// LIVE FEED - blood in the air and on the world: what a hit throws (ropes that stretch, thin out, snap into drops, and a
// short fine mist), what drips from a wound, and what all of it leaves on floors and walls (elongated spots, a splash with
// runs, smears, a pool that creeps out).
//
// FLFBloodSim is plain C++ and takes its collisions through a function, so it is tested without a renderer. A rope is a chain
// of beads thrown with slightly different speeds; the thread between two beads keeps its volume, so it thins as it
// stretches, pulls the beads together a little, and snaps when it gets too thin. ALFBloodActor draws threads, beads and
// landed spots as instanced meshes (M_Blood) and the rest as decals (Scripts/create_blood_assets.py). Cosmetic, per machine.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "LFBlood.generated.h"

class UDecalComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;

struct FLFBloodContact
{
	FVector Point = FVector::ZeroVector;
	FVector Normal = FVector::UpVector;
};

/** The first solid thing between two points. */
using FLFBloodTrace = TFunctionRef<bool(const FVector& From, const FVector& To, FLFBloodContact& Out)>;

struct LIVEFEED_API FLFBloodSim
{
	struct FBead
	{
		FVector Pos = FVector::ZeroVector, Vel = FVector::ZeroVector, Last = FVector::ZeroVector;
		float Radius = 0.15f;       // cm
		float Age = 0.f;
		/** The thread to the next bead: its volume (cm3) and how long it can get (cm). 0 = none. */
		float Thread = 0.f;
		float Snap = 0.f;
		float Until = 0.f;          // the age at which the thread pinches off
		float Life = 4.f;           // fine spray is gone in the air before it lands
		bool bLinked = false;       // the bead before this one holds on to it
	};
	struct FPuff
	{
		FVector Pos = FVector::ZeroVector, Vel = FVector::ZeroVector;
		float Age = 0.f, Life = 0.4f, Size = 5.f, Grow = 30.f, Dense = 0.5f, Turn = 0.f;
	};
	struct FMark
	{
		FVector Pos = FVector::ZeroVector, Normal = FVector::UpVector, Along = FVector::ForwardVector;
		float Long = 0.5f, Wide = 0.5f;   // half sizes, cm
	};

	int32 MaxBeads = 1800;

	FLFBloodSim() : Rng(0x51A2B) {}
	void Seed(int32 S) { Rng.Initialize(S); }

	/** Ropes: Count chains thrown from Pos along Dir (a cone), the front of each faster than its tail. */
	void Ropes(const FVector& Pos, const FVector& Dir, int32 Count, float SpeedMin, float SpeedMax, float ConeDeg, float Thick);
	/** Ropes in a few directions off the axis (Lean degrees away from it): a burst is lopsided, not a star. */
	void Lobes(const FVector& Pos, const FVector& Dir, int32 HowMany, int32 Count, float SpeedMin, float SpeedMax, float LeanMin, float LeanMax, float Thick);
	/** Loose drops. */
	void Drops(const FVector& Pos, const FVector& Dir, int32 Count, float SpeedMin, float SpeedMax, float ConeDeg, float RadiusMin, float RadiusMax);
	void Mist(const FVector& Pos, const FVector& Dir, int32 Count, float Speed, float Size, float Dense);
	/** Fine spray: droplets that shoot out, stop and fade within a third of a second. */
	void Spray(const FVector& Pos, const FVector& Dir, int32 Count, float Speed, float ConeDeg);
	void Step(float Dt, FLFBloodTrace Trace, TArray<FMark>& Landed);
	void Clear() { Beads.Reset(); Puffs.Reset(); }

	const TArray<FBead>& GetBeads() const { return Beads; }
	const TArray<FPuff>& GetPuffs() const { return Puffs; }
	int32 NumThreads() const;
	/** Half thickness of the thread after bead I, cm. */
	float ThreadRadius(int32 I) const;

private:
	TArray<FBead> Beads;
	TArray<FPuff> Puffs;
	FRandomStream Rng;
};

UCLASS(NotPlaceable, Transient)
class LIVEFEED_API ALFBloodActor : public AActor
{
	GENERATED_BODY()

public:
	ALFBloodActor();
	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;

	struct FGrowing   // a decal that changes for a while
	{
		TWeakObjectPtr<UDecalComponent> Decal;
		TWeakObjectPtr<UMaterialInstanceDynamic> Mid;
		float Age = 0.f, Delay = 0.f;
		float Most = 30.f;      // pool: radius in cm. Splash: how far the runs get (0..1)
		float Slow = 20.f;      // seconds to about 2/3 of it
		bool bPool = false;
		float Fed = 1.f;        // pool: 1 while blood still comes
	};

	FLFBloodSim Sim;
	TArray<FGrowing> Growing;
	TArray<TWeakObjectPtr<UDecalComponent>> Splashes, Smears;
	int32 LandedNext = 0;
	int32 LandedTotal = 0;

	UDecalComponent* Decal(const TCHAR* Material, const FVector& At, const FVector& Normal, const FVector& Up, const FVector& Size);
	void ClearAll();

private:
	void Draw();
	void Land(const TArray<FLFBloodSim::FMark>& Marks);

	UPROPERTY(VisibleAnywhere, Category="Blood")
	TObjectPtr<UInstancedStaticMeshComponent> Threads;
	UPROPERTY(VisibleAnywhere, Category="Blood")
	TObjectPtr<UInstancedStaticMeshComponent> Drops;
	UPROPERTY(VisibleAnywhere, Category="Blood")
	TObjectPtr<UInstancedStaticMeshComponent> Spots;
	UPROPERTY(VisibleAnywhere, Category="Blood")
	TObjectPtr<UInstancedStaticMeshComponent> Haze;

	TArray<FTransform> PrevThreads, PrevDrops;
	TArray<FLFBloodSim::FMark> Landed;
};

UCLASS()
class LIVEFEED_API ULFBloodSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	/** One hit: a little back towards the shooter from Entry, most of it out of Exit along Dir. Strength 1 = a 9 mm through the chest. */
	void Burst(const FVector& Entry, const FVector& Exit, bool bExit, const FVector& Dir, float Strength, const AActor* Body);
	/** One beat of a cut artery, or a dribble. */
	void Spurt(const FVector& Pos, const FVector& Dir, float Strength);
	void Drip(const FVector& Pos, const FVector& Vel, float Radius = 0.22f);
	/** Starts a pool on the floor under At. Returns its number, or -1 if there is no floor close by. */
	int32 StartPool(const FVector& At, float MostCm, float Slow, const AActor* Body);
	void FeedPool(int32 Pool, float MostCm);
	void Smear(const FVector& From, const FVector& To, float WidthCm, const AActor* Body);
	/** A wound on bare skin: stuck to a bone. */
	UDecalComponent* SkinWound(USceneComponent* On, FName Bone, const FVector& Point, const FVector& Out, float SizeCm);
	void Clear();

	ALFBloodActor* GetActor(bool bMake = true);

private:
	UPROPERTY(Transient)
	TObjectPtr<ALFBloodActor> Actor;
};
