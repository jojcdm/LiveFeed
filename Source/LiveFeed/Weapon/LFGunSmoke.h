// LIVE FEED - gun smoke: muzzle jet, buoyant cloud, ejection-port puff, hot-barrel wisp and indoor haze.
//
// Physics-based estimates (no measured source): propellant smoke leaves the muzzle as a short jet (3-6 m/s) that air
// drag stops within ~0.1 s; the warm cloud then rises slowly (0.1-0.3 m/s), drifts with the air, spreads (size ~ sqrt t)
// and thins out over 2-4 s indoors. Rapid fire leaves a faint haze that drifts and slowly clears.
//
// The puffs are simulated on the CPU (a few hundred at most) and drawn as lit, camera-facing translucent cards in one
// instanced mesh, sorted back to front each frame. Lit (not unlit) so smoke shows in the weapon light and range lights
// and barely in darkness. The material fades softly where a card meets geometry. Spawned in the same frame as the shot.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "LFGunSmoke.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;

/** What a bullet hit, for its impact effect. */
enum class ELFImpactSurface : uint8
{
	Dust,     // concrete, block, wood: a puff of grey dust
	Steel,    // the deflector and steel plates: a spark flash and a little dust
	Rubber,   // baffles and the berm: a small dark puff
	Paper,    // a paper target: a few fibres
	Wood,     // target stands
	None      // nothing to show (people)
};

