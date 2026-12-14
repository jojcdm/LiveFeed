#include "Bodycam/LFBodycamRigComponent.h"

#include "Bodycam/LFBodycamCharacter.h"
#include "Bodycam/LFBodycamSettings.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Engine/Texture2D.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

// ---- Recorded chest motion library (CMU Graphics Lab mocap, see MocapData/README.md) ----
// Built by Scripts/extract_cmu_chest_strides.py. Each stride: left strike at 0, right strike at Split,
// next left strike at 1; channels are offsets from the smoothed walking path in Unreal conventions.
namespace LFMocap
{
	enum class EGait : uint8 { Walk, Run, Creep };

	struct FStride
	{
		EGait Gait = EGait::Walk;
		float Speed = 130.f;
		float Split = 0.5f;
		TArray<float> Ch[6]; // up, right, fwd (cm), pitch, yaw, roll (deg)
	};

	static TArray<FStride> GStrides;
	static bool bTriedLoad = false;

	static const TArray<FStride>& Get()
	{
		if (bTriedLoad)
		{
			return GStrides;
		}
		bTriedLoad = true;

		const FString Path = FPaths::ProjectContentDir() / TEXT("LiveFeed/Data/ChestStrides.json");
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *Path)
			|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
		{
			UE_LOG(LogTemp, Warning, TEXT("LFMocap: could not load %s, using procedural steps only"), *Path);
			return GStrides;
		}

		static const TCHAR* Names[6] = { TEXT("up"), TEXT("right"), TEXT("fwd"), TEXT("pitch"), TEXT("yaw"), TEXT("roll") };
		for (const TSharedPtr<FJsonValue>& V : Root->GetArrayField(TEXT("strides")))
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			if (!O.IsValid())
			{
				continue;
			}
			FStride St;
			const FString Gait = O->GetStringField(TEXT("gait"));
			St.Gait = Gait == TEXT("run") ? EGait::Run : (Gait == TEXT("creep") ? EGait::Creep : EGait::Walk);
			St.Speed = FMath::Max(10.f, (float)O->GetNumberField(TEXT("speed")));
			St.Split = FMath::Clamp((float)O->GetNumberField(TEXT("split")), 0.3f, 0.7f);
			bool bOk = true;
			for (int32 c = 0; c < 6; ++c)
			{
				const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
				if (!O->TryGetArrayField(Names[c], Arr) || Arr->Num() < 2)
				{
					bOk = false;
					break;
				}
				for (const TSharedPtr<FJsonValue>& X : *Arr)
				{
					St.Ch[c].Add((float)X->AsNumber());
				}
			}
			if (bOk)
			{
				GStrides.Add(MoveTemp(St));
			}
		}
		UE_LOG(LogTemp, Log, TEXT("LFMocap: loaded %d recorded strides"), GStrides.Num());
		return GStrides;
	}

	static float Sample(const TArray<float>& C, float U)
	{
		const float F = FMath::Clamp(U, 0.f, 1.f) * (C.Num() - 1);
		const int32 I = FMath::Min(FMath::FloorToInt(F), C.Num() - 2);
		return FMath::Lerp(C[I], C[I + 1], F - I);
	}
}

void FLFAngularSpring::Step(float DeltaTime, float Stiffness, float Damping, float MaxOffset)
{
	const int32 Substeps = FMath::Clamp(FMath::CeilToInt(DeltaTime / (1.f / 240.f)), 1, 16);
	const float H = DeltaTime / Substeps;
	for (int32 i = 0; i < Substeps; ++i)
	{
		const FVector2D Accel = Offset * -Stiffness - Velocity * Damping;
		Velocity += Accel * H;
		Offset += Velocity * H;
	}
	Offset.X = FMath::Clamp(Offset.X, -MaxOffset, MaxOffset);
	Offset.Y = FMath::Clamp(Offset.Y, -MaxOffset, MaxOffset);
}

ULFBodycamRigComponent::ULFBodycamRigComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	bAutoActivate = true;
}

void ULFBodycamRigComponent::OnRegister()
{
	Super::OnRegister();
	if (!Camera)
	{
		for (USceneComponent* Child : GetAttachChildren())
		{
			if (UCameraComponent* Cam = Cast<UCameraComponent>(Child))
			{
				Camera = Cam;
				break;
			}
		}
	}
}

void ULFBodycamRigComponent::SetCamera(UCameraComponent* InCamera)
{
	Camera = InCamera;
}

void ULFBodycamRigComponent::SetSettings(ULFBodycamSettings* InSettings)
{
	Settings = InSettings;
	LensMID = nullptr;
	FootageMID = nullptr;
	if (HasBegunPlay())
	{
		ApplyPostProcess();
	}
}

const ULFBodycamSettings* ULFBodycamRigComponent::GetSettings() const
{
	return Settings ? Settings.Get() : GetDefault<ULFBodycamSettings>();
}

void ULFBodycamRigComponent::BeginPlay()
{
	Super::BeginPlay();
	if (const ALFBodycamCharacter* Character = Cast<ALFBodycamCharacter>(GetOwner()))
	{
		AddTickPrerequisiteComponent(Character->GetMesh());
	}
	ApplyPostProcess();
}

void ULFBodycamRigComponent::AddLookDelta(float YawDegrees, float PitchDegrees)
{
	const ULFBodycamSettings* S = GetSettings();
	LookSpring.Offset.X += -PitchDegrees * S->LookLagAmount;
	LookSpring.Offset.Y += -YawDegrees * S->LookLagAmount;
}

void ULFBodycamRigComponent::AddRecoil()
{
	const ULFBodycamSettings* S = GetSettings();
	RecoilSpring.Velocity.X += S->RecoilKickDegrees * 40.f;
	RecoilSpring.Velocity.Y += FMath::FRandRange(-S->RecoilRandomYaw, S->RecoilRandomYaw) * 40.f;
}

void ULFBodycamRigComponent::SetWeaponDynamics(const FRotator& BoreDeviation, float BoreBackCm, const FRotator& CameraKick, float CameraBackCm)
{
	WeaponDeviation = BoreDeviation;
	WeaponBackCm = BoreBackCm;
	WeaponCameraKick = CameraKick;
	WeaponCameraBackCm = CameraBackCm;
}

void ULFBodycamRigComponent::AddExposurePump(float EV)
{
	ExposurePump = FMath::Clamp(ExposurePump + EV, -3.f, 3.f);
	if (const UWorld* W = GetWorld())
	{
		ExposureHoldUntil = W->GetTimeSeconds() + GetSettings()->ShotExposureHoldSeconds;
	}
	ShotStress = FMath::Min(ShotStress + 0.25f, 1.f);
}

void ULFBodycamRigComponent::SetFlashBand(float Top, float Bottom, float Strength)
{
	if (LensMID)
	{
		LensMID->SetScalarParameterValue(TEXT("FlashTop"), Top);
		LensMID->SetScalarParameterValue(TEXT("FlashBottom"), Bottom);
		LensMID->SetScalarParameterValue(TEXT("FlashBand"), Strength * GetSettings()->FlashBandStrength);
	}
}

void ULFBodycamRigComponent::ApplyAnimatedGripOffset(const ALFBodycamCharacter& Character)
{
	// The mount is snapped to the hand grip socket. Rotate the rifle about the grip by the bore deviation
	// (pitch about the barrel's horizontal axis, yaw about world up) and push it back along the barrel.
	USceneComponent* Mount = Character.GetWeaponMount();
	USkeletalMeshComponent* Body = Character.GetMesh();
	if (!Mount || !Body)
	{
		return;
	}
	const FTransform Grip = Body->GetSocketTransform(GetSettings()->RifleGripSocket, RTS_World);
	const FVector Barrel = Grip.TransformVectorNoScale(FVector(0.f, 1.f, 0.f)).GetSafeNormal();   // rifle mesh barrel = +Y
	const FRotator BarrelRot = Barrel.Rotation();
	const FRotator Deviated(BarrelRot.Pitch + WeaponDeviation.Pitch, BarrelRot.Yaw + WeaponDeviation.Yaw, 0.f);
	const FQuat Delta = Deviated.Quaternion() * BarrelRot.Quaternion().Inverse();
	Mount->SetWorldLocationAndRotation(Grip.GetLocation() - Deviated.Vector() * WeaponBackCm, Delta * Grip.GetRotation());
}

