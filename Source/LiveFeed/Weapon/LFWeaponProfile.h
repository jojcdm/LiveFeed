// LIVE FEED - one firearm + load + shooter: everything the weapon dynamics need.
// Defaults: patrol carbine (16" AR-15 / M4-type, A2 birdcage, 5.56 M855 62 gr), trained officer, standing.
// Sources and which values are measured vs estimated: Source/LiveFeed/Weapon/README.md and HANDOFF.md.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "LFWeaponProfile.generated.h"

/** One force pulse the gun pushes into the shooter. Times from trigger break; impulse as a fraction of free-recoil impulse.
 *  A negative fraction is a forward tap (e.g. the bolt carrier slamming back into battery). */
USTRUCT(BlueprintType)
struct LIVEFEED_API FLFRecoilPulse
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Pulse", meta=(ClampMin="0", ClampMax="500"))
	float StartMs = 0.f;

	UPROPERTY(EditAnywhere, Category="Pulse", meta=(ClampMin="0.2", ClampMax="50"))
	float DurationMs = 3.f;

	UPROPERTY(EditAnywhere, Category="Pulse", meta=(ClampMin="-1", ClampMax="1.5"))
	float ImpulseFraction = 1.f;
};

/** One band of hold sway: band-limited noise around a centre frequency. RMS in milliradians (1 mrad = 0.0573 deg = 3.44 MOA). */
USTRUCT(BlueprintType)
struct LIVEFEED_API FLFSwayBand
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Sway", meta=(ClampMin="0.05", ClampMax="30"))
	float FrequencyHz = 1.f;

	/** Resonance sharpness: ~0.7 = broad drift, 3 = narrow tremor peak, 6+ = near-periodic (breathing). */
	UPROPERTY(EditAnywhere, Category="Sway", meta=(ClampMin="0.3", ClampMax="20"))
	float Q = 0.7f;

	UPROPERTY(EditAnywhere, Category="Sway", meta=(ClampMin="0", ClampMax="50"))
	float RmsMradPitch = 1.f;

	UPROPERTY(EditAnywhere, Category="Sway", meta=(ClampMin="0", ClampMax="50"))
	float RmsMradYaw = 1.f;

	/** How much this band grows at full exertion (heart rate ~170). */
	UPROPERTY(EditAnywhere, Category="Sway", meta=(ClampMin="1", ClampMax="5"))
	float ExertionMultiplier = 1.8f;

	/** Frequency multiplier at full exertion (breathing speeds up ~2.5x). */
	UPROPERTY(EditAnywhere, Category="Sway", meta=(ClampMin="1", ClampMax="4"))
	float ExertionFrequencyMultiplier = 1.f;
};

