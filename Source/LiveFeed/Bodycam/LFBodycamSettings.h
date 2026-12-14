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

	/** Full-body locomotion (the Game Animation Sample officer on the gasp branch): the vest bone when that anim graph drives
	 *  the body. Its skeleton (UEFN mannequin) has the same bone names; spine_05 is the upper chest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount|Full-body locomotion")
	FName ExternalChestBone = TEXT("spine_05");

	/** Full-body locomotion: standing calibration pose on that skeleton (sets the neutral lens height and angle). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount|Full-body locomotion")
	TSoftObjectPtr<UAnimSequence> ExternalCalibrationPose = TSoftObjectPtr<UAnimSequence>(
		FSoftObjectPath(TEXT("/Game/Characters/UEFN_Mannequin/Animations/Idle/M_Neutral_Stand_Idle_Loop.M_Neutral_Stand_Idle_Loop")));

	/** Full-body locomotion: strength of LiveFeed's own walk layers on the chest camera (recorded chest twist, stride rock,
	 *  sprint swing; not the standing sway). The animation already moves the chest, so these stay a light layer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount|Full-body locomotion", meta=(ClampMin="0", ClampMax="1"))
	float ExternalLayerScale = 0.2f;

	/** Full-body locomotion: share of the animation's forward torso lean (beyond its standing lean) taken back out, over
	 *  spine_01..05. The sample's sprint folds the chest 25-50 deg forward, which pointed the chest camera at the floor
	 *  and dropped it 35-60 cm (player feedback 2026-12-08: "when running the camera is way too low"). Running a duty
	 *  belt and vest, officers stay much more upright; real chest-cam sprint footage keeps the horizon in frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount|Full-body locomotion", meta=(ClampMin="0", ClampMax="1"))
	float ExternalTorsoUpright = 0.65f;

	/** The same with the gun aimed: the torso stays upright over the moving hips (an aimed jog), so the arms and the gun
	 *  ride steady in front of the chest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount|Full-body locomotion", meta=(ClampMin="0", ClampMax="1"))
	float ExternalTorsoUprightAimed = 0.95f;

	/** Full-body locomotion: share of the chest's turn away from the direction the character faces (the run cycle's
	 *  shoulder twist) taken out, so the chest camera looks where the character is going. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount|Full-body locomotion", meta=(ClampMin="0", ClampMax="1"))
	float ExternalTorsoFaceAim = 0.6f;

	/** The same with the gun aimed: the chest stays square to the gun, as an officer's does in an aimed jog. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount|Full-body locomotion", meta=(ClampMin="0", ClampMax="1"))
	float ExternalTorsoFaceAimAimed = 1.f;

	/** Full-body locomotion: share of the hips' drop below their standing height (the sample's run cycle runs low, which
	 *  takes the chest camera ~17 cm down) taken back out, the feet kept planted, as far as the legs reach. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount|Full-body locomotion", meta=(ClampMin="0", ClampMax="1"))
	float ExternalHipLift = 0.7f;

	/** Full-body locomotion: the support hand on the gun, in the gun hand's space (that anim graph has no pistol pose and
	 *  its arms swing with the stride). Measured from the pistol idle (ABP_TP_Pistol), where it is constant. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount|Full-body locomotion")
	FTransform ExternalSupportHandOnGun = FTransform(FQuat(0.23772, -0.96089, 0.1283, 0.06101).GetNormalized(), FVector(-3.591f, 12.138f, -4.726f));

	/** The skeleton ExternalSupportHandOnGun was measured on (the old body's). The grip is turned onto the body's own
	 *  hand bones through the two reference poses, as the bones' axes differ between the skeletons. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount|Full-body locomotion")
	TSoftObjectPtr<USkeletalMesh> ExternalSupportHandSkeleton = TSoftObjectPtr<USkeletalMesh>(
		FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")));

	/** Full-body locomotion: sprint with the gun aimed is an aimed jog on the sample's run gait, at these speeds
	 *  (forward, sideways, backwards; cm/s), not its sprint. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount|Full-body locomotion")
	FVector ExternalAimedJogSpeeds = FVector(230.f, 210.f, 190.f);

	/** Full-body locomotion: fraction of the animated chest twist (yaw) and roll shown in the view. Pitch uses ChestRotationFollow.
	 *  The sample's walk swings its chest about twice as much as measured chest-camera footage (BWC_REFERENCE.md: 1-5 Hz RMS yaw
	 *  1.23, roll 0.62 deg); a vest-mounted camera also rides out some of the torso twist. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount|Full-body locomotion", meta=(ClampMin="0", ClampMax="1"))
	float ExternalChestYawFollow = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount|Full-body locomotion", meta=(ClampMin="0", ClampMax="1"))
	float ExternalChestRollFollow = 0.9f;   // 0.45 -> 0.9 (P2-53): half the roll of real walks

	/** Full-body locomotion: the chest motion shown at a full sprint, as a fraction of the above (the sample sprints with free
	 *  arm swing; holding a pistol, the torso turns far less: footage turns 80-110 deg/s RMS). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount|Full-body locomotion", meta=(ClampMin="0", ClampMax="1"))
	float ExternalSprintChestFollow = 1.f;   // 0.55 -> 1 (P2-26): the sprint turned 39/22 deg/s, real running 92/52

	/** Full-body locomotion: gait speeds given to the sample Blueprint (X forward, Y sideways, Z backwards; cm/s). Its own are
	 *  walk 200 / sprint 700, too fast for an officer in kit. Walk 140 gives about 1.5 steps/s, sprint 550 about 3.75-4. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount|Full-body locomotion")
	FVector ExternalWalkSpeeds = FVector(115.f, 85.f, 70.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount|Full-body locomotion")
	FVector ExternalSprintSpeeds = FVector(500.f, 500.f, 500.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount|Full-body locomotion")
	FVector ExternalCrouchSpeeds = FVector(120.f, 110.f, 100.f);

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

	/** Distance between footfalls when sprinting; only used when SprintStepsPerSecond is 0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="50", ClampMax="250"))
	float SprintStrideCm = 150.f;

	/** Footfalls per second at a sprint, whatever the speed (real officers running in BWC footage: 3.75-4.0). 0 = use
	 *  SprintStrideCm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="5"))
	float SprintStepsPerSecond = 3.75f;

	/** Sprint camera swing on top of the chest motion, deg (sine amplitudes, x a random 0.8-1.2 per step): a nod down
	 *  at every footfall, and a pitch rock that alternates with the feet (one cycle per stride, as the chest twists
	 *  over each leg). Real running BWC footage swings about +/-9-12 deg vertically. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="15"))
	float SprintNodDegrees = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="15"))
	float SprintRockPitchDegrees = 8.f;

	/** At a full sprint, the chest's yaw twist and roll are scaled by this (they speed up with the faster steps; this
	 *  keeps the camera's turn rate near the real 80-110 deg/s RMS). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="2"))
	float SprintTwistScale = 1.3f;

	/** Stride multiplier while crouched. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0.3", ClampMax="1"))
	float CrouchStrideScale = 0.7f;

	/** Vertical dip kick per footfall (the heel strike; the step spring brings it back up smoothly). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="5"))
	float StepDipCm = 1.5f;   // 0.8 -> 1.5 (2026-12-09, Jack's list 2); step rates stay the measured 1.5 / 3.75 Hz

	/** Sideways shift towards the planted foot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="5"))
	float StepSwayCm = 0.5f;

	/** Chest-bone mode: side-to-side rock, one cycle per stride, sine amplitude (real footage: per-clip medians 2.8-4.7, calm 1.6). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="10"))
	float StrideRollDegrees = 3.6f;   // 3 -> 3.6 (2026-12-09, reference video): still inside the real 2.8-4.7

	/** Random change of each stride's rock amplitude (0.3 = +-30%). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="1"))
	float StrideRollVariation = 0.3f;

	/** Chest-bone mode: random roll offset per footfall, smoothed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="5"))
	float StepRollJitterDegrees = 0.6f;

	/** Chest-bone mode: standing sway RMS in pitch and roll (breathing ~0.25 Hz + slow weight shift). Real: 0.2-0.6. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Sway", meta=(ClampMin="0", ClampMax="3"))
	float IdleSwayDegrees = 0.5f;   // 0.4 -> 0.5 (realism round 1), with the turns and tremor below

	/** Standing: small turns of the torso (degrees, either way) to a new resting angle every few seconds. The quietest
	 *  3 s windows of the CPD clips still move 0.4-2 px per frame at 1280 wide and drift 10-60 px; the game did 0.1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Sway", meta=(ClampMin="0", ClampMax="10"))
	float IdleTurnDegrees = 1.8f;

	/** Standing: the fine unsteadiness of a chest that is never quite still (degrees, roughly 1-3 Hz). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Sway", meta=(ClampMin="0", ClampMax="2"))
	float IdleTremorDegrees = 0.2f;

	/** How much harder the wearer breathes and sways right after a long sprint (1 = no change); it fades over
	 *  ExertionRecoverSeconds. A string of shots adds a smaller, shorter version. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Sway", meta=(ClampMin="1", ClampMax="5"))
	float ExertionSwayScale = 2.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Sway", meta=(ClampMin="1", ClampMax="60"))
	float ExertionRecoverSeconds = 14.f;

	/** Roll towards the planted foot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="5"))
	float StepRollDegrees = 1.0f;   // 0.9 -> 1.0 (2026-12-09, Jack's list 2)

	/** Pitch jolt per footfall (random direction bias). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="5"))
	float StepPitchDegrees = 0.5f;   // 0.3 -> 0.5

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
	float AccelTiltDegrees = 1.6f;   // 1.2 -> 1.6 (2026-12-09): the camera tips more as the body starts and stops

	/** Camera roll when strafing, degrees at a 2 m/s side step (the torso leans into it). Jack's notes 2026-12-09:
	 *  the horizon stayed too level. Leaning (Q/E) rolls LeanRollDegrees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="10"))
	float StrafeRollDegrees = 3.5f;

	/** Camera kick when landing from a fall. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Footsteps", meta=(ClampMin="0", ClampMax="5"))
	float LandingKick = 0.9f;

	// ---------- Movement ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Movement", meta=(ClampMin="50", ClampMax="800"))
	float WalkSpeed = 115.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Movement", meta=(ClampMin="50", ClampMax="1200"))
	float SprintSpeed = 450.f;

	/** Sprint with the gun aimed: a jog with the gun up instead of a flat-out run (2026-12-08, player feedback that
	 *  running with the gun aimed glitched). Nobody sprints at full extension: officers move at a walk or a jog with the
	 *  gun on target. Letting go of aim while still holding sprint runs on at SprintSpeed; aiming again slows to this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Movement", meta=(ClampMin="50", ClampMax="1200"))
	float AimedJogSpeed = 230.f;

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
	// 2026-12-09, Jack, from a reference video: "the fisheye lens feel a little more". Barrel 0.25/0.06 -> 0.38/0.08,
	// then (his side-by-side notes: verticals near the edges should visibly bow) 0.48/0.1. The corners still fill the
	// frame: no round black border. Colour fringing only in the outer part of the frame (none in the centre).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="1"))
	float BarrelK1 = 0.48f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="-0.5", ClampMax="0.5"))
	float BarrelK2 = 0.1f;

	/** Red/cyan fringing on edges in the outer ~20-40% of the frame, rising to about 1.5 x this many pixels (at 1280
	 *  wide) in the corners; nothing in the middle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="5"))
	float ChromaticAberration = 2.5f;

	/** The lens housing darkening the extreme corners (on top of Vignette): 0 = off, 1 = corners black. A soft falloff,
	 *  not a hard round mask (Jack: no black circle border). 0.5 leaves the very corners at about a third. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="1"))
	float CornerMaskStrength = 0.5f;

	/** Corner darkening: corners at 1 - 0.85 x this of the centre. 0.24 put them at ~0.8, as measured on real Axon
	 *  clips; 0.3 (~0.75) for the stronger lens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="1.5"))
	float Vignette = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="1"))
	float EdgeSoftness = 0.18f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="2"))
	float LensFlare = 0.f;  // ghosts of the weapon light read as a blob in the sky; raise for headlights etc.

	/** Only very bright sources make lens-flare ghosts (stops a lit wall throwing a ghost blob into the sky). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="1", ClampMax="100"))
	float LensFlareThreshold = 16.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="4"))
	float Bloom = 0.9f;   // 1.1 -> 0.9 (2026-12-09, Jack's list 2)

	/** Only light brighter than this blooms (Gemini spec: 0.75). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="8"))
	float BloomThreshold = 1.3f;   // 0.75 -> 1.3 (2026-12-09, Jack's list 2)

	/** Smudges on the lens window that light up around bright lights (T_LensDirt) and how strongly. 0 = clean. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="10"))
	float LensDirtIntensity = 1.2f;   // 3 -> 1.2 (realism round 1): the lamps now feed it ~25x more light

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens")
	TSoftObjectPtr<UTexture> LensDirtMask = TSoftObjectPtr<UTexture>(FSoftObjectPath(TEXT("/Game/LiveFeed/Bodycam/T_LensDirt.T_LensDirt")));

	/** Brightest value (after exposure) that feeds the dirty-lens bloom. Without a cap a clipped hotspot a few cm from
	 *  a wall is hundreds of times over white and its glow covers the frame in a solid white blob. 0 = no cap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Post", meta=(ClampMin="0", ClampMax="100"))
	float BloomPreFilterMax = 8.f;

	/** Dirty-lens convolution bloom: diagonal oil-smear streaks + milky glare on bright lights. Needs BloomKernel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens")
	bool bDirtyLensStreaks = true;

	/** Fraction of the screen the streak kernel covers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0.05", ClampMax="1"))
	float StreakSize = 0.6f;

	/** How much light leaks into the streaks/glare (convolution Scatter Dispersion). Higher = smearier image. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="1"))
	float StreakScatter = 0.014f;

	/** Bare lamps are the brightest thing in a night frame by a factor of thousands, but a lamp mesh here is only a few
	 *  tens of times white. Anything this many times over white (StreakLampMin) is taken for a lamp and boosted by
	 *  StreakLampBoost, up to StreakLampMax, before it makes its glow and diagonal streak: every street lamp in the CPD
	 *  night clips has both. Facing a near surface (the meter's near range) BloomPreFilterMax is the cap instead, so the
	 *  weapon light's own hotspot never becomes a white blob. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="1", ClampMax="100"))
	float StreakLampMin = 16.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="8", ClampMax="2000"))
	float StreakLampMax = 220.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="1", ClampMax="100"))
	float StreakLampBoost = 14.f;

	/** Applies the three values above, just before the bloom (UE 5.8 no longer reads the bloom pre-filter settings). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens")
	TSoftObjectPtr<UMaterialInterface> LampBoostMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/LiveFeed/Bodycam/M_BodycamLampBoost.M_BodycamLampBoost")));

	/** Near-field softness of a fixed-focus bodycam lens: things closer than ~30-40 cm (hands, gun, flashlight) are
	 *  slightly soft, everything past ~1 m sharp. Blur diameter in pixels (at 1280 wide) at NearBlurAtCm; 0 = off.
	 *  Off in sight view (the sights must stay crisp). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="12"))
	float NearBlurPx = 0.f;   // 2.5 -> 0 (2026-12-09): a tiny-sensor bodycam is sharp from the hands to the far wall

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="10", ClampMax="100"))
	float NearBlurAtCm = 35.f;

	/** Where the fixed-focus lens is sharpest, cm (beyond the hyperfocal-ish distance the blur stays tiny). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="50", ClampMax="2000"))
	float FocusDistanceCm = 300.f;

	// ---------- Exposure ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="0.1", ClampMax="20"))
	float AdaptDarkSpeed = 1.f;   // stops per second. 2.5 -> 1 (realism round 1): the room doubled in brightness in 10 frames when a lit person dropped

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="0.1", ClampMax="20"))
	float AdaptBrightSpeed = 8.f;   // real Axon: a weapon light on a near wall blows white ~3 frames, then recovers

	/** Exposure compensation, EV. 1.5 measured against the six CPD Axon Body 3 clips (Scripts/bwc_look_stats.py,
	 *  2026-12-09): their lit frames have a median brightness of 67-85 and whites of 160-250 (of 255); the lit range
	 *  at -0.4 (DA_Bodycam's old value) was 16 and 90, at 1.5 it is 75 and 203. At night the weapon-lit target's top end
	 *  goes from 100 to 169 (real night frames: 180-250); the unlit room stays dark. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="-4", ClampMax="4"))
	float ExposureBias = 1.2f;   // 1.5 -> 1.2 (realism round 1): with the lifted shadows the lit range read a median of 88-125 (real 67-85), the lot 54 (real 38-43)

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="-6", ClampMax="10"))
	float MinEV100 = 0.f;   // -1.5 -> 0 (playtest round 1): with the room lights and weapon light off a near wall still read mid grey   // -2.5 -> -1.5 (2026-12-09): the sensor can't brighten unlit corners as far: they stay near black

	/** Each shot: how much the exposure drops (EV, recovering in ~0.3 s), and how long the auto exposure holds still
	 *  afterwards, so the muzzle flash and smoke don't darken the room and leave it slowly brightening again (Jack's
	 *  notes, 2026-12-09). 0 EV: the flash frame simply blows out, as on the real cameras. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="-3", ClampMax="0"))
	float ShotExposureDipEV = -0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="0", ClampMax="2"))
	float ShotExposureHoldSeconds = 0.4f;

	/** High enough that AE can stop down for the weapon light on a wall at 0.5 m (it was 11 in DA_Bodycam, which left
	 *  the near beam a solid white disc). Daylight scenes meter well under this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="0", ClampMax="20"))
	float MaxEV100 = 18.f;

	/** Lumen quality through the bodycam; 0 = the engine's own (1). Measured 2026-12-09 on the RTX 4080 laptop in
	 *  the range booth: final gather 2 + scene detail 1.5 cost about 3 ms at 1080p (52 -> 45 fps) for no difference
	 *  you could see in the bodycam picture, so they stay at the engine's values. Raise them for stills. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure|Lumen", meta=(ClampMin="0", ClampMax="4"))
	float LumenFinalGatherQuality = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure|Lumen", meta=(ClampMin="0", ClampMax="4"))
	float LumenSceneDetail = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure|Lumen", meta=(ClampMin="0", ClampMax="2"))
	float LumenSceneLightingQuality = 0.f;

	/** Metering window: the auto exposure averages the scene between these brightness percentiles. A small, bright
	 *  subject (a target in the weapon light) sits in the top percent of the frame, so the top of the window decides
	 *  whether it counts at all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="50", ClampMax="100"))
	float MeterLowPercent = 97.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="50", ClampMax="100"))
	float MeterHighPercent = 99.9f;

	/** The metering window when the camera faces a near surface (closer than MeterNearCm, blended out by MeterFarCm):
	 *  the lit wall fills much of the frame, so the meter averages more of it and the hotspot doesn't run to white. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="50", ClampMax="100"))
	float MeterNearLowPercent = 93.f;   // 90 -> 96 (realism round 1): a person in the beam at 2 m is ~8% of the frame and burnt out

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="50", ClampMax="100"))
	float MeterNearHighPercent = 99.f;   // 98 -> 99.5 (realism round 1), same reason

	/** Local highlight compression (engine local exposure; 1 = off, 0.8 = the project default). Tried for the
	 *  weapon-light washout (2026-12-08): 0.5 stopped the hotspot clipping but turned a lit near wall nearly black
	 *  (frame median 153 -> 16) and did nothing for the target's contrast; the centre-weighted meter below did. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="0.1", ClampMax="1"))
	float WdrHighlightContrast = 0.62f;   // 0.75 -> 0.62 (round 3): skin at 1.5 to 3 m in the beam keeps its colour

	/** The same for the shadows: below 1 lifts dark areas locally (black itself stays black). 0.8 = the project default. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="0.1", ClampMax="1"))
	float WdrShadowContrast = 0.64f;

	/** Local detail kept inside the compressed highlights (1 = as rendered). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="0", ClampMax="4"))
	float WdrDetailStrength = 1.f;

	/** Centre-weighted metering, as camera meters do: the middle of the frame (where the gun points, so where the
	 *  weapon light's hotspot and its target are) counts MeterCentreWeight times as much as the edges. Without it a
	 *  lit target is a few hundred pixels in a dark frame and the meter exposes for the dark: the target blows out.
	 *  Like an evaluative meter it follows the scene: looking at a surface nearer than MeterNearCm (a wall the light
	 *  fills the frame with) it meters the whole frame; from MeterFarCm on, the centre gets the full weight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="1", ClampMax="50"))
	float MeterCentreWeight = 12.f;   // 20 -> 12 (realism round 1), with the wider centre: one white shirt pulled the whole frame a stop

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="0", ClampMax="2000"))
	float MeterNearCm = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="1", ClampMax="5000"))
	float MeterFarCm = 400.f;

	/** Radius of the weighted centre, as a fraction of the frame height (Gaussian sigma). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="0.03", ClampMax="1"))
	float MeterCentreRadius = 0.18f;   // 0.12 -> 0.18 (realism round 1)

	/** Height of the weighted centre in the frame (0 top, 1 bottom): just above the middle, above the hands. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="0", ClampMax="1"))
	float MeterCentreY = 0.42f;

	// ---------- Sensor ----------
	/** Old lens-pass noise. 0: section 14 Footage Look now does the measured sensor noise. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="2"))
	float SensorNoise = 0.f;

	/** Camera sharpening: 0.12 gives a 1 px halo of ~12% (real native 720p Axon footage: 6-9%, target 10-15%). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="2"))
	float Sharpen = 0.3f;   // 0.12 -> 0.3 (2026-12-09): more micro-contrast, as on the reference

	/** Old lens-pass block smear. 0: section 14 Footage Look now does the compression. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="1"))
	float Compression = 0.f;

	/** Lens-pass highlight push to white; kept low, as the footage pass compresses highlights (~0.2% clip). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="1"))
	float HighlightClip = 0.12f;   // 0.45 -> 0.12 (round 3): from 84% grey up it bled a face in the weapon light to paper white. 0.25 -> 0.1 (realism round 1): it pushed the weapon light's hotspot to a hard-edged white disc

	/** 2026-12-09 (Jack's reference video: harder, greyer picture): 0.88 -> 0.8 and contrast 1.06 -> 1.12, checked
	 *  against the real Axon mid-tones (median 67-85 of 255 on lit frames). Then (his side-by-side notes: cooler,
	 *  steel-grey, crushed blacks) 0.72 and 1.18, the toe 0.68 -> 0.6, white balance 6100 -> 5600 K and a slight
	 *  cyan push (ColorGainCool). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="2"))
	float Saturation = 0.72f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0.5", ClampMax="2"))
	float Contrast = 1.18f;

	/** Tone curve toe: lower crushes the blacks harder (Gemini spec: 0.68). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="1"))
	float FilmToe = 0.65f;   // 0.6 -> 0.65 (2026-12-09, Jack's list 2)

	/** Tone curve slope and shoulder (2026-12-09, Jack's list 2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="1"))
	float FilmSlope = 0.92f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="1"))
	float FilmShoulder = 0.22f;

	/** The engine's film grain on top of the footage look's sensor noise (2026-12-09, Jack's list 2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="1"))
	float FilmGrain = 0.22f;

	/** Cool steel-grey cast: red gain 1 - this, blue gain 1 + this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="-0.2", ClampMax="0.2"))
	float ColorGainCool = 0.04f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="2000", ClampMax="12000"))
	float WhiteBalance = 5600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="1"))
	float MotionBlur = 0.12f;   // 1 -> 0.12 (2026-12-09, Jack's notes): a short shutter, crisp in fast turns

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="10"))
	float MotionBlurMax = 1.f;   // 4 -> 1 (2026-12-09): no full-screen smear when turning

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
	float FlashlightTemperature = 6000.f;   // 4900 -> 6000 K (2026-12-09, Jack's list 2)

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="1", ClampMax="60"))
	float FlashlightInnerCone = 2.f;   // soft WML hotspot core (no hard laser disc on walls)

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="1", ClampMax="80"))
	float FlashlightOuterCone = 24.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="100", ClampMax="10000"))
	float FlashlightRange = 4000.f;

	/** The lens stays at least this far off walls (a sphere swept from the body's centre to the lens). 0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount", meta=(ClampMin="0", ClampMax="30"))
	float CameraWallClearanceCm = 10.f;

	/** The weapon light's bounce onto the hands and gun, candela for a surface 2 m ahead (rises as 1/d^2, capped 8x).
	 *  About 5 cd: a 2 m wall in the 11000 cd hotspot puts ~30 lux back on the hands. 0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Flashlight", meta=(ClampMin="0", ClampMax="100"))
	float FlashlightBounceCd = 15.f;   // 5 -> 15 (playtest round 4 review: the hands stayed near black)

	/** Outer half-angle of the reflector spill, in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="10", ClampMax="89"))
	float FlashlightSpillCone = 80.f;   // 64 -> 80 (round 3, E3-02: black beside the pool); 36 -> 48 (2026-12-09, Jack's list 2); before that 29 -> 36, edge 4 -> 24 deg, spill 0.55 -> 0.35 (2026-12-09, Jack's notes: no hard cut-out circle)

	/** Angular width of the spill's feathered outer rim. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0.5", ClampMax="30"))
	float FlashlightSpillEdgeDegrees = 24.f;

	/** How strongly the weapon light bounces off what it hits and lights the room around it (Lumen; 1 = physical). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0", ClampMax="8"))
	float FlashlightBounce = 1.5f;

	/** What the beam's lit patch gives back to the room, times the physical amount (reflectance x flux / pi): a shadowless
	 *  half-space light on the surface the beam meets. Lumen alone left everything outside the pool black. 0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0", ClampMax="10"))
	float FlashlightRoomBounce = 7.f;

	/** Candela mode (2026-12-09, Jack's list 2): the hotspot and the spill set directly in candela (0 = share FlashlightLumens by
	 *  FlashlightSpillFraction instead). The spill's inner cone is FlashlightSpillInnerCone; it casts no shadows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0", ClampMax="200000"))
	float FlashlightHotspotCandela = 4200.f;   // 5000 -> 4200 (round 3, bleached faces at 2 m); 7500 -> 5000 (round 3, E3-02); 11000 -> 7500 (realism round 1): with the lower spill, keeps the hotspot about 5x the spill

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0", ClampMax="50000"))
	float FlashlightSpillCandela = 1500.f;   // 1700 -> 1500 (round 3, E3-02: wider, so less per degree); 2600 -> 1700 (realism round 1): the spill burnt the floor at the feet white

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0", ClampMax="80"))
	float FlashlightSpillInnerCone = 20.f;   // 8 -> 20 (round 3, E3-02)

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon")
	bool bFlashlightSpillShadows = false;

	/** Fraction of the total output carried by the broad spill. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0", ClampMax="0.9"))
	float FlashlightSpillFraction = 0.35f;

	/** Size of the emitter (cm): softens the beam edge and shadows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0", ClampMax="10"))
	float FlashlightSourceRadius = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0", ClampMax="20"))
	float FlashlightSoftSourceRadius = 3.f;

	/** Near field of the light's reflector: candela ratings hold only a metre or more out. Closer, a real beam does
	 *  not keep brightening with the inverse square (the reflector is several cm wide), so the on-axis irradiance is
	 *  limited to that at this distance: I / (d^2 + Near^2), from a trace along the beam each tick. 0 = off.
	 *  2026-12-08 (player feedback "up close it is super bright, way too bright, it should not be so solid"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Flashlight", meta=(ClampMin="0", ClampMax="300"))
	float FlashlightNearFieldCm = 110.f;   // 60 -> 110 (realism round 1): near things were flat white cut-outs (3.9% of the frame clipped; real 0.1-1%)

	/** The same limit while the beam is on a person (round 3): a face at 2 m was about 1.5 stops over and lost its skin
	 *  tone. 400 = a fifth of the light at 2 m, a third at 3 m; empty rooms and the lot don't change. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Flashlight", meta=(ClampMin="0", ClampMax="600"))
	float FlashlightPersonNearFieldCm = 500.f;   // 400 -> 500 (round 3 check): a face at 3 m in the lit range still burnt out

	/** Visible beam shaft in the air. Keep 0 in clear air; raise for rain, fog or smoke. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0", ClampMax="4"))
	float FlashlightVolumetric = 1.4f;

	/** Light position relative to the rifle's Muzzle socket, along the beam: X ahead of the muzzle, Z below the barrel.
	 *  Keep X > 0 so no rifle geometry sits in front of the light (that caused jagged self-shadowing). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon")
	FVector FlashlightMuzzleOffset = FVector(4.f, 0.f, -3.f);

	/** Beam direction relative to the aim (the light hangs off the low-ready rifle, so it points a bit down). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(UIMin="-45", UIMax="10"))
	float FlashlightPitch = -7.f;

	// ---------- Overlay (burned-in text): bShowOverlay off hides the timestamp ----------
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

	/** Put the text into the recorded picture (M_FootageLook draws it: slightly soft, with the video's compression noise)
	 *  instead of on top of it. Needs the footage look; without it the text is drawn on the screen as before. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="9 Overlay")
	bool bOverlayInVideo = true;

	// ---------- Assets (filled in by Scripts/create_bodycam_assets.py) ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="10 Assets")
	TSoftObjectPtr<UMaterialInterface> LensMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="10 Assets")
	TSoftObjectPtr<USkeletalMesh> BodyMesh;

	/** MetaHuman body shown in place of the mannequin. The mannequin still drives everything (animation, the gun on
	 *  its HandGrip_R socket, arm and finger IK) and is hidden; the MetaHuman copies its pose bone for bone. Empty, or
	 *  not on this machine (MetaHuman assets are not in git), = show the mannequin. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="10 Assets")
	TSoftObjectPtr<USkeletalMesh> MetaHumanBodyMesh = TSoftObjectPtr<USkeletalMesh>(
		FSoftObjectPath(TEXT("/Game/MetaHumans/MH_Officer/Body/SKM_MH_Officer_BodyMesh.SKM_MH_Officer_BodyMesh")));

	/** The MetaHuman's clothes (its assembled body mesh has no skin where they cover it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="10 Assets")
	TSoftObjectPtr<USkeletalMesh> MetaHumanOutfitMesh = TSoftObjectPtr<USkeletalMesh>(
		FSoftObjectPath(TEXT("/Game/MetaHumans/MH_Officer/Clothing/MH_Officer_Outfits.MH_Officer_Outfits")));

	/** Size of the MetaHuman body against the mannequin's frame. The joints always sit on the mannequin's; this
	 *  scales the flesh around them (1 = the MetaHuman's own build; 0.93 = its shoulders at the mannequin's height). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="10 Assets", meta=(ClampMin="0.8", ClampMax="1.1"))
	float MetaHumanBodyScale = 1.f;

	/** Thickness of the MetaHuman's hands and fingers against its own (across them; their length still matches the
	 *  mannequin's joints). Its hands are bulkier than the mannequin's and swallowed the gun. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="10 Assets", meta=(ClampMin="0.5", ClampMax="1.2"))
	float MetaHumanHandThickness = 1.f;

	/** The MetaHuman body's material when armed: the duty uniform with black tactical gloves (made by
	 *  Scripts/create_glove_material.py; needs the MetaHuman). Its clothes keep UniformMaterial. Empty or missing =
	 *  UniformMaterial everywhere. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="10 Assets")
	TSoftObjectPtr<UMaterialInterface> MetaHumanGloveMaterial = TSoftObjectPtr<UMaterialInterface>(
		FSoftObjectPath(TEXT("/Game/LiveFeed/Bodycam/MI_UniformGloved_MH.MI_UniformGloved_MH")));

	/** Gloved hands drawn from the mannequin under the MetaHuman when armed (everything but its hands masked out; the
	 *  MetaHuman's own, bulkier hands are hidden). The mannequin's hands are the ones the pose and the grip are made
	 *  for, so they wrap the gun with every finger. Empty or missing = the MetaHuman's own gloved hands. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="10 Assets")
	TSoftObjectPtr<UMaterialInterface> GloveHandsMaterial = TSoftObjectPtr<UMaterialInterface>(
		FSoftObjectPath(TEXT("/Game/LiveFeed/Bodycam/MI_GloveHands.MI_GloveHands")));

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

	/** The pistol's surface: black polymer frame, dark nitride slide with worn edges, stippled grip (M_DutyPistol,
	 *  built by Scripts/create_range_assets.py). Empty = the mesh's own material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	TSoftObjectPtr<UMaterialInterface> PistolMaterial = TSoftObjectPtr<UMaterialInterface>(
		FSoftObjectPath(TEXT("/Game/LiveFeed/Weapon/M_DutyPistol.M_DutyPistol")));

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

	/** Aim (hold right mouse / left trigger), chest-camera view: how far in front of the chest lens the rear sight is
	 *  held, cm, along the look (AimGunDropCm below the eye line). This is the number to change to bring the gun
	 *  closer or push it out. 35 (2026-12-08, Jack: "gun closer"; was 46.6 measured, from the old 43 cm eye
	 *  setting). The arms' reach still limits it; sight view uses SightViewSightCm instead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="20", ClampMax="80"))
	float AimGunFromCameraCm = 35.f;

	/** Aim, chest-camera view: the sights sit straight in front of the chest lens (centred in the frame), moved this
	 *  far right (cm; negative = left). 2026-12-08, Jack: the gun was "a little too left", "would prefer it to be more
	 *  centered" (it followed the head, which sits off the lens: about 5 cm left on the GASP body). Later the same day:
	 *  centred looked "too much like real ADS", so 4 cm right of the lens. Back to 0 on 2026-12-13: off centre the slide runs
	 *  towards the vanishing point and leans left in the picture, which Jack read as a tilted gun. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="-15", ClampMax="15"))
	float AimGunLateralCm = 0.f;

	/** Aim, chest-camera view: the rear sight this far below the lens, cm, square to the aim (the camera's own aim
	 *  up-tilt then shows it a little higher). 3 keeps the old body's hold as Jack tuned it (in the picture 0.4-0.9 cm
	 *  under the lens); the GASP body, placed from its head, had it 9-10 cm lower, which bent the wrists. 5: a little lower, less like
	 *  aiming down the sights (2026-12-08). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="-10", ClampMax="30"))
	float AimSightBelowLensCm = 12.f;   // 5 -> 12 (2026-12-09, Jack's notes): the gun sits lower in the frame, under the point of aim, so the hits show above it

	/** Aim, chest-camera view: the gun's natural inward cant (roll), degrees; the top of the slide leans towards the
	 *  body's centre, as a relaxed two-handed hold does (2026-12-09). 0 = upright (2026-12-13, Jack: "the gun is for
	 *  some reason tilted left even when ADSing"; it was 13.5, 45% of it in sight view). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="-20", ClampMax="20"))
	float AimCantDeg = 0.f;

	/** Free aim: while aiming, the mouse first moves the gun inside this window (degrees from the view's centre, yaw
	 *  and pitch); past it the view turns. The view then follows the gun back to centre at FreeAimFollowRate (1/s), so
	 *  the gun leads and the chest camera trails it. Off = the gun stays on the view's centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	bool bFreeAim = true;

	/** The chest-camera (hip) window: 4 x 2.5 -> 10 x 6 deg (2026-12-09, Jack's list 2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="20"))
	float FreeAimYawDeg = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="20"))
	float FreeAimPitchDeg = 6.f;

	/** The window's edge is soft: over its outer fraction the view already takes a growing share of the movement
	 *  (none at the inner edge, all of it at the limit), so the turn doesn't start with a jolt. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="0.5"))
	float FreeAimSoftBleed = 0.18f;

	/** The window in sight view (ADS), yaw and pitch, degrees: small but never zero, so the gun still leads. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0.5", ClampMax="10"))
	float FreeAimSightYawDeg = 4.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0.5", ClampMax="10"))
	float FreeAimSightPitchDeg = 2.8f;

	/** The gun's turn onto its aim as a spring: stiffness (1/s^2) and damping (1/s). ~190 / 21 settles in ~0.3 s with
	 *  a slight overshoot. Stiffness 0 = the older critically damped AimConvergeOmega. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="2000"))
	float AimSpringStiffness = 190.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="100"))
	float AimSpringDamping = 21.f;

	/** Sight view: the gun comes up this far past the sight line and settles back (degrees of pitch). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="5"))
	float SightSettleOvershootDeg = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="20"))
	float FreeAimFollowRate = 1.5f;

	/** Wall tuck (2026-12-09, Jack's list 2): a sphere (WallTuckRadiusCm) swept WallTuckLengthCm straight out of the
	 *  camera; a wall WallTuckNearCm away or closer tucks the gun fully, none within WallTuckLengthCm not at all.
	 *  Tucked, the gun moves WallTuckOffsetCm in the view's frame (X ahead, Z up) and tips WallTuckPitchDeg up. The
	 *  shoulder-to-muzzle sweep (ObstructionMaxRetractCm etc.) still keeps it out of the wall after that. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	bool bWallTuck = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="1", ClampMax="30"))
	float WallTuckRadiusCm = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="20", ClampMax="200"))
	float WallTuckLengthCm = 90.f;   // 70 -> 90, near 25 -> 35, back 18 -> 24 cm (playtest round 2): walking into a wall the muzzle reached it before the tuck finished

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="100"))
	float WallTuckNearCm = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FVector WallTuckOffsetCm = FVector(-24.f, 0.f, -8.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="60"))
	float WallTuckPitchDeg = 25.f;

	/** Weapon obstruction: a sweep from the shoulders to the muzzle (plus ObstructionMarginCm) finds walls, doors and
	 *  people in the way. The gun then comes back along the barrel, up to ObstructionMaxRetractCm, and tips its muzzle
	 *  up (and a little in) by up to ObstructionTiltDeg, so it never goes through them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	bool bWeaponObstruction = true;

	/** Clearance kept in front of the muzzle, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="20"))
	float ObstructionMarginCm = 4.f;

	/** Radius of the sweep (about the slide's half-height), cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0.5", ClampMax="10"))
	float ObstructionRadiusCm = 3.f;

	/** How far the gun can come back toward the chest, cm; past that it only tips up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="40"))
	float ObstructionMaxRetractCm = 22.f;

	/** Muzzle-up tilt when fully obstructed, deg, and how much of it turns the muzzle in toward the body's centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="85"))
	float ObstructionTiltDeg = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="45"))
	float ObstructionInwardDeg = 15.f;

	/** How fast the gun pulls in and pushes back out (per second; ~14 = settled in about a quarter second). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="1", ClampMax="60"))
	float ObstructionBlendSpeed = 14.f;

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
	 *  (acromion-elbow, elbow-wrist). 1.2 matches the upper arm; the forearm runs a little long, which lets the elbows
	 *  bend out wide at a close hold. Stretches along the bone only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0.9", ClampMax="1.25"))
	float ArmLengthScale = 1.20f;

	/** Aimed elbows: how far each elbow sits below (and a little outside) the shoulder-to-hand line, in cm. Low, relaxed
	 *  elbows bring the forearms up from the bottom of the chest-camera frame, as in real chest-cam footage. The arms'
	 *  reach, and so the sight distance, follows from this drop. 0 = use AimArmExtension instead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="28"))
	float AimElbowDrop = 4.f;

	/** The aimed gun sits this far below the true eye line (chest-camera aim only; sight view raises it to the eye).
	 *  38 holds it ~11 cm below the chest lens, so the lens looks down onto the slide over the hands and the gun sits
	 *  at the frame centre, as in real chest-cam footage. The barrel still converges on the aim point.
	 *  With a chest camera the height is now set from the lens (AimSightBelowLensCm); this only applies without one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="50"))
	float AimGunDropCm = 38.f;

	/** How far the aimed arms extend when AimElbowDrop is 0: 1 = locked straight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0.85", ClampMax="1"))
	float AimArmExtension = 0.93f;

	/** Elbow pole: below and outside the shoulder-hand line (cm), as in an isosceles hold. The chest camera sits
	 *  ~18 cm below the shoulders, so elbows swung wide keep the forearms coming in from the sides of the frame
	 *  rather than down over the lens (26% arm coverage at sights 47 cm, vs 39% with elbows tucked at 14). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	float ElbowPoleDownCm = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	float ElbowPoleOutCm = 40.f;

	/** The support (left) elbow's outward pull, cm. Wider than the gun elbow, so the support forearm comes in low
	 *  from the left edge of the chest-camera frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	float SupportElbowPoleOutCm = 45.f;

	/** Chest-camera aim (not low ready or sight view) and the reload: the elbows' pull down and out. Real chest-cam
	 *  footage shows the elbows low and in, below the lens, so the forearms rise steeply from the bottom corners. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	float ChestAimElbowPoleDownCm = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	float ChestAimElbowPoleOutCm = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	float ChestAimSupportElbowPoleOutCm = 15.f;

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

	/** Camera up-tilt while aiming (replaces MountPitchBias). With the low hold (AimGunDropCm) a slight down-tilt
	 *  keeps the gun at the frame centre and the horizon a little above it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(UIMin="-10", UIMax="10"))
	float AimMountPitchBias = -1.f;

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

	/** Reload: the gun comes back into the workspace in front of the chest (well clear of it, a little below the
	 *  shoulders), muzzle up, magazine well turned toward the support hand. Body frame: X forward from the shoulder
	 *  midpoint, Y right, Z up, cm. 2026-12-08: (45, 3, -13) / (30, -15, -25) -> (42, 8, -14) / (30, -20, -32): a little
	 *  further right and canted more, so the gun forearm no longer crosses the frame centre and the magwell faces the
	 *  lens while the new magazine goes in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FVector ReloadGrip = FVector(46.f, 8.f, -20.f);   // playtest round 4: 8 cm lower (it sat at lens height and read as "by the face")   // 42 -> 48 cm out, 2 cm up (2026-12-09): further from the lens, readable

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FRotator ReloadRotation = FRotator(15.f, -16.f, -30.f);   // muzzle 30 -> 15 deg up: pointed downrange-ish, not at the ceiling

	/** Topping up a part-full gun: the gun's place against ReloadGrip and its barrel direction (it stays lower, flatter). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FVector TacticalReloadGripOffset = FVector(-2.f, -1.f, -5.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FRotator TacticalReloadRotation = FRotator(6.f, -9.f, 24.f);

	/** Draw and holster: where the hands meet, in front of the breastbone (body frame, cm, as the other grips). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FVector DrawJoinGrip = FVector(43.f, 5.f, -19.f);

	/** 0..1: how far the reload tucks the elbows down and in (the ChestAimElbowPole* values), so the forearms do
	 *  not lie across the chest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="1"))
	float ReloadElbowTuck = 1.f;

	/** Holster on the right hip, the support hand's magazine pouch on the left front of the belt, and the
	 *  "hand to chest" point the support hand waits at during the draw. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FVector HolsterGrip = FVector(0.f, 21.f, -62.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FVector MagPouch = FVector(12.f, -13.f, -56.f);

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

	/** Fired-case ejection, cm/s in the gun's frame: right, up, back. 2026-12-08 (reference videos: the cases arc up and
	 *  to the right and land 1.5-2 m away): (340, 220, -80) -> (210, 280, -60), about 0.35 m up over the port. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FVector BrassEjectVelocity = FVector(210.f, 280.f, -60.f);

	/** Shot-to-shot spread of the ejection speed (+/- this fraction per axis); now and then a case comes back past the lens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="0.6"))
	float BrassEjectSpread = 0.18f;

	/** Chance that a case kicks back towards the shooter (passing close to the chest camera). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="1"))
	float BrassBackKickChance = 0.2f;

	/** Bodycam shutter (ms) when a shot goes off, which decides how often the 2 ms fireball lands in a frame at the
	 *  muzzle's rows: outdoors by day ~1/500 s (about 1 shot in 8 shows it), under indoor lights ~1/125 s (about 1 in
	 *  3), at night wide open (every shot). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(Units="ms"))
	float FlashShutterDayMs = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(Units="ms"))
	float FlashShutterIndoorMs = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(Units="ms"))
	float FlashShutterNightMs = 33.f;

	/** Strength of the rolling-shutter flash band (the rows that saw the 2 ms flash brighter and warmer). 1 was the
	 *  full effect, which also pulled the rest of the frame down and read as a split screen (top dark, bottom orange)
	 *  on Jack's capture in the dark range; the band now only brightens, and gently. 0 = the flash frame lit evenly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="1"))
	float FlashBandStrength = 0.3f;

	/** Every shot lights the room for a frame (and a third of that the next): warm, crisp, strong on the hands and the
	 *  near walls (2026-12-09, Jack's notes: the reference's flash "violently lights up" walls and silhouettes). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="200000"))
	float MuzzleLightLumens = 5000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="10000"))
	float MuzzleLightTempK = 3000.f;

	/** The shot's light as a fixed point light instead (2026-12-09, Jack's list 2): candela, radius (cm), colour and
	 *  how long it stays, s. 0 candela = the lumens above with the bodycam-frame model. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="200000"))
	float MuzzleLightCandela = 500.f;   // 1500 -> 500 (round 2, S2-13): near walls lost their pattern in the flash frame   // 4000 -> 1500 (playtest round 1): at arm's length 4000 turned the black booth dividers bright beige for the flash frame   // spec 12000 whited out the whole booth for two frames (Saved/Batch_JackList2/sheet_flash2.png)

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="50", ClampMax="5000"))
	float MuzzleLightRadiusCm = 2000.f;   // 500 -> 2000 (S2-59): the light ended in a hard disc on the floor

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FLinearColor MuzzleLightColor = FLinearColor(FColor(0xFF, 0xBE, 0x78));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0.005", ClampMax="0.2"))
	float MuzzleLightSeconds = 0.035f;

	/** A weak shadowless light over the slide for the same moment, candela: the burning gas lights the gun, the gloves and
	 *  the cuffs from outside their own shadow (S2-17). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="1000"))
	float MuzzleHandLightCandela = 70.f;

	/** How long the burning gas shows (M_MuzzleStar), s: one frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0.005", ClampMax="0.2"))
	float MuzzleFlameSeconds = 0.03f;

	/** The burning gas' emissive scale (M_MuzzleStar Brightness), 0 hides it. Each shot takes its own share of it, less
	 *  in bright surroundings (ULFMuzzleFlashComponent::Flash). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0.0", ClampMax="50.0"))
	float MuzzleStarBrightness = 1.5f;

	/** The flame's size as a fraction of the round's flash size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0.1", ClampMax="3.0"))
	float MuzzleStarScale = 1.0f;

	/** Fired cases stay on the floor; past this many the oldest goes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="500"))
	int32 BrassMaxOnFloor = 80;

	/** Brass on concrete bounces (restitution) and skitters (friction). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="1"))
	float BrassBounce = 0.45f;

	// ---------- Handgun recoil. Copied onto the pistol's weapon profile when play starts (so they win over it). ----------
	/** Use the values below instead of the pistol profile's own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil")
	bool bOverrideHandgunRecoil = true;

	/** Muzzle flip of one shot, two-handed and calm, deg. An average officer ~8-10; a trained crush grip ~6. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="1", ClampMax="30"))
	float FlipPeakDeg = 3.75f;   // 9 -> 3.75 +- 20% = 3.0-4.5 deg (2026-12-09, Jack's list 2: spec values until real footage)

	/** Shot-to-shot spread of the flip, +- this fraction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="0", ClampMax="0.6"))
	float FlipRandomFraction = 0.2f;

	/** Time from the shot to the top of the flip, ms. Real handgun flip is quick: 35-45 ms. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="25", ClampMax="150"))
	float FlipPeakMs = 35.f;   // 32 -> 35 ms snap (2026-12-09, Jack's list 2: spec values until real footage)

	/** Damping of the return: 1 = straight back with no bounce (stiff); 0.45-0.55 = swings ~1-2 deg below the aim point
	 *  and wobbles once or twice before settling. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="0.2", ClampMax="1.5"))
	float FlipDamping = 0.5f;

	/** Time from the top of the flip until the muzzle is first back within 10% of it, ms (calm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="20", ClampMax="1000"))
	float FlipReturnMs = 180.f;   // 70 -> 180 ms spring return (2026-12-09, Jack's list 2: spec values until real footage)

	/** Flip and return time at full heart rate (stress, exertion). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="1", ClampMax="40"))
	float FlipStressedDeg = 14.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="20", ClampMax="3000"))
	float FlipStressedReturnMs = 300.f;

	/** How far the hands and gun come back toward the chest, cm (the elbows give with it). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="0", ClampMax="10"))
	float KickBackCm = 2.5f;   // 4 -> 2.5 (2026-12-09, Jack's list 2: spec values until real footage)

	/** Gun cant (roll) per shot, deg: average and +/- random. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="-10", ClampMax="10"))
	float CantDeg = 0.f;   // +-2.5 deg roll (2026-12-09, Jack's list 2: spec values until real footage)

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="0", ClampMax="10"))
	float CantRandomDeg = 2.5f;

	/** Sideways kick per shot, deg: average (to the strong side) and +/- random. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="-5", ClampMax="5"))
	float KickYawDeg = 0.3f;   // 0.3 +- 1.5 = -1.2..+1.8 deg (2026-12-09, Jack's list 2: spec values until real footage)

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="0", ClampMax="5"))
	float KickYawRandomDeg = 1.5f;

	/** The body's flinch seen by the chest camera, deg pitch at the flip's peak and roll; and a quick 1-2 frame shake. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="0", ClampMax="5"))
	float CameraFlinchDeg = 0.4f;   // 0.8 -> 0.4 (2026-12-09, Jack's list 2: spec values until real footage); since round 2 each shot varies and a fast string adds up   // 0.8 -> 0.4 (2026-12-09, Jack's list 2: spec values until real footage)

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="0", ClampMax="5"))
	float CameraFlinchRollDeg = 0.25f;   // 0.6 -> 0.2, random side per shot

	/** How long the chest jolt lasts, s (a half-sine bump per shot). 0 = it follows the gun's flip instead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="0", ClampMax="0.5"))
	float CameraFlinchSeconds = 0.13f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="12 Handgun Recoil", meta=(ClampMin="0", ClampMax="5"))
	float CameraShakeDeg = 0.35f;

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

	// ---------- Footage look: a cheap sensor recorded at a low H.264 bitrate. Measured on 8 frames of real Axon clips
	// (720p at ~2.8 Mb/s): little static grain, shadow noise crawling frame to frame, compression smear and mild 8x8
	// blocking in dark flat areas and in fast motion, lifted blacks, muted colour. Applies in both camera modes. ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="14 Footage Look")
	bool bFootageLook = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="14 Footage Look")
	TSoftObjectPtr<UMaterialInterface> FootageMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/LiveFeed/Bodycam/M_FootageLook.M_FootageLook")));

	/** Luma noise std in the shadows (luma under ~30/255), in 8-bit code values, re-randomised every frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="14 Footage Look", meta=(ClampMin="0", ClampMax="10"))
	float NoiseShadowCodes = 1.6f;   // 4.5 -> 1.6 (realism round 1): dark flat areas measured 4-8 codes of fine noise, the CPD clips 0.1-0.3 (the encoder eats it)

	/** Luma noise std in the mid-tones, code values. Highlights get none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="14 Footage Look", meta=(ClampMin="0", ClampMax="10"))
	float NoiseMidCodes = 1.f;

	/** Chroma noise vs luma noise; it is blotchy (3 px cells). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="14 Footage Look", meta=(ClampMin="0", ClampMax="2"))
	float ChromaNoise = 0.35f;   // 0.5 -> 0.35 (realism round 1), now in soft 10-30 px blotches

	/** How much the noise grows with the auto-exposure gain (darker scene = more gain = more noise). 0 = fixed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="14 Footage Look", meta=(ClampMin="0", ClampMax="2"))
	float NoiseGainScale = 1.f;

	/** Extra noise in really dark scenes only (grows with the square of the exposure gain), on top of NoiseGainScale:
	 *  night chest-cam footage is noticeably grainier in the dark areas. 0.35 = +35% at full gain; day unchanged. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="14 Footage Look", meta=(ClampMin="0", ClampMax="2"))
	float NightNoiseBoost = 0.35f;   // 0.6 -> 0.35 (realism round 1), same measurement

	/** Encoder smear: fine detail low-passed in 8x8 blocks, most in dark and flat areas. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="14 Footage Look", meta=(ClampMin="0", ClampMax="1"))
	float CompressionSmear = 0.65f;

	/** Pull toward the 8x8 block average in dark gradients: block edges at ~1.04-1.18x the interior contrast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="14 Footage Look", meta=(ClampMin="0", ClampMax="1"))
	float Blocking = 0.3f;

	/** Fast camera motion starves the encoder: extra smear and blocking at full motion. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="14 Footage Look", meta=(ClampMin="0", ClampMax="2"))
	float MotionStarve = 1.f;

	/** Camera turn rate that counts as full motion, degrees per second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="14 Footage Look", meta=(ClampMin="10", ClampMax="720"))
	float MotionFullDegPerSec = 150.f;

	/** Colour at half resolution (4:2:0): colour edges bleed slightly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="14 Footage Look")
	bool bChroma420 = true;

	/** Black floor, code values out of 255 (the darkest 0.5% of real pixels sit at 5-17). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="14 Footage Look", meta=(ClampMin="0", ClampMax="40"))
	float BlackFloorCodes = 10.f;

	/** Lifts the shadows just above black (1 = doubles the slope there) and leaves black and the mid tones where they
	 *  are. Night frames had 38-44% of their pixels under code 16; the CPD clips have 6-17%. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="14 Footage Look", meta=(ClampMin="0", ClampMax="3"))
	float ShadowLift = 0.6f;

	/** Highlights roll off above this luma, so only ~0.2% of pixels clip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="14 Footage Look", meta=(ClampMin="0.5", ClampMax="1"))
	float HighlightKnee = 0.8f;

	/** Colour removed on top of the grade (real chroma is muted: mean 5-21 on a +/-128 scale). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="14 Footage Look", meta=(ClampMin="0", ClampMax="1"))
	float Desaturate = 0.3f;

	/** Slight magenta cast in the shadows of dark scenes, growing with exposure gain (real night chest-cam footage: the
	 *  cheap sensor's dark level sits a little high in red and blue). Negative = the older green-cyan cast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="14 Footage Look", meta=(ClampMin="-1", ClampMax="1"))
	float NightShadowTint = 0.5f;

	/** Slight softness above 720p, like a 720p/1080p low-bitrate recording. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="14 Footage Look")
	bool bSoft720 = true;

	// ---------- Sight view (B toggles; remembered between sessions). While aiming, the view goes to the dominant eye
	// and looks straight down the pistol's sights. Low ready and walking stay on the chest camera. ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="15 Sight View", meta=(ClampMin="40", ClampMax="110"))
	float SightViewFOV = 98.f;

	/** Eye-to-chest blend time when raising or lowering the gun in sight view. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="15 Sight View", meta=(ClampMin="0.05", ClampMax="1"))
	float SightViewSeconds = 0.2f;   // 0.25 -> 0.2 (2026-12-09, Jack's list 2)

	/** Rear sight distance from the eye in sight view (arms nearly straight). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="15 Sight View", meta=(ClampMin="35", ClampMax="80"))
	float SightViewSightCm = 64.f;   // 58 -> 64 (2026-12-09): arms out further, so less of the frame is hands

	/** The eye's offset from EyeOffsetFromHead, cm (X forward, Y right, Z up): right eye, dominant. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="15 Sight View")
	FVector SightViewEyeTrim = FVector(0.f, 3.2f, 0.f);

	// ---------- Aim lag: the gun's weight against the view while aiming, in both aim modes. Turning, it trails behind
	// and catches up with a slight overshoot; walking makes the sights drift in a figure-eight; strafing pushes the gun
	// against the movement. Shots go where the barrel points, so a lagging gun puts them behind the turn. ----------
	/** The arms' spring on the gun (natural frequency). Higher = stiffer, less lag. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="16 Aim Lag", meta=(ClampMin="1", ClampMax="20"))
	float AimLagFreqHz = 7.f;

	/** Damping ratio: 1 = no overshoot when a turn stops, lower = more swing-back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="16 Aim Lag", meta=(ClampMin="0.2", ClampMax="1.5"))
	float AimLagDamping = 0.65f;

	/** The furthest the gun trails the view, degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="16 Aim Lag", meta=(ClampMin="0", ClampMax="15"))
	float AimLagMaxDeg = 6.f;

	/** How much of the lag turns the gun, against moving it (2026-12-09, Jack, from a reference video: "the end doesn't
	 *  lag so far behind the back and grip part"). The whole gun still trails the turn by the full lag, as a block in
	 *  the hands; only this share of it swings the barrel off the view, and the arms' pull onto the aim point
	 *  (AimConvergeOmega) is this much quicker. 1 = the old swing (muzzle trailing ~13 deg at 90 deg/s), 0 = the gun
	 *  only slides. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="16 Aim Lag", meta=(ClampMin="0.05", ClampMax="1"))
	float LagAngularScale = 0.45f;

	/** Where the gun turns when it lags, cm ahead of the rear sight along the barrel. -12 = about the right wrist
	 *  (2026-12-09, Jack's list 2): the muzzle swings and the front sight drifts against the rear when turning and
	 *  strafing. 16 = about the muzzle: the grip end swings, the muzzle stays near the view. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="16 Aim Lag", meta=(ClampMin="-40", ClampMax="40"))
	float LagPivotForwardCm = -12.f;

	/** Movement sway and strafe lag (1 = about 0.7 deg bob and 1 deg side drift per stride at walking pace). 0 = off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="16 Aim Lag", meta=(ClampMin="0", ClampMax="3"))
	float MoveSwayScale = 1.f;

	/** The gun lags sideways when a strafe starts or stops (and swings back), up to this many cm (2026-12-09, Jack's
	 *  list 2). It follows the change of sideways speed at WeaponStrafeLagRate (1/s). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="16 Aim Lag", meta=(ClampMin="0", ClampMax="5"))
	float WeaponStrafeLagCm = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="16 Aim Lag", meta=(ClampMin="0.5", ClampMax="30"))
	float WeaponStrafeLagRate = 6.f;

	/** Where the gun sits in the gun hand, cm, in the gun's frame (X across, Y along the barrel, Z up): negative Z
	 *  lowers the gun so the web of the hand is high under the beavertail and the fingers wrap the grip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun")
	FVector PistolInHandOffsetCm = FVector(0.f, 0.5f, 2.f);   // Z -2.5 -> 2 (2026-12-09): the hands rose over the slide and hid the gun in sight view (Saved/Batch_Hands)

	// ---------- Fingers on the pistol. Points in the gun's frame, cm (X = left, Y = along the barrel, Z = up; origin
	// at the grip, real size). The trigger finger's pad goes on the trigger face when aimed and rests along the frame
	// above the trigger guard otherwise (trigger discipline); both thumbs lie forward along the left of the frame. ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="17 Fingers")
	bool bFingerGrip = true;

	/** Where the trigger finger's last joint line crosses the trigger: just in front of the trigger face (the pad
	 *  touches the face), at the blade's middle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="17 Fingers")
	FVector TriggerFaceCm = FVector(0.f, 4.5f, 4.3f);

	/** Trigger travel when firing (the finger follows it), then it resets on release. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="17 Fingers", meta=(ClampMin="0", ClampMax="10"))
	float TriggerPullMm = 5.f;

	/** Off the trigger (low ready, draw, reload): the finger straight along the right side of the frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="17 Fingers")
	FVector IndexOnFrameCm = FVector(-1.7f, 6.f, 5.f);

	/** Tip of the support (left) thumb: forward along the left of the frame, under the slide. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="17 Fingers")
	FVector SupportThumbTipCm = FVector(1.9f, 6.5f, 5.2f);

	/** Tip of the gun-hand thumb: resting on top of the support thumb. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="17 Fingers")
	FVector StrongThumbTipCm = FVector(2.5f, 4.f, 6.2f);

	// ---------- The LF-9 (Import/Pistol, built by lf9.py + build_glb.py + Scripts/import_lf9.py). Its own frame: cm from
	// the grip web, X = the gun's left, Y = along the bore, Z = up. It has marker bones Muzzle, ShellEject,
	// RearSightNotch, FrontSightTop and TriggerFace, and moving bones Slide, Barrel, Trigger, Magazine. Off = the old
	// template pistol with the settings above. ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9")
	bool bUseLF9 = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9")
	TSoftObjectPtr<USkeletalMesh> LF9Mesh = TSoftObjectPtr<USkeletalMesh>(
		FSoftObjectPath(TEXT("/Game/LiveFeed/Weapon/LF9/SKM_LF9/SkeletalMeshes/SKM_LF9.SKM_LF9")));

	/** Where the LF-9's grip web sits in the gun frame above (the hand's frame): chosen so the gun-hand palm lies on
	 *  the grip's right panel and the trigger finger reaches the trigger. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9")
	FVector LF9WebInGunCm = FVector(0.3f, -1.45f, 5.3f);

	/** Palm anchors on the grip panels (right = gun hand, left = support hand), LF-9 frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9")
	FVector LF9StrongPalmCm = FVector(-1.5f, 0.5f, -3.3f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9")
	FVector LF9SupportPalmCm = FVector(1.5f, 0.5f, -3.3f);

	/** How far the middle of the palm (halfway between the wrist and the knuckles, inside the hand) sits off the grip
	 *  panel it presses on. The support palm sits on the gun hand's fingertips, so it is further out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9", meta=(ClampMin="0", ClampMax="5"))
	float PalmStandOffCm = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9", meta=(ClampMin="0", ClampMax="6"))
	float SupportPalmStandOffCm = 2.6f;

	/** A finger's bone line off the surface it touches: half the finger's thickness plus 1-2 mm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9", meta=(ClampMin="0.3", ClampMax="2"))
	float FingerStandOffCm = 0.85f;

	/** Grip front strap (Y, Z) at its top and bottom, LF-9 frame; the grip is GripHalfWidthCm either side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9")
	FVector2D LF9FrontStrapTop = FVector2D(4.6f, -0.6f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9")
	FVector2D LF9FrontStrapBottom = FVector2D(1.5f, -9.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9")
	float LF9GripHalfWidthCm = 1.5f;

	/** Heights (Z) of the gun hand's middle, ring and little fingers on the grip, under the trigger guard. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9")
	FVector LF9StrongFingerRowsZ = FVector(-4.7f, -6.5f, -8.2f);

	/** Heights of the support hand's index, middle, ring and little fingers, wrapped over the gun hand's fingers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9")
	FVector4 LF9SupportFingerRowsZ = FVector4(-4.5f, -6.2f, -7.8f, -9.3f);

	/** The trigger finger's bone line on the trigger: just in front of the TriggerFace marker. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9")
	FVector LF9TriggerPadOffsetCm = FVector(0.f, 0.8f, 0.f);

	/** Off the trigger: the finger straight along the right of the frame, above the trigger guard. LF-9 frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9")
	FVector LF9IndexOnFrameCm = FVector(-2.f, 6.f, 0.3f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9")
	FVector LF9SupportThumbTipCm = FVector(2.f, 7.f, 0.2f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9")
	FVector LF9StrongThumbTipCm = FVector(2.7f, 4.f, 1.1f);

	/** The barrel rides back with the slide this far before it unlocks and stops. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9", meta=(ClampMin="0", ClampMax="1"))
	float LF9BarrelTravelCm = 0.3f;

	/** The empty magazine falls free along the magwell (LF-9 frame direction) when the support hand strips it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9")
	FVector LF9MagazineDropDir = FVector(0.f, -0.332f, -0.943f);

	/** Reload (2026-12-08, Jack: "I cannot see a new clip go into the gun"): the empty magazine drops free as its own
	 *  physics object, and the new one is a separate magazine the support hand pulls from the pouch, brings up in
	 *  front of the lens and pushes up the magwell until it seats. Top centre of the seated magazine and its length
	 *  along LF9MagazineDropDir (LF-9 frame, cm; from lf9.py: 87 mm body + 6 mm base plate). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9")
	FVector LF9MagTopCm = FVector(0.f, 2.37f, -0.2f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9", meta=(ClampMin="5", ClampMax="15"))
	float LF9MagLengthCm = 9.3f;

	/** Where the support hand's wrist bone sits while it holds the new magazine, in the magazine's own frame (cm; origin
	 *  the magazine's top, Z up the magazine, Y toward its front, X to the gun's left): palm under the base plate,
	 *  wrist below it and a little to the left, so the magazine body stays in view above the fingers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9")
	FVector LF9HandOnMagCm = FVector(2.5f, -1.f, -15.f);

	/** The new magazine lines up this far below the magwell (along its axis) before it goes in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9", meta=(ClampMin="2", ClampMax="25"))
	float ReloadMagApproachCm = 10.f;

	/** How long a dropped magazine stays on the floor before it is cleaned up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9", meta=(ClampMin="1", ClampMax="120"))
	float DroppedMagazineLifeSeconds = 8.f;

	/** Weapon light below the dust cover, from the muzzle in the beam's frame (X along the bore, Z up). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 LF-9")
	FVector LF9LightOffset = FVector(-2.5f, 0.f, -3.6f);

	// ---------- Hold shake (both aim modes). The sway from the weapon profile turns the whole gun about the shoulders
	// (so in sight view the sights wander over the target together, as they do for a real shooter); the shot's flip,
	// side kick and cant turn it about the wrist (so the front sight jumps out of the notch). ----------
	/** How far behind the grip the sway pivots (the shoulders, roughly). 0 = about the grip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="19 Hold Shake", meta=(ClampMin="0", ClampMax="80"))
	float SwayPivotBackCm = 45.f;

	/** While aiming, the gun's hold sway is this fraction of the weapon profile's (blended in with the raise). 0.72 =
	 *  28% steadier (2026-12-08, Jack: "a little less shake on the gun when aiming"): RMS 0.20/0.22 deg pitch/yaw
	 *  -> 0.14/0.16. Only the gun: the chest camera's walk bob and breathing are unchanged. 1 = the profile's sway. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="19 Hold Shake", meta=(ClampMin="0", ClampMax="2"))
	float AimSwayScale = 0.72f;

	/** Sight view: the eye moves with the body too, this fraction of the chest camera's breathing, sway and flinch. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="19 Hold Shake", meta=(ClampMin="0", ClampMax="1.5"))
	float SightViewHeadFollow = 0.6f;

	/** Sight view: how much of the gun's lag behind a turn and its walking swing is left (1 = as in the chest view). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 Sight view", meta=(ClampMin="0", ClampMax="1"))
	float SightViewLagScale = 0.4f;

	/** Sight view: the hold sway, as a fraction of the aimed chest view's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 Sight view", meta=(ClampMin="0", ClampMax="2"))
	float SightViewSwayScale = 0.6f;

	/** Sight view: the eye's own bob against the gun with the steps and the recoil, as a fraction. Small, or the post
	 *  leaves the notch at every step. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="18 Sight view", meta=(ClampMin="0", ClampMax="1"))
	float SightViewEyeBob = 0.08f;

	/** The wearer's own view: no part of an arm comes nearer to the lens than this, cm (the elbow swings aside). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="40"))
	float ArmLensClearanceCm = 17.f;

	/** The wearer's own view: how much of an upward look the shoulders turn with, about the lens, so the arms come from
	 *  the bottom of the picture as they do when level instead of across it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="11 Handgun", meta=(ClampMin="0", ClampMax="1"))
	float ArmPitchFollow = 1.f;

	/** Sight view: the head comes back with the recoil this fraction of the chest's push. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="19 Hold Shake", meta=(ClampMin="0", ClampMax="1.5"))
	float SightViewHeadKickBack = 0.5f;
};