void ULFBodycamRigComponent::AddLandingImpact(float FallSpeed)
{
	const ULFBodycamSettings* S = GetSettings();
	LookSpring.Velocity.X -= (FallSpeed / 100.f) * S->LandingKick * 30.f;
	// The knees and the trunk take the fall: the chest drops about 0.04 cm per cm/s and tips to one side (P2-28).
	constexpr float W = 19.f, Overshoot = 2.f;   // a damped spring peaks at about half of velocity / W
	JoltSpring.Velocity.X -= FMath::Min(FallSpeed * 0.04f, 14.f) * W * Overshoot;
	JoltSpring.Velocity.Y += FMath::Clamp(FallSpeed / 100.f, 0.8f, 3.5f) * FMath::FRandRange(0.8f, 1.15f) * (FMath::RandBool() ? 1.f : -1.f) * W * Overshoot;
	HeelSpring.Velocity.X -= FMath::Clamp(FallSpeed / 250.f, 0.4f, 1.6f) * 63.f * 1.5f;
}

void ULFBodycamRigComponent::AddBump(float PitchDownDeg, float RollDeg)
{
	constexpr float W = 10.f, Overshoot = 2.2f;
	BumpSpring.Velocity.X -= PitchDownDeg * W * Overshoot;
	BumpSpring.Velocity.Y += RollDeg * W * Overshoot;
	HeelSpring.Velocity.X -= 0.1f * PitchDownDeg * 63.f;
}

void ULFBodycamRigComponent::AddCrouchOffset(float HeightDelta)
{
	CrouchOffsetZ += HeightDelta;
}

FVector ULFBodycamRigComponent::GetAimLocation() const
{
	return Camera ? Camera->GetComponentLocation() : GetComponentLocation();
}

FVector ULFBodycamRigComponent::GetAimDirection() const
{
	if (GetSettings()->MountMode == ELFBodycamMountMode::ChestBone)
	{
		if (const APawn* Pawn = Cast<APawn>(GetOwner()); Pawn && Pawn->GetController())
		{
			return Pawn->GetControlRotation().Vector();
		}
	}
	return Camera ? Camera->GetForwardVector() : GetForwardVector();
}

void ULFBodycamRigComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UpdateRig(DeltaTime);
#if WITH_EDITOR
	ApplyPostProcess(); // live tuning of DA_Bodycam during PIE
#endif
}

bool ULFBodycamRigComponent::GetChestMount(const ALFBodycamCharacter& Character, FVector& Location, FRotator& Rotation)
{
	const ULFBodycamSettings* S = GetSettings();
	const USkeletalMeshComponent* Body = Character.GetMesh();
	USkeletalMesh* Mesh = Body->GetSkeletalMeshAsset();
	if (S->MountMode != ELFBodycamMountMode::ChestBone || !Mesh || !Body->GetAnimInstance())
	{
		return false;
	}
	// Full-body locomotion (GASP officer): its own skeleton's upper-chest bone and standing pose.
	const bool bExternal = Character.HasExternalLocomotion();
	const auto& CalibrationPose = bExternal ? S->ExternalCalibrationPose : S->MountCalibrationPose;
	const FName ChestBoneName = bExternal ? S->ExternalChestBone : S->ChestBone;
	if (CachedMesh.Get() != Mesh || CachedBone != ChestBoneName || CachedCalibrationPath != CalibrationPose.ToSoftObjectPath())
	{
		CachedMesh = Mesh;
		CachedBone = ChestBoneName;
		CachedCalibrationPath = CalibrationPose.ToSoftObjectPath();
		ChestIndex = Body->GetBoneIndex(CachedBone);
		if (ChestIndex != INDEX_NONE)
		{
			const FReferenceSkeleton& Bones = Mesh->GetRefSkeleton();
			ReferenceChest = Bones.GetBoneAbsoluteTransform(ChestIndex);
			// Sample a reproducible neutral pose, including every ancestor of the
			// mount. Spawning mid-stride must not recalibrate the camera to a footfall.
			if (const UAnimSequence* Idle = CalibrationPose.LoadSynchronous();
				Idle && Idle->GetSkeleton() && Idle->GetSkeleton() == Mesh->GetSkeleton())
			{
				ReferenceChest = FTransform::Identity;
				for (int32 Index = ChestIndex; Index != INDEX_NONE; Index = Bones.GetParentIndex(Index))
				{
					FTransform Local = Bones.GetRefBonePose()[Index];
					const int32 TrackBone = Idle->GetSkeleton()->GetReferenceSkeleton().FindBoneIndex(Bones.GetBoneName(Index));
					if (TrackBone != INDEX_NONE)
					{
						Idle->GetBoneTransform(Local, FSkeletonPoseBoneIndex(TrackBone), FAnimExtractContext(0.0), false);
					}
					ReferenceChest *= Local;
				}
			}
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("Bodycam: missing chest bone %s on %s; using procedural mount"), *CachedBone.ToString(), *Mesh->GetName());
		}
	}
	if (ChestIndex == INDEX_NONE || !Body->GetComponentSpaceTransforms().IsValidIndex(ChestIndex))
	{
		return false;
	}

	// Express the calibrated lens point in bone space, then carry it
	// through the live pose. Chest twist moves an offset lens even with yaw stabilized.
	const FTransform StandingMesh(Character.GetBaseRotationOffset(), Character.GetClass()->GetDefaultObject<ACharacter>()->GetMesh()->GetRelativeLocation(), Body->GetRelativeScale3D());
	// The armed graph blends the rifle upper body over locomotion. Its neutral
	// chest differs from either source clip in isolation.
	const bool bSpine04 = !bExternal && CachedBone == TEXT("spine_04");
	const bool bPistolChest = Character.IsHandgun() && bSpine04 && !S->PistolNeutralChest.Equals(FTransform::Identity);
	const FTransform& NeutralChest = Character.HasAnimatedGrip() && bSpine04 ? S->ArmedNeutralChest
		: bPistolChest ? S->PistolNeutralChest : ReferenceChest;
	const FVector LensOffset = Character.HasAnimatedGrip() ? S->MountOffset + S->ArmedMountTrim
		: Character.IsHandgun() ? S->MountOffset + S->PistolMountTrim : S->MountOffset;
	const FVector LensInChest = NeutralChest.InverseTransformPosition(StandingMesh.InverseTransformPosition(LensOffset));
	// Full-body locomotion: the body mesh has already turned the torso back to the aim (ULFBodyMeshComponent::FaceTorsoToAim).
	const FTransform& Pose = Body->GetComponentSpaceTransforms()[ChestIndex];
	Location = Body->GetRelativeTransform().TransformPosition(Pose.TransformPosition(LensInChest)
		- Body->GetComponentTransform().InverseTransformVector(Character.GetBodyShift()));
	const FQuat MeshBasis = Body->GetRelativeRotation().Quaternion();
	const FQuat Delta = MeshBasis * Pose.GetRotation() * NeutralChest.GetRotation().Inverse() * MeshBasis.Inverse();
	Rotation = Delta.Rotator();
	return true;
}

