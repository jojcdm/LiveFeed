#include "Bodycam/LFBodycamCharacter.h"

#include "Bodycam/LFBodyMeshComponent.h"
#include "Bodycam/LFBodycamRigComponent.h"
#include "Bodycam/LFBodycamSettings.h"
#include "Weapon/LFMuzzleFlashComponent.h"
#include "Weapon/LFWeaponDynamicsComponent.h"
#include "Weapon/LFWeaponProfile.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "DrawDebugHelpers.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

ALFBodycamCharacter::ALFBodycamCharacter(const FObjectInitializer& Initializer)
	: Super(Initializer.SetDefaultSubobjectClass<ULFBodyMeshComponent>(ACharacter::MeshComponentName))
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(38.f, 92.f);

	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->GetNavAgentPropertiesRef().bCanCrouch = true;
	Move->bCanWalkOffLedgesWhenCrouching = true;
	Move->MaxWalkSpeed = 150.f;
	Move->MaxWalkSpeedCrouched = 100.f;
	Move->SetCrouchedHalfHeight(60.f);
	Move->BrakingDecelerationWalking = 900.f;
	Move->GroundFriction = 6.f;
	Move->MaxAcceleration = 1100.f;
	Move->JumpZVelocity = 380.f;
	Move->AirControl = 0.15f;
	Move->bOrientRotationToMovement = false;

	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -92.f), FRotator(0.f, -90.f, 0.f));
	GetMesh()->SetOwnerNoSee(false);
	GetMesh()->bCastHiddenShadow = true;
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	BodycamRig = CreateDefaultSubobject<ULFBodycamRigComponent>(TEXT("BodycamRig"));
	BodycamRig->SetupAttachment(GetCapsuleComponent());

	BodycamCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("BodycamCamera"));
	BodycamCamera->SetupAttachment(BodycamRig);
	BodycamCamera->bUsePawnControlRotation = false;
	BodycamCamera->SetConstraintAspectRatio(false);
	BodycamCamera->SetFieldOfView(104.f);
	BodycamRig->SetCamera(BodycamCamera);

	WeaponMount = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponMount"));
	WeaponMount->SetupAttachment(GetCapsuleComponent());

	RifleMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("RifleMesh"));
	RifleMesh->SetupAttachment(WeaponMount);
	RifleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RifleMesh->CastShadow = true;

	Flashlight = CreateDefaultSubobject<USpotLightComponent>(TEXT("Flashlight"));
	Flashlight->SetupAttachment(WeaponMount);
	Flashlight->SetIntensityUnits(ELightUnits::Candelas);
	Flashlight->SetCastShadows(true);
	Flashlight->bUseTemperature = true;
	Flashlight->bUseInverseSquaredFalloff = true;

	FlashlightSpill = CreateDefaultSubobject<USpotLightComponent>(TEXT("FlashlightSpill"));
	FlashlightSpill->SetupAttachment(WeaponMount);
	FlashlightSpill->SetIntensityUnits(ELightUnits::Candelas);
	FlashlightSpill->SetCastShadows(true);
	FlashlightSpill->bUseTemperature = true;
	FlashlightSpill->bUseInverseSquaredFalloff = true;

	WeaponDynamics = CreateDefaultSubobject<ULFWeaponDynamicsComponent>(TEXT("WeaponDynamics"));

	MuzzleFlash = CreateDefaultSubobject<ULFMuzzleFlashComponent>(TEXT("MuzzleFlash"));
	MuzzleFlash->SetupAttachment(RifleMesh);

	SettingsAsset = TSoftObjectPtr<ULFBodycamSettings>(FSoftObjectPath(TEXT("/Game/LiveFeed/Bodycam/DA_Bodycam.DA_Bodycam")));
}

const ULFBodycamSettings* ALFBodycamCharacter::GetBodycamSettings() const
{
	return LoadedSettings ? LoadedSettings.Get() : GetDefault<ULFBodycamSettings>();
}

