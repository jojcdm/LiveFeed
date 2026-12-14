// LIVE FEED - solid debris thrown out of a bullet impact: concrete chips, paper confetti, wood splinters, gypsum chunks,
// rubber crumbs, glass glitter and steel sparks.
//
// The dust and powder puffs (LFGunSmoke) are the soft part of an impact; this is the hard part: small lit pieces that
// fly out of the face the bullet came through, fall under gravity, bounce on the floor and the struck surface, and
// (chips, splinters, crumbs) stay on the floor for a few seconds. Sparks are short, hot, emissive streaks stretched
// along their velocity. The amount and speed scale with the bullet's energy (a 9 mm ~ 500 J is 1x).
//
// FLFDebrisSim is plain C++ (tested without a renderer). ALFImpactDebrisActor draws it with one instanced cube per
// look (M_Debris, per-instance custom data 0 = heat for the sparks). Instances carry their previous transforms so
// the fast pieces get motion blur. Counts are capped (live and resting) to keep the frame cost flat.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "Weapon/LFGunSmoke.h"
#include "LFImpactDebris.generated.h"

class UDecalComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;

/** How a debris piece looks (one instanced mesh each). */
enum class ELFDebrisLook : uint8
{
	Concrete,   // grey chips
	Paper,      // off-white confetti
	Ink,        // confetti from the printed silhouette
	Cardboard,  // brown backer flakes
	Wood,       // pale splinters
	Drywall,    // white gypsum chunks
	Rubber,     // black crumbs
	Glass,      // glossy glitter
	Paint,      // car paint flakes
	Spark,      // hot steel / lead (emissive)
	Ceramic,    // white glazed shards
	Lint,       // fibres and down
	Plastic,    // flakes of a housing
	Water,      // drops
	Count
};

/** One kind of piece in an impact. Speeds in cm/s, sizes in cm, times in s. */
struct FLFDebrisBurst
{
	ELFDebrisLook Look = ELFDebrisLook::Concrete;
	int32 Count = 0;
	float SizeMin = 0.2f, SizeMax = 0.6f;
	FVector Shape = FVector(1.f, 1.f, 1.f);   // relative dimensions (x along the flight at launch)
	float SpeedMin = 200.f, SpeedMax = 800.f;
	float ConeDeg = 45.f;
	float ReflectWeight = 0.3f;   // 0: straight out of the surface, 1: along the bullet's mirror direction
	float Drag = 0.5f;            // 1/s
	float Bounce = 0.3f;
	float Flutter = 0.f;          // random push, cm/s^2 (paper flakes tumble and drift)
	float Life = 1.f;             // in flight; a piece that has come to rest may stay longer (Persist)
	float Persist = 0.f;          // seconds a resting piece stays on the floor
	float SpinMax = 30.f;         // rad/s
};

/** The plain simulation. */
struct LIVEFEED_API FLFDebrisSim
{
	struct FPiece
	{
		FVector Pos = FVector::ZeroVector;
		FVector Vel = FVector::ZeroVector;
		FVector Spin = FVector::ZeroVector;   // axis * rad/s
		FQuat Rot = FQuat::Identity;
		FVector Size = FVector(0.5f);
		FVector PlaneP = FVector::ZeroVector; // the struck surface: pieces bounce off it rather than pass back through
		FVector PlaneN = FVector::UpVector;
		float FloorZ = -UE_BIG_NUMBER;
		float Age = 0.f;
		float Life = 1.f;
		float Persist = 0.f;
		float RestAge = 0.f;
		float Drag = 0.5f;
		float Bounce = 0.3f;
		float Flutter = 0.f;
		ELFDebrisLook Look = ELFDebrisLook::Concrete;
		bool bResting = false;
		FTransform LastXf;                    // last drawn (for motion blur)
		bool bDrawn = false;
	};

	int32 MaxPieces = 500;
	int32 MaxResting = 160;
	float Gravity = 980.f;
	/** Spark streak: the length a spark draws is its travel over this long (as a camera shutter would smear it). */
	float StreakSeconds = 1.f / 60.f;

	FLFDebrisSim() : Rng(0x1F2E3D) {}
	void Seed(int32 S) { Rng.Initialize(S); }

	/** The pieces an impact on this surface throws, at 1x energy. Returns the number of bursts written (<= 3). */
	static int32 GetBursts(ELFImpactSurface Surface, FLFDebrisBurst Out[3]);
	/** Energy factor for a bullet energy in J: sqrt(E / 500), 0.4..2. */
	static float EnergyScale(float EnergyJ);

	/** Throws an impact's pieces. Dir = the bullet's direction arriving; Normal = the struck face's outward normal (the
	 *  side the pieces come out of). FloorZ = the floor below. Returns the number of pieces added. */
	int32 Emit(const FVector& Pos, const FVector& Normal, const FVector& Dir, ELFImpactSurface Surface, float EnergyJ,
		float FloorZ, bool bInkFace = false);
	int32 EmitBurst(const FLFDebrisBurst& B, const FVector& Pos, const FVector& Normal, const FVector& Dir, float Scale,
		float FloorZ);

