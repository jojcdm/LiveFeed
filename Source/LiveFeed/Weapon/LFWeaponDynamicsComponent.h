// LIVE FEED - physically based weapon handling: hold sway + recoil, simulated at a fixed 1 kHz.
//
// Recoil: the free-recoil impulse (bullet + powder gas momentum) is fed into the shooter as the profile's force
// pulses (ballistic pulse, buffer impact, return to battery). Each axis is a damped spring (the shooter driving the
// gun back on target) whose stiffness comes from the measured recovery time and whose gain is calibrated so a
// single shot produces the measured peak muzzle rise / rearward travel. Strings of shots superpose naturally.
//
// Sway: band-limited noise per physiological band (postural drift, breathing, tremor) plus a heartbeat pulse,
// scaled by movement, crouch and exertion (heart rate rises while sprinting, recovers over time).
//
// No crosshair anywhere: callers use GetAimDeviation() to rotate the actual barrel; shots leave the muzzle.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Math/RandomStream.h"
#include "LFWeaponDynamicsComponent.generated.h"

class ULFWeaponProfile;

USTRUCT()
struct LIVEFEED_API FLFShotInfo
{
	GENERATED_BODY()

	double TimeSeconds = 0.0;
	float FlashDurationMs = 2.f;
	float FlashPeakLumens = 0.f;
	float FlashColorTempK = 2200.f;
	float FlashSizeCm = 10.f;
	bool bSecondaryFlash = false;
	float SecondaryFlashScale = 1.f;
	/** Bore deviation from the control rotation at the moment the shot broke (sway + previous recoil). */
	FRotator AimDeviation = FRotator::ZeroRotator;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FLFOnShot, const FLFShotInfo&);

UCLASS(ClassGroup=(LiveFeed), meta=(BlueprintSpawnableComponent))
class LIVEFEED_API ULFWeaponDynamicsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULFWeaponDynamicsComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void SetProfile(ULFWeaponProfile* InProfile);
	const ULFWeaponProfile& GetProfile() const;
	void SetSeed(int32 InSeed);

	/** Call every frame before ticking: movement state drives sway and exertion. */
	void SetHoldState(float Speed2D, bool bCrouched, bool bSprinting);

	/** Breaks a shot if a round is chambered and the slide is in battery. Applies recoil and broadcasts OnShot. */
	bool TryFire();

	// ---- Ammunition and action ----
	int32 GetRoundsInMagazine() const { return RoundsInMag; }
	bool IsChambered() const { return bChambered; }
	int32 GetRoundsLoaded() const { return RoundsInMag + (bChambered ? 1 : 0); }
	int32 GetSpareMagazineCount() const { return SpareMags.Num(); }
	/** Slide held open on an empty magazine. */
	bool IsSlideLocked() const { return bSlideLocked; }
	/** Slide (or bolt) home and locked: the gun can fire again. */
	bool IsInBattery() const;
	/** Visible slide travel right now, cm (0 = in battery). */
	float GetSlideOffsetCm() const;
	/** A reload is possible: a spare magazine with more rounds than the one in the gun. */
	bool CanReload() const;
	/** Tactical if a round is still chambered (the partial magazine goes back in the pouch), otherwise an empty reload
	 *  (the empty magazine is dropped, the slide is released and chambers a round). */
	bool IsTacticalReload() const { return bChambered; }
	/** Instantly swaps magazines (the caller plays the reload for its duration first). */
	void Reload();
	/** Range setting: the pouches refill after every reload, so the shooter never runs dry. */
	void SetInfiniteMagazines(bool bOn) { bInfiniteMagazines = bOn; }
	bool HasInfiniteMagazines() const { return bInfiniteMagazines; }
	/** Why CanReload() is false, for the shooter's feedback (empty when a reload is possible). */
	FString GetReloadBlockReason() const;
	/** Full gun and spare magazines. */
	void ResetAmmo();

	/** Steady aiming lets the sway settle; one-handed raises flip, recovery time and sway. */
	void SetAiming(bool bInAiming) { bAiming = bInAiming; }
	void SetOneHanded(bool bInOneHanded) { bOneHanded = bInOneHanded; }
	/** 0 = settled hold, 1 = just raised / moving. */
	float GetUnsettled() const { return Unsettled; }
	/** 0..1: heart rate between resting and maximum (drives stressed recoil). */
	float GetStress() const { return Exertion; }
	/** Tests: set the exertion level directly. */
	void SetExertionForTest(float InExertion) { Exertion = FMath::Clamp(InExertion, 0.f, 1.f); }

	/** Recoil + sway in weapon space: X = forward cm (negative = into the shoulder), rotation = muzzle pitch/yaw deg. */
	FTransform GetWeaponOffset() const;
	/** Where the bore points relative to the control rotation, deg. */
	FRotator GetAimDeviation() const;
	/** The hold-sway part of GetAimDeviation (no recoil), deg. */
	FRotator GetSwayDeviation() const;
	/** Cant of the gun about its bore from recoil, deg. */
	float GetCantDeg() const;
	/** Recoil reaching the chest camera (pitch, yaw and roll). */
	FRotator GetCameraKick() const;
	float GetCameraKickBackCm() const;

	float GetExertion() const { return Exertion; }
	float GetHeartRate() const;
	/** Breathing rate now: BreathsPerMinuteRest at rest, rising with exertion. */
	float GetBreathsPerMinute() const;
	/** 0..1: how tired the arms are from a long aimed hold (0 until ArmFatigueStartSeconds). */
	float GetArmFatigue() const;
	/** Seconds the aim has been held (decays back to 0 once the gun is lowered). */
	float GetAimHoldSeconds() const { return AimHoldSeconds; }
	/** Zero-mean, unit-RMS breathing waveform for a cycle phase in [0, 1). */
	static double BreathShape(double Phase);

	/** Same entry point as TickComponent (used by tests). */
	void AdvanceSimulation(float DeltaTime);

	/** Calibrated per-axis constants (exposed for tests and tuning logs). */
	float GetNaturalFrequency() const { return Omega; }
	double GetSimTime() const { return SimTime; }

	FLFOnShot OnShot;