void ALFBodycamCharacter::BeginPlay()
{
	LoadedSettings = SettingsAsset.LoadSynchronous();
	if (!LoadedSettings)
	{
		UE_LOG(LogTemp, Warning, TEXT("LIVE FEED: DA_Bodycam not found, using built-in defaults. Run Scripts/create_bodycam_assets.py."));
	}
	BodycamRig->SetSettings(LoadedSettings);

	const ULFBodycamSettings* S = GetBodycamSettings();
	if (USkeletalMesh* Body = S->BodyMesh.LoadSynchronous())
	{
		GetMesh()->SetSkeletalMesh(Body);
	}
	if (USkeletalMesh* Rifle = S->RifleMesh.LoadSynchronous())
	{
		RifleMesh->SetSkeletalMesh(Rifle);
		if (GetMesh()->DoesSocketExist(S->RifleGripSocket))
		{
			if (UClass* ArmedClass = S->RifleBodyAnimClass.LoadSynchronous())
			{
				bAnimatedGrip = WeaponMount->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, S->RifleGripSocket);
				if (bAnimatedGrip)
				{
					GetMesh()->SetAnimInstanceClass(ArmedClass);
				}
			}
		}
	}
	if (!bAnimatedGrip)
	{
		GetMesh()->SetAnimInstanceClass(S->BodyAnimClass.LoadSynchronous());
	}
	if (HasAuthority())
	{
		bFlashlightOn = S->bFlashlightStartsOn;
	}
	ApplyFlashlightSettings();
	AttachMuzzleFlash();

	if (ULFWeaponProfile* Profile = WeaponProfile.LoadSynchronous())
	{
		WeaponDynamics->SetProfile(Profile);
	}
	else
	{
		WeaponDynamics->SetProfile(NewObject<ULFWeaponProfile>(this, TEXT("DefaultWeaponProfile")));
	}
	WeaponDynamics->SetSeed(int32(FPlatformTime::Cycles() & 0x7fffffff));
	WeaponDynamics->OnShot.AddUObject(this, &ALFBodycamCharacter::HandleShot);

	Super::BeginPlay();
	UpdateMovementSpeed();
}

void ALFBodycamCharacter::AttachMuzzleFlash()
{
	if (RifleMesh->GetSkinnedAsset() && RifleMesh->DoesSocketExist(TEXT("Muzzle")))
	{
		MuzzleFlash->AttachToComponent(RifleMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("Muzzle"));
	}
	// Flash points along the bore (rifle mesh +Y), whatever the socket's own orientation.
	const FVector Barrel = RifleMesh->GetComponentTransform().TransformVectorNoScale(FVector(0.f, 1.f, 0.f));
	MuzzleFlash->SetWorldRotation(Barrel.Rotation());
	if (!RifleMesh->DoesSocketExist(TEXT("Muzzle")))
	{
		MuzzleFlash->SetRelativeLocation(FVector(0.f, 50.f, 0.f));
	}
}

void ALFBodycamCharacter::GetMuzzle(FVector& OutOrigin, FVector& OutDirection) const
{
	const FTransform& Rifle = RifleMesh->GetComponentTransform();
	OutDirection = Rifle.TransformVectorNoScale(FVector(0.f, 1.f, 0.f)).GetSafeNormal();
	OutOrigin = RifleMesh->GetSkinnedAsset() && RifleMesh->DoesSocketExist(TEXT("Muzzle"))
		? RifleMesh->GetSocketLocation(TEXT("Muzzle"))
		: Rifle.GetLocation() + OutDirection * 50.f;
}

void ALFBodycamCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ALFBodycamCharacter, bIsSprinting, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ALFBodycamCharacter, LeanAxis, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ALFBodycamCharacter, bFlashlightOn, COND_SkipOwner);
}

void ALFBodycamCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const ULFBodycamSettings* Settings = GetBodycamSettings();
	const bool bChestMount = Settings->MountMode == ELFBodycamMountMode::ChestBone
		&& GetMesh()->GetAnimInstance() && GetMesh()->GetBoneIndex(Settings->ChestBone) != INDEX_NONE;
	GetMesh()->SetVisibility(bAnimatedGrip || bChestMount || Settings->bShowBody);
	const FName Head(TEXT("head"));
	const bool bHideHead = (bChestMount || bAnimatedGrip) && IsLocallyControlled() && GetNetMode() != NM_DedicatedServer;
	if (GetMesh()->IsBoneHiddenByName(Head) != bHideHead)
	{
		if (bHideHead)
		{
			GetMesh()->HideBoneByName(Head, PBO_None);
		}
		else
		{
			GetMesh()->UnHideBoneByName(Head);
		}
	}

	if (IsLocallyControlled())
	{
		// Ramp key input for a weightier start/stop, then move relative to where we're aiming.
		SmoothedMove = FMath::Vector2DInterpTo(SmoothedMove, LastMoveInput, DeltaSeconds, GetBodycamSettings()->MoveInputRamp);
		if (Controller && !SmoothedMove.IsNearlyZero(0.01f))
		{
			const FRotator YawRot(0.f, Controller->GetControlRotation().Yaw, 0.f);
			AddMovementInput(FRotationMatrix(YawRot).GetUnitAxis(EAxis::X), SmoothedMove.Y);
			AddMovementInput(FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y), SmoothedMove.X);
		}

		// Sprint only when mostly moving forward.
		const bool bCanSprint = bWantsSprint && LastMoveInput.Y > 0.5f && LastMoveInput.Y >= FMath::Abs(LastMoveInput.X) && !bIsCrouched
			&& GetCharacterMovement()->IsMovingOnGround();
		if (bCanSprint != bIsSprinting)
		{
			SetSprinting(bCanSprint);
		}

		const float NewLean = bIsSprinting ? 0.f : (LeanRightHeld - LeanLeftHeld);
		if (!FMath::IsNearlyEqual(NewLean, LeanAxis))
		{
			SetLean(NewLean);
		}

		if (bFireHeld)
		{
			FireOnce();
		}
	}

	// Hold sway + recoil (simulated in WeaponDynamics' own tick) drive the rifle and the chest camera.
	WeaponDynamics->SetHoldState(GetVelocity().Size2D(), bIsCrouched, bIsSprinting);
	BodycamRig->SetWeaponDynamics(WeaponDynamics->GetAimDeviation(), -WeaponDynamics->GetWeaponOffset().GetLocation().X,
		WeaponDynamics->GetCameraKick(), WeaponDynamics->GetCameraKickBackCm());
	float BandTop, BandBottom, BandStrength;
	MuzzleFlash->GetBand(BandTop, BandBottom, BandStrength);
	BodycamRig->SetFlashBand(BandTop, BandBottom, BandStrength);

#if WITH_EDITOR
	UpdateMovementSpeed();
	ApplyFlashlightSettings();
#endif
}

void ALFBodycamCharacter::UpdateMovementSpeed()
{
	const ULFBodycamSettings* S = GetBodycamSettings();
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = bIsSprinting ? S->SprintSpeed : S->WalkSpeed;
	Move->MaxWalkSpeedCrouched = S->CrouchSpeed;
}

void ALFBodycamCharacter::SetSprinting(bool bNew)
{
	bIsSprinting = bNew;
	UpdateMovementSpeed();
	if (!HasAuthority())
	{
		ServerSetSprinting(bNew);
	}
}

void ALFBodycamCharacter::ServerSetSprinting_Implementation(bool bNewSprinting)
{
	bIsSprinting = bNewSprinting && !bIsCrouched;
	UpdateMovementSpeed();
}

void ALFBodycamCharacter::OnRep_IsSprinting()
{
	UpdateMovementSpeed();
}

void ALFBodycamCharacter::SetLean(float NewLean)
{
	LeanAxis = FMath::Clamp(NewLean, -1.f, 1.f);
	if (!HasAuthority())
	{
		ServerSetLean(LeanAxis);
	}
}

void ALFBodycamCharacter::ServerSetLean_Implementation(float NewLean)
{
	LeanAxis = FMath::Clamp(NewLean, -1.f, 1.f);
}

