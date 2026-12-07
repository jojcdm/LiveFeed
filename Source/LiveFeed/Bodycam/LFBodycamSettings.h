// LIVE FEED - bodycam tuning asset. Every slider for the camera look and feel lives here.
// Edit DA_Bodycam in the editor while playing (PIE) and changes apply on the next frame.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "LFBodycamSettings.generated.h"

class UMaterialInterface;
class USkeletalMesh;
class UAnimInstance;
class UAnimSequence;
class UTexture2D;
class ULFWeaponProfile;

UENUM(BlueprintType)
enum class ELFBodycamMountMode : uint8
{
	Procedural,
	ChestBone
};

UCLASS(BlueprintType)
class LIVEFEED_API ULFBodycamSettings : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// ---------- Mount ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount")
	ELFBodycamMountMode MountMode = ELFBodycamMountMode::ChestBone;

	/** Bone carrying the vest. MountOffset locates the lens in the standing reference pose. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount")
	FName ChestBone = TEXT("spine_04");

	/** Standing calibration pose. The first frame sets the neutral lens height and angle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount")
	TSoftObjectPtr<UAnimSequence> MountCalibrationPose = TSoftObjectPtr<UAnimSequence>(
		FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle")));

	/** Fraction of animated pitch and roll shown in the view. A rigid mount uses 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount", meta=(ClampMin="0", ClampMax="1"))
	float ChestRotationFollow = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount", meta=(ClampMin="60", ClampMax="140", UIMin="80", UIMax="125"))
	float FieldOfView = 124.f;

	/** Camera position relative to the capsule centre (X forward, Y right, Z up), in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount")
	FVector MountOffset = FVector(22.f, 4.f, 40.f);

	/** How much of the aim pitch the chest follows (1 = camera points exactly where you aim). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount", meta=(ClampMin="0.5", ClampMax="1.0"))
	float PitchFollow = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount", meta=(UIMin="-10", UIMax="10"))
	float MountPitchBias = 6.f;

	/** Degrees of turn per unit of look input (mouse input already includes the engine's 0.07 mouse scale). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount", meta=(ClampMin="0.05", ClampMax="10"))
	float LookSensitivity = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount")
	bool bInvertLookY = false;

	/** Also show the body in procedural mode. ChestBone shows the animated body automatically. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount")
	bool bShowBody = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount", meta=(ClampMin="10", ClampMax="89"))
	float MaxLookPitch = 80.f;

	// ---------- Sway (spring driven) ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Sway", meta=(ClampMin="5", ClampMax="600"))
	float LookLagStiffness = 140.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Sway", meta=(ClampMin="0", ClampMax="80"))
	float LookLagDamping = 17.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Sway", meta=(ClampMin="0", ClampMax="1"))
	float LookLagAmount = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Sway", meta=(ClampMin="0", ClampMax="20"))
	float LookLagMaxDegrees = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Sway", meta=(ClampMin="0", ClampMax="0.1"))
	float RollFromTurnRate = 0.012f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Sway", meta=(ClampMin="0", ClampMax="2"))
	float IdleBreathDegrees = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Sway", meta=(ClampMin="0.01", ClampMax="2"))
	float IdleBreathSpeed = 0.28f;

	// ---------- Footsteps (distance-driven, spring impulses) ----------
	/** Distance between footfalls when walking. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="30", ClampMax="150"))
	float WalkStrideCm = 74.f;   // 115 cm/s / 74 cm = 1.55 steps/s (real officers: median 1.5, BWC_REFERENCE.md)

	/** Distance between footfalls when sprinting. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="50", ClampMax="250"))
	float SprintStrideCm = 150.f;

	/** Stride multiplier while crouched. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0.3", ClampMax="1"))
	float CrouchStrideScale = 0.7f;

	/** Vertical dip kick per footfall. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="5"))
	float StepDipCm = 0.8f;

	/** Sideways shift towards the planted foot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="5"))
	float StepSwayCm = 0.5f;

	/** Chest-bone mode: side-to-side rock, one cycle per stride, sine amplitude (real footage: per-clip medians 2.8-4.7, calm 1.6). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="10"))
	float StrideRollDegrees = 3.f;

	/** Random change of each stride's rock amplitude (0.3 = +-30%). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="1"))
	float StrideRollVariation = 0.3f;

	/** Chest-bone mode: random roll offset per footfall, smoothed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="5"))
	float StepRollJitterDegrees = 0.6f;

	/** Chest-bone mode: standing sway RMS in pitch and roll (breathing ~0.25 Hz + slow weight shift). Real: 0.2-0.6. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Sway", meta=(ClampMin="0", ClampMax="3"))
	float IdleSwayDegrees = 0.4f;

	/** Roll towards the planted foot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="5"))
	float StepRollDegrees = 0.5f;

	/** Pitch jolt per footfall (random direction bias). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="5"))
	float StepPitchDegrees = 0.3f;

	/** Play real recorded chest motion (CMU mocap, Content/LiveFeed/Data/ChestStrides.json) between footfalls.
	 *  The Step Dip/Sway/Roll/Pitch sliders above scale it (1x at their default values). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps")
	bool bUseMocapSteps = true;

	/** Overall strength of the recorded chest motion (1 = as recorded on a real walker's chest). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="2"))
	float MocapAmplitude = 0.5f;

	/** How much of the recorded torso twist turns the camera (real chest cams swing a lot). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="1"))
	float MocapYawScale = 0.4f;

	/** Chest-bone mode: share of the recorded (CMU) torso twist added to the view while walking. Measured on six
	 *  Chicago PD Axon Body 3 clips: 1-5 Hz yaw sway 1.23 deg RMS vs 1.14 in the mocap, so 1.08. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="2"))
	float ChestTwistFromMocap = 1.08f;

	/** Strength of the procedural per-step spring kicks while recorded motion plays (adds variation). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="1"))
	float ProceduralStepWeight = 0.25f;

	/** Footfall strength multiplier at full sprint. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="1", ClampMax="4"))
	float SprintStepScale = 2.0f;

	/** Footfall strength multiplier while crouched. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="1"))
	float CrouchStepScale = 0.6f;

	/** Per-step, per-axis random variation of strength (+/- fraction). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="1"))
	float StepRandomness = 0.25f;

	/** Random variation of stride length (+/- fraction). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="0.3"))
	float StepTimingJitter = 0.07f;

	/** Spring stiffness of the step response (higher = quicker, tighter). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="10", ClampMax="400"))
	float StepSpringStiffness = 95.f;

	/** Spring damping (below 2*sqrt(stiffness) = soft overshoot). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="1", ClampMax="60"))
	float StepSpringDamping = 12.f;

	/** Slow organic wander of pitch/yaw while moving. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="2"))
	float WalkNoiseDegrees = 0.2f;

	/** Body inertia: dip forward when starting, rock back when stopping (per 1000 cm/s^2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="5"))
	float AccelTiltDegrees = 1.2f;

	/** Camera kick when landing from a fall. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="5"))
	float LandingKick = 0.9f;

	// ---------- Movement ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Movement", meta=(ClampMin="50", ClampMax="800"))
	float WalkSpeed = 115.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Movement", meta=(ClampMin="50", ClampMax="1200"))
	float SprintSpeed = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Movement", meta=(ClampMin="30", ClampMax="600"))
	float CrouchSpeed = 77.f;   // scaled with walk (100 * 115/150)

	/** How quickly key input ramps up/down (higher = snappier). Gives the body some weight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Movement", meta=(ClampMin="1", ClampMax="40"))
	float MoveInputRamp = 9.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Movement", meta=(ClampMin="0", ClampMax="80"))
	float LeanDistanceCm = 32.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Movement", meta=(ClampMin="0", ClampMax="40"))
	float LeanRollDegrees = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Movement", meta=(ClampMin="1", ClampMax="30"))
	float LeanSpeed = 7.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Movement", meta=(ClampMin="1", ClampMax="30"))
	float CrouchBlendSpeed = 9.f;

	// ---------- Lens (post-process material) ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="1"))
	float BarrelK1 = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="-0.5", ClampMax="0.5"))
	float BarrelK2 = 0.06f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="3"))
	float ChromaticAberration = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="1.5"))
	float Vignette = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="1"))
	float EdgeSoftness = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="2"))
	float LensFlare = 0.f;  // ghosts of the weapon light read as a blob in the sky; raise for headlights etc.

	/** Only very bright sources make lens-flare ghosts (stops a lit wall throwing a ghost blob into the sky). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="1", ClampMax="100"))
	float LensFlareThreshold = 16.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="4"))
	float Bloom = 1.1f;

	/** Only light brighter than this blooms (Gemini spec: 0.75). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="8"))
	float BloomThreshold = 0.75f;

	/** Dirty-lens convolution bloom: diagonal oil-smear streaks + milky glare on bright lights. Needs BloomKernel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens")
	bool bDirtyLensStreaks = true;

	/** Fraction of the screen the streak kernel covers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0.05", ClampMax="1"))
	float StreakSize = 0.6f;

	/** How much light leaks into the streaks/glare (convolution Scatter Dispersion). Higher = smearier image. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="1"))
	float StreakScatter = 0.06f;

	// ---------- Exposure ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="0.1", ClampMax="20"))
	float AdaptDarkSpeed = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="0.1", ClampMax="20"))
	float AdaptBrightSpeed = 8.f;   // real Axon: a weapon light on a near wall blows white ~3 frames, then recovers

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="-4", ClampMax="4"))
	float ExposureBias = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="-6", ClampMax="10"))
	float MinEV100 = -2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="0", ClampMax="20"))
	float MaxEV100 = 8.5f;

	// ---------- Sensor ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="2"))
	float SensorNoise = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="2"))
	float Sharpen = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="1"))
	float Compression = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="1"))
	float HighlightClip = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="2"))
	float Saturation = 0.88f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0.5", ClampMax="2"))
	float Contrast = 1.06f;

	/** Tone curve toe: lower crushes the blacks harder (Gemini spec: 0.68). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="1"))
	float FilmToe = 0.68f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="2000", ClampMax="12000"))
	float WhiteBalance = 6100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="1"))
	float MotionBlur = 1.f;   // full 1/30 s shutter at night: light trails as long as the frame-to-frame motion

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="10"))
	float MotionBlurMax = 3.f;

	// ---------- Weapon feel ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0", ClampMax="10"))
	float RecoilKickDegrees = 2.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0", ClampMax="5"))
	float RecoilRandomYaw = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="1", ClampMax="30"))
	float FireRate = 11.f;

	/** Rotation = mesh alignment only (turns the rifle mesh to face forward). Location = where it sits below the camera, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon")
	FTransform RifleOffset = FTransform(FRotator(0.f, -90.f, 0.f), FVector(46.f, 13.f, -34.f));

	/** Low-ready carry: muzzle tilted down (negative) and slightly across the body, applied after the mesh alignment. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(UIMin="-60", UIMax="10"))
	float LowReadyPitch = -27.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(UIMin="-30", UIMax="30"))
	float LowReadyYaw = -9.f;

	/** The arms (and so the gun) follow the aim pitch up to this many degrees up or down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0", ClampMax="89"))
	float ArmAimPitchLimit = 70.f;

	// ---------- Weapon light (F toggles) ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon")
	bool bFlashlightStartsOn = true;

	/** Total light output. Split between the tight hotspot beam and the wide spill (see FlashlightSpillFraction). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0", ClampMax="5000"))
	float FlashlightLumens = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="1000", ClampMax="12000"))
	float FlashlightTemperature = 4900.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="1", ClampMax="60"))
	float FlashlightInnerCone = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="1", ClampMax="80"))
	float FlashlightOuterCone = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="100", ClampMax="10000"))
	float FlashlightRange = 4000.f;

	/** Outer half-angle of the reflector spill, in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="10", ClampMax="89"))
	float FlashlightSpillCone = 29.f;

	/** Angular width of the spill's feathered outer rim. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0.5", ClampMax="30"))
	float FlashlightSpillEdgeDegrees = 4.f;

	/** Fraction of the total output carried by the broad spill. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0", ClampMax="0.9"))
	float FlashlightSpillFraction = 0.55f;

	/** Size of the emitter (cm): softens the beam edge and shadows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0", ClampMax="10"))
	float FlashlightSourceRadius = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0", ClampMax="20"))
	float FlashlightSoftSourceRadius = 3.f;

	/** Visible beam shaft in the air. Keep 0 in clear air; raise for rain, fog or smoke. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0", ClampMax="4"))
	float FlashlightVolumetric = 0.f;

	/** Light position relative to the rifle's Muzzle socket, along the beam: X ahead of the muzzle, Z below the barrel.
	 *  Keep X > 0 so no rifle geometry sits in front of the light (that caused jagged self-shadowing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon")
	FVector FlashlightMuzzleOffset = FVector(4.f, 0.f, -3.f);

	/** Beam direction relative to the aim (the light hangs off the low-ready rifle, so it points a bit down). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(UIMin="-45", UIMax="10"))
	float FlashlightPitch = -7.f;

	// ---------- Overlay (burned-in text) ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="9 Overlay")
	bool bShowOverlay = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="9 Overlay")
	FString CameraId = TEXT("LFC-2");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="9 Overlay")
	FString UnitId = TEXT("SN 07-4417");

	/** UTC offset printed after the time, as real bodycams burn in (e.g. "-0600"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="9 Overlay")
	FString UtcOffset = TEXT("-0600");

	/** Blinking REC dot and battery (from the art mockup). Real Axon Body 3 footage shows neither, so off by default. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="9 Overlay")
	bool bShowRecIndicator = false;

	/** In-game clock at the start of play; it then ticks in real time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="9 Overlay")
	FDateTime ClockStart = FDateTime(2026, 12, 5, 2, 14, 37);

	/** Text line height as a fraction of screen height (spec: ~2.8%). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="9 Overlay", meta=(ClampMin="0.01", ClampMax="0.08"))
	float OverlayTextHeight = 0.028f;

	/** Margin from the screen edges as a fraction of screen height (spec: 3.5%). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="9 Overlay", meta=(ClampMin="0", ClampMax="0.2"))
	float OverlayMargin = 0.035f;

	// ---------- Assets (filled in by Scripts/create_bodycam_assets.py) ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="10 Assets")
	TSoftObjectPtr<UMaterialInterface> LensMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="10 Assets")
	TSoftObjectPtr<USkeletalMesh> BodyMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="10 Assets")
	TSoftClassPtr<UAnimInstance> BodyAnimClass;

	/** Paired full-body animation and attachment socket for the template rifle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="10 Assets")
	TSoftClassPtr<UAnimInstance> RifleBodyAnimClass = TSoftClassPtr<UAnimInstance>(
		FSoftObjectPath(TEXT("/Game/Variant_Shooter/Anims/ABP_TP_Rifle.ABP_TP_Rifle_C")));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="10 Assets")
	FName RifleGripSocket = TEXT("HandGrip_R");

	/** Vest mounting adjustment in cm (X forward, Y right, Z up) while armed. Centre chest, on the sternum and
	 *  clear of the vest: the rifle stance turns the chest, and the old (-4,-12,8) put the lens inside the left shoulder. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount")
	FVector ArmedMountTrim = FVector(0.f, 0.f, 1.f);

	/** Component-space spine_04 transform measured in the mannequin's blended rifle idle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount")
	FTransform ArmedNeutralChest = FTransform(FQuat(0.076448, -0.723190, 0.201699, 0.656102).GetNormalized(),
		FVector(-2.378356, 5.036341, 118.940262));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="10 Assets")
	TSoftObjectPtr<USkeletalMesh> RifleMesh;

	// ---------- Handgun (LF-9 duty pistol). Positions: cm from the midpoint between the shoulders, X forward along the
	// body's facing, Y right, Z up. The arms reach each pose by two-bone IK. Spec: Docs/Handgun_Spec.md ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	TSoftObjectPtr<USkeletalMesh> PistolMesh = TSoftObjectPtr<USkeletalMesh>(
		FSoftObjectPath(TEXT("/Game/Weapons/Pistol/Meshes/SKM_Pistol.SKM_Pistol")));

	/** Two-handed pistol upper body; the arms are then placed by IK. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	TSoftClassPtr<UAnimInstance> PistolBodyAnimClass = TSoftClassPtr<UAnimInstance>(
		FSoftObjectPath(TEXT("/Game/Variant_Shooter/Anims/ABP_TP_Pistol.ABP_TP_Pistol_C")));

	/** Component-space spine_04 in the pistol idle (identity = use the unarmed calibration pose). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FTransform PistolNeutralChest = FTransform::Identity;

	/** Lens position trim while holding the pistol (centre chest). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FVector PistolMountTrim = FVector(0.f, 0.f, 1.f);

	/** Eye point relative to the head bone, in the body's facing frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FVector EyeOffsetFromHead = FVector(10.f, 0.f, 7.f);

	/** Aim (hold right mouse / left trigger): the sights sit this far in front of the eyes, at eye level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="30", ClampMax="80"))
	float AimSightDistanceCm = 60.f;

	/** Rear sight relative to the grip, cm, in the gun's frame (Y = barrel, Z = up), at PistolMeshScale. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FVector PistolSightFromGrip = FVector(0.f, -3.4f, 10.2f);

	/** The template pistol mesh is 242 mm long; a full-size duty 9 mm is 202 mm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0.5", ClampMax="1.5"))
	float PistolMeshScale = 0.835f;

	/** Shoulders roll forward this far when the arms push out to aim (isosceles). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="12"))
	float AimShoulderProtractionCm = 10.f;

	/** Upper arm and forearm length vs the mannequin. Mannequin 27.8 + 27.3 cm; ANSUR II male means are 33.6 + 26.9 cm
	 *  (acromion-elbow, elbow-wrist), so a duty officer's arms are ~10% longer. Stretches along the bone only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0.9", ClampMax="1.25"))
	float ArmLengthScale = 1.10f;

	/** Aimed elbows: how far each elbow sits below (and a little outside) the shoulder-to-hand line, in cm. Low, relaxed
	 *  elbows bring the forearms up from the bottom of the chest-camera frame, as in real chest-cam footage. The arms'
	 *  reach, and so the sight distance, follows from this drop. 0 = use AimArmExtension instead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="28"))
	float AimElbowDrop = 4.f;

	/** The aimed gun sits this far below the true eye line (a chin-height hold, as many officers shoot). The barrel
	 *  still converges on the aim point. In the chest camera the gun then sits just above the target, not over it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="20"))
	float AimGunDropCm = 12.f;

	/** How far the aimed arms extend when AimElbowDrop is 0: 1 = locked straight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0.85", ClampMax="1"))
	float AimArmExtension = 0.93f;

	/** Elbow pole: below and outside the shoulder-hand line (cm), as in an isosceles hold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	float ElbowPoleDownCm = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	float ElbowPoleOutCm = 14.f;

	/** The support (left) elbow's outward pull, cm. More than ElbowPoleOutCm swings the support forearm wider, so it
	 *  covers less of the chest-camera frame (24% arm coverage at 30, vs 32% at 14). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	float SupportElbowPoleOutCm = 30.f;

	/** Share of the hand's roll about the forearm that the forearm twist bones take (stops candy-wrapper wrists). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="1"))
	float ForearmTwistShare = 0.7f;

	/** Dark duty uniform and gloves on the body instead of the mannequin's white plastic. Empty = keep the mannequin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	TSoftObjectPtr<UMaterialInterface> UniformMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/LiveFeed/Bodycam/MI_Uniform_Navy.MI_Uniform_Navy")));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0.05", ClampMax="2"))
	float AimRaiseSeconds = 0.35f;

	/** How fast the arms bring the barrel onto the point under screen centre (rad/s; 25 = settled in ~0.23 s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="2", ClampMax="100"))
	float AimConvergeOmega = 25.f;

	/** Camera up-tilt while aiming (replaces MountPitchBias). The aimed gun sits ~30 deg above the chest lens, so it
	 *  already shows near the top of the frame; lowering this pushes it out of the top. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(UIMin="-10", UIMax="10"))
	float AimMountPitchBias = 6.f;

	/** Low ready (default with the gun out): grip position, muzzle pitch, yaw, and how much of the look pitch it follows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FVector LowReadyGrip = FVector(30.f, 12.f, -44.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(UIMin="-80", UIMax="0"))
	float HandgunLowReadyPitch = -45.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(UIMin="-30", UIMax="30"))
	float HandgunLowReadyYaw = -6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="1"))
	float LowReadyPitchFollow = 0.5f;

	/** Compressed / high ready (V toggles): gun close to the chest, below the lens's line of sight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FVector CompressedGrip = FVector(22.f, 4.f, -32.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(UIMin="-60", UIMax="20"))
	float CompressedPitch = -8.f;

	/** Reload: the gun comes in close to the lens, muzzle up, magazine well turned toward the support hand. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FVector ReloadGrip = FVector(26.f, 2.f, -20.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FRotator ReloadRotation = FRotator(25.f, -10.f, -35.f);

	/** Holster on the right hip, the support hand's magazine pouch on the left front of the belt, and the
	 *  "hand to chest" point the support hand waits at during the draw. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FVector HolsterGrip = FVector(0.f, 21.f, -62.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FVector MagPouch = FVector(8.f, -12.f, -58.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FVector SupportHandChest = FVector(14.f, -2.f, -30.f);

	/** Draw (H, holstered) and holster (H, drawn) durations. Spec: draw 1.2-1.8 s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0.5", ClampMax="4"))
	float DrawSeconds = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0.5", ClampMax="4"))
	float HolsterSeconds = 1.3f;

	/** Weapon light aim relative to the pistol bore (it is mounted on the dust cover, parallel to the barrel). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FVector PistolLightOffset = FVector(-1.f, 0.f, -3.f);

	/** Fired-case ejection, cm/s in the gun's frame: right, up, back (9 mm: roughly 3-4 m/s to the right). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FVector BrassEjectVelocity = FVector(340.f, 220.f, -80.f);

	// ---------- Handgun recoil. Copied onto the pistol's weapon profile when play starts (so they win over it). ----------
	/** Use the values below instead of the pistol profile's own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil")
	bool bOverrideHandgunRecoil = true;

	/** Muzzle flip of one shot, two-handed and calm, deg. An average officer ~8-10; a trained crush grip ~6. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="1", ClampMax="30"))
	float FlipPeakDeg = 9.f;

	/** Time from the shot to the top of the flip, ms. Real handgun flip is quick: 35-45 ms. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="25", ClampMax="150"))
	float FlipPeakMs = 40.f;

	/** Damping of the return: 1 = straight back with no bounce (stiff); 0.45-0.55 = swings ~1-2 deg below the aim point
	 *  and wobbles once or twice before settling. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="0.2", ClampMax="1.5"))
	float FlipDamping = 0.5f;

	/** Time from the top of the flip until the muzzle is first back within 10% of it, ms (calm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="20", ClampMax="1000"))
	float FlipReturnMs = 80.f;

	/** Flip and return time at full heart rate (stress, exertion). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="1", ClampMax="40"))
	float FlipStressedDeg = 14.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="20", ClampMax="3000"))
	float FlipStressedReturnMs = 300.f;

	/** How far the hands and gun come back toward the chest, cm (the elbows give with it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="0", ClampMax="10"))
	float KickBackCm = 4.f;

	/** Gun cant (roll) per shot, deg: average and +/- random. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="-10", ClampMax="10"))
	float CantDeg = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="0", ClampMax="10"))
	float CantRandomDeg = 1.5f;

	/** Sideways kick per shot, deg: average (to the strong side) and +/- random. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="-5", ClampMax="5"))
	float KickYawDeg = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="0", ClampMax="5"))
	float KickYawRandomDeg = 0.6f;

	/** The body's flinch seen by the chest camera, deg pitch at the flip's peak and roll; and a quick 1-2 frame shake. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="0", ClampMax="5"))
	float CameraFlinchDeg = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="0", ClampMax="5"))
	float CameraFlinchRollDeg = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="0", ClampMax="5"))
	float CameraShakeDeg = 0.15f;

	/** Copies the values above onto a pistol profile. */
	void ApplyHandgunRecoil(ULFWeaponProfile& Profile) const;

	// ---------- Laser module (optional accessory under the dust cover, K toggles) ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="13 Laser")
	bool bLaserStartsOn = false;

	/** Green dot: about 3 mm at the module, ~1 cm at 7 m (0.1 cm per metre of beam divergence). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="13 Laser", meta=(ClampMin="0.05", ClampMax="3"))
	float LaserDotBaseCm = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="13 Laser", meta=(ClampMin="0", ClampMax="1"))
	float LaserDotCmPerMetre = 0.1f;

	/** Glow the dot casts on the surface, lumens (a 5 mW green laser is ~3 lm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="13 Laser", meta=(ClampMin="0", ClampMax="50"))
	float LaserGlowLumens = 3.f;

	/** A small camera sensor blooms a saturated green point into a blob a few pixels wide, so the drawn dot is never
	 *  smaller than this angle (milliradians) seen from the gun: 10 mrad is about 3.5 pixels in the 124 degree chest camera.
	 *  0 = draw only the true beam size (then the dot is under a pixel past about 3 m). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="13 Laser", meta=(ClampMin="0", ClampMax="20"))
	float LaserBloomMrad = 10.f;

	/** Module position relative to the muzzle, cm in the gun's frame (X right, Y forward along the barrel, Z up). The
	 *  beam is zeroed to cross the bore at LaserZeroMetres. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="13 Laser")
	FVector LaserFromMuzzle = FVector(0.f, -4.f, -3.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="13 Laser", meta=(ClampMin="3", ClampMax="50"))
	float LaserZeroMetres = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="13 Laser")
	TSoftObjectPtr<UMaterialInterface> LaserDotMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/LiveFeed/Weapon/M_LaserDot.M_LaserDot")));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="10 Assets")
	TSoftObjectPtr<UTexture2D> BloomKernel;
};