void ULFBodycamRigComponent::UpdateRig(float DeltaTime)
{
	if (DeltaTime <= 0.f)
	{
		return;
	}

	const ULFBodycamSettings* S = GetSettings();
	const ALFBodycamCharacter* Char = Cast<ALFBodycamCharacter>(GetOwner());
	TimeAccum += DeltaTime;

	// Aim must come from the control rotation. APawn::GetBaseAimRotation() returns the camera POV for a
	// controlled pawn, and that POV is this rig's own camera (bias + springs) -> pitch would feed back and run away.
	FRotator Aim = FRotator::ZeroRotator;
	if (Char)
	{
		if (const AController* C = Char->GetController())
		{
			Aim = C->GetControlRotation();      // owner / server: raw aim, no camera feedback
		}
		else
		{
			Aim = Char->GetBaseAimRotation();   // simulated proxies: replicated RemoteViewPitch
		}
	}
	const float AimPitch = FRotator::NormalizeAxis(Aim.Pitch);

	if (!bHaveLastAimYaw)
	{
		LastAimYaw = Aim.Yaw;
		LastAimPitch = AimPitch;
		bHaveLastAimYaw = true;
	}
	const float YawDelta = FRotator::NormalizeAxis(Aim.Yaw - LastAimYaw);
	const float PitchDelta = AimPitch - LastAimPitch;
	const float YawRate = YawDelta / DeltaTime;
	LastAimYaw = Aim.Yaw;
	LastAimPitch = AimPitch;
	AddLookDelta(YawDelta, PitchDelta);

	const float TargetRoll = FMath::Clamp(-YawRate * S->RollFromTurnRate, -6.f, 6.f);
	TurnRoll = FMath::FInterpTo(TurnRoll, TargetRoll, DeltaTime, 6.f);

	LookSpring.Step(DeltaTime, S->LookLagStiffness, S->LookLagDamping, S->LookLagMaxDegrees);
	RecoilSpring.Step(DeltaTime, 220.f, 22.f, 12.f);

	float Speed2D = 0.f;
	bool bGrounded = true;
	bool bSprinting = false;
	bool bCrouched = false;
	float LeanTarget = 0.f;
	FVector Velocity = FVector::ZeroVector;
	if (Char)
	{
		Velocity = Char->GetVelocity();
		Speed2D = Velocity.Size2D();
		bGrounded = Char->GetCharacterMovement() && Char->GetCharacterMovement()->IsMovingOnGround();
		bSprinting = Char->IsSprinting();
		bCrouched = Char->bIsCrouched;
		LeanTarget = Char->GetLeanAxis();
	}
	const float SpeedRatio = Speed2D / FMath::Max(S->WalkSpeed, 1.f);
	SprintBlend = FMath::FInterpTo(SprintBlend, (bSprinting && bGrounded) ? FMath::Clamp((Speed2D - S->WalkSpeed) / FMath::Max(S->SprintSpeed - S->WalkSpeed, 1.f), 0.f, 1.f) : 0.f, DeltaTime, 6.f);

	// ---- Footsteps: driven by distance travelled, each one an impulse into springs ----
	if (bGrounded)
	{
		float StrideLen = S->WalkStrideCm * (bCrouched ? S->CrouchStrideScale : 1.f) * FMath::Clamp(0.7f + 0.3f * SpeedRatio, 0.7f, 1.1f);
		// Sprinting: a fixed step rate (real runners raise cadence to ~3.75-4 steps/s), so the stride follows the speed.
		const float SprintStride = S->SprintStepsPerSecond > 0.f ? FMath::Max(Speed2D, 1.f) / S->SprintStepsPerSecond : S->SprintStrideCm * 1.1f;
		StrideLen = FMath::Lerp(StrideLen, SprintStride, SprintBlend);
		if (Speed2D < 10.f)
		{
			DistAccum = StrideLen * 0.5f;   // first step lands half a stride after starting to move
			NextStepDist = StrideLen;
			MocapStride = INDEX_NONE;       // pick a fresh recorded stride when we set off again
		}
		else
		{
			if (MocapStride == INDEX_NONE && S->bUseMocapSteps && LFMocap::Get().Num() > 0)
			{
				// Setting off: play the second half of a stride until the first footfall.
				PickMocapStride(Speed2D, bCrouched);
				MocapHalf = 1;
				bMocapMirror = FootSide < 0.f;
			}
			DistAccum += Speed2D * DeltaTime;
			if (DistAccum >= NextStepDist)
			{
				DistAccum = 0.f;
				NextStepDist = StrideLen * FMath::FRandRange(1.f - S->StepTimingJitter, 1.f + S->StepTimingJitter);
				FireFootstep(Speed2D, SpeedRatio, bCrouched);
			}
		}
	}
	StepPosSpring.Step(DeltaTime, S->StepSpringStiffness, S->StepSpringDamping, 10.f);
	StepRotSpring.Step(DeltaTime, S->StepSpringStiffness, S->StepSpringDamping, 10.f);
	HeelSpring.Step(DeltaTime, 3950.f, 40.f, 3.f);
	JoltSpring.Step(DeltaTime, 361.f, 23.f, 16.f);
	BumpSpring.Step(DeltaTime, 100.f, 14.f, 12.f);

	// ---- Recorded chest motion: phase comes from the footstep system, so it stays locked to the footfalls ----
	{
		const bool bMoving = bGrounded && Speed2D >= 10.f && MocapStride != INDEX_NONE && S->bUseMocapSteps;
		const float Target = bMoving ? 1.f : 0.f;
		MocapWeight = FMath::FInterpTo(MocapWeight, Target, DeltaTime, Target > MocapWeight ? 3.f : 5.f);
		if (bMoving)
		{
			const float StepPhase = FMath::Clamp(DistAccum / FMath::Max(NextStepDist, 1.f), 0.f, 1.f);
			FVector P, R;
			SampleMocap(StepPhase, P, R);
			const float A = S->MocapAmplitude * MocapSpeedScale * (bCrouched ? S->CrouchStepScale : 1.f);
			// The Step sliders act as multipliers (1x at their defaults).
			MocapPos = FVector(P.X, P.Y * S->StepSwayCm / 0.5f, P.Z * S->StepDipCm / 0.8f) * A;
			MocapRot = FVector(R.X * S->StepPitchDegrees / 0.3f, R.Y * S->MocapYawScale, R.Z * S->StepRollDegrees / 0.5f) * A;
			MocapTwist = R.Y * MocapSpeedScale * (bCrouched ? S->CrouchStepScale : 1.f);
		}
		// When stopping, the last pose is held and faded out by MocapWeight.
	}
	// ---- Chest-bone mode layers measured from real bodycam footage (BWC_REFERENCE.md) ----
	{
		const bool bWalking = bGrounded && Speed2D >= 10.f;
		StrideWeight = FMath::FInterpTo(StrideWeight, bWalking ? 1.f : 0.f, DeltaTime, bWalking ? 3.f : 4.f);
		const float StepPhase = FMath::Clamp(DistAccum / FMath::Max(NextStepDist, 1.f), 0.f, 1.f);
		// Rock towards the planted foot: half a sine per step, sign alternating -> one cycle per stride.
		StepJitter = FMath::FInterpTo(StepJitter, StepJitterTarget, DeltaTime, 6.f);
		StrideRoll = (FootSide * FMath::Sin(PI * StepPhase) * StrideRollAmp + StepJitter) * StrideWeight
			* (bCrouched ? S->CrouchStepScale : 1.f);
		// Sprint swing: a nod down at each footfall plus a pitch rock alternating with the feet.
		SprintPitch = SprintBlend * StrideWeight * SprintStepVar
			* (-S->SprintNodDegrees * FMath::Cos(2.f * PI * StepPhase) + FootSide * S->SprintRockPitchDegrees * FMath::Sin(PI * StepPhase));
		UpdateIdleSway(DeltaTime, Char ? Char->GetAimAlpha() : 0.f);
	}

	const FVector MPos = MocapPos * MocapWeight;
	const FVector MRot = MocapRot * MocapWeight;

	// Rifle follows the step motion at 40% with ~0.05 s lag, so it bobs a little out of sync with the camera.
	WeaponStepPos = FMath::Vector2DInterpTo(WeaponStepPos, (StepPosSpring.Offset + FVector2D(MPos.Z, MPos.Y)) * 0.4f, DeltaTime, 20.f);
	WeaponStepRot = FMath::Vector2DInterpTo(WeaponStepRot, (StepRotSpring.Offset + FVector2D(MRot.X, MRot.Z)) * 0.4f, DeltaTime, 20.f);

	// ---- Organic wander while moving (no two steps identical) ----
	const float MoveNoiseAmt = S->WalkNoiseDegrees * FMath::Clamp(SpeedRatio, 0.f, 1.5f);
	const float NoiseT = TimeAccum * 0.6f;
	const float WalkNoisePitch = FMath::PerlinNoise1D(NoiseT + 113.f) * MoveNoiseAmt;
	const float WalkNoiseYaw = FMath::PerlinNoise1D(NoiseT * 0.83f + 271.f) * MoveNoiseAmt;

	// ---- Body inertia: dip forward when starting, rock back when stopping ----
	{
		const FVector RawAccel = (Velocity - LastVelocity) / DeltaTime;
		LastVelocity = Velocity;
		SmoothedAccel = FMath::VInterpTo(SmoothedAccel, FVector(RawAccel.X, RawAccel.Y, 0.f), DeltaTime, 10.f);
		const FVector LocalAccel = Char ? Char->GetActorRotation().UnrotateVector(SmoothedAccel) : FVector::ZeroVector;
		const float TargetPitch = FMath::Clamp(-LocalAccel.X / 1000.f * S->AccelTiltDegrees, -3.f, 3.f);
		const float TargetRollI = FMath::Clamp(LocalAccel.Y / 1000.f * S->AccelTiltDegrees * 0.6f, -3.f, 3.f);
		InertiaPitch = FMath::Clamp(FMath::FInterpTo(InertiaPitch, TargetPitch, DeltaTime, 5.f), -3.f, 3.f);
		InertiaRoll = FMath::Clamp(FMath::FInterpTo(InertiaRoll, TargetRollI, DeltaTime, 5.f), -3.f, 3.f);
		// Strafing: the torso leans into the side step, so the chest camera rolls with it.
		const FVector LocalVel = Char ? Char->GetActorRotation().UnrotateVector(Velocity) : FVector::ZeroVector;
		const float TargetStrafe = FMath::Clamp(LocalVel.Y / 200.f, -1.5f, 1.5f) * S->StrafeRollDegrees;
		StrafeRoll = FMath::FInterpTo(StrafeRoll, TargetStrafe, DeltaTime, 4.f);
	}

	const float T = TimeAccum * S->IdleBreathSpeed;
	const float BreathPitch = FMath::PerlinNoise1D(T * 1.7f) * S->IdleBreathDegrees + FMath::Sin(T * 2.f * PI) * S->IdleBreathDegrees * 0.5f;
	const float BreathYaw = FMath::PerlinNoise1D(T * 1.3f + 37.f) * S->IdleBreathDegrees;

	CurrentLean = FMath::FInterpTo(CurrentLean, LeanTarget, DeltaTime, S->LeanSpeed);
	CrouchOffsetZ = FMath::FInterpTo(CrouchOffsetZ, 0.f, DeltaTime, S->CrouchBlendSpeed);

	FVector Loc = S->MountOffset;
	Loc.X += MPos.X;
	Loc.Y += CurrentLean * S->LeanDistanceCm + StepPosSpring.Offset.Y + MPos.Y;
	Loc.Z += StepPosSpring.Offset.X + MPos.Z + CrouchOffsetZ - FMath::Abs(CurrentLean) * 4.f;

	const float BodyPitch = AimPitch * S->PitchFollow;
	Loc = FRotator(BodyPitch * 0.35f, 0.f, 0.f).RotateVector(Loc);

	const float SprintTwist = FMath::Lerp(1.f, S->SprintTwistScale, SprintBlend);
	FRotator Rot;
	Rot.Pitch = BodyPitch + S->MountPitchBias + LookSpring.Offset.X + RecoilSpring.Offset.X + WeaponCameraKick.Pitch
		+ StepRotSpring.Offset.X + MRot.X + BreathPitch + WalkNoisePitch + InertiaPitch + SprintPitch;
	Rot.Yaw = LookSpring.Offset.Y + RecoilSpring.Offset.Y + WeaponCameraKick.Yaw + MRot.Y * SprintTwist + BreathYaw + WalkNoiseYaw;
	Rot.Roll = CurrentLean * S->LeanRollDegrees + (StepRotSpring.Offset.Y + MRot.Z) * SprintTwist + TurnRoll + InertiaRoll + StrafeRoll
		+ WeaponCameraKick.Roll;

	FVector ChestLocation;
	FRotator ChestRotation;
	if (Char && GetChestMount(*Char, ChestLocation, ChestRotation))
	{
		// The current mannequin has standing locomotion. UE raises its mesh inside
		// the shorter capsule on crouch. Preserve the camera's crouch travel until
		// a dedicated crouch pose is available.
		const float CrouchTravel = Char->bIsCrouched
			? Char->GetClass()->GetDefaultObject<ACharacter>()->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()
				- Char->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : 0.f;
		// Translation before the existing sight blend and camera collision sweep.
		// Nearby objects shift against distant walls when the wearer settles.
		Loc = ChestLocation + ChestTravelCm;
		// Full-body locomotion: the animation already sways, twists and rocks the chest, so LiveFeed's own walk layers stay light.
		const bool bExternal = Char->HasExternalLocomotion();
		const float L = bExternal ? FMath::Lerp(S->ExternalLayerScale, FMath::Max(S->ExternalLayerScale, 0.5f), SprintBlend) : 1.f;
		if (!Char->IsArmed() && !bExternal)
		{
			Loc.Z += CrouchOffsetZ - CrouchTravel;
		}
		// Shift and roll around a common lean pivot, keeping the lens upright at rest.
		const FRotator LeanRotation(0.f, 0.f, CurrentLean * S->LeanRollDegrees);
		const float MaxLeanRadians = FMath::DegreesToRadians(S->LeanRollDegrees);
		if (!FMath::IsNearlyZero(FMath::Sin(MaxLeanRadians)))
		{
			const FVector Lever(0.f, 0.f, S->LeanDistanceCm / FMath::Sin(MaxLeanRadians));
			Loc += LeanRotation.RotateVector(Lever) - Lever;
		}
		// The animation has no torso twist: add the recorded chest yaw so walking swings the view like real footage.
		// Aiming the handgun, the chest comes forward over the gun: less lens up-tilt, so the gun shows high in frame.
		const float PitchBias = FMath::Lerp(S->MountPitchBias, S->AimMountPitchBias, Char->GetAimAlpha());
		const float ChestSprint = bExternal ? FMath::Lerp(1.f, S->ExternalSprintChestFollow, SprintBlend) : 1.f;
		const float RollFollow = bExternal ? S->ExternalChestRollFollow : S->ChestRotationFollow;
		Rot = FRotator(BodyPitch + PitchBias + LookSpring.Offset.X + RecoilSpring.Offset.X + WeaponCameraKick.Pitch
				+ ChestRotation.Pitch * S->ChestRotationFollow * ChestSprint + SprintPitch * L,
			LookSpring.Offset.Y + RecoilSpring.Offset.Y + WeaponCameraKick.Yaw + IdleYaw + MocapTwist * MocapWeight * S->ChestTwistFromMocap * SprintTwist * L
				+ (bExternal ? ChestRotation.Yaw * S->ExternalChestYawFollow * ChestSprint : 0.f),
			LeanRotation.Roll + (ChestRotation.Roll * RollFollow * ChestSprint + StrideRoll * L) * FMath::Min(SprintTwist, 1.f) + IdleSway.Y + WeaponCameraKick.Roll);
		Rot.Pitch += IdleSway.X;   // full strength in both locomotion modes: the full-body idle hardly moves the chest (0.1-0.2 px a frame)
	}
	Loc.Z += JoltSpring.Offset.X;
	Rot.Pitch += HeelSpring.Offset.X + BumpSpring.Offset.X;
	Rot.Roll += HeelSpring.Offset.Y + JoltSpring.Offset.Y + BumpSpring.Offset.Y;
	if (Char)
	{
		// Reaching for the holster or the belt turns and drops the shoulders, and the camera on the chest with them.
		Rot += Char->GetHandlingTurn();
		Loc.Z -= Char->GetHandlingDropCm();
	}
	// Recoil shoves the chest (and the camera on it) back a little.
	Loc.X -= WeaponCameraBackCm;

	// Sight view: while aiming, the view moves to the dominant eye and looks along the aim, down the pistol's sights.
	// The head doesn't ride the gun: the sights move in the view (sway, flip). It does move with the body: breathing,
	// standing sway, steps and the shot's flinch turn it, and the recoil rocks it back, so the sight picture breaks on
	// each shot and has to be found again, as in the chest camera.
	const float SightA = Char ? Char->GetSightAlpha() : 0.f;
	if (SightA > 0.f && GetAttachParent())
	{
		const FTransform ParentW = GetAttachParent()->GetComponentTransform();
		const float HF = S->SightViewHeadFollow;
		const FRotator HeadW(Aim.Pitch + WeaponCameraKick.Pitch + (IdleSway.X + BreathPitch + WalkNoisePitch + StepRotSpring.Offset.X + HeelSpring.Offset.X * 0.5f) * HF,
			Aim.Yaw + WeaponCameraKick.Yaw + (BreathYaw + WalkNoiseYaw + IdleYaw * 0.5f) * HF,
			WeaponCameraKick.Roll + (IdleSway.Y + StepRotSpring.Offset.Y + JoltSpring.Offset.Y) * HF);
		// Back along the sights' own line, and hardly any bob of its own: the post stays in the notch.
		const FVector EyeW = Char->GetSightEyeForView() - Aim.Vector() * (WeaponCameraBackCm * S->SightViewHeadKickBack)
			+ FVector(0.f, 0.f, (StepPosSpring.Offset.X + JoltSpring.Offset.X) * S->SightViewEyeBob);
		const FVector EyeRel = ParentW.InverseTransformPosition(EyeW);
		const FQuat EyeRot = ParentW.GetRotation().Inverse() * HeadW.Quaternion();
		Loc = FMath::Lerp(Loc, EyeRel, SightA);
		Rot = FQuat::Slerp(Rot.Quaternion(), EyeRot, SightA).Rotator();
	}
	// Keep the lens off walls (playtest round 4): the chest mount sits ahead of the capsule, so walking into a wall the
	// lens went into it. A sphere swept from the body's centre (at lens height) out to the lens stops it short.
	if (Char && GetAttachParent() && GetWorld() && S->CameraWallClearanceCm > 0.f)
	{
		const FTransform ParentW = GetAttachParent()->GetComponentTransform();
		const FVector Want = ParentW.TransformPosition(Loc);
		FVector Push = FVector::ZeroVector;
		FVector From = Char->GetActorLocation();
		From.Z = Want.Z;
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(LFLensWall), false, Char);
		if (GetWorld()->SweepSingleByChannel(Hit, From, Want, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(S->CameraWallClearanceCm), Q)
			&& !Hit.bStartPenetrating)
		{
			Loc = ParentW.InverseTransformPosition(Hit.Location);
			Push = Hit.Location - Want;
		}
		WallPush = Push.SizeSquared() > WallPush.SizeSquared() ? FMath::VInterpTo(WallPush, Push, DeltaTime, 25.f) : FMath::VInterpTo(WallPush, Push, DeltaTime, 8.f);
	}
	SetRelativeLocationAndRotation(Loc, Rot);

	if (Camera)
	{
		Camera->SetFieldOfView(FMath::Lerp(S->FieldOfView, S->SightViewFOV, SightA));
		UpdateNearBlur(SightA);
		// Turn rate for the encoder-starve effect.
		const FQuat CamQ = Camera->GetComponentQuat();
		if (bHaveCamQuat)
		{
			const float Rate = FMath::RadiansToDegrees(CamQ.AngularDistance(LastCamQuat)) / DeltaTime;
			CamTurnRate = FMath::FInterpTo(CamTurnRate, Rate, DeltaTime, 12.f);
		}
		LastCamQuat = CamQ;
		bHaveCamQuat = true;
		if (FootageMID)
		{
			FootageMID->SetScalarParameterValue(TEXT("Motion"), FMath::Clamp(CamTurnRate / FMath::Max(S->MotionFullDegPerSec, 1.f), 0.f, 1.f));
		}
		ExposurePump = FMath::FInterpTo(ExposurePump, 0.f, DeltaTime, 10.f);   // ~0.3 s to recover
		ApplyShotExposure(Camera->PostProcessSettings);
		// Metering follows the view: how far away is what the camera looks at?
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(LFMeterTrace), false, GetOwner());
		const FVector From = Camera->GetComponentLocation();
		const float MaxCm = FMath::Max(S->MeterFarCm, S->MeterNearCm) * 1.5f;
		MeterViewDistanceCm = GetWorld()->LineTraceSingleByChannel(Hit, From, From + Camera->GetForwardVector() * MaxCm, ECC_Visibility, Q)
			? Hit.Distance : MaxCm;
		UpdateMeterMask();
		Camera->PostProcessSettings.bOverride_AutoExposureMeterMask = MeterMask != nullptr;
		Camera->PostProcessSettings.AutoExposureMeterMask = MeterMask;
		ApplyMeterWindow(Camera->PostProcessSettings);
		StreakCapBlend = FMath::FInterpTo(StreakCapBlend, MeterFarBlend, DeltaTime, 4.f);
		ApplyStreakCap(Camera->PostProcessSettings);
	}

	if (Char && Char->HasAnimatedGrip())
	{
		ApplyAnimatedGripOffset(*Char);
	}

	// Only the legacy floating mount needs a procedural transform.
	if (Char && !Char->IsArmed())
	{
		if (USceneComponent* WeaponMount = Char->GetWeaponMount())
		{
			FVector WLoc = S->MountOffset;
			WLoc.Y += CurrentLean * S->LeanDistanceCm + WeaponStepPos.Y;
			WLoc.Z += CrouchOffsetZ + WeaponStepPos.X;
			WLoc = FRotator(BodyPitch * 0.35f, 0.f, 0.f).RotateVector(WLoc);
			const FRotator WRot(AimPitch + RecoilSpring.Offset.X * 1.4f + WeaponStepRot.X + InertiaPitch * 0.5f + WeaponDeviation.Pitch,
				RecoilSpring.Offset.Y + WeaponDeviation.Yaw,
				CurrentLean * S->LeanRollDegrees * 0.6f + WeaponStepRot.Y);
			WLoc -= WRot.Vector() * WeaponBackCm;
			WeaponMount->SetRelativeLocationAndRotation(WLoc, WRot);
		}
	}
}