void ALFBodycamCharacter::ApplyFlashlightSettings()
{
	const ULFBodycamSettings* S = GetBodycamSettings();

	// Rifle: mesh alignment first, then the low-ready tilt in camera/mount space, then position.
	const FTransform Align(S->RifleOffset.GetRotation());
	const FTransform LowReady(FRotator(S->LowReadyPitch, S->LowReadyYaw, 0.f), S->RifleOffset.GetLocation());
	RifleMesh->SetRelativeTransform(bAnimatedGrip ? FTransform::Identity : Align * LowReady);


	// Weapon light: just in front of the muzzle (never behind rifle geometry), following the weapon mount,
	// which already lags the camera a little, so the beam drifts in frame like a real bodycam.
	const FRotator BeamRot(S->FlashlightPitch, bAnimatedGrip ? 90.f : S->LowReadyYaw * 0.5f, 0.f);
	FVector MuzzleLoc = bAnimatedGrip ? FVector(0.f, 50.f, 0.f) : S->RifleOffset.GetLocation() + FVector(50.f, 0.f, -10.f);
	if (RifleMesh->GetSkinnedAsset() && RifleMesh->DoesSocketExist(TEXT("Muzzle")))
	{
		const FTransform SocketInMesh = RifleMesh->GetSocketTransform(TEXT("Muzzle"), RTS_Component);
		MuzzleLoc = RifleMesh->GetRelativeTransform().TransformPosition(SocketInMesh.GetLocation());
	}
	const FVector LightLoc = MuzzleLoc + BeamRot.RotateVector(S->FlashlightMuzzleOffset);

	// The renderer squares the cosine ramp between the inner and outer cones.
	// Integrating that ramp keeps the total flux consistent when tuning the rim.
	const float Inner = FMath::Clamp(S->FlashlightInnerCone, 0.f, 86.f);
	const float Outer = FMath::Clamp(S->FlashlightOuterCone, Inner + 0.5f, 87.f);
	const float Spill = FMath::Clamp(S->FlashlightSpillCone, Outer + 1.f, 89.f);
	const float SpillInner = FMath::Clamp(Spill - S->FlashlightSpillEdgeDegrees, 0.f, Spill - 0.5f);
	const auto EffectiveSolidAngle = [](float InnerDegrees, float OuterDegrees)
	{
		const float InnerCos = FMath::Cos(FMath::DegreesToRadians(InnerDegrees));
		const float OuterCos = FMath::Cos(FMath::DegreesToRadians(OuterDegrees));
		return 2.f * PI * (1.f - InnerCos + (InnerCos - OuterCos) / 3.f);
	};
	const float MainCd = S->FlashlightLumens * (1.f - S->FlashlightSpillFraction) / EffectiveSolidAngle(Inner, Outer);
	const float SpillCd = S->FlashlightLumens * S->FlashlightSpillFraction / EffectiveSolidAngle(SpillInner, Spill);

	for (USpotLightComponent* L : { Flashlight.Get(), FlashlightSpill.Get() })
	{
		L->SetRelativeLocationAndRotation(LightLoc, BeamRot);
		L->SetTemperature(S->FlashlightTemperature);
		L->SetAttenuationRadius(S->FlashlightRange);
		L->SetSourceRadius(S->FlashlightSourceRadius);
		L->SetSoftSourceRadius(S->FlashlightSoftSourceRadius);
		L->SetVolumetricScatteringIntensity(S->FlashlightVolumetric);
	}
	Flashlight->SetIntensity(MainCd);
	Flashlight->SetInnerConeAngle(Inner);
	Flashlight->SetOuterConeAngle(Outer);
	FlashlightSpill->SetIntensity(SpillCd);
	FlashlightSpill->SetInnerConeAngle(SpillInner);
	FlashlightSpill->SetOuterConeAngle(Spill);
	SetFlashlightVisible(bFlashlightOn);
}

void ALFBodycamCharacter::SetFlashlightVisible(bool bOn)
{
	Flashlight->SetVisibility(bOn);
	FlashlightSpill->SetVisibility(bOn);
}

void ALFBodycamCharacter::OnRep_FlashlightOn()
{
	SetFlashlightVisible(bFlashlightOn);
}

void ALFBodycamCharacter::ServerSetFlashlight_Implementation(bool bOn)
{
	bFlashlightOn = bOn;
	SetFlashlightVisible(bFlashlightOn);
}

void ALFBodycamCharacter::Input_Flashlight()
{
	bFlashlightOn = !bFlashlightOn;
	SetFlashlightVisible(bFlashlightOn);
	if (!HasAuthority())
	{
		ServerSetFlashlight(bFlashlightOn);
	}
}

void ALFBodycamCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	BodycamRig->AddLandingImpact(FMath::Abs(GetCharacterMovement()->Velocity.Z));
}

void ALFBodycamCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	BodycamRig->AddCrouchOffset(ScaledHalfHeightAdjust);
}

void ALFBodycamCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	BodycamRig->AddCrouchOffset(-ScaledHalfHeightAdjust);
}

