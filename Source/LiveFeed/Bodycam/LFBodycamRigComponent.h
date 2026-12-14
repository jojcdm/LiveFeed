#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "LFBodycamRigComponent.generated.h"

class USkeletalMesh;
class ALFBodycamCharacter;
class UCameraComponent;
class ULFBodycamSettings;
class UMaterialInstanceDynamic;
class UTexture;

/** Fired on each footfall: FootSide (-1 left, +1 right) and Intensity (0..~2.6). For footstep audio later. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FLFOnFootstep, float /*FootSide*/, float /*Intensity*/);

USTRUCT()
struct FLFAngularSpring
{
	GENERATED_BODY()

	FVector2D Offset = FVector2D::ZeroVector;
	FVector2D Velocity = FVector2D::ZeroVector;

	void Step(float DeltaTime, float Stiffness, float Damping, float MaxOffset);
};

UCLASS(ClassGroup=(LiveFeed), meta=(BlueprintSpawnableComponent))
class LIVEFEED_API ULFBodycamRigComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	ULFBodycamRigComponent();

	virtual void OnRegister() override;
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UCameraComponent* GetCamera() const { return Camera; }
	void SetCamera(UCameraComponent* InCamera);

	// A shared respiratory clock for the microphone and the chest mount.
	bool IsChestRising() const { return bChestRising; }
	float GetChestEffort() const { return ChestEffort; }

	void SetSettings(ULFBodycamSettings* InSettings);
	const ULFBodycamSettings* GetSettings() const;

	/** Distance to what the camera looks at (cm), as the exposure meter uses it, and the metering mask in use. */
	float GetMeterViewDistanceCm() const { return MeterViewDistanceCm; }
	const UTexture2D* GetMeterMask() const { return MeterMask; }
	/** True when the footage pass burns the overlay text into the picture; the HUD hands it the text's texture. */
	bool DrawsOverlayInVideo() const;
	void SetOverlayTexture(UTexture* Texture);
	void SetMeterViewDistanceForTest(float Cm) { MeterViewDistanceCm = Cm; UpdateMeterMask(); }

	void AddLookDelta(float YawDegrees, float PitchDegrees);
	void AddRecoil();

	/** Weapon handling from ULFWeaponDynamicsComponent, applied every tick in both mount modes. */
	void SetWeaponDynamics(const FRotator& BoreDeviation, float BoreBackCm, const FRotator& CameraKick, float CameraBackCm);
	/** Auto-exposure reacting to a bright frame: a negative EV offset that recovers. */
	void AddExposurePump(float EV);
	/** Rolling-shutter flash band for the lens material (0..1 rows from top). */
	void SetFlashBand(float Top, float Bottom, float Strength);
	void AddLandingImpact(float FallSpeed);

	/** The hips or a shoulder run into something: the chest tips (deg, + = forward) and comes back within half a second. */
	void AddBump(float PitchDownDeg, float RollDeg);
	void AddCrouchOffset(float HeightDelta);

	FVector GetAimLocation() const;
	FVector GetAimDirection() const;

	FLFOnFootstep OnFootstep;

	/** Near-field blur diameter (pixels of a 1280-wide frame) at DepthCm for a fixed-focus lens focused at FocusCm that
	 *  blurs AtCm by NearBlurPx; at most twice NearBlurPx. The lens material does the same per pixel. */
	static float NearBlurPxAt(float DepthCm, float NearBlurPx, float AtCm, float FocusCm);

protected:
	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(Transient)
	TObjectPtr<ULFBodycamSettings> Settings;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LensMID;

	/** Footage look (sensor noise and low-bitrate compression), after the lens pass. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FootageMID;

	/** Before bloom: gives bare lamps the light that makes their glow and streak. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LampMID;

	/** Centre-weighted metering masks, one per weight step (built on demand), and the one in use. */
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<UTexture2D>> MeterMasks;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> MeterMask;
	FVector2f MeterMaskKey = FVector2f::ZeroVector;
	float MeterViewDistanceCm = 1.0e5f;
	float MeterFarBlend = 1.f;   // 0 = near-surface metering, 1 = distant subject
	void ApplyMeterWindow(FPostProcessSettings& PP) const;
	/** Picks the mask for the distance the camera looks at (traced each tick). */
	void UpdateMeterMask();
	UTexture2D* BuildMeterMask(float Weight) const;

	/** Camera turn rate (deg/s, smoothed): fast motion starves the simulated encoder. */
	float CamTurnRate = 0.f;
	FQuat LastCamQuat = FQuat::Identity;
	bool bHaveCamQuat = false;

public:
	/** How far a wall holds the lens back from its place on the chest (world, cm, smoothed). The arms and the gun go back with
	 *  it: the lens alone was pushed in among the sleeves (S3-02). */
	FVector GetWallPush() const { return WallPush; }
	/** The lean as it is now, eased: -1 left to 1 right. */
	float GetCurrentLean() const { return CurrentLean; }