void ULFBodycamRigComponent::UpdateIdleSway(float DeltaTime, float AimAlpha)
{
	// Standing: breathing, the weight shifting from foot to foot, a small turn of the torso every few seconds, and a
	// fine unsteadiness on top. A sprint leaves the wearer breathing faster and deeper for a while, shots a little.
	const ULFBodycamSettings* S = GetSettings();
	const float Standing = 1.f - StrideWeight;
	Exertion = SprintBlend > 0.5f ? FMath::Min(Exertion + DeltaTime / 6.f, 1.f)
		: Exertion * FMath::Exp(-DeltaTime / FMath::Max(S->ExertionRecoverSeconds * 0.5f, 0.1f));
	ShotStress *= FMath::Exp(-DeltaTime / 4.f);
	const float Effort = FMath::Clamp(Exertion + 0.35f * ShotStress, 0.f, 1.f);
	const float Scale = FMath::Lerp(1.f, S->ExertionSwayScale, Effort);

	// ~15 breaths a minute at rest, ~38 after a long sprint. Inhaling is quicker than exhaling.
	BreathPhase = FMath::Fmod(BreathPhase + DeltaTime * 2.f * PI * FMath::Lerp(0.25f, 0.63f, Effort), 2.f * PI);
	const float ChestCycle = BreathPhase + 0.35f * FMath::Sin(BreathPhase);
	const float Breath = FMath::Sin(ChestCycle);
	bChestRising = FMath::Cos(ChestCycle) >= 0.f;
	ChestEffort = Effort;

	IdleTurnWait -= DeltaTime;
	if (IdleTurnWait <= 0.f)
	{
		IdleTurnWait = FMath::FRandRange(1.2f, 4.f) / FMath::Lerp(1.f, 1.5f, Effort);
		const FVector2D Next(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-0.45f, 0.45f));
		IdleTurnSpring.Offset += IdleTurnTarget - Next;   // the spring holds the distance left to the new resting angle
		IdleTurnTarget = Next;
	}
	IdleTurnSpring.Step(DeltaTime, 16.f, 6.8f, 3.f);
	const FVector2D Turned = IdleTurnTarget + IdleTurnSpring.Offset;

	const float T = TimeAccum;
	const auto Noise = [T](float Rate, float Seed) { return 2.f * FMath::PerlinNoise1D(T * Rate + Seed); };
	const float Tremor = S->IdleTremorDegrees * FMath::Lerp(1.f, 1.6f, Effort);
	const float Sway = S->IdleSwayDegrees;
	// Keep the existing gait. Shift the mount with lateral weight transfer at rest.
	// Respect the idle control, ease out on movement, attenuate while aiming.
	const float TravelScale = FMath::Clamp(Sway * 2.f, 0.f, 1.f) * Standing
		* FMath::Lerp(1.f, 0.3f, AimAlpha);
	const float ChestRise = Breath * (1.f + 0.45f * Effort);
	ChestTravelCm = FVector(0.42f * ChestRise,
		0.85f * FMath::Clamp(float(Turned.Y), -0.6f, 0.6f) + 0.32f * Noise(0.13f, 53.9f),
		0.34f * ChestRise) * TravelScale;
	// Aiming, the arms and back brace the torso: fewer, smaller turns.
	const float Turn = S->IdleTurnDegrees * FMath::Lerp(1.f, 0.6f, AimAlpha);
	IdleSway.X = Standing * (Sway * (0.8f * Scale * Breath + 0.9f * Noise(0.17f, 11.3f)) + Tremor * (Noise(1.1f, 71.7f) + 0.35f * Noise(2.9f, 19.1f)));
	IdleSway.Y = Standing * (Sway * (0.3f * Scale * FMath::Sin(BreathPhase + 1.1f) + 1.1f * Noise(0.13f, 53.9f)) + Turn * Turned.Y
		+ Tremor * 0.8f * Noise(0.9f, 37.2f));
	IdleYaw = Standing * (Turn * Turned.X + Sway * 0.8f * Noise(0.21f, 91.4f) + Tremor * (Noise(1.3f, 5.6f) + 0.35f * Noise(3.1f, 43.8f)));
}