void ALFBodycamCharacter::FireOnce()
{
	// Semi-auto: the trigger has to be released before the next shot (the profile's cyclic rate gates full-auto).
	if (WeaponDynamics->GetProfile().bSemiAuto && !bTriggerReset)
	{
		return;
	}
	if (WeaponDynamics->TryFire())
	{
		bTriggerReset = false;
	}
}

void ALFBodycamCharacter::HandleShot(const FLFShotInfo& Shot)
{
	// The bullet leaves the real muzzle along the real barrel, which already carries sway and earlier recoil.
	FVector Origin, Direction;
	GetMuzzle(Origin, Direction);
	PlayShotFX(Shot);
	ServerFire(Origin, Direction);
}

void ALFBodycamCharacter::PlayShotFX(const FLFShotInfo& Shot)
{
	MuzzleFlash->Flash(Shot);
	if (IsLocallyControlled())
	{
		BodycamRig->AddExposurePump(-0.6f);
	}
}

void ALFBodycamCharacter::ServerFire_Implementation(FVector_NetQuantize Origin, FVector_NetQuantizeNormal Direction)
{
	// Server-authoritative: the shot must start at this character's muzzle, point roughly where it is looking,
	// and respect the weapon's cyclic rate. Then the server traces from the barrel.
	const UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	const ULFWeaponProfile& Profile = WeaponDynamics->GetProfile();
	if (Now + 0.02 < ServerNextShotTime)
	{
		return;
	}
	ServerNextShotTime = Now + 60.0 / FMath::Max(Profile.CyclicRateRPM, 1.f);

	FVector ServerMuzzle, ServerBarrel;
	GetMuzzle(ServerMuzzle, ServerBarrel);
	const FVector Dir = FVector(Direction).GetSafeNormal();
	const FVector Look = GetControlRotation().Vector();
	if (FVector::DistSquared(FVector(Origin), ServerMuzzle) > FMath::Square(75.f) || Dir.IsNearlyZero()
		|| FVector::DotProduct(Dir, Look) < FMath::Cos(FMath::DegreesToRadians(35.f)))
	{
		UE_LOG(LogTemp, Warning, TEXT("LIVE FEED: rejected shot (origin %.0f cm from muzzle, %.1f deg from view)"),
			FVector::Dist(FVector(Origin), ServerMuzzle), FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Dir, Look), -1.f, 1.f))));
		return;
	}

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(LFFire), true, this);
	const FVector Start = FVector(Origin);
	const FVector End = Start + Dir * 50000.f;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params);
	if (bHit)
	{
		UGameplayStatics::ApplyPointDamage(Hit.GetActor(), 35.f, Dir, Hit, GetController(), this, nullptr);
		if (UPrimitiveComponent* Comp = Hit.GetComponent())
		{
			if (Comp->IsSimulatingPhysics())
			{
				// Bullet momentum (kg*m/s) -> UE impulse (kg*cm/s).
				const float Momentum = Profile.BulletMassGrams * 0.001f * Profile.MuzzleVelocityMps * 100.f;
				Comp->AddImpulseAtLocation(Dir * Momentum, Hit.ImpactPoint);
			}
		}
	}
	MulticastFireFX(bHit ? FVector(Hit.ImpactPoint) : End, bHit);
}

void ALFBodycamCharacter::MulticastFireFX_Implementation(FVector_NetQuantize Impact, bool bHit)
{
	if (!IsLocallyControlled())
	{
		// Other players see this rifle's flash (the shooter already played it when the shot broke).
		const ULFWeaponProfile& P = WeaponDynamics->GetProfile();
		FLFShotInfo Shot;
		Shot.FlashDurationMs = P.FlashDurationMs;
		Shot.FlashPeakLumens = P.FlashPeakLumens;
		Shot.FlashColorTempK = P.FlashColorTempK;
		Shot.FlashSizeCm = P.FlashSizeCm;
		Shot.bSecondaryFlash = FMath::FRand() < P.SecondaryFlashChance;
		Shot.SecondaryFlashScale = P.SecondaryFlashScale;
		PlayShotFX(Shot);
	}
#if ENABLE_DRAW_DEBUG
	if (bHit)
	{
		DrawDebugPoint(GetWorld(), Impact, 6.f, FColor(255, 200, 120), false, 2.f);
	}
#endif
}