	void Step(float Dt);
	void Clear() { Pieces.Reset(); }

	/** The transform a piece draws with (engine cube: 100 cm), sparks stretched along their velocity. MinSizeCm: the
	 *  piece is drawn at least this large (its longest side; a spark's thickness), so it stays visible far away. */
	FTransform PieceTransform(const FPiece& P, float MinSizeCm = 0.f) const;
	/** 0..1: a spark's heat (custom data 0), 1 for everything else. */
	static float Heat(const FPiece& P);

	const TArray<FPiece>& GetPieces() const { return Pieces; }
	TArray<FPiece>& GetPiecesMutable() { return Pieces; }
	int32 NumMoving() const;
	int32 NumResting() const { return Pieces.Num() - NumMoving(); }

private:
	TArray<FPiece> Pieces;
	FRandomStream Rng;
};

/** Draws the debris. Spawned by the subsystem; ticks itself. */
UCLASS(NotPlaceable, Transient)
class LIVEFEED_API ALFImpactDebrisActor : public AActor
{
	GENERATED_BODY()

public:
	ALFImpactDebrisActor();
	virtual void Tick(float DeltaSeconds) override;

	FLFDebrisSim& GetSim() { return Sim; }

	/** Smallest a piece is drawn on screen, in pixels (at 1920 wide). Real fragments are 1-5 mm, under a pixel past
	 *  a few metres, yet in real footage they show as specks and streaks (blur, sharpening, compression). Near
	 *  pieces draw at their true size. */
	float MinPixels = 2.f;
	void UpdateInstances();

	/** Base colour, roughness, metallic, emissive (sparks) per look. */
	static void LookParams(ELFDebrisLook Look, FLinearColor& OutColor, float& OutRough, float& OutMetal, FLinearColor& OutEmissive);

private:
	UPROPERTY(VisibleAnywhere, Category="Debris")
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Groups;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> MIDs;

	FLFDebrisSim Sim;
	TArray<FTransform> Cur, Prev;
	TArray<float> HeatData;
	bool bWasEmpty = true;
};

/** A hook for impact sounds (ricochet whine, paper snap): fires on every client for every impact it shows. */
DECLARE_MULTICAST_DELEGATE_FourParams(FLFOnImpactFX, const FVector& /*Pos*/, const FVector& /*Normal*/, ELFImpactSurface, float /*EnergyJ*/);

/** What a hit leaves round its hole: rows of the mark atlas (M_ImpactMark, Scripts/create_impact_marks.py). */
enum class ELFImpactMark : uint8 { DrywallEntry, DrywallExit, Concrete, Wood, SheetMetal, Rubber, Steel, Dust };

/** Per-world debris. Nothing on a dedicated server. */
UCLASS()
class LIVEFEED_API ULFImpactDebrisSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	/** Throws the pieces for one impact (finds the floor below itself). bInkFace: a hit on the printed silhouette. */
	void EmitImpact(const FVector& Pos, const FVector& Normal, const FVector& Dir, ELFImpactSurface Surface, float EnergyJ,
		bool bInkFace = false, bool bMarks = true);

	/** Grains of powder that leave the muzzle still burning: 0-6 short sparks, gone within two frames. */
	void EmitMuzzleSparks(const FVector& Muzzle, const FVector& Bore);

	/** Removes every piece (range reset). */
	void Clear();

	/** Puts one mark on a surface (a random one of its four pictures, turned and sized at random, ~WidthCm across).
	 *  Outer, if given, owns the decal (set dressing: not counted, never recycled); otherwise the oldest of MaxMarks goes first. */
	UDecalComponent* AddMark(ELFImpactMark Mark, const FVector& Pos, const FVector& Normal, float WidthCm, FRandomStream& Rand,
		AActor* Outer = nullptr);

	int32 MaxMarks = 160;

	const FLFDebrisSim* GetSim() const;

	/** A layer right behind a face this bullet has just marked (S3-10): no mark of its own. */
	bool IsUnderFace(const FVector& Pos, const FVector& Normal);

	FLFOnImpactFX OnImpactFX;

private:
	/** The marks one impact leaves: the torn or chipped surround, and on walls the dust that ran down below it. */
	double LastFaceTime = -1.0;
	FVector LastFacePos = FVector::ZeroVector, LastFaceNormal = FVector::UpVector;
	void MarkImpact(const FVector& Pos, const FVector& Normal, const FVector& Dir, ELFImpactSurface Surface);

	ALFImpactDebrisActor* GetActor();

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> MarkMaterial;

	bool bMarkLoaded = false;
	TArray<TWeakObjectPtr<UDecalComponent>> Marks;
	FRandomStream MarkRandom{ 2611 };

	UPROPERTY(Transient)
	TObjectPtr<ALFImpactDebrisActor> Actor;
};
