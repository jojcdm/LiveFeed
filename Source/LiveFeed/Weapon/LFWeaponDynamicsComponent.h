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

	/** Breaks a shot if the action has cycled. Applies recoil and broadcasts OnShot. */
	bool TryFire();

	/** Recoil + sway in weapon space: X = forward cm (negative = into the shoulder), rotation = muzzle pitch/yaw deg. */
	FTransform GetWeaponOffset() const;
	/** Where the bore points relative to the control rotation, deg. */
	FRotator GetAimDeviation() const;
	/** Recoil reaching the chest camera. */
	FRotator GetCameraKick() const;
	float GetCameraKickBackCm() const;

	float GetExertion() const { return Exertion; }
	float GetHeartRate() const;

	/** Same entry point as TickComponent (used by tests). */
	void AdvanceSimulation(float DeltaTime);

	/** Calibrated per-axis constants (exposed for tests and tuning logs). */
	float GetNaturalFrequency() const { return Omega; }

	FLFOnShot OnShot;

private:
	struct FShot
	{
		double StartTime;
		float PitchScale;   // rise multiplier (random spread, movement)
		float YawDeg;       // this shot's sideways kick target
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

	// Sway.
	TArray<FBandState> Bands;
	double SwayPitchMrad = 0.0, SwayYawMrad = 0.0;
	double HeartPhase = 0.0;
	double TimeSinceBeat = 10.0;

	// Hold state.
	float MoveBlend = 0.f;
	bool bIsCrouched = false;
	bool bIsSprinting = false;
	float Exertion = 0.f;
};
