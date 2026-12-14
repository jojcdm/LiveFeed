// LIVE FEED - bullets as projectiles: drag and drop in flight, penetration with energy loss, ricochet by angle,
// per-material decals and debris. The server simulates; hits become point damage and impact effects for everyone.
//
// Flight: gravity plus quadratic drag, a = -k|v|v, k = 0.5 * rho * Cd * A / m (rho 1.225 kg/m3), in 2 ms steps.
// In a material, energy falls as dE/dx = -a * (1 + E/Eref): a constant cutting term plus a speed-squared term (the
// Poncelet form), with Eref = the bullet's own energy at 350 m/s, so a = the material's resistance at that speed.
//   a = Resistance (J/cm, 9 mm FMJ reference) * (A / A_9mm) * CoreHardness [* TumbleFactor in tissue] / 2
//   E(x) = (E0 + Eref) * exp(-a x / Eref) - Eref        depth to stop = Eref / a * ln(1 + E0 / Eref)
// Values and sources: Source/LiveFeed/Weapon/README.md ("Ballistics").

#pragma once

#include "CoreMinimal.h"
#include "Engine/HitResult.h"
#include "Subsystems/WorldSubsystem.h"
#include "LFBallistics.generated.h"

class AController;
class UDecalComponent;
class ULFWeaponProfile;
class UMaterialInterface;

/** What a bullet is going through. Tag an actor or component "LF_Mat_<Name>" (e.g. LF_Mat_Glass) to set it by hand. */
UENUM(BlueprintType)
enum class ELFBallisticMaterial : uint8
{
	Concrete,
	Drywall,
	Wood,
	Glass,
	SheetMetal,
	Steel,
	Flesh,
	Rubber,
	Paper,
	Ceramic,   // tiles, toilet, sink, tub
	Fabric,    // bedding, curtains, carpet, lamp shades
	Plastic,
	Water,     // wet ground: the bullet meets the asphalt under a film of water
	Count UMETA(Hidden)
};

/** How one material treats a bullet. */
struct LIVEFEED_API FLFBallisticMaterialProps
{
	/** J per cm for the 9 mm FMJ reference at 350 m/s. */
	float ResistanceJPerCm = 100.f;
	/** > 0: built as skins (walls of two drywall panels, car bodies, panes, paper). A body thicker than two skins
	 *  costs two skins (air between); a thinner one costs its real thickness. */
	float SkinCm = 0.f;
	/** Solid: the most material one pass counts (flesh: one body part). 0 = no cap. */
	float MaxSolidCm = 0.f;
	/** Ricochet below this grazing angle (deg from the surface): always under half of it, then less and less likely. */
	float RicochetCriticalDeg = 0.f;
	/** Share of the energy a ricochet keeps (at a skim; less nearer the critical angle). */
	float RicochetEnergyKeep = 0.5f;
	float RicochetScatterDeg = 3.f;
	/** Random turn on the way through, deg. */
	float DeflectDeg = 0.f;
	/** Damage points per joule left in the material. */
	float DamagePerJoule = 0.05f;
	/** Soft tissue: pointed rifle bullets tumble (ammo TumbleFactor applies). */
	bool bTumbles = false;

	static const FLFBallisticMaterialProps& Get(ELFBallisticMaterial M);
};

/** The bullet itself. Pistol9mm() and Rifle556() are the two loads; FromProfile reads a weapon profile. */
struct LIVEFEED_API FLFAmmo
{
	float MassGrams = 8.04f;
	float DiameterMm = 9.02f;
	float MuzzleVelocityMps = 350.f;
	float DragCoefficient = 0.29f;
	float CoreHardness = 1.f;
	float TumbleFactor = 1.f;

	static FLFAmmo FromProfile(const ULFWeaponProfile& Profile);
	static FLFAmmo Pistol9mm();
	static FLFAmmo Rifle556();

	float MassKg() const { return MassGrams * 0.001f; }
	float AreaM2() const;
	/** Drag constant k, 1/m. */
	float DragK() const;
	/** Frontal area over the 9 mm reference. */
	float AreaRatio() const;
	/** Energy at 350 m/s, J (the reference speed the resistance table is given at). */
	float RefEnergyJ() const { return 0.5f * MassKg() * 350.f * 350.f; }
};

enum class ELFBulletEventKind : uint8
{
	Enter,     // into a surface (EnergyJ = energy left in this body on the way through)
	Exit,      // out of the far side
	Ricochet,  // glanced off
	Stop       // came to rest inside
};

struct LIVEFEED_API FLFBulletEvent
{
	ELFBulletEventKind Kind = ELFBulletEventKind::Enter;
	ELFBallisticMaterial Material = ELFBallisticMaterial::Concrete;
	FVector Point = FVector::ZeroVector;
	FVector Normal = FVector::UpVector;   // the surface's outward normal there
	FVector Dir = FVector::ForwardVector; // the bullet's direction arriving
	float SpeedInMps = 0.f;
	float SpeedOutMps = 0.f;
	float EnergyJ = 0.f;
	FHitResult Hit;
};