private:
	FVector WallPush = FVector::ZeroVector;
	bool GetChestMount(const ALFBodycamCharacter& Character, FVector& Location, FRotator& Rotation);
	TWeakObjectPtr<USkeletalMesh> CachedMesh;
	FSoftObjectPath CachedCalibrationPath;
	FName CachedBone;
	int32 ChestIndex = INDEX_NONE;
	FTransform ReferenceChest;
	void ApplyPostProcess();
	/** Near-field softness of the fixed-focus lens (off in sight view). */
	void UpdateNearBlur(float SightAlpha);
	void UpdateRig(float DeltaTime);
	void FireFootstep(float Speed2D, float SpeedRatio, bool bCrouched);
	void PickMocapStride(float Speed2D, bool bCrouched);
	void SampleMocap(float StepPhase, FVector& OutPos, FVector& OutRot) const;

	FRotator WeaponDeviation = FRotator::ZeroRotator;
	float WeaponBackCm = 0.f;
	FRotator WeaponCameraKick = FRotator::ZeroRotator;
	float WeaponCameraBackCm = 0.f;
	float ExposurePump = 0.f;
	double ExposureHoldUntil = -1.0;
	void ApplyShotExposure(FPostProcessSettings& PP) const;
	void ApplyAnimatedGripOffset(const ALFBodycamCharacter& Character);

	FLFAngularSpring LookSpring;
	FLFAngularSpring RecoilSpring;
	float TurnRoll = 0.f;
	float LastAimYaw = 0.f;
	float LastAimPitch = 0.f;
	bool bHaveLastAimYaw = false;
	float SprintBlend = 0.f;

	// Footsteps
	FLFAngularSpring StepPosSpring;   // X = vertical cm, Y = lateral cm
	FLFAngularSpring StepRotSpring;   // X = pitch deg, Y = roll deg
	FLFAngularSpring HeelSpring;      // the heel strike through the body: ~10 Hz, gone in 0.15 s. X = pitch deg, Y = roll deg
	FLFAngularSpring BumpSpring;      // running into things, trunk over the hips: ~1.6 Hz. X = pitch deg, Y = roll deg
	FLFAngularSpring JoltSpring;      // landings and knocks, knees and trunk: ~3 Hz. X = vertical cm, Y = roll deg
	FVector2D WeaponStepPos = FVector2D::ZeroVector;   // lagged copy for the rifle
	FVector2D WeaponStepRot = FVector2D::ZeroVector;
	float DistAccum = 0.f;
	float NextStepDist = 72.f;
	float FootSide = 1.f;

	// Recorded chest motion (CMU mocap): one stride = left strike -> right strike -> next left strike.
	int32 MocapStride = INDEX_NONE;
	int32 MocapHalf = 1;          // 0 = first step of the stride, 1 = second
	bool bMocapMirror = false;    // stride started on the right foot
	float MocapSpeedScale = 1.f;
	float MocapWeight = 0.f;      // fades in while walking, out when stopping
	FVector MocapPos = FVector::ZeroVector;   // X fwd, Y right, Z up (cm)
	FVector MocapRot = FVector::ZeroVector;   // X pitch, Y yaw, Z roll (deg)
	float StrideWeight = 0.f;        // 1 while walking (fades), drives the stride rock
	float StrideRollAmp = 0.f;       // this stride's rock amplitude (deg)
	float StepJitterTarget = 0.f, StepJitter = 0.f;
	float StrideRoll = 0.f;          // chest-bone mode extra roll (deg)
	FVector2D IdleSway = FVector2D::ZeroVector;   // chest-bone mode standing sway (pitch, roll deg)
	float IdleYaw = 0.f;             // standing: small torso turns (deg)
	FLFAngularSpring IdleTurnSpring; // X = yaw, Y = roll, relative to the current resting angle
	FVector2D IdleTurnTarget = FVector2D::ZeroVector;
	float IdleTurnWait = 1.f;        // seconds to the next small turn
	bool bChestRising = true;
	float ChestEffort = 0.f;
	FVector ChestTravelCm = FVector::ZeroVector;
	float BreathPhase = 0.f;         // radians: the rate changes with exertion
	float Exertion = 0.f;            // 0 rested, 1 after a long sprint
	float ShotStress = 0.f;          // 0..1, after firing
	float StreakCapBlend = 1.f;      // 1 = lamps get their full streak, 0 = the near-surface cap
	void UpdateIdleSway(float DeltaTime, float AimAlpha);
	void ApplyStreakCap(FPostProcessSettings& PP) const;
	float MocapTwist = 0.f;                   // recorded chest yaw at 1x (deg), used in chest-bone mode
	float SprintStepVar = 1.f;                // this step's sprint-swing strength (random per footfall)
	float SprintPitch = 0.f;                  // sprint swing layer, pitch deg

	// Body inertia
	FVector LastVelocity = FVector::ZeroVector;
	FVector SmoothedAccel = FVector::ZeroVector;
	float InertiaPitch = 0.f;
	float InertiaRoll = 0.f;
	float StrafeRoll = 0.f;
	float CurrentLean = 0.f;
	float CrouchOffsetZ = 0.f;
	float TimeAccum = 0.f;
};