bool ULFBodycamRigComponent::DrawsOverlayInVideo() const
{
	const ULFBodycamSettings* S = GetSettings();
	return FootageMID != nullptr && S->bFootageLook && S->bOverlayInVideo;
}

void ULFBodycamRigComponent::SetOverlayTexture(UTexture* Texture)
{
	if (FootageMID)
	{
		FootageMID->SetScalarParameterValue(TEXT("OverlayOn"), Texture ? 1.f : 0.f);
		if (Texture)
		{
			FootageMID->SetTextureParameterValue(TEXT("OverlayTex"), Texture);
		}
	}
}

void ULFBodycamRigComponent::ApplyStreakCap(FPostProcessSettings& PP) const
{
	// Far view: lamps get the light they really have. Near surface, or a shot this instant: only the plain cap.
	const ULFBodycamSettings* S = GetSettings();
	const UWorld* W = GetWorld();
	const double SinceShot = W ? W->GetTimeSeconds() - (ExposureHoldUntil - S->ShotExposureHoldSeconds) : 1.0;
	const float Near = FMath::Max(S->BloomPreFilterMax, S->StreakLampMin + 1.f);
	const float Cap = FMath::Lerp(Near, FMath::Max(S->StreakLampMax, Near), StreakCapBlend * StreakCapBlend);
	if (LampMID)
	{
		LampMID->SetScalarParameterValue(TEXT("LampMin"), S->StreakLampMin);
		LampMID->SetScalarParameterValue(TEXT("LampMax"), SinceShot >= 0.0 && SinceShot < 0.1 ? FMath::Min(Cap, 4.f * Near) : Cap);
		LampMID->SetScalarParameterValue(TEXT("LampBoost"), S->StreakLampBoost);
	}
}

