#include "Bodycam/LFBodycamRigComponent.h"

#include "Bodycam/LFBodycamCharacter.h"
#include "Bodycam/LFBodycamSettings.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Engine/Texture2D.h"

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

void ULFBodycamRigComponent::AddLandingImpact(float FallSpeed)
{
	const ULFBodycamSettings* S = GetSettings();
	LookSpring.Velocity.X -= (FallSpeed / 100.f) * S->LandingKick * 30.f;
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
	float LeanTarget = 0.f;
	if (Char)
	{
		Speed2D = Char->GetVelocity().Size2D();
		bGrounded = Char->GetCharacterMovement() && Char->GetCharacterMovement()->IsMovingOnGround();
		bSprinting = Char->IsSprinting();
		LeanTarget = Char->GetLeanAxis();
	}
	const float SpeedRatio = Speed2D / FMath::Max(S->WalkSpeed, 1.f);
	const float TargetBobWeight = bGrounded ? FMath::Clamp(SpeedRatio, 0.f, 2.f) * (bSprinting ? S->SprintBobScale / 2.f + 0.5f : 1.f) : 0.f;
	BobWeight = FMath::FInterpTo(BobWeight, TargetBobWeight, DeltaTime, 8.f);
	SprintBlend = FMath::FInterpTo(SprintBlend, (bSprinting && bGrounded) ? FMath::Clamp((Speed2D - S->WalkSpeed) / FMath::Max(S->SprintSpeed - S->WalkSpeed, 1.f), 0.f, 1.f) : 0.f, DeltaTime, 6.f);
	const float StepRateNow = FMath::Lerp(S->StepRate * FMath::Clamp(SpeedRatio, 0.6f, 1.2f), S->SprintStepRate, SprintBlend);
	StepPhase += DeltaTime * StepRateNow * PI;
	StepPhase = FMath::Fmod(StepPhase, 2.f * PI * 64.f);

	const float BobZ = -FMath::Abs(FMath::Sin(StepPhase)) * S->BobVerticalCm * BobWeight;
	const float BobY = FMath::Sin(StepPhase * 0.5f) * S->BobLateralCm * BobWeight;
	const float BobRoll = FMath::Sin(StepPhase * 0.5f) * FMath::Lerp(S->BobRollDegrees * BobWeight, S->SprintRollDegrees, SprintBlend);
	const float BobPitch = FMath::Cos(StepPhase) * FMath::Lerp(S->BobPitchDegrees * BobWeight, S->SprintPitchDegrees, SprintBlend);

	const float T = TimeAccum * S->IdleBreathSpeed;
	const float BreathPitch = FMath::PerlinNoise1D(T * 1.7f) * S->IdleBreathDegrees + FMath::Sin(T * 2.f * PI) * S->IdleBreathDegrees * 0.5f;
	const float BreathYaw = FMath::PerlinNoise1D(T * 1.3f + 37.f) * S->IdleBreathDegrees;

	CurrentLean = FMath::FInterpTo(CurrentLean, LeanTarget, DeltaTime, S->LeanSpeed);
	CrouchOffsetZ = FMath::FInterpTo(CrouchOffsetZ, 0.f, DeltaTime, S->CrouchBlendSpeed);

	FVector Loc = S->MountOffset;
	Loc.Y += CurrentLean * S->LeanDistanceCm + BobY;
	Loc.Z += BobZ + CrouchOffsetZ - FMath::Abs(CurrentLean) * 4.f;

	const float BodyPitch = AimPitch * S->PitchFollow;
	Loc = FRotator(BodyPitch * 0.35f, 0.f, 0.f).RotateVector(Loc);

	FRotator Rot;
	Rot.Pitch = BodyPitch + S->MountPitchBias + LookSpring.Offset.X + RecoilSpring.Offset.X + BobPitch + BreathPitch;
	Rot.Yaw = LookSpring.Offset.Y + RecoilSpring.Offset.Y + BreathYaw;
	Rot.Roll = CurrentLean * S->LeanRollDegrees + BobRoll + TurnRoll;

	SetRelativeLocationAndRotation(Loc, Rot);

	if (Camera)
	{
		Camera->SetFieldOfView(S->FieldOfView);
	}

	// Rifle follows aim without the camera springs, so the camera sways around it.
	if (Char)
	{
		if (USceneComponent* WeaponMount = Char->GetWeaponMount())
		{
			FVector WLoc = S->MountOffset;
			WLoc.Y += CurrentLean * S->LeanDistanceCm;
			WLoc.Z += CrouchOffsetZ;
			WLoc = FRotator(BodyPitch * 0.35f, 0.f, 0.f).RotateVector(WLoc);
			const FRotator WRot(AimPitch + RecoilSpring.Offset.X * 1.4f, RecoilSpring.Offset.Y, CurrentLean * S->LeanRollDegrees * 0.6f);
			WeaponMount->SetRelativeLocationAndRotation(WLoc, WRot);
		}
	}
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
	PP.bOverride_AutoExposureSpeedUp = true;
	PP.AutoExposureSpeedUp = S->AdaptBrightSpeed;
	PP.bOverride_AutoExposureSpeedDown = true;
	PP.AutoExposureSpeedDown = S->AdaptDarkSpeed;
	PP.bOverride_AutoExposureBias = true;
	PP.AutoExposureBias = S->ExposureBias;
	PP.bOverride_AutoExposureMinBrightness = true;
	PP.AutoExposureMinBrightness = S->MinEV100;
	PP.bOverride_AutoExposureMaxBrightness = true;
	PP.AutoExposureMaxBrightness = S->MaxEV100;

	PP.bOverride_BloomIntensity = true;
	PP.BloomIntensity = S->Bloom;
	PP.bOverride_LensFlareIntensity = true;
	PP.LensFlareIntensity = S->LensFlare;
	PP.bOverride_BloomThreshold = true;
	PP.BloomThreshold = S->BloomThreshold;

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
	PP.FilmGrainIntensity = 0.f;
	// Fixed-focus bodycam lens: no depth of field (0 focal distance disables DOF).
	PP.bOverride_DepthOfFieldFocalDistance = true;
	PP.DepthOfFieldFocalDistance = 0.f;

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

	if (!LensMID)
	{
		if (UMaterialInterface* Base = S->LensMaterial.LoadSynchronous())
		{
			LensMID = UMaterialInstanceDynamic::Create(Base, this);
			PP.WeightedBlendables.Array.Reset();
			PP.AddBlendable(LensMID, 1.f);
		}
	}
	if (LensMID)
	{
		LensMID->SetScalarParameterValue(TEXT("K1"), S->BarrelK1);
		LensMID->SetScalarParameterValue(TEXT("K2"), S->BarrelK2);
		LensMID->SetScalarParameterValue(TEXT("Chroma"), S->ChromaticAberration);
		LensMID->SetScalarParameterValue(TEXT("Vignette"), S->Vignette);
		LensMID->SetScalarParameterValue(TEXT("EdgeSoft"), S->EdgeSoftness);
		LensMID->SetScalarParameterValue(TEXT("Noise"), S->SensorNoise);
		LensMID->SetScalarParameterValue(TEXT("Sharpen"), S->Sharpen);
		LensMID->SetScalarParameterValue(TEXT("Compression"), S->Compression);
		LensMID->SetScalarParameterValue(TEXT("HighlightClip"), S->HighlightClip);
	}
}
