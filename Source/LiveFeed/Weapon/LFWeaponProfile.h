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

	/** Shown in logs and future UI. Original names only, no real brands. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="0 Identity")
	FString DisplayName = TEXT("Patrol carbine, 5.56 mm 62 gr");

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

	// The bullet in flight and in targets (LFBallistics). Drag coefficient is the plain Cd at the bullet's usual speed
	// (not a G1 ballistic coefficient).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Ballistics", meta=(ClampMin="2", ClampMax="20"))
	float BulletDiameterMm = 5.70f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Ballistics", meta=(ClampMin="0.05", ClampMax="1"))
	float DragCoefficient = 0.25f;      // pointed boat-tail at Mach 2-2.7

	/** Penetration resistance multiplier from the core: 1 = lead core FMJ, below 1 = steel penetrator / AP. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Ballistics", meta=(ClampMin="0.1", ClampMax="3"))
	float CoreHardness = 0.85f;         // M855 steel tip

	/** Extra resistance in soft tissue from tumbling (pointed rifle bullets yaw ~10-15 cm in): 1 = stays nose-on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Ballistics", meta=(ClampMin="1", ClampMax="10"))
	float TumbleFactor = 5.f;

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

	/** Rounds in a full magazine. With bChamberPlusOne a loaded gun holds one more in the chamber (17+1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Action", meta=(ClampMin="1", ClampMax="200"))
	int32 MagazineCapacity = 30;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Action")
	bool bChamberPlusOne = true;

	/** Full spare magazines carried (duty belt pouches). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Action", meta=(ClampMin="0", ClampMax="20"))
	int32 SpareMagazines = 3;

	/** One loaded cartridge. The gun gets lighter as it is fired, so the same impulse flips it slightly more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Action", meta=(ClampMin="0", ClampMax="200"))
	float CartridgeMassGrams = 12.f;

	/** Visible slide travel and the time for one full cycle back and into battery. 0 = no visible slide (rifle). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Action", meta=(ClampMin="0", ClampMax="10"))
	float SlideTravelCm = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Action", meta=(ClampMin="0", ClampMax="300"))
	float SlideCycleMs = 0.f;

	/** Fraction of the cycle spent travelling back (the rest is the spring driving it home). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Action", meta=(ClampMin="0.1", ClampMax="0.9"))
	float SlideRearwardFraction = 0.4f;

	/** Reload times: magazine swap with a round still chambered, and from slide lock (includes the slide release). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Action", meta=(ClampMin="0.3", ClampMax="10"))
	float TacticalReloadSeconds = 2.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Action", meta=(ClampMin="0.3", ClampMax="10"))
	float EmptyReloadSeconds = 3.0f;

	/** Total rounds in a fully loaded gun. */
	int32 GetFullLoad() const { return MagazineCapacity + (bChamberPlusOne ? 1 : 0); }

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

	/** Two-stage response (handguns). Until the peak the wrist and elbow give passively. After it, the shooter drives the
	 *  gun back (no overshoot). PeakMs = time of the peak after trigger break. 0 = one damped spring set by RecoveryMs (rifle). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="0", ClampMax="500"))
	float PeakMs = 0.f;

	/** Damping of the passive wrist/elbow spring before the peak. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="0.2", ClampMax="1.5"))
	float PassiveDampingRatio = 0.55f;

	/** Two-stage only: time from the peak until the muzzle is back within 10% of it, calm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="20", ClampMax="5000"))
	float ReturnMs = 120.f;

	/** At full heart rate (stress / fatigue): rise multiplier and return time (0 = unchanged). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="1", ClampMax="5"))
	float StressedRiseMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="0", ClampMax="5000"))
	float StressedReturnMs = 0.f;

	/** One-handed hold: rise multiplier, return time (0 = unchanged) and sway multiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="1", ClampMax="6"))
	float OneHandedRiseMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="0", ClampMax="5000"))
	float OneHandedReturnMs = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="1", ClampMax="5"))
	float OneHandedSwayMultiplier = 2.f;

	/** Two-stage only: damping of the shooter's return after the peak. 1 = drives straight back with no bounce; below 1
	 *  the muzzle swings through the aim point (0.5: ~16% of the flip) and wobbles once or twice before settling. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="0.2", ClampMax="1.5"))
	float ReturnDampingRatio = 1.f;

	/** Cant (roll) of the gun per shot, deg: average and +/- spread. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="-10", ClampMax="10"))
	float RollBiasDeg = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="0", ClampMax="10"))
	float RollSpreadDeg = 0.f;

	/** Body flinch at the chest camera when the flip peaks, deg pitch and roll (0 = use CameraKickFraction instead). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="0", ClampMax="5"))
	float CameraFlinchDeg = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="0", ClampMax="5"))
	float CameraFlinchRollDeg = 0.f;

	/** If above 0: the flinch is its own half-sine bump of this many seconds per shot (pitch up CameraFlinchDeg, roll
	 *  CameraFlinchRollDeg to a random side) instead of following the gun's flip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="0", ClampMax="0.5"))
	float CameraFlinchSeconds = 0.f;

	/** A quick shake of the chest camera at the shot (~30 Hz, gone in ~60 ms: one or two frames), deg. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Shooter", meta=(ClampMin="0", ClampMax="5"))
	float CameraShakeDeg = 0.f;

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

	/** Settling: sway is this many times larger when a hold starts (or after moving) and drops to normal over SettleSeconds
	 *  of steady aiming. 1 = no settling. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Sway", meta=(ClampMin="1", ClampMax="4"))
	float UnsettledSwayMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Sway", meta=(ClampMin="0.2", ClampMax="10"))
	float SettleSeconds = 2.f;

	/** Breathing cycle: a regular in-out on the hold (pitch mostly), on top of the noise bands. RMS mrad at rest; 0 =
	 *  none (breathing then only comes from a noise band). Inhale ~40% of the cycle, exhale and a short pause the rest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Sway", meta=(ClampMin="0", ClampMax="20"))
	float BreathCycleMradPitch = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Sway", meta=(ClampMin="0", ClampMax="20"))
	float BreathCycleMradYaw = 0.f;

	/** Breaths per minute at rest (adults 12-20) and at full exertion (after a hard sprint, 35-45). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Sway", meta=(ClampMin="6", ClampMax="30"))
	float BreathsPerMinuteRest = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Sway", meta=(ClampMin="10", ClampMax="70"))
	float BreathsPerMinuteMax = 40.f;

	/** Breathing depth at full exertion, times the resting depth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Sway", meta=(ClampMin="1", ClampMax="6"))
	float BreathExertionMultiplier = 2.6f;

	/** Arm fatigue: after this long holding the aim, the sway slowly grows (deltoids tire), up to ArmFatigueMaxMultiplier
	 *  after another ArmFatigueRampSeconds. Lowering the gun rests the arms: it is gone again within
	 *  ArmFatigueRecoverySeconds. 0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Sway", meta=(ClampMin="0", ClampMax="300"))
	float ArmFatigueStartSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Sway", meta=(ClampMin="1", ClampMax="600"))
	float ArmFatigueRampSeconds = 40.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Sway", meta=(ClampMin="1", ClampMax="5"))
	float ArmFatigueMaxMultiplier = 1.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Sway", meta=(ClampMin="0.1", ClampMax="60"))
	float ArmFatigueRecoverySeconds = 2.f;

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

/** LF-9 duty pistol: an original full-size 9 mm striker pistol (no real brand), 124 gr duty load, trained officer,
 *  two-handed. Values and sources: Docs/Handgun_Spec.md and Source/LiveFeed/Weapon/README.md. */
UCLASS(BlueprintType)
class LIVEFEED_API ULFPistolProfile : public ULFWeaponProfile
{
	GENERATED_BODY()

public:
	ULFPistolProfile();
};