private:
	struct FShot
	{
		double StartTime;
		float PitchScale;   // rise multiplier (random spread, movement)
		float YawDeg;       // this shot's sideways kick target
		float RollDeg;      // this shot's cant
		float ShakePhase;   // chest-camera shake
	};

	struct FBiquad
	{
		double B0 = 0, B1 = 0, B2 = 0, A1 = 0, A2 = 0;
		double X1 = 0, X2 = 0, Y1 = 0, Y2 = 0;
		double Step(double X)
		{
			const double Y = B0 * X + B1 * X1 + B2 * X2 - A1 * Y1 - A2 * Y2;
			X2 = X1; X1 = X; Y2 = Y1; Y1 = Y;
			return Y;
		}
	};

	struct FBandState
	{
		FBiquad Pitch, Yaw;
		float DesignedHz = 0.f;
	};

	void Calibrate();
	/** Two-stage mode: unit-impulse response of the passive spring until its peak. Returns the peak value. */
	double SimulatePassivePeak(double W, double Z, double& OutPeakTime) const;
	double LastPulseEnd() const;
	double ReturnOmega() const;
	/** Dimensionless time for a spring of damping Z released from rest to first come back within 10%: 3.89 at Z = 1. */
	static double ReturnTau(double Z);
	void DesignBand(int32 Index, float FrequencyHz);
	double PulseForce(double Age) const;   // N, sum of the profile's pulses for one shot at Age seconds
	void StepOnce();

	UPROPERTY(Transient)
	TObjectPtr<ULFWeaponProfile> Profile;

	FRandomStream Random;
	int32 Seed = 1;

	double SimTime = 0.0;
	double Remainder = 0.0;
	double NextShotTime = 0.0;
	TArray<FShot> Shots;

	// Recoil state (unit-gain responses; outputs scaled by calibrated gains).
	float Omega = 30.f;          // rad/s
	float Zeta = 0.8f;
	double LinearGain = 1.0;     // cm per (N/kg response unit)
	double PitchGain = 1.0;      // deg per unit
	double Back = 0.0, BackVel = 0.0;      // cm
	double Rise = 0.0, RiseVel = 0.0;      // deg
	double Side = 0.0, SideVel = 0.0;      // deg
	double Roll = 0.0, RollVel = 0.0;      // deg

	// Two-stage (handgun) recoil.
	double OmegaPassive = 30.0, ZetaPassive = 0.55;
	bool bReturnPhase = true;              // past the peak: the shooter's return spring drives the gun back

	// Ammunition and action.
	int32 RoundsInMag = 0;
	bool bChambered = false;
	bool bSlideLocked = false;
	double SlideStartTime = -100.0;
	TArray<int32> SpareMags;
	bool bInfiniteMagazines = false;

	// Settling.
	bool bAiming = false;
	bool bOneHanded = false;
	float Unsettled = 1.f;

	// Sway.
	TArray<FBandState> Bands;
	double SwayPitchMrad = 0.0, SwayYawMrad = 0.0;
	/** The extra sway from moving / an unsettled hold, low-passed (two poles at 3 Hz) so it adds drift, not buzz. */
	double MoveSwayP[2] = { 0.0, 0.0 }, MoveSwayY[2] = { 0.0, 0.0 };
	double HeartPhase = 0.0;
	double TimeSinceBeat = 10.0;
	double BreathPhase = 0.0;
	float AimHoldSeconds = 0.f;

	// Hold state.
	float MoveBlend = 0.f;
	bool bIsCrouched = false;
	bool bIsSprinting = false;
	float Exertion = 0.f;
};