void ULFBodycamRigComponent::FireFootstep(float Speed2D, float SpeedRatio, bool bCrouched)
{
	const ULFBodycamSettings* S = GetSettings();
	FootSide = -FootSide;
	if (FootSide < 0.f)   // left foot: a new stride, with its own rock amplitude
	{
		StrideRollAmp = S->StrideRollDegrees * FMath::FRandRange(1.f - S->StrideRollVariation, 1.f + S->StrideRollVariation);
	}
	StepJitterTarget = FMath::FRandRange(-1.f, 1.f) * S->StepRollJitterDegrees;
	SprintStepVar = FMath::FRandRange(0.8f, 1.2f);

	float Intensity = FMath::Clamp(SpeedRatio, 0.f, 1.3f);
	Intensity *= FMath::Lerp(1.f, S->SprintStepScale, SprintBlend);
	Intensity *= bCrouched ? S->CrouchStepScale : 1.f;

	// Recorded chest motion: a new stride starts on every second footfall.
	float Kick = Intensity;
	if (S->bUseMocapSteps && LFMocap::Get().Num() > 0)
	{
		if (MocapStride == INDEX_NONE || MocapHalf == 1)
		{
			PickMocapStride(Speed2D, bCrouched);
			MocapHalf = 0;
			bMocapMirror = FootSide > 0.f;   // strides are stored left-foot-first
		}
		else
		{
			MocapHalf = 1;
		}
		Kick *= S->ProceduralStepWeight;    // springs only add a little variation on top
	}

	auto R = [S]() { return FMath::FRandRange(1.f - S->StepRandomness, 1.f + S->StepRandomness); };
	const float W = FMath::Sqrt(S->StepSpringStiffness);

	StepPosSpring.Velocity.X -= S->StepDipCm * W * 1.3f * Kick * R();
	StepPosSpring.Velocity.Y += FootSide * S->StepSwayCm * W * Kick * R();
	StepRotSpring.Velocity.X += S->StepPitchDegrees * W * Kick * R() * (FMath::RandBool() ? 1.f : -0.4f);
	StepRotSpring.Velocity.Y += FootSide * S->StepRollDegrees * W * Kick * R();
	LookSpring.Velocity.Y += FMath::FRandRange(-1.f, 1.f) * S->StepRollDegrees * 0.3f * Kick * W;

	// The heel strike itself (P2-27): real chests have 31% of a run's up-down energy above 4 Hz, ours had 7%.
	const float HeelDeg = FMath::Lerp(bCrouched ? 0.1f : 0.3f, 1.2f, SprintBlend);
	HeelSpring.Velocity.X -= HeelDeg * 63.f * 1.5f * FMath::FRandRange(0.6f, 1.3f);
	HeelSpring.Velocity.Y += FootSide * 0.4f * HeelDeg * 63.f * 1.5f * FMath::FRandRange(0.5f, 1.3f);

	OnFootstep.Broadcast(FootSide, Intensity);
}

void ULFBodycamRigComponent::PickMocapStride(float Speed2D, bool bCrouched)
{
	const TArray<LFMocap::FStride>& Lib = LFMocap::Get();
	if (Lib.Num() == 0)
	{
		MocapStride = INDEX_NONE;
		return;
	}
	const LFMocap::EGait Want = bCrouched ? LFMocap::EGait::Creep
		: (SprintBlend > 0.5f ? LFMocap::EGait::Run : LFMocap::EGait::Walk);
	const float Speed = FMath::Max(Speed2D, 20.f);

	// Score each stride by gait match and how close its recorded speed is; pick randomly among the best.
	TArray<float, TInlineAllocator<128>> Score;
	Score.SetNumUninitialized(Lib.Num());
	float Best = TNumericLimits<float>::Max();
	for (int32 i = 0; i < Lib.Num(); ++i)
	{
		Score[i] = FMath::Abs(FMath::Loge(Speed / Lib[i].Speed)) + (Lib[i].Gait == Want ? 0.f : 3.f);
		Best = FMath::Min(Best, Score[i]);
	}
	TArray<int32, TInlineAllocator<64>> Pool;
	for (int32 i = 0; i < Lib.Num(); ++i)
	{
		if (Score[i] <= Best + 0.25f && (i != MocapStride || Lib.Num() == 1))
		{
			Pool.Add(i);
		}
	}
	MocapStride = Pool.Num() > 0 ? Pool[FMath::RandHelper(Pool.Num())] : 0;
	MocapSpeedScale = FMath::Clamp(FMath::Sqrt(Speed / Lib[MocapStride].Speed), 0.6f, 1.3f);
}