/** Every gun-smoke number, as a data asset (DA_GunSmoke). All values are estimates [E]; tune by eye. */
UCLASS(BlueprintType)
class LIVEFEED_API ULFGunSmokeSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	// --- Muzzle jet ---
	UPROPERTY(EditAnywhere, Category="Muzzle Jet", meta=(ClampMin="0", ClampMax="20"))
	int32 JetPuffs = 8;

	UPROPERTY(EditAnywhere, Category="Muzzle Jet", meta=(Units="cm/s"))
	float JetSpeedMin = 300.f;

	UPROPERTY(EditAnywhere, Category="Muzzle Jet", meta=(Units="cm/s"))
	float JetSpeedMax = 600.f;

	/** Half-angle of the jet cone around the bore. */
	UPROPERTY(EditAnywhere, Category="Muzzle Jet", meta=(ClampMin="0", ClampMax="60"))
	float JetConeDeg = 10.f;

	/** Drag time constant of the jet: speed falls to e^-1 in this time (0.03 s -> ~4% left at 0.1 s). */
	UPROPERTY(EditAnywhere, Category="Muzzle Jet", meta=(Units="s"))
	float JetDragSeconds = 0.03f;

	UPROPERTY(EditAnywhere, Category="Muzzle Jet", meta=(Units="cm"))
	float JetStartSizeCm = 2.5f;

	/** Peak opacity of one puff card (its soft, noisy edge averages far less). Retuned 2026-12-08 after player feedback
	 *  that the plume looked fake and far too thick: ~80% less smoke per shot; it should only read in a strong beam.
	 *  Then (same day, "more fluid, less patterned") split into more, smaller, thinner puffs: 8 x 0.05 at 2.5 cm
	 *  (was 3 x 0.1 at 3 cm), about the same smoke in all (opacity x area within ~10%). */
	UPROPERTY(EditAnywhere, Category="Muzzle Jet", meta=(ClampMin="0", ClampMax="1"))
	float PuffOpacity = 0.05f;

	// --- Cloud ---
	/** Rise speed of the warm cloud (0.1-0.3 m/s). */
	UPROPERTY(EditAnywhere, Category="Cloud", meta=(Units="cm/s"))
	float RiseSpeed = 18.f;

	/** How fast a puff takes up the rise speed and the air current once the jet has stopped. */
	UPROPERTY(EditAnywhere, Category="Cloud", meta=(Units="s"))
	float BuoyancySeconds = 0.5f;

	/** Slow swirl of the air: a curl-noise velocity field (divergence free, so puffs near each other move together like
	 *  one stirred cloud and the smoke curls instead of wobbling in step). Typical speed. */
	UPROPERTY(EditAnywhere, Category="Cloud", meta=(Units="cm/s"))
	float TurbulenceSpeed = 6.f;

	/** How fast the swirl pattern itself changes. */
	UPROPERTY(EditAnywhere, Category="Cloud", meta=(Units="Hz"))
	float TurbulenceHz = 0.35f;

	/** Size of the swirls. */
	UPROPERTY(EditAnywhere, Category="Cloud", meta=(Units="cm"))
	float TurbulenceScaleCm = 22.f;

	/** Each puff turns at its own random rate up to this (either way), slowing as it spreads. */
	UPROPERTY(EditAnywhere, Category="Cloud", meta=(Units="deg/s"))
	float SpinDegPerSecond = 35.f;

	/** Random spread of each puff's size and life, +/- this fraction. */
	UPROPERTY(EditAnywhere, Category="Cloud", meta=(ClampMin="0", ClampMax="0.6"))
	float Variation = 0.28f;

	/** Puff diameter grows as size0 + Growth * sqrt(age). */
	UPROPERTY(EditAnywhere, Category="Cloud")
	float GrowthCmPerSqrtSecond = 10.f;

	UPROPERTY(EditAnywhere, Category="Cloud", meta=(Units="cm"))
	float MaxPuffSizeCm = 28.f;

	/** Lifetime indoors (still air), +/-25% per puff. */
	UPROPERTY(EditAnywhere, Category="Cloud", meta=(Units="s"))
	float LifeSecondsIndoor = 2.3f;

	/** Outdoors the smoke is torn up and gone sooner. */
	UPROPERTY(EditAnywhere, Category="Cloud", meta=(ClampMin="0.1", ClampMax="1"))
	float OutdoorLifeScale = 0.5f;

	UPROPERTY(EditAnywhere, Category="Cloud", meta=(Units="s"))
	float FadeInSeconds = 0.03f;

	// --- Ejection port ---
	UPROPERTY(EditAnywhere, Category="Ejection Port", meta=(ClampMin="0", ClampMax="10"))
	int32 PortPuffs = 2;

	UPROPERTY(EditAnywhere, Category="Ejection Port", meta=(Units="cm/s"))
	float PortSpeed = 90.f;

	UPROPERTY(EditAnywhere, Category="Ejection Port", meta=(ClampMin="0", ClampMax="1"))
	float PortOpacity = 0.04f;

	UPROPERTY(EditAnywhere, Category="Ejection Port", meta=(Units="cm"))
	float PortStartSizeCm = 1.5f;

	// --- Hot-barrel wisp after the last shot ---
	/** The wisp starts once no shot has followed for this long. */
	UPROPERTY(EditAnywhere, Category="Wisp", meta=(Units="s"))
	float WispDelay = 0.1f;

	UPROPERTY(EditAnywhere, Category="Wisp", meta=(Units="s"))
	float WispSeconds = 0.8f;

	UPROPERTY(EditAnywhere, Category="Wisp")
	float WispPuffsPerSecond = 14.f;

	UPROPERTY(EditAnywhere, Category="Wisp", meta=(ClampMin="0", ClampMax="1"))
	float WispOpacity = 0.06f;

	UPROPERTY(EditAnywhere, Category="Wisp", meta=(Units="cm"))
	float WispStartSizeCm = 0.8f;

	UPROPERTY(EditAnywhere, Category="Wisp", meta=(Units="s"))
	float WispLifeSeconds = 0.9f;

	/** Slide locked open on an empty magazine: more smoke curls out of the open chamber too. */
	UPROPERTY(EditAnywhere, Category="Wisp")
	float SlideLockWispScale = 1.8f;

	// --- Indoor haze ---
	UPROPERTY(EditAnywhere, Category="Haze", meta=(ClampMin="0", ClampMax="5"))
	int32 HazePuffsPerShot = 1;

	UPROPERTY(EditAnywhere, Category="Haze", meta=(Units="cm"))
	float HazeStartSizeCm = 50.f;

	UPROPERTY(EditAnywhere, Category="Haze")
	float HazeGrowthCmPerSqrtSecond = 40.f;

	UPROPERTY(EditAnywhere, Category="Haze", meta=(Units="cm"))
	float HazeMaxSizeCm = 300.f;

	UPROPERTY(EditAnywhere, Category="Haze", meta=(ClampMin="0", ClampMax="1"))
	float HazeOpacity = 0.012f;

	UPROPERTY(EditAnywhere, Category="Haze", meta=(Units="s"))
	float HazeLifeSeconds = 14.f;

	/** Global cap on haze puffs: the oldest goes first. */
	UPROPERTY(EditAnywhere, Category="Haze", meta=(ClampMin="0", ClampMax="200"))
	int32 MaxHazePuffs = 24;

	// --- Bullet impacts (so a miss shows where it went). A 9 mm into concrete or a dirt berm kicks up a puff 20-40 cm
	//     across within a quarter second; smaller than that it is under a few pixels at 15 m in the chest camera. ---
	UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0", ClampMax="30"))
	int32 ImpactPuffs = 10;

	UPROPERTY(EditAnywhere, Category="Impact", meta=(Units="cm/s"))
	float ImpactSpeedMin = 150.f;

	UPROPERTY(EditAnywhere, Category="Impact", meta=(Units="cm/s"))
	float ImpactSpeedMax = 600.f;

	/** Half-angle of the puff around the surface normal. */
	UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0", ClampMax="89"))
	float ImpactConeDeg = 40.f;

	UPROPERTY(EditAnywhere, Category="Impact", meta=(Units="s"))
	float ImpactDragSeconds = 0.05f;

	UPROPERTY(EditAnywhere, Category="Impact", meta=(Units="cm"))
	float ImpactStartSizeCm = 8.f;

	UPROPERTY(EditAnywhere, Category="Impact")
	float ImpactGrowthCmPerSqrtSecond = 45.f;

	UPROPERTY(EditAnywhere, Category="Impact", meta=(Units="cm"))
	float ImpactMaxSizeCm = 70.f;

	UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0", ClampMax="1"))
	float ImpactOpacity = 0.7f;

	UPROPERTY(EditAnywhere, Category="Impact", meta=(Units="s"))
	float ImpactLifeSeconds = 1.6f;

	/** Dust is heavier than smoke: it sinks slowly instead of rising. */
	UPROPERTY(EditAnywhere, Category="Impact", meta=(Units="cm/s"))
	float ImpactSettleSpeed = 12.f;

	UPROPERTY(EditAnywhere, Category="Impact")
	FLinearColor ImpactDustColor = FLinearColor(0.62f, 0.58f, 0.52f);

	/** Steel: a brief orange spark flash. */
	UPROPERTY(EditAnywhere, Category="Impact", meta=(Units="lm"))
	float SparkLumens = 2500.f;

	UPROPERTY(EditAnywhere, Category="Impact", meta=(Units="s"))
	float SparkSeconds = 0.045f;

	// --- Look and budget ---
	UPROPERTY(EditAnywhere, Category="Look")
	FLinearColor SmokeColor = FLinearColor(0.72f, 0.72f, 0.70f);

	/** Soft-particle fade: cards fade out this close to the surface behind them. */
	UPROPERTY(EditAnywhere, Category="Look", meta=(Units="cm"))
	float SoftFadeCm = 25.f;

	/** Global cap on all puffs: the oldest goes first. */
	UPROPERTY(EditAnywhere, Category="Look", meta=(ClampMin="16", ClampMax="4000"))
	int32 MaxPuffs = 600;
};