/** The first surface along a segment, and where the bullet would come out of it. */
struct LIVEFEED_API FLFSurfaceHit
{
	FVector Point = FVector::ZeroVector;
	FVector Normal = FVector::UpVector;
	ELFBallisticMaterial Material = ELFBallisticMaterial::Concrete;
	/** Distance along the segment's direction from Point to the far side; < 0 = none found (thick, or a single sheet). */
	float ExitCm = -1.f;
	FVector ExitNormal = FVector::ZeroVector;
	FHitResult Hit;
};

/** Finds the first surface on From -> To. The world version traces; tests use slabs. */
using FLFTraceFn = TFunctionRef<bool(const FVector& From, const FVector& To, FLFSurfaceHit& Out)>;

/** One bullet in flight. Advance() is pure (all geometry comes through the trace function), so it is tested directly. */
struct LIVEFEED_API FLFBullet
{
	static constexpr float SubstepSeconds = 0.002f;
	static constexpr float MaxSeconds = 5.f;
	static constexpr float MinSpeedMps = 25.f;
	static constexpr int32 MaxRicochets = 3;

	FLFAmmo Ammo;
	FVector Pos = FVector::ZeroVector;
	FVector Vel = FVector::ZeroVector;   // cm/s
	float Age = 0.f;
	float DistanceCm = 0.f;
	float DragMul = 1.f;                 // a ricochet deforms the bullet: more drag, more resistance
	float ResistMul = 1.f;
	int32 Ricochets = 0;
	bool bDone = false;
	FRandomStream Rng;

	TWeakObjectPtr<AActor> Shooter;
	TWeakObjectPtr<AController> Instigator;
	/** One damage event per thing per bullet (paper + backer = one hole), but one per part of a body: a bullet that goes
	 *  through a raised hand still does all its harm to the chest behind it. The name is None for anything but a body. */
	TArray<TPair<TWeakObjectPtr<AActor>, FName>> Damaged;
	TArray<TWeakObjectPtr<UPrimitiveComponent>> Ignored;
	TFunction<void(const FLFBulletEvent&)> OnEvent;

	void Launch(const FLFAmmo& InAmmo, const FVector& Start, const FVector& Dir, int32 Seed);
	float SpeedMps() const { return float(Vel.Size()) * 0.01f; }
	float EnergyJ() const { const float V = SpeedMps(); return 0.5f * Ammo.MassKg() * V * V; }

	void Advance(float Dt, FLFTraceFn Trace, TArray<FLFBulletEvent>& OutEvents);

	/** Energy after Cm of material with cutting term A (J/cm) for a bullet with reference energy ERef. <= 0: stopped. */
	static float EnergyAfter(float E0, float Cm, float A, float ERef);
	static float DepthToStop(float E0, float A, float ERef);
	/** The cutting term a (J/cm) for this bullet in this material. */
	float CuttingTerm(ELFBallisticMaterial M) const;

private:
	void Resolve(const FLFSurfaceHit& S, TArray<FLFBulletEvent>& OutEvents);
	void SetEnergy(float E, const FVector& Dir);
	FVector Scatter(const FVector& Dir, float ConeDeg);
};

/** All bullets in a world. Fire() on the server; Tick moves them. Decals are spawned locally (from the multicast). */
UCLASS()
class LIVEFEED_API ULFBallisticsSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	using FOnEvent = TFunction<void(const FLFBulletEvent&)>;

	/** Launch a bullet. Seed < 0 = random. Events also apply point damage (energy left x material DamagePerJoule) and
	 *  push physics bodies; OnEvent is for effects. */
	void Fire(const FLFAmmo& Ammo, const FVector& Start, const FVector& Dir, AActor* Shooter, AController* Instigator,
		FOnEvent OnEvent = nullptr, int32 Seed = -1);
	void StepAll(float Dt);
	int32 NumInFlight() const { return Bullets.Num(); }

	/** The first surface on From -> To in this world, with its thickness (component traces back from beyond it). */
	bool TraceWorld(const FLFBullet& Bullet, const FVector& From, const FVector& To, FLFSurfaceHit& Out) const;
	/** Tag, range target, pawn, physical material, then material name; concrete if nothing says otherwise. */
	static ELFBallisticMaterial Classify(const FHitResult& Hit);

	/** A bullet mark (M_ImpactDecal), set up for the material. Old marks are recycled past MaxDecals. */
	void SpawnImpactDecal(const FVector& Pos, const FVector& Normal, const FVector& Dir, ELFBallisticMaterial Mat,
		ELFBulletEventKind Kind, bool bTyre = false);
	int32 NumDecals() const { return Decals.Num(); }

	static constexpr int32 MaxDecals = 160;

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

private:
	void Dispatch(FLFBullet& Bullet, const FLFBulletEvent& E);

	TArray<FLFBullet> Bullets;
	TArray<TWeakObjectPtr<UDecalComponent>> Decals;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> DecalMaterial;
	bool bDecalLoaded = false;
};