void ULFBodycamRigComponent::SampleMocap(float StepPhase, FVector& OutPos, FVector& OutRot) const
{
	const TArray<LFMocap::FStride>& Lib = LFMocap::Get();
	if (!Lib.IsValidIndex(MocapStride))
	{
		OutPos = OutRot = FVector::ZeroVector;
		return;
	}
	const LFMocap::FStride& St = Lib[MocapStride];
	const float U = MocapHalf == 0 ? StepPhase * St.Split : St.Split + StepPhase * (1.f - St.Split);
	const float M = bMocapMirror ? -1.f : 1.f;
	OutPos = FVector(LFMocap::Sample(St.Ch[2], U), M * LFMocap::Sample(St.Ch[1], U), LFMocap::Sample(St.Ch[0], U));
	OutRot = FVector(LFMocap::Sample(St.Ch[3], U), M * LFMocap::Sample(St.Ch[4], U), M * LFMocap::Sample(St.Ch[5], U));
}

float ULFBodycamRigComponent::NearBlurPxAt(float DepthCm, float NearBlurPx, float AtCm, float FocusCm)
{
	// Thin lens focused at FocusCm: the blur circle grows as (FocusCm / depth - 1). Same as the lens material's pass.
	if (NearBlurPx <= 0.f || AtCm >= FocusCm)
	{
		return 0.f;
	}
	const float Ratio = FMath::Max(FocusCm / FMath::Max(DepthCm, 1.f) - 1.f, 0.f) / FMath::Max(FocusCm / AtCm - 1.f, 0.01f);
	return NearBlurPx * FMath::Min(Ratio, 2.f);
}

void ULFBodycamRigComponent::UpdateNearBlur(float SightAlpha)
{
	if (!Camera)
	{
		return;
	}
	const ULFBodycamSettings* S = GetSettings();
	// Done in the lens material after tonemapping (engine depth of field changes what the auto exposure meters: it
	// darkened night scenes by a third). The engine's own depth of field stays off (0 focal distance).
	FPostProcessSettings& PP = Camera->PostProcessSettings;
	PP.bOverride_DepthOfFieldFocalDistance = true;
	PP.DepthOfFieldFocalDistance = 0.f;
	if (LensMID)
	{
		LensMID->SetScalarParameterValue(TEXT("NearBlurPx"), S->NearBlurPx * (1.f - SightAlpha));
		LensMID->SetScalarParameterValue(TEXT("NearAtCm"), S->NearBlurAtCm);
		LensMID->SetScalarParameterValue(TEXT("FocusCm"), S->FocusDistanceCm);
	}
}

UTexture2D* ULFBodycamRigComponent::BuildMeterMask(float Weight) const
{
	const ULFBodycamSettings* S = GetSettings();
	// 16:9, small: the meter reads it bilinearly. Relative weights: the edges 1 / Weight, the centre 1.
	constexpr int32 W = 64, H = 36;
	UTexture2D* Tex = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
	if (!Tex)
	{
		return nullptr;
	}
	Tex->SRGB = false;
	Tex->Filter = TF_Bilinear;
	Tex->AddressX = Tex->AddressY = TA_Clamp;
	FTexture2DMipMap& Mip = Tex->GetPlatformData()->Mips[0];
	FColor* Px = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
	const float Sigma = FMath::Max(S->MeterCentreRadius, 0.03f);
	for (int32 y = 0; y < H; ++y)
	{
		for (int32 x = 0; x < W; ++x)
		{
			const float Dx = ((x + 0.5f) / W - 0.5f) * (16.f / 9.f);
			const float Dy = (y + 0.5f) / H - S->MeterCentreY;
			const float G = FMath::Exp(-(Dx * Dx + Dy * Dy) / (2.f * Sigma * Sigma));
			const float Wt = (1.f + (Weight - 1.f) * G) / Weight;
			const uint8 V = uint8(FMath::Clamp(FMath::RoundToInt(Wt * 255.f), 1, 255));
			Px[y * W + x] = FColor(V, V, V, 255);
		}
	}
	Mip.BulkData.Unlock();
	Tex->UpdateResource();
	return Tex;
}

void ULFBodycamRigComponent::ApplyMeterWindow(FPostProcessSettings& PP) const
{
	const ULFBodycamSettings* S = GetSettings();
	const float Lo = FMath::Lerp(S->MeterNearLowPercent, S->MeterLowPercent, MeterFarBlend);
	const float Hi = FMath::Lerp(S->MeterNearHighPercent, S->MeterHighPercent, MeterFarBlend);
	PP.bOverride_AutoExposureLowPercent = true;
	PP.AutoExposureLowPercent = Lo;
	PP.bOverride_AutoExposureHighPercent = true;
	PP.AutoExposureHighPercent = FMath::Max(Hi, Lo + 0.5f);
}

void ULFBodycamRigComponent::UpdateMeterMask()
{
	const ULFBodycamSettings* S = GetSettings();
	const FVector2f Shape(S->MeterCentreRadius, S->MeterCentreY);
	if (Shape != MeterMaskKey)
	{
		MeterMasks.Reset();   // the shape changed (live tuning): rebuild on demand
		MeterMaskKey = Shape;
	}
	const float Near = S->MeterNearCm, Far = FMath::Max(S->MeterFarCm, Near + 1.f);
	const float T = FMath::Clamp((MeterViewDistanceCm - Near) / (Far - Near), 0.f, 1.f);
	MeterFarBlend = T * T * (3.f - 2.f * T);
	const float Weight = FMath::Lerp(1.f, FMath::Max(S->MeterCentreWeight, 1.f), MeterFarBlend);
	const int32 Step = FMath::RoundToInt(Weight);   // a mask per whole weight step
	if (Step <= 1)
	{
		MeterMask = nullptr;
		return;
	}
	TObjectPtr<UTexture2D>& Slot = MeterMasks.FindOrAdd(Step);
	if (!Slot)
	{
		Slot = BuildMeterMask(float(Step));
	}
	MeterMask = Slot;
}

void ULFBodycamRigComponent::ApplyShotExposure(FPostProcessSettings& PP) const
{
	const ULFBodycamSettings* S = GetSettings();
	PP.AutoExposureBias = S->ExposureBias + ExposurePump;
	// Hold the exposure still right after a shot: the flash, and the smoke in front of the lens (bright, in the middle
	// of the centre-weighted meter), must not pull it down and leave the room slowly brightening again.
	const UWorld* W = GetWorld();
	const bool bHold = W && W->GetTimeSeconds() < ExposureHoldUntil;
	PP.AutoExposureSpeedUp = bHold ? 0.02f : S->AdaptBrightSpeed;
	PP.AutoExposureSpeedDown = bHold ? 0.02f : S->AdaptDarkSpeed;
}