UCLASS(BlueprintType)
class LIVEFEED_API ULFWeaponProfile : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	ULFWeaponProfile();

	// ---------- 1 Ballistics (drives the recoil impulse) ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Ballistics", meta=(ClampMin="0.1", ClampMax="100"))
	float BulletMassGrams = 4.02f;      // 62 gr M855

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Ballistics", meta=(ClampMin="50", ClampMax="1500"))
	float MuzzleVelocityMps = 913.5f;   // 16" barrel, 2,997 fps

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Ballistics", meta=(ClampMin="0", ClampMax="10"))
	float PowderMassGrams = 1.69f;      // ~26 gr WC844 (estimate)

	/** Powder gas exit velocity as a multiple of muzzle velocity (SAAMI/Hatcher: 1.75 rifle, 1.5 pistol/shotgun). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Ballistics", meta=(ClampMin="1", ClampMax="3"))
	float GasVelocityFactor = 1.75f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Ballistics", meta=(ClampMin="0.3", ClampMax="10"))
	float FirearmMassKg = 3.63f;        // Colt LE6920 + loaded 30-rd magazine

	/** Free-recoil impulse, N*s: bullet momentum + powder gas momentum. */
	float ComputeFreeRecoilImpulse() const;
	/** Free-recoil velocity of the gun alone, m/s. */
	float ComputeFreeRecoilVelocity() const;
	/** Free-recoil energy, J. */
	float ComputeFreeRecoilEnergy() const;

	// ---------- 2 Action (timing of the pushes into the shooter) ----------
	/** Ballistic pulse, buffer bottoming out, carrier returning to battery. Fractions should sum to ~1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Action")
	TArray<FLFRecoilPulse> Pulses;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Action", meta=(ClampMin="30", ClampMax="2000"))
	float CyclicRateRPM = 800.f;

	/** Semi-auto: one shot per trigger press. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Action")
	bool bSemiAuto = true;

	// ---------- 3 Shooter response (calibrated to measured/observed behaviour) ----------
	/** Peak muzzle rise of a single shot for a trained shooter, standing, degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="0", ClampMax="40"))
	float MuzzleRiseDeg = 1.5f;

	/** Peak rearward travel of the gun into the shoulder / hands, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="0", ClampMax="15"))
	float RearwardCm = 2.0f;

	/** Time for the muzzle to settle back on target (within 2%), ms. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="30", ClampMax="2000"))
	float RecoveryMs = 170.f;

	/** Damping ratio of the shooter's return (0.7-0.9: a trained shooter drives the gun back without bounce). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="0.2", ClampMax="1.5"))
	float DampingRatio = 0.8f;

	/** Shot-to-shot spread of rise (fraction) and sideways kick (deg, +/-). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="0", ClampMax="1"))
	float RiseSpread = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="0", ClampMax="10"))
	float YawSpreadDeg = 0.35f;

	/** Average sideways bias of the kick (right-handed shooters push slightly right/left depending on grip), deg. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="-5", ClampMax="5"))
	float YawBiasDeg = 0.1f;

	/** Firing while walking: more rise and slower recovery. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="1", ClampMax="3"))
	float MovingRiseMultiplier = 1.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="1", ClampMax="3"))
	float MovingRecoveryMultiplier = 1.3f;

	/** Share of the gun's angular kick that reaches the chest camera (stock is on the shoulder beside it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="0", ClampMax="1"))
	float CameraKickFraction = 0.2f;

	/** Share of the gun's rearward travel the chest camera sees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="0", ClampMax="1"))
	float CameraLinearFraction = 0.15f;

	// ---------- 4 Hold sway ----------
	/** Postural drift, breathing, physiological tremor. Defaults: rifle, standing unsupported, at rest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Sway")
	TArray<FLFSwayBand> SwayBands;

	/** Heartbeat kick on pitch, mrad peak, at resting heart rate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Sway", meta=(ClampMin="0", ClampMax="5"))
	float PulseMrad = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Sway", meta=(ClampMin="40", ClampMax="120"))
	float RestingHeartRate = 72.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Sway", meta=(ClampMin="120", ClampMax="210"))
	float MaxHeartRate = 172.f;

	/** Sway multiplier while walking (standing moving / standing rest). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Sway", meta=(ClampMin="1", ClampMax="6"))
	float MovingSwayMultiplier = 2.2f;

	/** Sway multiplier while crouched (kneeling / standing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Sway", meta=(ClampMin="0.1", ClampMax="1"))
	float CrouchSwayMultiplier = 0.62f;

	/** Seconds of sprinting to reach full exertion, and to recover from it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Sway", meta=(ClampMin="1", ClampMax="120"))
	float ExertionBuildSeconds = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Sway", meta=(ClampMin="1", ClampMax="300"))
	float ExertionRecoverySeconds = 45.f;

	// ---------- 5 Muzzle flash ----------
	/** Visible flash duration, ms (small arms ~1.5-3.5 ms). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Flash", meta=(ClampMin="0.1", ClampMax="20"))
	float FlashDurationMs = 2.2f;

	/** Peak light output while the flash lasts (primary flash with flash hider). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Flash", meta=(ClampMin="0", ClampMax="500000"))
	float FlashPeakLumens = 6000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Flash", meta=(ClampMin="1000", ClampMax="6000"))
	float FlashColorTempK = 2200.f;

	/** Visible flame length, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Flash", meta=(ClampMin="1", ClampMax="100"))
	float FlashSizeCm = 13.f;

	/** Chance of a secondary (re-ignition) fireball, and how much brighter it is than the primary flash. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Flash", meta=(ClampMin="0", ClampMax="1"))
	float SecondaryFlashChance = 0.18f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Flash", meta=(ClampMin="1", ClampMax="20"))
	float SecondaryFlashScale = 5.f;
};