static UInputAction* MakeAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type)
{
	UInputAction* Action = NewObject<UInputAction>(Outer, Name);
	Action->ValueType = Type;
	return Action;
}

void ALFBodycamCharacter::BuildInput()
{
	if (MappingContext)
	{
		return;
	}

	MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Bodycam"));
	MoveAction = MakeAction(this, TEXT("IA_Move"), EInputActionValueType::Axis2D);
	LookAction = MakeAction(this, TEXT("IA_Look"), EInputActionValueType::Axis2D);
	JumpAction = MakeAction(this, TEXT("IA_Jump"), EInputActionValueType::Boolean);
	SprintAction = MakeAction(this, TEXT("IA_Sprint"), EInputActionValueType::Boolean);
	CrouchAction = MakeAction(this, TEXT("IA_Crouch"), EInputActionValueType::Boolean);
	LeanLeftAction = MakeAction(this, TEXT("IA_LeanLeft"), EInputActionValueType::Boolean);
	LeanRightAction = MakeAction(this, TEXT("IA_LeanRight"), EInputActionValueType::Boolean);
	FireAction = MakeAction(this, TEXT("IA_Fire"), EInputActionValueType::Boolean);
	FlashlightAction = MakeAction(this, TEXT("IA_Flashlight"), EInputActionValueType::Boolean);

	auto Swizzle = [this]() { return NewObject<UInputModifierSwizzleAxis>(MappingContext); };
	auto Negate = [this](bool bX, bool bY)
	{
		UInputModifierNegate* N = NewObject<UInputModifierNegate>(MappingContext);
		N->bX = bX; N->bY = bY; N->bZ = false;
		return N;
	};

	MappingContext->MapKey(MoveAction, EKeys::W).Modifiers.Add(Swizzle());
	{
		FEnhancedActionKeyMapping& S = MappingContext->MapKey(MoveAction, EKeys::S);
		S.Modifiers.Add(Swizzle());
		S.Modifiers.Add(Negate(true, true));
	}
	MappingContext->MapKey(MoveAction, EKeys::A).Modifiers.Add(Negate(true, true));
	MappingContext->MapKey(MoveAction, EKeys::D);
	MappingContext->MapKey(MoveAction, EKeys::Gamepad_Left2D);

	// Raw axes: X+ = right, Y+ = up. Input_Look applies them directly (no legacy input scales).
	MappingContext->MapKey(LookAction, EKeys::Mouse2D);
	MappingContext->MapKey(LookAction, EKeys::Gamepad_Right2D);

	MappingContext->MapKey(JumpAction, EKeys::SpaceBar);
	MappingContext->MapKey(JumpAction, EKeys::Gamepad_FaceButton_Bottom);
	MappingContext->MapKey(SprintAction, EKeys::LeftShift);
	MappingContext->MapKey(SprintAction, EKeys::Gamepad_LeftThumbstick);
	MappingContext->MapKey(CrouchAction, EKeys::C);
	MappingContext->MapKey(CrouchAction, EKeys::LeftControl);
	MappingContext->MapKey(CrouchAction, EKeys::Gamepad_FaceButton_Right);
	MappingContext->MapKey(LeanLeftAction, EKeys::Q);
	MappingContext->MapKey(LeanRightAction, EKeys::E);
	MappingContext->MapKey(FireAction, EKeys::LeftMouseButton);
	MappingContext->MapKey(FireAction, EKeys::Gamepad_RightTrigger);
	MappingContext->MapKey(FlashlightAction, EKeys::F);
	MappingContext->MapKey(FlashlightAction, EKeys::Gamepad_DPad_Up);
}

void ALFBodycamCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	BuildInput();

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		// Start level with the horizon, and keep the camera manager's pitch limits in step with ours.
		const float MaxPitch = GetBodycamSettings()->MaxLookPitch;
		PC->SetControlRotation(FRotator(0.f, PC->GetControlRotation().Yaw, 0.f));
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->ViewPitchMin = -MaxPitch;
			PC->PlayerCameraManager->ViewPitchMax = MaxPitch;
		}

		if (ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Sub = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				Sub->RemoveMappingContext(MappingContext);
				Sub->AddMappingContext(MappingContext, 1);
			}
		}
	}
}

void ALFBodycamCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	BuildInput();

	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EIC)
	{
		UE_LOG(LogTemp, Error, TEXT("LIVE FEED: input component is not Enhanced Input."));
		return;
	}

	EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ALFBodycamCharacter::Input_Move);
	EIC->BindAction(MoveAction, ETriggerEvent::Completed, this, &ALFBodycamCharacter::Input_Move);
	EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &ALFBodycamCharacter::Input_Look);
	EIC->BindAction(JumpAction, ETriggerEvent::Started, this, &ALFBodycamCharacter::Input_JumpStart);
	EIC->BindAction(JumpAction, ETriggerEvent::Completed, this, &ALFBodycamCharacter::Input_JumpStop);
	EIC->BindAction(SprintAction, ETriggerEvent::Started, this, &ALFBodycamCharacter::Input_SprintStart);
	EIC->BindAction(SprintAction, ETriggerEvent::Completed, this, &ALFBodycamCharacter::Input_SprintStop);
	EIC->BindAction(CrouchAction, ETriggerEvent::Started, this, &ALFBodycamCharacter::Input_Crouch);
	EIC->BindAction(LeanLeftAction, ETriggerEvent::Started, this, &ALFBodycamCharacter::Input_LeanLeft);
	EIC->BindAction(LeanLeftAction, ETriggerEvent::Completed, this, &ALFBodycamCharacter::Input_LeanLeft);
	EIC->BindAction(LeanRightAction, ETriggerEvent::Started, this, &ALFBodycamCharacter::Input_LeanRight);
	EIC->BindAction(LeanRightAction, ETriggerEvent::Completed, this, &ALFBodycamCharacter::Input_LeanRight);
	EIC->BindAction(FireAction, ETriggerEvent::Started, this, &ALFBodycamCharacter::Input_FireStart);
	EIC->BindAction(FireAction, ETriggerEvent::Completed, this, &ALFBodycamCharacter::Input_FireStop);
	EIC->BindAction(FlashlightAction, ETriggerEvent::Started, this, &ALFBodycamCharacter::Input_Flashlight);
}

void ALFBodycamCharacter::Input_Move(const FInputActionValue& Value)
{
	// X = right, Y = forward. Applied (ramped) in Tick.
	LastMoveInput = Value.Get<FVector2D>();
}

void ALFBodycamCharacter::Input_Look(const FInputActionValue& Value)
{
	// Applied straight to the control rotation so the sign and speed don't depend on
	// bEnableLegacyInputScales / InputPitchScale in DefaultInput.ini. Mouse up = look up.
	if (!Controller)
	{
		return;
	}
	const ULFBodycamSettings* S = GetBodycamSettings();
	const FVector2D Look = Value.Get<FVector2D>() * S->LookSensitivity;
	FRotator Rot = Controller->GetControlRotation();
	Rot.Yaw = FRotator::NormalizeAxis(Rot.Yaw + Look.X);
	Rot.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Rot.Pitch) + (S->bInvertLookY ? -Look.Y : Look.Y), -S->MaxLookPitch, S->MaxLookPitch);
	Rot.Roll = 0.f;
	Controller->SetControlRotation(Rot);
}

void ALFBodycamCharacter::Input_JumpStart() { Jump(); }
void ALFBodycamCharacter::Input_JumpStop() { StopJumping(); }
void ALFBodycamCharacter::Input_SprintStart() { bWantsSprint = true; if (bIsCrouched) { UnCrouch(); } }
void ALFBodycamCharacter::Input_SprintStop() { bWantsSprint = false; }

void ALFBodycamCharacter::Input_Crouch()
{
	if (bIsCrouched) { UnCrouch(); } else { Crouch(); }
}

void ALFBodycamCharacter::Input_LeanLeft(const FInputActionValue& Value) { LeanLeftHeld = Value.Get<bool>() ? 1.f : 0.f; }
void ALFBodycamCharacter::Input_LeanRight(const FInputActionValue& Value) { LeanRightHeld = Value.Get<bool>() ? 1.f : 0.f; }
void ALFBodycamCharacter::Input_FireStart() { bFireHeld = true; }
void ALFBodycamCharacter::Input_FireStop() { bFireHeld = false; bTriggerReset = true; }