void ULFBodycamRigComponent::ApplyPostProcess()
{
	if (!Camera)
	{
		return;
	}
	const ULFBodycamSettings* S = GetSettings();
	FPostProcessSettings& PP = Camera->PostProcessSettings;
	Camera->PostProcessBlendWeight = 1.f;

	PP.bOverride_AutoExposureMethod = true;
	PP.AutoExposureMethod = EAutoExposureMethod::AEM_Histogram;
	// Meter the illuminated surface even when it occupies a small fraction of the wide bodycam frame. The top of the
	// window decides whether a small bright subject (a white target in the weapon light) counts at all.
	ApplyMeterWindow(PP);
	// WDR: compress the highlights locally (a lit target stays readable without darkening the whole frame).
	PP.bOverride_LocalExposureHighlightContrastScale = true;
	PP.LocalExposureHighlightContrastScale = S->WdrHighlightContrast;
	PP.bOverride_LocalExposureShadowContrastScale = true;
	PP.LocalExposureShadowContrastScale = S->WdrShadowContrast;
	PP.bOverride_LocalExposureDetailStrength = true;
	PP.LocalExposureDetailStrength = S->WdrDetailStrength;
	UpdateMeterMask();
	PP.bOverride_AutoExposureMeterMask = MeterMask != nullptr;
	PP.AutoExposureMeterMask = MeterMask;
	PP.bOverride_AutoExposureSpeedUp = true;
	PP.bOverride_AutoExposureSpeedDown = true;
	PP.bOverride_AutoExposureBias = true;
	// Also here, not only in UpdateRig: in editor builds this runs after it every tick (live tuning), and used to
	// reset the per-shot exposure values (so the shot hold, and before it the shot dip, never took effect in PIE).
	ApplyShotExposure(PP);
	PP.bOverride_AutoExposureMinBrightness = true;
	PP.AutoExposureMinBrightness = S->MinEV100;
	PP.bOverride_AutoExposureMaxBrightness = true;
	PP.AutoExposureMaxBrightness = S->MaxEV100;

	PP.bOverride_LumenFinalGatherQuality = S->LumenFinalGatherQuality > 0.f;
	PP.LumenFinalGatherQuality = S->LumenFinalGatherQuality;
	PP.bOverride_LumenSceneDetail = S->LumenSceneDetail > 0.f;
	PP.LumenSceneDetail = S->LumenSceneDetail;
	PP.bOverride_LumenSceneLightingQuality = S->LumenSceneLightingQuality > 0.f;
	PP.LumenSceneLightingQuality = S->LumenSceneLightingQuality;

	PP.bOverride_BloomIntensity = true;
	PP.BloomIntensity = S->Bloom;
	PP.bOverride_LensFlareIntensity = true;
	PP.LensFlareIntensity = S->LensFlare;
	PP.bOverride_LensFlareThreshold = true;
	PP.LensFlareThreshold = S->LensFlareThreshold;
	PP.bOverride_BloomThreshold = true;
	PP.BloomThreshold = S->BloomThreshold;
	ApplyStreakCap(PP);

	UTexture2D* Kernel = S->bDirtyLensStreaks ? S->BloomKernel.LoadSynchronous() : nullptr;
	PP.bOverride_BloomMethod = true;
	PP.BloomMethod = Kernel ? EBloomMethod::BM_FFT : EBloomMethod::BM_SOG;
	if (Kernel)
	{
		PP.bOverride_BloomConvolutionTexture = true;
		PP.BloomConvolutionTexture = Kernel;
		PP.bOverride_BloomConvolutionSize = true;
		PP.BloomConvolutionSize = S->StreakSize;
		PP.bOverride_BloomConvolutionScatterDispersion = true;
		PP.BloomConvolutionScatterDispersion = S->StreakScatter;
	}

	PP.bOverride_VignetteIntensity = true;
	PP.VignetteIntensity = 0.f;
	PP.bOverride_SceneFringeIntensity = true;
	PP.SceneFringeIntensity = 0.f;
	PP.bOverride_FilmGrainIntensity = true;
	PP.FilmGrainIntensity = S->FilmGrain;
	UTexture* Dirt = S->LensDirtIntensity > 0.f ? S->LensDirtMask.LoadSynchronous() : nullptr;
	PP.bOverride_BloomDirtMask = Dirt != nullptr;
	PP.BloomDirtMask = Dirt;
	PP.bOverride_BloomDirtMaskIntensity = true;
	PP.BloomDirtMaskIntensity = Dirt ? S->LensDirtIntensity : 0.f;
	// Fixed-focus bodycam lens: only the near field is soft (UpdateNearBlur, every frame).
	UpdateNearBlur(0.f);

	PP.bOverride_MotionBlurAmount = true;
	PP.MotionBlurAmount = S->MotionBlur;
	PP.bOverride_MotionBlurMax = true;
	PP.MotionBlurMax = S->MotionBlurMax;

	PP.bOverride_ColorSaturation = true;
	PP.ColorSaturation = FVector4(1.f, 1.f, 1.f, S->Saturation);
	PP.bOverride_ColorContrast = true;
	PP.ColorContrast = FVector4(1.f, 1.f, 1.f, S->Contrast);
	PP.bOverride_WhiteTemp = true;
	PP.WhiteTemp = S->WhiteBalance;
	PP.bOverride_FilmToe = true;
	PP.FilmToe = S->FilmToe;
	PP.bOverride_FilmSlope = true;
	PP.FilmSlope = S->FilmSlope;
	PP.bOverride_FilmShoulder = true;
	PP.FilmShoulder = S->FilmShoulder;
	PP.bOverride_ColorGain = true;
	PP.ColorGain = FVector4(1.f - S->ColorGainCool, 1.f, 1.f + S->ColorGainCool, 1.f);

	if (!LensMID)
	{
		if (UMaterialInterface* Base = S->LensMaterial.LoadSynchronous())
		{
			LensMID = UMaterialInstanceDynamic::Create(Base, this);
			PP.WeightedBlendables.Array.Reset();
			PP.AddBlendable(LensMID, 1.f);
			FootageMID = nullptr;
			if (UMaterialInterface* Lamp = S->LampBoostMaterial.LoadSynchronous())
			{
				LampMID = UMaterialInstanceDynamic::Create(Lamp, this);
				PP.AddBlendable(LampMID, 1.f);
				ApplyStreakCap(PP);
			}
		}
	}
	if (LensMID)
	{
		LensMID->SetScalarParameterValue(TEXT("K1"), S->BarrelK1);
		LensMID->SetScalarParameterValue(TEXT("K2"), S->BarrelK2);
		LensMID->SetScalarParameterValue(TEXT("Chroma"), S->ChromaticAberration);
		LensMID->SetScalarParameterValue(TEXT("Vignette"), S->Vignette);
		LensMID->SetScalarParameterValue(TEXT("CornerMask"), S->CornerMaskStrength);
		LensMID->SetScalarParameterValue(TEXT("EdgeSoft"), S->EdgeSoftness);
		LensMID->SetScalarParameterValue(TEXT("Noise"), S->SensorNoise);
		LensMID->SetScalarParameterValue(TEXT("Sharpen"), S->Sharpen);
		LensMID->SetScalarParameterValue(TEXT("Compression"), S->Compression);
		LensMID->SetScalarParameterValue(TEXT("HighlightClip"), S->HighlightClip);
	}
	if (!FootageMID && S->bFootageLook)
	{
		if (UMaterialInterface* Base = S->FootageMaterial.LoadSynchronous())
		{
			FootageMID = UMaterialInstanceDynamic::Create(Base, this);
			PP.AddBlendable(FootageMID, 1.f);
		}
	}
	if (FootageMID)
	{
		// Turn the pass off without rebuilding the blendables list.
		for (FWeightedBlendable& B : PP.WeightedBlendables.Array)
		{
			if (B.Object == FootageMID)
			{
				B.Weight = S->bFootageLook ? 1.f : 0.f;
			}
		}
		FootageMID->SetScalarParameterValue(TEXT("Soft720"), S->bSoft720 ? 1.f : 0.f);
		FootageMID->SetScalarParameterValue(TEXT("Smear"), S->CompressionSmear);
		FootageMID->SetScalarParameterValue(TEXT("Blocking"), S->Blocking);
		FootageMID->SetScalarParameterValue(TEXT("MotionStarve"), S->MotionStarve);
		FootageMID->SetScalarParameterValue(TEXT("Chroma420"), S->bChroma420 ? 1.f : 0.f);
		FootageMID->SetScalarParameterValue(TEXT("NoiseShadow"), S->NoiseShadowCodes);
		FootageMID->SetScalarParameterValue(TEXT("NoiseMid"), S->NoiseMidCodes);
		FootageMID->SetScalarParameterValue(TEXT("ChromaNoise"), S->ChromaNoise);
		FootageMID->SetScalarParameterValue(TEXT("NoiseGainScale"), S->NoiseGainScale);
		FootageMID->SetScalarParameterValue(TEXT("BlackFloor"), S->BlackFloorCodes);
		FootageMID->SetScalarParameterValue(TEXT("ShadowLift"), S->ShadowLift);
		FootageMID->SetScalarParameterValue(TEXT("Knee"), S->HighlightKnee);
		FootageMID->SetScalarParameterValue(TEXT("Desaturate"), S->Desaturate);
		FootageMID->SetScalarParameterValue(TEXT("NightTint"), S->NightShadowTint);
		FootageMID->SetScalarParameterValue(TEXT("NightNoise"), S->NightNoiseBoost);
	}
}