/** The smoke simulation itself, with no rendering (also used by the tests). Units: cm, s. */
struct LIVEFEED_API FLFSmokeSim
{
	enum class EKind : uint8 { Plume, Haze, Dust };

	struct FPuff
	{
		FVector Pos = FVector::ZeroVector;
		FVector Vel = FVector::ZeroVector;
		float Age = 0.f;
		float Life = 1.f;
		float Size0 = 1.f;
		float Growth = 0.f;
		float MaxSize = 1.f;
		float Opacity = 0.f;
		float DragSeconds = 0.05f;
		float Seed = 0.f;
		float Spin = 0.f;               // deg at birth
		float SpinRate = 0.f;           // deg/s at birth
		EKind Kind = EKind::Plume;
	};

	void Configure(const ULFGunSmokeSettings& InSettings) { Settings = &InSettings; }
	void SetAmbient(const FVector& InAirCmS, bool bInIndoor) { Air = InAirCmS; bIndoor = bInIndoor; }

	/** One shot: the muzzle jet, the ejection-port puff and (indoors) a haze puff. */
	void EmitShot(const FVector& Muzzle, const FVector& BoreDir, const FVector& Port, const FVector& PortDir);

	/** A bullet impact: a puff thrown off the surface along its normal. Strength scales the count and density. */
	void EmitImpact(const FVector& Pos, const FVector& Normal, float Strength, float SizeScale = 1.f);

	/** One small, slow puff of the hot-barrel wisp. */
	void EmitWisp(const FVector& Pos, const FVector& Dir, float Strength);

	void Step(float Dt);
	void Reset() { Puffs.Reset(); }

	int32 Num() const { return Puffs.Num(); }
	int32 NumHaze() const;
	const TArray<FPuff>& GetPuffs() const { return Puffs; }

	float SizeOf(const FPuff& P) const;
	float AlphaOf(const FPuff& P) const;
	/** The card's roll about the view, deg. */
	float SpinOf(const FPuff& P) const;

	FRandomStream Random{ 0x5307E };

private:
	FPuff& Add(EKind Kind);
	const ULFGunSmokeSettings& S() const { return Settings ? *Settings : *GetDefault<ULFGunSmokeSettings>(); }
	float LifeScale() const { return bIndoor ? 1.f : S().OutdoorLifeScale; }

	/** The air's swirl at a point (curl of a smooth noise potential), cm/s. */
	FVector Swirl(const FVector& Pos) const;
	float Vary() { return Random.FRandRange(1.f - S().Variation, 1.f + S().Variation); }

	const ULFGunSmokeSettings* Settings = nullptr;
	TArray<FPuff> Puffs;
	float SimTime = 0.f;
	FVector Air = FVector::ZeroVector;
	bool bIndoor = false;
};

/** Draws one world's smoke: one instanced card mesh, rebuilt each frame after everything else has moved. */
UCLASS(NotPlaceable, Transient)
class LIVEFEED_API ALFGunSmokeActor : public AActor
{
	GENERATED_BODY()

public:
	ALFGunSmokeActor();

	virtual void Tick(float DeltaSeconds) override;

	void Init(const ULFGunSmokeSettings& InSettings, const FLinearColor& Color);

	/** Brief light at a point (steel sparks). */
	void Flash(const FVector& Pos, float Lumens, float Seconds);
	FLFSmokeSim& GetSim() { return Sim; }

	/** Rebuilds the cards now (also called after an emit so the smoke shows in the shot's own frame). */
	void UpdateCards();

private:
	UPROPERTY(VisibleAnywhere, Category="Smoke")
	TObjectPtr<UInstancedStaticMeshComponent> Cards;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MID;

	UPROPERTY(VisibleAnywhere, Category="Smoke")
	TObjectPtr<UPointLightComponent> FlashLight;

	double FlashOffTime = -1.0;

	FLFSmokeSim Sim;
	TArray<int32> Order;
};

/** Per-world access to the gun smoke. Spawns the smoke actor on first use; nothing on a dedicated server. */
UCLASS()
class LIVEFEED_API ULFGunSmokeSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	void EmitShot(const FVector& Muzzle, const FVector& BoreDir, const FVector& Port, const FVector& PortDir);
	void EmitWisp(const FVector& Pos, const FVector& Dir, float Strength);
	void EmitImpact(const FVector& Pos, const FVector& Normal, ELFImpactSurface Surface);
	void SetAmbient(const FVector& AirCmS, bool bIndoor);

	const ULFGunSmokeSettings& GetSettings();

	/** The live simulation, or null when nothing has been emitted yet (or on a dedicated server). */
	const FLFSmokeSim* GetSim() const;
	/** Impact dust (its own cards, in the dust colour). */
	const FLFSmokeSim* GetDustSim() const;

private:
	ALFGunSmokeActor* GetActor();
	ALFGunSmokeActor* GetDustActor();
	ALFGunSmokeActor* SpawnSmokeActor(const FLinearColor& Color);

	UPROPERTY(Transient)
	TObjectPtr<ALFGunSmokeActor> Actor;

	UPROPERTY(Transient)
	TObjectPtr<ALFGunSmokeActor> DustActor;

	UPROPERTY(Transient)
	TObjectPtr<const ULFGunSmokeSettings> Settings;

	FVector Air = FVector::ZeroVector;
	bool bIndoor = false;
};
