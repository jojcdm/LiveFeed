#include "Bodycam/LFBodycamCharacter.h"

#include "Bodycam/LFBodyMeshComponent.h"
#include "Bodycam/LFMetaHumanPoseComponent.h"
#include "Bodycam/LFBodycamRigComponent.h"
#include "Bodycam/LFBodycamSettings.h"
#include "Range/LFRangeManager.h"
#include "Range/LFRangeTarget.h"
#include "Weapon/LFGunSmoke.h"
#include "Weapon/LFImpactDebris.h"
#include "Weapon/LFBreakables.h"
#include "Weapon/LFBallistics.h"
#include "Weapon/LFMuzzleFlashComponent.h"
#include "Weapon/LFGunMeshComponent.h"
#include "Weapon/LFWeaponDynamicsComponent.h"
#include "Weapon/LFWeaponProfile.h"
#include "Weapon/LFHoldMotion.h"
#include "Weapon/LFObstruction.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
#include "Materials/MaterialInstance.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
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
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Components/PointLightComponent.h"
#include "Misc/ConfigCacheIni.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Engine/DirectionalLight.h"
#include "Components/LightComponent.h"
#include "Weapon/LFFreeAim.h"
#include "Weapon/LFSoundSubsystem.h"

namespace LFSightView
{
	const TCHAR* Section = TEXT("LiveFeed");
	const TCHAR* Key = TEXT("bSightView");
}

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
	Move->SetCrouchedHalfHeight(46.f);   // 60 -> 46 (playtest round 4): the eye dropped 26 cm, a real crouch ~45
	Move->BrakingDecelerationWalking = 900.f;
	Move->GroundFriction = 6.f;
	Move->MaxAcceleration = 1100.f;
	Move->JumpZVelocity = 228.f;   // 27 cm in boots, vest and belt, after a dip (P3-20)
	Move->AirControl = 0.15f;
	Move->bOrientRotationToMovement = false;

	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -92.f), FRotator(0.f, -90.f, 0.f));
	GetMesh()->SetOwnerNoSee(false);
	GetMesh()->bCastHiddenShadow = true;
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	MetaHumanBody = CreateDefaultSubobject<ULFMetaHumanPoseComponent>(TEXT("MetaHumanBody"));
	MetaHumanBody->SetupAttachment(GetMesh());
	MetaHumanBody->SetOwnerNoSee(false);
	MetaHumanBody->bCastHiddenShadow = true;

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

	PistolMesh = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("PistolMesh"));
	PistolMesh->SetupAttachment(WeaponMount);
	PistolMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PistolMesh->CastShadow = true;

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
	// Playtest round 3 (A/B with "show Translucency", Saved/Playtest/ab.jpg): gun smoke 5-30 cm in front of the light's
	// head sat in both beams and saturated into a white ball ~1.5 m across for ~1 s, which then dragged the auto
	// exposure down (lot mean 80 -> 26). Neither beam lights translucency now; smoke shows by the room and lot lights.
	Flashlight->bAffectTranslucentLighting = false;
	FlashlightSpill->bAffectTranslucentLighting = false;
	FlashlightSpill->bUseTemperature = true;
	FlashlightSpill->bUseInverseSquaredFalloff = true;

	FlashlightBounce = CreateDefaultSubobject<UPointLightComponent>(TEXT("FlashlightBounce"));
	FlashlightBounce->SetupAttachment(WeaponMount);
	FlashlightBounce->SetRelativeLocation(FVector(-15.f, 0.f, 22.f));   // above and behind the gun: lights what the lens sees of it
	FlashlightBounce->SetIntensityUnits(ELightUnits::Candelas);
	FlashlightBounce->SetIntensity(0.f);
	FlashlightBounce->SetAttenuationRadius(90.f);
	FlashlightBounce->SetCastShadows(false);
	FlashlightBounce->bAffectTranslucentLighting = false;
	FlashlightBounce->SetVolumetricScatteringIntensity(0.f);
	FlashlightBounce->SetLightColor(FLinearColor(1.f, 0.97f, 0.92f));
	FlashlightRoomBounce = CreateDefaultSubobject<USpotLightComponent>(TEXT("FlashlightRoomBounce"));
	FlashlightRoomBounce->SetupAttachment(WeaponMount);
	FlashlightRoomBounce->SetUsingAbsoluteLocation(true);
	FlashlightRoomBounce->SetUsingAbsoluteRotation(true);
	FlashlightRoomBounce->SetIntensityUnits(ELightUnits::Candelas);
	FlashlightRoomBounce->SetIntensity(0.f);
	FlashlightRoomBounce->SetAttenuationRadius(800.f);
	FlashlightRoomBounce->SetInnerConeAngle(25.f);
	FlashlightRoomBounce->SetOuterConeAngle(88.f);
	FlashlightRoomBounce->SetSourceRadius(25.f);
	FlashlightRoomBounce->SetCastShadows(false);
	FlashlightRoomBounce->SetSpecularScale(0.f);
	FlashlightRoomBounce->SetVolumetricScatteringIntensity(0.f);
	FlashlightRoomBounce->SetLightColor(FLinearColor(1.f, 0.97f, 0.92f));

	WeaponDynamics = CreateDefaultSubobject<ULFWeaponDynamicsComponent>(TEXT("WeaponDynamics"));

	MuzzleFlash = CreateDefaultSubobject<ULFMuzzleFlashComponent>(TEXT("MuzzleFlash"));
	MuzzleFlash->SetupAttachment(WeaponMount);


	SettingsAsset = TSoftObjectPtr<ULFBodycamSettings>(FSoftObjectPath(TEXT("/Game/LiveFeed/Bodycam/DA_Bodycam.DA_Bodycam")));
}

USkeletalMeshComponent* ALFBodycamCharacter::GetVisibleBody() const
{
	return bMetaHumanBody ? static_cast<USkeletalMeshComponent*>(MetaHumanBody) : GetMesh();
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
	if (bExternalLocomotion)
	{
		// The Blueprint's mesh and anim graph stay; the body always faces the aim (its strafe mode, driven in SyncExternalLocomotion).
		bUseControllerRotationYaw = true;
		// The pistol hangs off LiveFeed's grip socket on hand_r. The sample's mesh has the same bone conventions, so it gets a
		// transient copy of that socket from LiveFeed's body mesh (never saved to the asset).
		USkeletalMesh* Own = GetMesh()->GetSkeletalMeshAsset();
		if (Own && !Own->FindSocket(S->RifleGripSocket))
		{
			if (const USkeletalMesh* Ref = S->BodyMesh.LoadSynchronous())
			{
				if (const USkeletalMeshSocket* Src = Ref->FindSocket(S->RifleGripSocket))
				{
					USkeletalMeshSocket* Copy = NewObject<USkeletalMeshSocket>(Own, NAME_None, RF_Transient);
					Copy->SocketName = Src->SocketName;
					Copy->BoneName = Src->BoneName;
					Copy->RelativeLocation = Src->RelativeLocation;
					Copy->RelativeRotation = Src->RelativeRotation;
					Copy->RelativeScale = Src->RelativeScale;
					Own->AddSocket(Copy);
				}
			}
		}
	}
	else if (USkeletalMesh* Body = S->BodyMesh.LoadSynchronous())
	{
		GetMesh()->SetSkeletalMesh(Body);
	}
	bHandgun = false;
	if (StartingWeapon == ELFWeaponKind::Pistol)
	{
		SetupPistol();
	}
	PistolMesh->SetVisibility(bHandgun);
	USkeletalMesh* Rifle = bHandgun ? nullptr : S->RifleMesh.LoadSynchronous();
	if (Rifle)
	{
		RifleMesh->SetSkeletalMesh(Rifle);
		if (!bExternalLocomotion && GetMesh()->DoesSocketExist(S->RifleGripSocket))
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
	if (!IsArmed() && !bExternalLocomotion)
	{
		GetMesh()->SetAnimInstanceClass(S->BodyAnimClass.LoadSynchronous());
	}
	// The handgun pose is computed in this actor's tick; the body's IK reads it, so tick first.
	GetMesh()->AddTickPrerequisiteActor(this);
	// Dark duty uniform and gloves instead of the mannequin's white plastic (the arms are in shot when armed).
	if (IsArmed())
	{
		if (UMaterialInterface* Uniform = S->UniformMaterial.LoadSynchronous())
		{
			for (int32 i = 0; i < GetMesh()->GetNumMaterials(); ++i)
			{
				GetMesh()->SetMaterial(i, Uniform);
			}
		}
	}
	// MetaHuman body in the mannequin's pose (the mannequin stays as the hidden driver).
	USkeletalMesh* MetaHuman = GetNetMode() == NM_DedicatedServer ? nullptr : S->MetaHumanBodyMesh.LoadSynchronous();
	bMetaHumanBody = MetaHuman != nullptr;
	if (bMetaHumanBody)
	{
		MetaHumanBody->SetSkeletalMesh(MetaHuman);
		MetaHumanBody->SetRelativeScale3D(FVector(S->MetaHumanBodyScale));
		MetaHumanBody->HandThickness = S->MetaHumanHandThickness;
		MetaHumanBody->SetPoseSource(GetMesh());
		MetaHumanBody->SetOutfit(S->MetaHumanOutfitMesh.LoadSynchronous());
		if (IsArmed())
		{
			// Long creased sleeves, trousers and boots (Scripts/create_uniform_mesh.py), over the body and its shirt.
			MetaHumanBody->SetUniform(LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/LiveFeed/Bodycam/Uniform/SKM_DutyUniform.SKM_DutyUniform"), nullptr, LOAD_NoWarn | LOAD_Quiet));
			MetaHumanBody->SetAllMaterials(S->UniformMaterial.LoadSynchronous());
			// Black tactical gloves. The mannequin's hands (made for the pose and the grip) are drawn gloved; the
			// MetaHuman's own bulkier hands are hidden. Without the hands material, the MetaHuman's own are gloved.
			bGloveHandsFromMannequin = ULFMetaHumanPoseComponent::ApplyGloveMaterial(GetMesh(), S->GloveHandsMaterial.LoadSynchronous()) != nullptr;
			MetaHumanBody->SetGloveMaterial(S->MetaHumanGloveMaterial.LoadSynchronous(), bGloveHandsFromMannequin);
		}
		GetMesh()->SetHiddenInGame(!bGloveHandsFromMannequin);
		GetMesh()->SetCastHiddenShadow(false);
	}
	else
	{
		MetaHumanBody->SetVisibility(false);
		MetaHumanBody->SetComponentTickEnabled(false);
	}
	if (HasAuthority())
	{
		bFlashlightOn = S->bFlashlightStartsOn;
	}
	ApplyFlashlightSettings();
	AttachMuzzleFlash();

	ULFWeaponProfile* Profile = (bHandgun ? PistolProfile : WeaponProfile).LoadSynchronous();
	if (!Profile)
	{
		Profile = bHandgun ? NewObject<ULFPistolProfile>(this, TEXT("DefaultPistolProfile")) : NewObject<ULFWeaponProfile>(this, TEXT("DefaultWeaponProfile"));
	}
	else if (bHandgun)
	{
		Profile = DuplicateObject(Profile, this);   // DA_Bodycam's recoil values go on a copy, never on the asset
	}
	if (bHandgun)
	{
		S->ApplyHandgunRecoil(*Profile);
	}
	WeaponDynamics->SetProfile(Profile);
	bLaserOn = S->bLaserStartsOn;
	// The player's saved choice; not in automation tests, which measure the chest-camera hold (the saved sight view
	// made LiveFeed.Bodycam.AimGunCentred and ObstructionAtWall fail on this machine).
	if (GConfig && !GIsAutomationTesting)
	{
		GConfig->GetBool(LFSightView::Section, LFSightView::Key, bSightView, GGameUserSettingsIni);
	}
	SpawnLaserDot();
	WeaponDynamics->SetSeed(int32(FPlatformTime::Cycles() & 0x7fffffff));
	ServerRoundsLoaded = WeaponDynamics->GetRoundsLoaded();
	ServerMagRounds = WeaponDynamics->GetRoundsInMagazine();
	ServerSpareMags.Init(WeaponDynamics->GetProfile().MagazineCapacity, WeaponDynamics->GetProfile().SpareMagazines);
	if (const ALFRangeManager* Range = ALFRangeManager::Find(GetWorld()))
	{
		bInfiniteMagazines = Range->bInfiniteMagazines;
	}
	WeaponDynamics->SetInfiniteMagazines(bInfiniteMagazines);
	WeaponDynamics->OnShot.AddUObject(this, &ALFBodycamCharacter::HandleShot);

	Super::BeginPlay();
	UpdateMovementSpeed();
}

USkinnedMeshComponent* ALFBodycamCharacter::GunMesh() const
{
	return bHandgun ? static_cast<USkinnedMeshComponent*>(PistolMesh) : static_cast<USkinnedMeshComponent*>(RifleMesh);
}

void ALFBodycamCharacter::AttachMuzzleFlash()
{
	USkinnedMeshComponent* Gun = GunMesh();
	const bool bSocket = Gun->GetSkinnedAsset() && Gun->DoesSocketExist(TEXT("Muzzle"));
	if (bSocket)
	{
		MuzzleFlash->AttachToComponent(Gun, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("Muzzle"));
	}
	else
	{
		MuzzleFlash->AttachToComponent(Gun, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		MuzzleFlash->SetRelativeLocation(FVector(0.f, bHandgun ? 18.f : 50.f, 0.f));
	}
	// Flash points along the bore (gun mesh +Y), whatever the socket's own orientation.
	const FVector Barrel = Gun->GetComponentTransform().TransformVectorNoScale(FVector(0.f, 1.f, 0.f));
	MuzzleFlash->SetWorldRotation(Barrel.Rotation());
}

void ALFBodycamCharacter::GetMuzzle(FVector& OutOrigin, FVector& OutDirection) const
{
	const USkinnedMeshComponent* Gun = GunMesh();
	const FTransform& GunXf = Gun->GetComponentTransform();
	OutDirection = GunXf.TransformVectorNoScale(FVector(0.f, 1.f, 0.f)).GetSafeNormal();
	OutOrigin = Gun->GetSkinnedAsset() && Gun->DoesSocketExist(TEXT("Muzzle"))
		? Gun->GetSocketLocation(TEXT("Muzzle"))
		: GunXf.GetLocation() + OutDirection * (bHandgun ? 18.f : 50.f);
}

FRotator ALFBodycamCharacter::GetAimRotation() const
{
	// Never GetBaseAimRotation() for a controlled pawn: for a player it returns the camera itself.
	return Controller ? Controller->GetControlRotation() : GetBaseAimRotation();
}

void ALFBodycamCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ALFBodycamCharacter, bIsSprinting, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ALFBodycamCharacter, LeanAxis, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ALFBodycamCharacter, bFlashlightOn, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ALFBodycamCharacter, GunState, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ALFBodycamCharacter, bAimHeld, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ALFBodycamCharacter, bCompressedReady, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ALFBodycamCharacter, bReloadTactical, COND_SkipOwner);
}

void ALFBodycamCharacter::SyncExternalLocomotion()
{
	// The sample Blueprint reads walk/sprint/strafe wishes from its CharacterInputState struct, normally filled by its own input
	// actions (not mapped here). Fields of a Blueprint struct carry generated suffixes, so they are matched by authored name.
	if (!ExternalWishes.bLookedUp)
	{
		ExternalWishes.bLookedUp = true;
		ExternalWishes.State = FindFProperty<FStructProperty>(GetClass(), TEXT("CharacterInputState"));
		if (ExternalWishes.State)
		{
			for (TFieldIterator<FBoolProperty> It(ExternalWishes.State->Struct); It; ++It)
			{
				const TPair<const TCHAR*, FBoolProperty**> Slots[] = { { TEXT("WantsToSprint"), &ExternalWishes.Sprint },
					{ TEXT("WantsToWalk"), &ExternalWishes.Walk }, { TEXT("WantsToStrafe"), &ExternalWishes.Strafe },
					{ TEXT("WantsToCrouch"), &ExternalWishes.Crouch }, { TEXT("WantsToAim"), &ExternalWishes.Aim } };
				const FString Name = It->GetAuthoredName();
				for (const TPair<const TCHAR*, FBoolProperty**>& Slot : Slots)
				{
					if (Name == Slot.Key)
					{
						*Slot.Value = *It;
					}
				}
			}
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("LIVE FEED: %s has no CharacterInputState; gait wishes not driven"), *GetClass()->GetName());
		}
		// Its speed tables (X forward, Y sideways, Z backwards), which it turns into the movement component's max speed every tick.
		const ULFBodycamSettings* S = GetBodycamSettings();
		PaceCap = 0.f;   // UpdateGroundPace writes them below
		// The sample jumps 1.27 m (500 cm/s). An officer in boots, vest and belt: 27 cm (P3-20).
		GetCharacterMovement()->JumpZVelocity = GetDefault<ALFBodycamCharacter>()->GetCharacterMovement()->JumpZVelocity;
		// Its movement component never goes below MinAnalogWalkSpeed (150): keep that under our slowest walk.
		GetCharacterMovement()->MinAnalogWalkSpeed = FMath::Min(GetCharacterMovement()->MinAnalogWalkSpeed,
			FMath::Min(50.f, FMath::Min3(S->ExternalWalkSpeeds.X, S->ExternalWalkSpeeds.Y, S->ExternalWalkSpeeds.Z)));   // 50: stairs
	}
	UpdateGroundPace();
	if (ExternalWishes.State)
	{
		void* State = ExternalWishes.State->ContainerPtrToValuePtr<void>(this);
		// An officer walks unless sprinting, and always faces the aim (strafe), so the pistol arms and chest camera point forward.
		// Sprint with the gun aimed is an aimed jog: the sample's run gait (neither walk nor sprint) at ExternalAimedJogSpeeds.
		const bool bAimedJog = bIsSprinting && bAimHeld;
		if (ExternalWishes.Sprint) ExternalWishes.Sprint->SetPropertyValue_InContainer(State, bIsSprinting && !bAimedJog);
		if (ExternalWishes.Walk) ExternalWishes.Walk->SetPropertyValue_InContainer(State, !bIsSprinting);
		if (ExternalWishes.Strafe) ExternalWishes.Strafe->SetPropertyValue_InContainer(State, true);
		if (ExternalWishes.Crouch) ExternalWishes.Crouch->SetPropertyValue_InContainer(State, bIsCrouched);
		if (ExternalWishes.Aim) ExternalWishes.Aim->SetPropertyValue_InContainer(State, false);   // no pistol pose in its graph
	}
	bUseControllerRotationYaw = true;

	// Its own input mapping (IMC_Sandbox) and cameras (spring arm, GameplayCameras) stay out: LiveFeed's input and bodycam rule.
	if (APlayerController* PC = Cast<APlayerController>(GetController()); PC && PC->IsLocalController())
	{
		if (ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Sub = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				static const FSoftObjectPath SampleContext(TEXT("/Game/Input/IMC_Sandbox.IMC_Sandbox"));
				if (const UInputMappingContext* IMC = Cast<UInputMappingContext>(SampleContext.ResolveObject()); IMC && Sub->HasMappingContext(IMC))
				{
					Sub->RemoveMappingContext(IMC);
				}
			}
		}
		if (PC->GetViewTarget() != this && PC->GetViewTarget() && PC->GetViewTarget()->GetClass()->GetName().Contains(TEXT("GameplayCamera")))
		{
			PC->SetViewTarget(this);
		}
	}
	TInlineComponentArray<UActorComponent*> Components(this);
	for (UActorComponent* Comp : Components)
	{
		// Its spring-arm cameras, and its GameplayCameras component (which hosts a whole camera system of its own when active).
		const bool bForeignCamera = (Comp->IsA<UCameraComponent>() && Comp != BodycamCamera)
			|| Comp->GetClass()->GetName().Contains(TEXT("GameplayCamera"));
		if (bForeignCamera && Comp->IsActive())
		{
			Comp->Deactivate();
		}
	}
	if (!BodycamCamera->IsActive())
	{
		BodycamCamera->Activate();
	}
}

void ALFBodycamCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bExternalLocomotion)
	{
		SyncExternalLocomotion();
	}
	if (bVaulting)
	{
		TickVault(DeltaSeconds);
	}

	const ULFBodycamSettings* Settings = GetBodycamSettings();
	const bool bChestMount = Settings->MountMode == ELFBodycamMountMode::ChestBone
		&& GetMesh()->GetAnimInstance() && GetMesh()->GetBoneIndex(Settings->ChestBone) != INDEX_NONE;
	const bool bBodyShown = IsArmed() || bChestMount || Settings->bShowBody;
	GetMesh()->SetVisibility(bBodyShown);
	const FName Head(TEXT("head"));
	const bool bHideHead = (bChestMount || IsArmed()) && IsLocallyControlled() && GetNetMode() != NM_DedicatedServer;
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
	if (bMetaHumanBody)
	{
		MetaHumanBody->SetVisibility(bBodyShown, true);
		if (MetaHumanBody->IsBoneHiddenByName(Head) != bHideHead)
		{
			if (bHideHead)
			{
				MetaHumanBody->HideBoneByName(Head, PBO_None);
			}
			else
			{
				MetaHumanBody->UnHideBoneByName(Head);
			}
		}
	}

	if (IsLocallyControlled())
	{
		// Ramp key input for a weightier start/stop, then move relative to where we're aiming.
		SmoothedMove = FMath::Vector2DInterpTo(SmoothedMove, LastMoveInput, DeltaSeconds, GetBodycamSettings()->MoveInputRamp);
		if (Controller && !SmoothedMove.IsNearlyZero(0.01f))
		{
			const FRotator YawRot(0.f, Controller->GetControlRotation().Yaw, 0.f);
			const FVector Wish = ShortOfWall(FRotationMatrix(YawRot).GetUnitAxis(EAxis::X) * SmoothedMove.Y + FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y) * SmoothedMove.X);
			if (!Wish.IsNearlyZero(0.01))
			{
				AddMovementInput(Wish.GetSafeNormal(), float(FMath::Min(Wish.Size(), 1.0)));
			}
		}
		if (GetWorld()->GetTimeSeconds() < ReelUntil)
		{
			SmoothedMove = FVector2D::ZeroVector;
		}
		if (JumpAt > 0.0 && GetWorld()->GetTimeSeconds() >= JumpAt)
		{
			JumpAt = -1.0;
			Jump();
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

		if (bFireHeld || GetWorld()->GetTimeSeconds() < PendingShotUntil)
		{
			FireOnce();
		}
	}

	// Hold sway + recoil (simulated in WeaponDynamics' own tick) drive the rifle and the chest camera.
	WeaponDynamics->SetHoldState(GetVelocity().Size2D(), bIsCrouched, bIsSprinting);
	WeaponDynamics->SetAiming(bHandgun && AimAlpha > 0.9f);
	BodycamRig->SetWeaponDynamics(WeaponDynamics->GetAimDeviation(), -WeaponDynamics->GetWeaponOffset().GetLocation().X,
		WeaponDynamics->GetCameraKick(), WeaponDynamics->GetCameraKickBackCm());
	TickGunState(DeltaSeconds);
	TickGunSmokeWisp(DeltaSeconds);
	TickPlaytest(DeltaSeconds);
	TickFlashlightNearField();
	UpdateLaser();
	if (bHandgun)
	{
		UpdateHandgunPose(DeltaSeconds);
		UpdatePistolBones();
	}
	if (Flashlight->IsVisible() != (bFlashlightOn && bGunVisible))
	{
		SetFlashlightVisible(bFlashlightOn);
	}
#if !UE_BUILD_SHIPPING
	static TAutoConsoleVariable<int32> CVarGunLog(TEXT("lf.GunLog"), 0, TEXT("1 logs the gun's tilt against the picture and its place in it, every frame."));
	if (CVarGunLog.GetValueOnGameThread() > 0 && bHandgun && BodycamCamera)
	{
		const FTransform& C = BodycamCamera->GetComponentTransform();
		const FVector Up = C.InverseTransformVectorNoScale(PistolMesh->GetComponentTransform().GetUnitAxis(EAxis::Z));
		const FVector Bore = C.InverseTransformVectorNoScale(PistolMesh->GetComponentTransform().GetUnitAxis(EAxis::Y));
		const FVector Notch = C.InverseTransformPosition(PistolMesh->GetComponentTransform().TransformPosition(LF9NotchInMesh));
		// How far the front post stands off the notch, as the lens sees them, deg (right, up).
		const FVector Front = C.InverseTransformPosition(PistolMesh->GetComponentTransform().TransformPosition(LF9FrontInMesh));
		UE_LOG(LogTemp, Log, TEXT("CAPTURE gun post %.3f %.3f deg off the notch, post at %.2f %.2f"), Front.Rotation().Yaw - Notch.Rotation().Yaw,
			Front.Rotation().Pitch - Notch.Rotation().Pitch, Front.Rotation().Yaw, Front.Rotation().Pitch);
		UE_LOG(LogTemp, Log, TEXT("CAPTURE gun tilt %.2f deg (camera roll %.2f) bore %.2f %.2f notch %.1f %.1f %.1f slide %.2f kick %.2f cam %.3f %.3f t %.3f"),
			FMath::RadiansToDegrees(FMath::Atan2(Up.Y, Up.Z)), C.Rotator().Roll, Bore.Rotation().Yaw, Bore.Rotation().Pitch,
			Notch.X, Notch.Y, Notch.Z, WeaponDynamics->GetSlideOffsetCm(), WeaponDynamics->GetCameraKick().Pitch, C.Rotator().Pitch, C.Rotator().Yaw,
			GetWorld()->GetTimeSeconds());
	}
#endif
	float BandTop, BandBottom, BandStrength;
	MuzzleFlash->GetBand(BandTop, BandBottom, BandStrength);
	BodycamRig->SetFlashBand(BandTop, BandBottom, BandStrength);





#if WITH_EDITOR
	UpdateMovementSpeed();
	ApplyFlashlightSettings();
#endif
}

void ALFBodycamCharacter::WadeThroughBody()
{
	WadeUntil = GetWorld()->GetTimeSeconds() + 0.15f;
}

bool ALFBodycamCharacter::IsOnStairs() const
{
	return GetWorld()->GetTimeSeconds() < StairsUntil;
}

void ALFBodycamCharacter::UpdateGroundPace()
{
	const float Now = GetWorld()->GetTimeSeconds();
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	if (Move->IsMovingOnGround() && Move->CurrentFloor.bBlockingHit)
	{
		// A riser lifts the floor under him 10 cm or more at once. Two within a second are a flight of stairs.
		const float Z = float(Move->CurrentFloor.HitResult.ImpactPoint.Z), Rise = FMath::Abs(Z - LastFloorZ);
		if (Rise > 9.f && Rise < 46.f)
		{
			if (Now - LastRiserAt < 1.1f)
			{
				StairsUntil = Now + 0.9f;
			}
			LastRiserAt = Now;
		}
		LastFloorZ = Z;
	}
	const bool bStairs = Now < StairsUntil, bWade = Now < WadeUntil;
	// Two risers a second at a 28 cm tread; running them, four.
	const float Cap = bWade ? 60.f : bStairs ? (bIsSprinting ? 115.f : 55.f) : 10000.f;
	if (Cap == PaceCap)
	{
		return;
	}
	PaceCap = Cap;
	const ULFBodycamSettings* S = GetBodycamSettings();
	for (const TPair<const TCHAR*, FVector>& Table : { TPair<const TCHAR*, FVector>(TEXT("WalkSpeeds"), S->ExternalWalkSpeeds),
		TPair<const TCHAR*, FVector>(TEXT("RunSpeeds"), S->ExternalAimedJogSpeeds),
		TPair<const TCHAR*, FVector>(TEXT("SprintSpeeds"), S->ExternalSprintSpeeds), TPair<const TCHAR*, FVector>(TEXT("CrouchSpeeds"), S->ExternalCrouchSpeeds) })
	{
		if (const FStructProperty* Prop = FindFProperty<FStructProperty>(GetClass(), Table.Key); Prop && Prop->Struct == TBaseStructure<FVector>::Get())
		{
			*Prop->ContainerPtrToValuePtr<FVector>(this) = Table.Value.ComponentMin(FVector(Cap));
		}
	}
}

void ALFBodycamCharacter::UpdateMovementSpeed()
{
	if (bExternalLocomotion)
	{
		return;   // the Blueprint sets the speeds every tick from its gait (SyncExternalLocomotion feeds it walk or sprint)
	}
	const ULFBodycamSettings* S = GetBodycamSettings();
	UCharacterMovementComponent* Move = GetCharacterMovement();
	// Sprint with the gun aimed is an aimed jog (AimedJogSpeed); both sides know bAimHeld and bIsSprinting.
	Move->MaxWalkSpeed = bIsSprinting ? (bAimHeld ? FMath::Min(S->AimedJogSpeed, S->SprintSpeed) : S->SprintSpeed) : S->WalkSpeed;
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
	PistolMesh->SetRelativeTransform(GetPistolMeshRelative());
	if (bHandgun)
	{
		WeaponMount->SetRelativeLocation(S->PistolInHandOffsetCm);
	}

	// Weapon light: just in front of the muzzle (never behind rifle geometry), following the weapon mount,
	// which already lags the camera a little, so the beam drifts in frame like a real bodycam.
	// The pistol light sits on the dust cover, parallel to the bore.
	const bool bGripFrame = bAnimatedGrip || bHandgun;
	const FRotator BeamRot(bHandgun ? 0.f : S->FlashlightPitch, bGripFrame ? 90.f : S->LowReadyYaw * 0.5f, 0.f);
	FVector MuzzleLoc = bGripFrame ? FVector(0.f, bHandgun ? 18.f : 50.f, 0.f) : S->RifleOffset.GetLocation() + FVector(50.f, 0.f, -10.f);
	USkinnedMeshComponent* Gun = GunMesh();
	if (Gun->GetSkinnedAsset() && Gun->DoesSocketExist(TEXT("Muzzle")))
	{
		const FTransform SocketInMesh = Gun->GetSocketTransform(TEXT("Muzzle"), RTS_Component);
		MuzzleLoc = Gun->GetRelativeTransform().TransformPosition(SocketInMesh.GetLocation());
	}
	const FVector LightLoc = MuzzleLoc + BeamRot.RotateVector(bHandgun ? (bLF9 ? S->LF9LightOffset : S->PistolLightOffset) : S->FlashlightMuzzleOffset);

	// The renderer squares the cosine ramp between the inner and outer cones.
	// Integrating that ramp keeps the total flux consistent when tuning the rim.
	const float Inner = FMath::Clamp(S->FlashlightInnerCone, 0.f, 86.f);
	const float Outer = FMath::Clamp(S->FlashlightOuterCone, Inner + 0.5f, 87.f);
	const float Spill = FMath::Clamp(S->FlashlightSpillCone, Outer + 1.f, 89.f);
	const bool bCandela = S->FlashlightHotspotCandela > 0.f;
	const float SpillInner = bCandela ? FMath::Clamp(S->FlashlightSpillInnerCone, 0.f, Spill - 0.5f)
		: FMath::Clamp(Spill - S->FlashlightSpillEdgeDegrees, 0.f, Spill - 0.5f);
	const auto EffectiveSolidAngle = [](float InnerDegrees, float OuterDegrees)
	{
		const float InnerCos = FMath::Cos(FMath::DegreesToRadians(InnerDegrees));
		const float OuterCos = FMath::Cos(FMath::DegreesToRadians(OuterDegrees));
		return 2.f * PI * (1.f - InnerCos + (InnerCos - OuterCos) / 3.f);
	};
	const float MainCd = bCandela ? S->FlashlightHotspotCandela
		: S->FlashlightLumens * (1.f - S->FlashlightSpillFraction) / EffectiveSolidAngle(Inner, Outer);
	const float SpillCd = bCandela ? S->FlashlightSpillCandela
		: S->FlashlightLumens * S->FlashlightSpillFraction / EffectiveSolidAngle(SpillInner, Spill);
	Flashlight->SetCastShadows(true);
	FlashlightSpill->SetCastShadows(!bCandela || S->bFlashlightSpillShadows);

	for (USpotLightComponent* L : { Flashlight.Get(), FlashlightSpill.Get() })
	{
		L->SetRelativeLocationAndRotation(LightLoc, BeamRot);
		L->SetTemperature(S->FlashlightTemperature);
		L->SetAttenuationRadius(S->FlashlightRange);
		L->SetSourceRadius(S->FlashlightSourceRadius);
		L->SetSoftSourceRadius(S->FlashlightSoftSourceRadius);
		L->SetVolumetricScatteringIntensity(S->FlashlightVolumetric);
		L->ContactShadowLength = 12.f;   // cm, world space: what the beam hits sits on the floor
		L->ContactShadowLengthInWS = true;
		L->SetIndirectLightingIntensity(S->FlashlightBounce);   // also re-sends the light to the renderer
	}
	FlashlightMainCd = MainCd;
	FlashlightSpillCd = SpillCd;
	Flashlight->SetIntensity(MainCd * FlashlightNearScale * FlashlightHotScale);
	Flashlight->SetInnerConeAngle(Inner);
	Flashlight->SetOuterConeAngle(Outer);
	FlashlightSpill->SetIntensity(SpillCd * FlashlightNearScale);
	FlashlightSpill->SetInnerConeAngle(SpillInner);
	FlashlightSpill->SetOuterConeAngle(Spill);
	SetFlashlightVisible(bFlashlightOn);
}

void ALFBodycamCharacter::SetFlashlightVisible(bool bOn)
{
	// The light is on the gun: none while it is in the holster.
	Flashlight->SetVisibility(bOn && bGunVisible);
	FlashlightSpill->SetVisibility(bOn && bGunVisible);
	FlashlightBounce->SetVisibility(bOn && bGunVisible);
	FlashlightRoomBounce->SetVisibility(bOn && bGunVisible);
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
	// Kit and all come down on bent knees: a deeper dip than the speed alone gives, never quite the same twice.
	BodycamRig->AddLandingImpact(FMath::Abs(GetCharacterMovement()->Velocity.Z) * FMath::FRandRange(1.25f, 1.6f));
	BodycamRig->AddBump(FMath::FRandRange(0.8f, 2.2f), FMath::FRandRange(-1.6f, 1.6f));
}

FVector ALFBodycamCharacter::ShortOfWall(const FVector& Wish) const
{
	FVector Out = Wish;
	if (Wish.IsNearlyZero() || !GetWorld())
	{
		return Out;
	}
	FCollisionQueryParams Q(SCENE_QUERY_STAT(LFShortOfWall), false, this);
	const FVector D = Wish.GetSafeNormal2D();
	const float Reach = GetCapsuleComponent()->GetScaledCapsuleRadius() + 20.f;
	for (const float Z : { 42.f, 5.f })
	{
		FHitResult H;
		const FVector From = GetActorLocation() + FVector(0.f, 0.f, bIsCrouched ? Z * 0.5f : Z);
		// Walls only: what can be pushed (a door, a target) is walked into, and a table top lets him lean over it.
		if (!GetWorld()->LineTraceSingleByChannel(H, From, From + D * Reach, ECC_Visibility, Q) || !H.GetComponent() || H.GetComponent()->Mobility == EComponentMobility::Movable || FMath::Abs(H.ImpactNormal.Z) > 0.3)
		{
			return Out;
		}
		const FVector N = FVector(H.ImpactNormal).GetSafeNormal2D();
		const double Into = -(Out | N);
		if (Into > 0.0)
		{
			Out += N * Into;
		}
	}
	return Out;
}

void ALFBodycamCharacter::MoveBlockedBy(const FHitResult& Impact)
{
	Super::MoveBlockedBy(Impact);
	if (!BodycamRig || (Impact.GetActor() && Impact.GetActor()->IsA<APawn>()))
	{
		return;   // people are handled where they are bumped into
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector V = GetCharacterMovement()->Velocity;
	if (Now - LastBumpTime < 0.6)
	{
		return;
	}
	if (Impact.Normal.Z < -0.5f && V.Z > 80.f)
	{
		LastBumpTime = Now;
		BodycamRig->AddLandingImpact(float(V.Z));   // the head against a ceiling (P2-62)
		return;
	}
	const FVector N = Impact.Normal.GetSafeNormal2D();
	const float Into = float(-(V | N));
	if (FMath::Abs(Impact.Normal.Z) > 0.3f || Into < 90.f)
	{
		return;
	}
	LastBumpTime = Now;
	// A bench or a bonnet stops the hips and the chest tips over it (P2-77); a wall stops the whole body.
	const FVector Chest = GetActorLocation() + FVector(0.f, 0.f, 35.f);
	FHitResult High;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(LFBump), false, this);
	const bool bLow = !GetWorld()->LineTraceSingleByChannel(High, Chest, Chest - N * 90.f, ECC_Visibility, Q);
	const float Speed = FMath::Clamp(Into / 200.f, 0.5f, 2.f);
	const float Side = FMath::RandBool() ? 1.f : -1.f;
	BodycamRig->AddBump(bLow ? FMath::Min(6.f * Speed, 10.f) : 2.4f * Speed * Speed, Side * 1.6f * Speed * Speed);
	if (Into > 250.f)
	{
		// Hands and shoulder take it and throw him a hand's breadth or two back; a moment passes before he goes on (P3-12).
		const float Hard = FMath::Clamp((Into - 250.f) / 300.f, 0.f, 1.f);
		GetCharacterMovement()->Velocity = FVector::VectorPlaneProject(V, N) * 0.25f + FVector(0.f, 0.f, V.Z);
		GetCharacterMovement()->AddImpulse(N * (FMath::Lerp(90.f, 190.f, Hard) * FMath::FRandRange(0.9f, 1.15f)), true);
		ReelUntil = Now + FMath::Lerp(0.2f, 0.5f, Hard);
		SmoothedMove = FVector2D::ZeroVector;
		BodycamRig->AddLandingImpact(FMath::Lerp(60.f, 170.f, Hard));
	}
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
	if (GunState != ELFGunState::Ready || !bGunVisible)
	{
		return;
	}
	if (bHandgun)
	{
		// Tucked against a wall the muzzle can point far off the view. Nobody fires like that: the gun comes down first
		// (PressOutAlpha, while the trigger is held), and the shot breaks when the barrel is on.
		FVector Muzzle, Barrel;
		GetMuzzle(Muzzle, Barrel);
		if (FVector::DotProduct(Barrel, GetAimRotation().Vector()) < FMath::Cos(FMath::DegreesToRadians(62.f)))
		{
			if (bFireHeld)
			{
				PendingShotUntil = GetWorld()->GetTimeSeconds() + 0.35;   // a quick pull still counts
			}
			return;
		}
	}
	if (WeaponDynamics->TryFire())
	{
		PendingShotUntil = -10.0;
		bTriggerReset = false;
	}
}

void ALFBodycamCharacter::HandleShot(const FLFShotInfo& Shot)
{
	// The bullet leaves the real muzzle along the real barrel, which already carries sway and earlier recoil.
	FVector Origin, Direction;
	GetMuzzle(Origin, Direction);
	if (bLF9 && SightAlpha > 0.5f)
	{
		// Down the sights the bullet lands where the front post stands, at any distance: the bore sits 17 mm under the
		// sights, and the bullet drops, so the barrel of a zeroed gun is tilted by that little (under 0.4 deg at 3 m).
		const FTransform& Gun = GunMesh()->GetComponentTransform();
		const FVector Rear = Gun.TransformPosition(LF9NotchInMesh), Line = (Gun.TransformPosition(LF9FrontInMesh) - Rear).GetSafeNormal();
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(LFSightZero), false, this);
		const FVector From = Origin + FVector::DotProduct(Rear - Origin, Gun.GetUnitAxis(EAxis::Z)) * Gun.GetUnitAxis(EAxis::Z);
		const double Dist = GetWorld()->LineTraceSingleByChannel(Hit, From, From + Line * 5000.0, ECC_Visibility, Params)
			? FMath::Max(double(Hit.Distance), 50.0) : 5000.0;
		const double FlightS = Dist / 36000.0;
		Direction = (From + Line * Dist + FVector(0.0, 0.0, 0.5 * 981.0 * FlightS * FlightS) - Origin).GetSafeNormal();
#if !UE_BUILD_SHIPPING
		UE_LOG(LogTemp, Log, TEXT("CAPTURE sight shot: post on %s at %.0f cm, %s"), *(From + Line * Dist).ToCompactString(), Dist,
			Hit.GetActor() ? *Hit.GetActor()->GetActorNameOrLabel() : TEXT("nothing"));
#endif
	}
	PlayShotFX(Shot);
	// The slide has to open first: the case leaves about a hundredth of a second after the shot (S3-16).
	FTimerHandle Eject;
	GetWorldTimerManager().SetTimer(Eject, this, &ALFBodycamCharacter::SpawnBrass, 0.012f, false);
	EmitGunSmoke();
	const double Now = GetWorld()->GetTimeSeconds();
	LastSplit = LastShotTime >= 0.0 ? float(Now - LastShotTime) : 0.f;
	LastShotTime = Now;
	++ShotCount;
	ServerFire(Origin, Direction);
}

void ALFBodycamCharacter::GetEjectionPort(FVector& OutPos, FVector& OutDirection) const
{
	FVector Muzzle, Bore;
	GetMuzzle(Muzzle, Bore);
	if (bHandgun)
	{
		// LF-9 mesh frame: +Y barrel, +Z up, -X right. The port is on the right of the slide, above the chamber.
		const FTransform Xf = GunMesh()->GetComponentTransform();
		OutPos = bLF9 && GunMesh()->DoesSocketExist(TEXT("ShellEject"))
			? GunMesh()->GetSocketLocation(TEXT("ShellEject")) : Xf.TransformPosition(FVector(-1.4f, 7.f, 10.5f));
		OutDirection = Xf.TransformVectorNoScale(FVector(-1.f, 0.f, 0.6f)).GetSafeNormal();
		return;
	}
	// Rifle: about 45 cm behind the muzzle, on the right.
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Bore).GetSafeNormal();
	OutPos = Muzzle - Bore * 45.f + Right * 3.f;
	OutDirection = (Right + FVector(0.f, 0.f, 0.5f)).GetSafeNormal();
}

void ALFBodycamCharacter::EmitGunSmoke()
{
	if (ULFGunSmokeSubsystem* Smoke = GetWorld()->GetSubsystem<ULFGunSmokeSubsystem>())
	{
		FVector Muzzle, Bore, Port, PortDir;
		GetMuzzle(Muzzle, Bore);
		GetEjectionPort(Port, PortDir);
		Smoke->EmitShot(Muzzle, Bore, Port, PortDir);
		if (ULFImpactDebrisSubsystem* Debris = GetWorld()->GetSubsystem<ULFImpactDebrisSubsystem>())
		{
			Debris->EmitMuzzleSparks(Muzzle, Bore);
		}
		const double Now = GetWorld()->GetTimeSeconds();
		const float Cool = FMath::Max(Smoke->GetSettings().BarrelCoolSeconds, 0.1f);
		BarrelHeat = BarrelHeat * FMath::Exp(-float(Now - LastSmokeShotTime) / Cool) + 1.f;
		LastSmokeShotTime = Now;
		WispAccumulator = 0.f;
		bThreading = false;
	}
}

static float GPersonNear = -1.f;
static FAutoConsoleVariableRef CVarPersonNear(TEXT("lf.PersonNear"), GPersonNear, TEXT("Near limit of the weapon light on a person, cm (-1: the bodycam settings)"));

void ALFBodycamCharacter::TickFlashlightNearField()
{
	const ULFBodycamSettings* S = GetBodycamSettings();
	if (!Flashlight || !Flashlight->IsVisible() || FlashlightMainCd <= 0.f)
	{
		return;
	}
	const float Near = S->FlashlightNearFieldCm;
	float Scale = 1.f, HotScale = 1.f;
	FlashlightHitCm = 1.0e5f;
	if (Near > 0.f)
	{
		const float MaxCm = FMath::Max(Near * 6.f, 800.f);   // beyond this the limit is under 3%
		const FVector From = Flashlight->GetComponentLocation();
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(LFLightNearField), false, this);
		if (GetWorld()->LineTraceSingleByChannel(Hit, From, From + Flashlight->GetForwardVector() * MaxCm, ECC_Visibility, Params))
		{
			FlashlightHitCm = Hit.Distance;
			FlashlightHitAt = Hit.ImpactPoint;
			FlashlightHitNormal = Hit.ImpactNormal;
			// Typical diffuse reflectance (the bounce scales with it): black car paint and glass return almost
			// nothing, painted drywall and paper most of it.
			switch (ULFBallisticsSubsystem::Classify(Hit))
			{
			case ELFBallisticMaterial::Drywall:    FlashlightHitAlbedo = 0.7f; break;
			case ELFBallisticMaterial::Paper:      FlashlightHitAlbedo = 0.8f; break;
			case ELFBallisticMaterial::Wood:       FlashlightHitAlbedo = 0.3f; break;
			case ELFBallisticMaterial::SheetMetal: FlashlightHitAlbedo = 0.15f; break;
			case ELFBallisticMaterial::Steel:      FlashlightHitAlbedo = 0.2f; break;
			case ELFBallisticMaterial::Glass:      FlashlightHitAlbedo = 0.08f; break;
			case ELFBallisticMaterial::Rubber:     FlashlightHitAlbedo = 0.05f; break;
			case ELFBallisticMaterial::Flesh:      FlashlightHitAlbedo = 0.35f; break;
			default:                               FlashlightHitAlbedo = 0.4f; break;   // concrete, block, plaster
			}
		}
		// The beam is wide: something near it but off its axis (a person's shoulder, a car's flank) is lit almost as hard,
		// so the nearest thing within 10 degrees counts, not only what the middle ray meets.
		float NearestCm = FlashlightHitCm;
		const FVector Fwd = Flashlight->GetForwardVector(), Rt = Flashlight->GetRightVector(), Up = Flashlight->GetUpVector();
		for (const FVector& Off : { Rt, -Rt, Up, -Up })
		{
			if (GetWorld()->LineTraceSingleByChannel(Hit, From, From + (Fwd + Off * 0.176f).GetSafeNormal() * MaxCm, ECC_Visibility, Params))
			{
				NearestCm = FMath::Min(NearestCm, Hit.Distance * 1.1f);
			}
		}
		const float D2 = FMath::Square(FMath::Max(NearestCm, 1.f));
		Scale = D2 / (D2 + Near * Near);
		// A person in the beam: skin is the one thing that must not bleach, so the near limit reaches further out. The gun
		// often points past the head, so anybody whose head or chest is within 13 degrees of the beam and in sight counts.
		float PersonCm = MaxCm;
		for (TActorIterator<APawn> It(GetWorld()); It; ++It)
		{
			if (*It == this || FVector::DistSquared(It->GetActorLocation(), From) > FMath::Square(MaxCm + 100.f))
			{
				continue;
			}
			const USkeletalMeshComponent* Body = nullptr;
			TInlineComponentArray<USkeletalMeshComponent*> Meshes(*It);
			for (const USkeletalMeshComponent* M : Meshes)
			{
				if (M->DoesSocketExist(TEXT("spine_04")))
				{
					Body = M;
					break;
				}
			}
			if (!Body)
			{
				continue;
			}
			for (const FName Bone : { FName(TEXT("head")), FName(TEXT("spine_04")) })
			{
				const FVector To = Body->GetSocketLocation(Bone) - From;
				const float Dist = To.Size();
				if (Dist < PersonCm && Dist > 1.f && (To / Dist | Fwd) > 0.974f
					&& (!GetWorld()->LineTraceSingleByChannel(Hit, From, From + To, ECC_Visibility, Params) || Hit.GetActor() == *It || Hit.Distance > Dist - 25.f))
				{
					PersonCm = Dist;
				}
			}
		}
		if (PersonCm < MaxCm)
		{
			const float P2 = FMath::Square(FMath::Max(PersonCm, 1.f));
			const float Person = P2 / (P2 + FMath::Square(GPersonNear >= 0.f ? GPersonNear : S->FlashlightPersonNearFieldCm));
			Scale = FMath::Min(Scale, Person);
			HotScale = FMath::Lerp(0.2f, 1.f, Person);   // and flatter: the core alone still burnt out a cheek
		}
	}
	// Bounce: a lit patch's intensity stays about constant with distance, so its light at the hands falls as 1/d^2.
	// FlashlightBounceCd is the value for a surface 2 m away; beyond the trace (6 x near field) it is ignored.
	// FlashlightBounceCd is for a mid-grey (50%) surface; the hit's reflectance scales it.
	const float BounceCd = FlashlightHitCm < 1.0e4f ? FMath::Min(S->FlashlightBounceCd * FMath::Square(200.f / FMath::Max(FlashlightHitCm, 25.f)), 8.f * S->FlashlightBounceCd)
		* (FlashlightHitAlbedo / 0.5f) : 0.f;
	FlashlightBounce->SetIntensity(BounceCd * FlashlightNearScale);
	// The room bounce: the hotspot's flux (about 0.18 sr) times the reflectance, spread over the half space. Faded out
	// towards the end of the trace, and eased so sweeping across an edge doesn't step it.
	{
		const float Dt = GetWorld()->GetDeltaSeconds();
		const bool bHit = FlashlightHitCm < 1.0e4f;
		const float Fade = bHit && Near > 0.f ? 1.f - FMath::SmoothStep(3.5f * Near, 6.f * Near, FlashlightHitCm) : 0.f;
		const float Cd = S->FlashlightRoomBounce * FlashlightHitAlbedo * FlashlightMainCd * 0.18f / PI * FlashlightNearScale * Fade;
		FlashlightRoomBounce->SetIntensity(FMath::FInterpTo(FlashlightRoomBounce->Intensity, Cd, Dt, 10.f));
		if (bHit)
		{
			const FVector At = FlashlightHitAt + FlashlightHitNormal * 12.f;
			const FVector Was = FlashlightRoomBounce->GetComponentLocation();
			const bool bFar = FVector::DistSquared(Was, At) > FMath::Square(400.f);
			FlashlightRoomBounce->SetWorldLocationAndRotation(bFar ? At : FMath::VInterpTo(Was, At, Dt, 14.f),
				FMath::RInterpTo(FlashlightRoomBounce->GetComponentRotation(), FlashlightHitNormal.Rotation(), bFar ? 0.f : Dt, 14.f));
		}
	}
	if (!FMath::IsNearlyEqual(Scale, FlashlightNearScale, 0.002f) || !FMath::IsNearlyEqual(HotScale, FlashlightHotScale, 0.002f))
	{
		// Eased, so sweeping the beam off a near edge doesn't step the light.
		FlashlightNearScale = FMath::FInterpTo(FlashlightNearScale, Scale, GetWorld()->GetDeltaSeconds(), 14.f);
		Scale = FlashlightNearScale;
		FlashlightHotScale = FMath::FInterpTo(FlashlightHotScale, HotScale, GetWorld()->GetDeltaSeconds(), 14.f);
		Flashlight->SetIntensity(FlashlightMainCd * Scale * FlashlightHotScale);
		FlashlightSpill->SetIntensity(FlashlightSpillCd * Scale);
	}
}

void ALFBodycamCharacter::TickGunSmokeWisp(float DeltaSeconds)
{
	// After the last shot of a string the hot barrel (and an open chamber at slide lock) keeps smoking a little.
	ULFGunSmokeSubsystem* Smoke = GetWorld()->GetSubsystem<ULFGunSmokeSubsystem>();
	if (!Smoke || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (!bGunVisible)
	{
		if (bThreading)
		{
			Smoke->EndThreads();
			bThreading = false;
		}
		return;
	}
	const ULFGunSmokeSettings& Set = Smoke->GetSettings();
	const float Since = float(GetWorld()->GetTimeSeconds() - LastSmokeShotTime);
	const bool bLocked = IsLocallyControlled() ? WeaponDynamics->IsSlideLocked() : false;

	// The barrel thread: a thin ribbon from the muzzle and the port for 0.25-0.9 s (longer and denser the hotter the barrel),
	// thinning out towards the end.
	const float Heat = FMath::Clamp((BarrelHeat - 1.f) / FMath::Max(Set.ThreadFullHeatShots - 1.f, 0.1f), 0.f, 1.f);
	const float ThreadSeconds = FMath::Lerp(Set.ThreadSecondsMin, Set.ThreadSecondsMax, Heat);
	if (Since >= Set.WispDelay && Since <= Set.WispDelay + ThreadSeconds)
	{
		const float U = (Since - Set.WispDelay) / FMath::Max(ThreadSeconds, 0.01f);
		const float ThreadStrength = FMath::Lerp(0.7f, 1.3f, Heat) * FMath::Pow(1.f - U, 0.6f) * (bLocked ? 1.3f : 1.f);
		FVector TMuzzle, TBore, TPort, TPortDir;
		GetMuzzle(TMuzzle, TBore);
		GetEjectionPort(TPort, TPortDir);
		Smoke->FeedThread(0, TMuzzle + TBore * 0.3f, ThreadStrength, DeltaSeconds);
		Smoke->FeedThread(1, TPort, ThreadStrength * (bLocked ? 0.9f : 0.5f), DeltaSeconds);
		bThreading = true;
	}
	else if (bThreading)
	{
		Smoke->EndThreads();
		bThreading = false;
	}

	if (Since < Set.WispDelay || Since > Set.WispDelay + Set.WispSeconds)
	{
		return;
	}
	const float Fade = 1.f - (Since - Set.WispDelay) / FMath::Max(Set.WispSeconds, 0.01f);
	const float Strength = Fade * (bLocked ? Set.SlideLockWispScale : 1.f);
	WispAccumulator += Set.WispPuffsPerSecond * DeltaSeconds * (bLocked ? 1.5f : 1.f);
	FVector Muzzle, Bore, Port, PortDir;
	GetMuzzle(Muzzle, Bore);
	GetEjectionPort(Port, PortDir);
	while (WispAccumulator >= 1.f)
	{
		WispAccumulator -= 1.f;
		Smoke->EmitWisp(Muzzle + Bore * 0.5f, Bore, Strength);
		// A thinner thread from the ejection port (more of it from an open chamber at slide lock).
		Smoke->EmitWisp(Port, PortDir, Strength * (bLocked ? 0.8f : 0.4f));
	}
}

float ALFBodycamCharacter::PickFlashShutterMs() const
{
	// Night: the range manager's lights-off mode, or (elsewhere) no sun above the horizon.
	const ULFBodycamSettings* S = GetBodycamSettings();
	bool bNight = true;
	if (const ALFRangeManager* Range = ALFRangeManager::Find(GetWorld()))
	{
		bNight = Range->IsNight();
	}
	else
	{
		for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
		{
			const ULightComponent* Sun = It->GetLightComponent();
			if (Sun && Sun->IsVisible() && Sun->Intensity >= 2.f && Sun->GetDirection().Z < -0.05f)
			{
				bNight = false;
				break;
			}
		}
	}
	if (bNight)
	{
		return S->FlashShutterNightMs;
	}
	const ULFGunSmokeSubsystem* Smoke = GetWorld()->GetSubsystem<ULFGunSmokeSubsystem>();
	return Smoke && Smoke->IsIndoor() ? S->FlashShutterIndoorMs : S->FlashShutterDayMs;
}

void ALFBodycamCharacter::PlayShotFX(const FLFShotInfo& Shot)
{
	MuzzleFlash->ShutterMs = PickFlashShutterMs();
	MuzzleFlash->MinLightLumens = GetBodycamSettings()->MuzzleLightLumens;
	MuzzleFlash->LightTempK = GetBodycamSettings()->MuzzleLightTempK;
	MuzzleFlash->LightCandela = GetBodycamSettings()->MuzzleLightCandela;
	MuzzleFlash->LightRadiusCm = GetBodycamSettings()->MuzzleLightRadiusCm;
	MuzzleFlash->LightColor = GetBodycamSettings()->MuzzleLightColor;
	MuzzleFlash->HandLightCandela = GetBodycamSettings()->MuzzleHandLightCandela;
	MuzzleFlash->LightSeconds = GetBodycamSettings()->MuzzleLightSeconds;
	MuzzleFlash->FlameSeconds = GetBodycamSettings()->MuzzleFlameSeconds;
	MuzzleFlash->StarBrightness = GetBodycamSettings()->MuzzleStarBrightness;
	MuzzleFlash->StarScale = GetBodycamSettings()->MuzzleStarScale;
	MuzzleFlash->Flash(Shot);
	if (IsLocallyControlled())
	{
		BodycamRig->AddExposurePump(GetBodycamSettings()->ShotExposureDipEV);
	}
}

void ALFBodycamCharacter::ServerFire_Implementation(FVector_NetQuantize Origin, FVector_NetQuantizeNormal Direction)
{
	// Server-authoritative: the shot must start at this character's muzzle, point roughly where it is looking,
	// and respect the weapon's cyclic rate. Then the server traces from the barrel.
	const UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	const ULFWeaponProfile& Profile = WeaponDynamics->GetProfile();
	if (Now + 0.02 < ServerNextShotTime || GunState != ELFGunState::Ready)
	{
		return;
	}
	ServerNextShotTime = Now + FMath::Max(60.0 / FMath::Max(Profile.CyclicRateRPM, 1.f), Profile.SlideCycleMs * 0.001);

	// Server-side ammunition: a round must be chambered. The slide (or bolt) then strips the next one.
	if (ServerRoundsLoaded - ServerMagRounds <= 0)
	{
		return;
	}
	--ServerRoundsLoaded;
	if (ServerMagRounds > 0)
	{
		--ServerMagRounds;
	}

	FVector ServerMuzzle, ServerBarrel;
	GetMuzzle(ServerMuzzle, ServerBarrel);
	const FVector Dir = FVector(Direction).GetSafeNormal();
	const FVector Look = GetAimRotation().Vector();   // low ready points ~45 deg below the view
	if (FVector::DistSquared(FVector(Origin), ServerMuzzle) > FMath::Square(75.f) || Dir.IsNearlyZero()
		|| FVector::DotProduct(Dir, Look) < FMath::Cos(FMath::DegreesToRadians(bHandgun ? 70.f : 35.f)))
	{
		UE_LOG(LogTemp, Warning, TEXT("LIVE FEED: rejected shot (origin %.0f cm from muzzle, %.1f deg from view)"),
			FVector::Dist(FVector(Origin), ServerMuzzle), FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Dir, Look), -1.f, 1.f))));
		return;
	}

	// The bullet flies as a projectile (LFBallistics): drag and drop, penetration, ricochets. Damage lands as it hits.
	if (ULFBallisticsSubsystem* Ballistics = World->GetSubsystem<ULFBallisticsSubsystem>())
	{
		TWeakObjectPtr<ALFBodycamCharacter> WeakThis(this);
		const FLFAmmo Ammo = FLFAmmo::FromProfile(Profile);
		const float MassKg = Ammo.MassKg();
		Ballistics->Fire(Ammo, FVector(Origin), Dir, this, GetController(),
			[WeakThis, MassKg](const FLFBulletEvent& E)
			{
				if (E.Kind != ELFBulletEventKind::Stop && WeakThis.IsValid())
				{
					// The bullet's energy arriving (the event's own EnergyJ is what it left in the material).
					const float ArrivingJ = 0.5f * MassKg * E.SpeedInMps * E.SpeedInMps;
					WeakThis->MulticastImpactFX(E.Point, E.Normal, E.Dir, uint8(E.Material), uint8(E.Kind),
						uint8(FMath::Clamp(FMath::RoundToInt(ArrivingJ / 10.f), 0, 255)));
				}
			});
	}
	MulticastFireFX();
}

void ALFBodycamCharacter::MulticastImpactFX_Implementation(FVector_NetQuantize Point, FVector_NetQuantizeNormal Normal,
	FVector_NetQuantizeNormal Dir, uint8 Material, uint8 Kind, uint8 Energy10J)
{
	const ELFBallisticMaterial Mat = ELFBallisticMaterial(FMath::Min<uint8>(Material, uint8(ELFBallisticMaterial::Count) - 1));
	const ELFBulletEventKind EventKind = ELFBulletEventKind(FMath::Min<uint8>(Kind, uint8(ELFBulletEventKind::Stop)));
	bool bOwnHoles = false;   // a paper target draws its own
	bool bTyre = false;
	if (ULFGunSmokeSubsystem* Smoke = GetWorld()->GetSubsystem<ULFGunSmokeSubsystem>())
	{
		ELFImpactSurface Surface = ELFImpactSurface::Concrete;
		switch (Mat)
		{
		case ELFBallisticMaterial::Drywall:    Surface = ELFImpactSurface::Drywall; break;
		case ELFBallisticMaterial::Wood:       Surface = ELFImpactSurface::Wood; break;
		case ELFBallisticMaterial::Glass:      Surface = ELFImpactSurface::Glass; break;
		case ELFBallisticMaterial::SheetMetal: Surface = ELFImpactSurface::SheetMetal; break;
		case ELFBallisticMaterial::Steel:      Surface = ELFImpactSurface::Steel; break;
		case ELFBallisticMaterial::Flesh:      Surface = ELFImpactSurface::Flesh; break;
		case ELFBallisticMaterial::Rubber:     Surface = ELFImpactSurface::Rubber; break;
		case ELFBallisticMaterial::Paper:      Surface = ELFImpactSurface::Paper; break;
		case ELFBallisticMaterial::Ceramic:    Surface = ELFImpactSurface::Ceramic; break;
		case ELFBallisticMaterial::Fabric:     Surface = ELFImpactSurface::Fabric; break;
		case ELFBallisticMaterial::Plastic:    Surface = ELFImpactSurface::Plastic; break;
		case ELFBallisticMaterial::Water:      Surface = ELFImpactSurface::Water; break;
		default: break;
		}
		// Panes, mirrors and lamps break (LFBreakables); a bullet through a gap in a broken pane touches nothing.
		FHitResult Struck;
		{
			FCollisionQueryParams Q(SCENE_QUERY_STAT(LFStruck), true);
			Q.bReturnFaceIndex = true;
			GetWorld()->LineTraceSingleByChannel(Struck, FVector(Point) - FVector(Dir) * 5.f, FVector(Point) + FVector(Dir) * 2.f, ECC_Visibility, Q);
		}
		bOwnHoles = Cast<ALFRangeTarget>(Struck.GetActor()) != nullptr;
		bTyre = Struck.GetComponent() && Struck.GetComponent()->ComponentHasTag(TEXT("LF_Tyre"));
		ULFBreakablesSubsystem* Breakables = GetWorld()->GetSubsystem<ULFBreakablesSubsystem>();
		if (EventKind == ELFBulletEventKind::Enter && Breakables && Struck.GetComponent() && !Breakables->Hit(Struck, FVector(Dir)))
		{
			return;
		}
		if (Mat == ELFBallisticMaterial::Glass && Breakables && EventKind != ELFBulletEventKind::Enter && Breakables->bLastWasGap)
		{
			return;
		}
		// The pane's own pieces show the hole; a painted crack would hang in the air once they fall.
		bOwnHoles |= Mat == ELFBallisticMaterial::Glass && Breakables && Breakables->bLastWasPane;
		// Rain-wet ground: the bullet still meets asphalt (and leaves its crater), but what flies up is water, not dust (S2-35).
		if (Surface == ELFImpactSurface::Concrete && Normal.Z > 0.8f && Struck.GetComponent() && Struck.FaceIndex >= 0)
		{
			int32 Section = 0;
			const UMaterialInterface* Ground = Struck.GetComponent()->GetMaterialFromCollisionFaceIndex(Struck.FaceIndex, Section);
			float Wet = 0.f, Puddle = 0.f;
			if (Ground && Ground->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Wet")), Wet)
				&& Ground->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Puddle")), Puddle) && Wet > 0.5f && Puddle > 0.f)
			{
				Surface = ELFImpactSurface::Water;
			}
		}
		// Debris blows out of the face the bullet came through: back towards the shooter on entry, onward on exit.
		Smoke->EmitImpact(FVector(Point), FVector(Normal), Surface);
		static IConsoleVariable* PlaytestVar = IConsoleManager::Get().FindConsoleVariable(TEXT("lf.Playtest"));
		if (PlaytestVar && PlaytestVar->GetInt() > 0)
		{
			UE_LOG(LogTemp, Log, TEXT("CAPTURE impact %s %s at %s %d J"), *UEnum::GetValueAsString(Mat), *FString(EventKind == ELFBulletEventKind::Enter ? TEXT("enter") : EventKind == ELFBulletEventKind::Exit ? TEXT("exit") : EventKind == ELFBulletEventKind::Ricochet ? TEXT("ricochet") : TEXT("stop")),
				*FVector(Point).ToCompactString(), int32(Energy10J) * 10);
			UE_LOG(LogTemp, Log, TEXT("CAPTURE struck %s (%s)"), Struck.GetActor() ? *Struck.GetActor()->GetActorNameOrLabel() : TEXT("?"),
				Struck.GetComponent() ? *GetNameSafe(Struck.FaceIndex >= 0 ? [&Struck]() { int32 I = 0; return Struck.GetComponent()->GetMaterialFromCollisionFaceIndex(Struck.FaceIndex, I); }() : Struck.GetComponent()->GetMaterial(0)) : TEXT("?"));
		}
		if (ULFSoundSubsystem* Sound = GetWorld()->GetSubsystem<ULFSoundSubsystem>())
		{
			const AActor* HitActor = nullptr;
			if (Surface == ELFImpactSurface::Glass)
			{
				// Which pane: a mirror and a window break differently.
				FHitResult Probe;
				FCollisionQueryParams Q(SCENE_QUERY_STAT(LFGlassProbe), true);
				Q.bReturnFaceIndex = true;
				if (GetWorld()->LineTraceSingleByChannel(Probe, FVector(Point) - FVector(Dir) * 5.f, FVector(Point) + FVector(Dir) * 2.f, ECC_Visibility, Q))
				{
					HitActor = Probe.GetActor();
					if (EventKind == ELFBulletEventKind::Enter)
					{
						ShatterTemperedPane(Probe, FVector(Dir));
					}
				}
			}
			Sound->PlayImpact(FVector(Point), Surface, EventKind, Energy10J * 10.f, HitActor);
		}
		if (ULFImpactDebrisSubsystem* Debris = GetWorld()->GetSubsystem<ULFImpactDebrisSubsystem>())
		{
			float EnergyJ = Energy10J * 10.f;
			bool bInk = false;
			if (Surface == ELFImpactSurface::Paper)
			{
				// Paper throws little back at the shooter; most of it leaves out the back with the bullet.
				if (EventKind == ELFBulletEventKind::Enter)
				{
					EnergyJ *= 0.35f;
				}
				FHitResult Probe;
				FCollisionQueryParams Q(SCENE_QUERY_STAT(LFInkProbe), false);
				if (GetWorld()->LineTraceSingleByChannel(Probe, FVector(Point) - FVector(Dir) * 5.f, FVector(Point) + FVector(Dir) * 2.f, ECC_Visibility, Q))
				{
					if (const ALFRangeTarget* T = Cast<ALFRangeTarget>(Probe.GetActor()))
					{
						FVector2D PaperPt;
						bInk = EventKind == ELFBulletEventKind::Enter && T->WorldToPaper(FVector(Point), PaperPt) && ALFRangeTarget::ScoreAt(PaperPt) > 0;
					}
				}
			}
			const bool bUnder = Debris->IsUnderFace(FVector(Point), FVector(Normal));
			bOwnHoles |= bUnder;
			Debris->EmitImpact(FVector(Point), FVector(Normal), FVector(Dir), Surface, EnergyJ, bInk, !bUnder && !bTyre);
		}
	}
	if (ULFBallisticsSubsystem* Ballistics = GetWorld()->GetSubsystem<ULFBallisticsSubsystem>())
	{
		if (!bOwnHoles)
		{
			Ballistics->SpawnImpactDecal(FVector(Point), FVector(Normal), FVector(Dir), Mat, EventKind, bTyre);
		}
	}
}

void ALFBodycamCharacter::MulticastFireFX_Implementation()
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
		RemoteSlideStart = GetWorld()->GetTimeSeconds();
		SpawnBrass();
		EmitGunSmoke();
	}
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
	AimAction = MakeAction(this, TEXT("IA_Aim"), EInputActionValueType::Boolean);
	ReloadAction = MakeAction(this, TEXT("IA_Reload"), EInputActionValueType::Boolean);
	HolsterAction = MakeAction(this, TEXT("IA_Holster"), EInputActionValueType::Boolean);
	CompressedAction = MakeAction(this, TEXT("IA_CompressedReady"), EInputActionValueType::Boolean);
	RangeLightsAction = MakeAction(this, TEXT("IA_RangeLights"), EInputActionValueType::Boolean);
	RangeResetAction = MakeAction(this, TEXT("IA_RangeReset"), EInputActionValueType::Boolean);
	RangeReadoutAction = MakeAction(this, TEXT("IA_RangeReadout"), EInputActionValueType::Boolean);
	LaserAction = MakeAction(this, TEXT("IA_Laser"), EInputActionValueType::Boolean);
	SightViewAction = MakeAction(this, TEXT("IA_SightView"), EInputActionValueType::Boolean);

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
	MappingContext->MapKey(AimAction, EKeys::RightMouseButton);
	MappingContext->MapKey(AimAction, EKeys::Gamepad_LeftTrigger);
	MappingContext->MapKey(ReloadAction, EKeys::R);
	MappingContext->MapKey(ReloadAction, EKeys::Gamepad_FaceButton_Left);
	MappingContext->MapKey(HolsterAction, EKeys::H);
	MappingContext->MapKey(HolsterAction, EKeys::Gamepad_DPad_Down);
	MappingContext->MapKey(CompressedAction, EKeys::V);
	MappingContext->MapKey(CompressedAction, EKeys::Gamepad_DPad_Left);
	MappingContext->MapKey(RangeLightsAction, EKeys::L);
	MappingContext->MapKey(RangeResetAction, EKeys::T);
	MappingContext->MapKey(RangeReadoutAction, EKeys::F1);
	MappingContext->MapKey(LaserAction, EKeys::K);
	MappingContext->MapKey(SightViewAction, EKeys::B);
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
	EIC->BindAction(AimAction, ETriggerEvent::Started, this, &ALFBodycamCharacter::Input_AimStart);
	EIC->BindAction(AimAction, ETriggerEvent::Completed, this, &ALFBodycamCharacter::Input_AimStop);
	EIC->BindAction(ReloadAction, ETriggerEvent::Started, this, &ALFBodycamCharacter::Input_Reload);
	EIC->BindAction(HolsterAction, ETriggerEvent::Started, this, &ALFBodycamCharacter::Input_Holster);
	EIC->BindAction(CompressedAction, ETriggerEvent::Started, this, &ALFBodycamCharacter::Input_Compressed);
	EIC->BindAction(RangeLightsAction, ETriggerEvent::Started, this, &ALFBodycamCharacter::Input_RangeLights);
	EIC->BindAction(RangeResetAction, ETriggerEvent::Started, this, &ALFBodycamCharacter::Input_RangeReset);
	EIC->BindAction(RangeReadoutAction, ETriggerEvent::Started, this, &ALFBodycamCharacter::Input_RangeReadout);
	EIC->BindAction(LaserAction, ETriggerEvent::Started, this, &ALFBodycamCharacter::Input_Laser);
	EIC->BindAction(SightViewAction, ETriggerEvent::Started, this, &ALFBodycamCharacter::Input_SightView);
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
	FVector2D Look = Value.Get<FVector2D>() * S->LookSensitivity;
	Look.Y = S->bInvertLookY ? -Look.Y : Look.Y;
	if (S->bFreeAim && bHandgun && AimAlpha > 0.5f)
	{
		// Free aim: the gun takes the movement first, inside its window; only what goes past turns the view. The
		// window is smaller in sight view, and its edge soft (FreeAimSoftBleed).
		const FVector2D Limit(FMath::Lerp(S->FreeAimYawDeg, S->FreeAimSightYawDeg, SightAlpha),
			FMath::Lerp(S->FreeAimPitchDeg, S->FreeAimSightPitchDeg, SightAlpha));
		FVector2D ToView;
		FreeAim = LFFreeAim::Take(FreeAim, Look, FVector2D(FMath::Max(Limit.X, 0.5f), FMath::Max(Limit.Y, 0.5f)), S->FreeAimSoftBleed, ToView);
		Look = ToView;
	}
	FRotator Rot = Controller->GetControlRotation();
	Rot.Yaw = FRotator::NormalizeAxis(Rot.Yaw + Look.X);
	Rot.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Rot.Pitch) + Look.Y, -S->MaxLookPitch, S->MaxLookPitch);
	Rot.Roll = 0.f;
	Controller->SetControlRotation(Rot);
}

void ALFBodycamCharacter::TickFreeAim(float DeltaSeconds)
{
	// The view follows the gun: the lead decays and the view turns by as much, so where the gun points doesn't move.
	// Not aiming, it folds back into the view quickly.
	const ULFBodycamSettings* S = GetBodycamSettings();
	if (!Controller || FreeAim.IsNearlyZero(1e-4f))
	{
		FreeAim = FVector2D::ZeroVector;
		return;
	}
	const bool bFree = S->bFreeAim && bHandgun && AimAlpha > 0.5f;
	const float Rate = bFree ? S->FreeAimFollowRate : 12.f;
	const FVector2D Take = FreeAim * (1.f - FMath::Exp(-Rate * DeltaSeconds));
	FreeAim -= Take;
	FRotator Rot = Controller->GetControlRotation();
	Rot.Yaw = FRotator::NormalizeAxis(Rot.Yaw + Take.X);
	Rot.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Rot.Pitch) + Take.Y, -S->MaxLookPitch, S->MaxLookPitch);
	Controller->SetControlRotation(Rot);
}

void ALFBodycamCharacter::Input_JumpStart()
{
	if (!bVaulting && !TryVault())
	{
		const UCharacterMovementComponent* Move = GetCharacterMovement();
		if (Move && Move->IsMovingOnGround() && !bIsCrouched && JumpAt < 0.0)
		{
			// The knees bend first (P3-20).
			BodycamRig->AddLandingImpact(FMath::FRandRange(130.f, 165.f));
			JumpAt = GetWorld()->GetTimeSeconds() + 0.17;
		}
		else if (JumpAt < 0.0)
		{
			Jump();
		}
	}
}

bool ALFBodycamCharacter::TryVault()
{
	// Scripted on the host only (no replicated vault yet): a network client jumps instead.
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!HasAuthority() || !Move || !Move->IsMovingOnGround() || bIsCrouched)
	{
		return false;
	}
	UWorld* W = GetWorld();
	const float HH = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float R = GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector Loc = GetActorLocation();
	const float Feet = Loc.Z - HH;
	FVector Fwd = GetActorForwardVector();
	Fwd.Z = 0.f;
	Fwd = Fwd.GetSafeNormal();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(LFVault), false, this);
	// 1. Something in front within reach: a wall, a car bonnet, or a counter with open space under it, so sweep a
	// thin box from knee to chest height.
	FHitResult Face;
	const FVector From(Loc.X, Loc.Y, Feet + 80.f);
	if (!W->SweepSingleByChannel(Face, From, From + Fwd * (R + 60.f), FQuat(FVector::UpVector, FMath::Atan2(Fwd.Y, Fwd.X)), ECC_Visibility,
		FCollisionShape::MakeBox(FVector(2.f, R * 0.6f, 45.f)), Q) || Face.bStartPenetrating || Face.ImpactNormal.Z > 0.5f)
	{
		return false;
	}
	// 2. Its top, 40-125 cm up.
	// Straight ahead (not towards wherever the box touched), 12 cm onto the top.
	const FVector FacePt = FVector(Loc.X, Loc.Y, Face.ImpactPoint.Z) + Fwd * (Face.Distance + 2.f + 12.f);
	FHitResult Top;
	if (!W->LineTraceSingleByChannel(Top, FVector(FacePt.X, FacePt.Y, Feet + 140.f), FVector(FacePt.X, FacePt.Y, Feet + 30.f), ECC_Visibility, Q)
		|| Top.bStartPenetrating)
	{
		return false;
	}
	const float TopZ = Top.ImpactPoint.Z;
	if (TopZ - Feet < 40.f || TopZ - Feet > 125.f)
	{
		return false;
	}
	// 3. Open above the top (not a wall), out to the far side.
	const float Over = TopZ + 25.f;
	if (W->LineTraceTestByChannel(FVector(Loc.X, Loc.Y, Over), FVector(FacePt.X, FacePt.Y, Over) + Fwd * 100.f, ECC_Visibility, Q))
	{
		return false;
	}
	// 4. The far edge: the first spot past the face where the ground is 30 cm or more below the top.
	FVector Land = FVector::ZeroVector;
	for (float D = 25.f; D <= 110.f; D += 15.f)
	{
		const FVector P = FacePt - Fwd * 12.f + Fwd * D;
		FHitResult Down;
		if (W->LineTraceSingleByChannel(Down, FVector(P.X, P.Y, TopZ + 10.f), FVector(P.X, P.Y, TopZ - 220.f), ECC_Visibility, Q)
			&& Down.ImpactPoint.Z < TopZ - 30.f && Down.ImpactNormal.Z > 0.7f)
		{
			Land = Down.ImpactPoint + Fwd * (R + 10.f);
			break;
		}
	}
	if (Land.IsZero())
	{
		return false;
	}
	FHitResult Floor;
	if (!W->LineTraceSingleByChannel(Floor, FVector(Land.X, Land.Y, TopZ + 10.f), FVector(Land.X, Land.Y, TopZ - 220.f), ECC_Visibility, Q))
	{
		return false;
	}
	const FVector End(Land.X, Land.Y, Floor.ImpactPoint.Z + HH + 2.f);
	if (W->OverlapAnyTestByChannel(End, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(R, HH), Q))
	{
		return false;
	}
	bVaulting = true;
	bVaultPlanted = false;
	VaultTime = 0.f;
	VaultDir = Fwd;
	VaultStart = Loc;
	VaultTop = FVector(FacePt.X, FacePt.Y, TopZ + HH + 8.f);
	VaultEnd = End;
	Move->StopMovementImmediately();
	Move->SetMovementMode(MOVE_None);
	return true;
}

void ALFBodycamCharacter::TickVault(float DeltaSeconds)
{
	// 0.28 s up onto the hand (the body rises fast, then hangs), 0.34 s over and down (slow, then falling).
	constexpr float Up = 0.28f, Down = 0.34f;
	VaultTime += DeltaSeconds;
	FVector P;
	if (VaultTime < Up)
	{
		const float A = VaultTime / Up;
		P = FMath::Lerp(VaultStart, VaultTop, A);
		P.Z = FMath::Lerp(VaultStart.Z, VaultTop.Z, 1.f - FMath::Square(1.f - A));
	}
	else
	{
		if (!bVaultPlanted)
		{
			// The hand takes the weight: the chest camera jolts down.
			bVaultPlanted = true;
			BodycamRig->AddLandingImpact(180.f);
		}
		const float A = FMath::Min((VaultTime - Up) / Down, 1.f);
		P = FMath::Lerp(VaultTop, VaultEnd, A);
		P.Z = FMath::Lerp(VaultTop.Z, VaultEnd.Z, A * A);
	}
	SetActorLocation(P);
	if (VaultTime >= Up + Down)
	{
		bVaulting = false;
		UCharacterMovementComponent* Move = GetCharacterMovement();
		Move->SetMovementMode(MOVE_Walking);
		Move->Velocity = VaultDir * 220.f;
		BodycamRig->AddLandingImpact(FMath::Max(300.f, (VaultTop.Z - VaultEnd.Z) * 4.f));
	}
}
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

// ---------------------------------------------------------------------------------------------------------------------
// Handgun: states, pose, slide, brass
// ---------------------------------------------------------------------------------------------------------------------

void ALFBodycamCharacter::SetupPistol()
{
	const ULFBodycamSettings* S = GetBodycamSettings();
	// The LF-9 when it is selected and imported; the old template pistol otherwise.
	USkeletalMesh* Pistol = S->bUseLF9 ? S->LF9Mesh.LoadSynchronous() : nullptr;
	if (S->bUseLF9 && !Pistol)
	{
		UE_LOG(LogTemp, Warning, TEXT("LIVE FEED: LF-9 mesh missing (run Scripts/import_lf9.py); using the old pistol."));
	}
	bLF9 = Pistol != nullptr;
	if (!Pistol)
	{
		Pistol = S->PistolMesh.LoadSynchronous();
	}
	UClass* Anim = S->PistolBodyAnimClass.LoadSynchronous();
	// Full-body locomotion keeps the Blueprint's anim graph: the pistol hold is the arms layer in ULFBodyMeshComponent.
	if (!Pistol || (!Anim && !bExternalLocomotion) || !GetMesh()->DoesSocketExist(S->RifleGripSocket))
	{
		UE_LOG(LogTemp, Warning, TEXT("LIVE FEED: pistol mesh, pistol animation or %s socket missing; using the rifle."), *S->RifleGripSocket.ToString());
		return;
	}
	if (!WeaponMount->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, S->RifleGripSocket))
	{
		return;
	}
	PistolMesh->SetSkinnedAssetAndUpdate(Pistol);
	// The LF-9 carries its own materials (one per part); the old pistol gets M_DutyPistol.
	UMaterialInterface* GunMat = bLF9 ? nullptr : S->PistolMaterial.LoadSynchronous();
	if (GunMat)
	{
		PistolMesh->SetMaterial(0, GunMat);
	}
	PistolMesh->SetRelativeTransform(GetPistolMeshRelative());
	if (GetNetMode() != NM_DedicatedServer)
	{
		if (!PistolVisual)
		{
			PistolVisual = NewObject<ULFGunMeshComponent>(this, TEXT("PistolVisual"));
			PistolVisual->SetupAttachment(PistolMesh);
			PistolVisual->RegisterComponent();
		}
		PistolVisual->Follow(PistolMesh);
	}
	// The gun sits a little low in the hand (web high under the beavertail); GetHandgunIK moves the hand to match.
	WeaponMount->SetRelativeLocation(S->PistolInHandOffsetCm);
	if (!bExternalLocomotion)
	{
		GetMesh()->SetAnimInstanceClass(Anim);
	}
	bHandgun = true;
	if (PistolMesh->GetBoneIndex(TEXT("Slide")) != INDEX_NONE)
	{
		SlideRestLocation = PistolMesh->GetBoneLocationByName(TEXT("Slide"), EBoneSpaces::ComponentSpace);
	}
	if (PistolMesh->GetBoneIndex(TEXT("Trigger")) != INDEX_NONE)
	{
		TriggerRestLocation = PistolMesh->GetBoneLocationByName(TEXT("Trigger"), EBoneSpaces::ComponentSpace);
	}
	if (PistolMesh->GetBoneIndex(TEXT("Barrel")) != INDEX_NONE)
	{
		BarrelRestLocation = PistolMesh->GetBoneLocationByName(TEXT("Barrel"), EBoneSpaces::ComponentSpace);
	}
	if (PistolMesh->GetBoneIndex(TEXT("Magazine")) != INDEX_NONE)
	{
		MagazineRestLocation = PistolMesh->GetBoneLocationByName(TEXT("Magazine"), EBoneSpaces::ComponentSpace);
	}
	if (bLF9 && PistolMesh->GetBoneIndex(TEXT("RearSightNotch")) != INDEX_NONE)
	{
		LF9NotchInMesh = PistolMesh->GetBoneLocationByName(TEXT("RearSightNotch"), EBoneSpaces::ComponentSpace);
		LF9FrontInMesh = PistolMesh->GetBoneIndex(TEXT("FrontSightTop")) != INDEX_NONE
			? PistolMesh->GetBoneLocationByName(TEXT("FrontSightTop"), EBoneSpaces::ComponentSpace) : LF9NotchInMesh + FVector(0.f, 16.5f, 0.f);
	}
	if (bLF9 && GetNetMode() != NM_DedicatedServer)
	{
		// The LF-9's parts each have their own material slot: find the magazine's.
		const TArray<FSkeletalMaterial>& Slots = Pistol->GetMaterials();
		for (int32 i = 0; i < Slots.Num(); ++i)
		{
			if (Slots[i].MaterialSlotName.ToString().Contains(TEXT("Magazine"))
				|| (Slots[i].MaterialInterface && Slots[i].MaterialInterface->GetName().Contains(TEXT("Magazine"))))
			{
				MagazineSlot = i;
				break;
			}
		}
		if (MagazineSlot == INDEX_NONE)
		{
			UE_LOG(LogTemp, Warning, TEXT("LIVE FEED: LF-9 has no Magazine material slot; the reload shows no separate magazine."));
		}
		else if (!HandMagazine)
		{
			HandMagazine = MakeMagazineOnly(this, TEXT("HandMagazine"));
			HandMagazine->SetupAttachment(PistolMesh);
			HandMagazine->RegisterComponent();
			HandMagazine->SetVisibility(false);
		}
	}
	if (HasAuthority())
	{
		GunState = ELFGunState::Ready;
	}
}

void ALFBodycamCharacter::SetGunState(ELFGunState NewState)
{
	GunState = NewState;
	GunStateTime = 0.f;
	bReloadApplied = false;
	if (!HasAuthority())
	{
		ServerSetGunState(NewState, bReloadTactical);
	}
}

void ALFBodycamCharacter::ServerSetGunState_Implementation(ELFGunState NewState, bool bTactical)
{
	// Accept only transitions a player can start; the timeline itself finishes them on every machine.
	const bool bOk = (NewState == ELFGunState::Reloading && GunState == ELFGunState::Ready)
		|| (NewState == ELFGunState::Holstering && GunState == ELFGunState::Ready && bHandgun)
		|| (NewState == ELFGunState::Drawing && GunState == ELFGunState::Holstered && bHandgun);
	if (bOk)
	{
		bReloadTactical = bTactical;
		GunState = NewState;
		GunStateTime = 0.f;
		bReloadApplied = false;
	}
}

void ALFBodycamCharacter::OnRep_GunState()
{
	GunStateTime = 0.f;
	bReloadApplied = false;
}

void ALFBodycamCharacter::ServerSetAim_Implementation(bool bAim, bool bCompressed)
{
	bAimHeld = bAim;
	bCompressedReady = bCompressed;
	UpdateMovementSpeed();
}

void ALFBodycamCharacter::SetAimHeld(bool bAim)
{
	bAimHeld = bAim;
	UpdateMovementSpeed();
	if (!HasAuthority())
	{
		ServerSetAim(bAimHeld, bCompressedReady);
	}
}

void ALFBodycamCharacter::SetCompressed(bool bCompressed)
{
	bCompressedReady = bCompressed;
	if (!HasAuthority())
	{
		ServerSetAim(bAimHeld, bCompressedReady);
	}
}

void ALFBodycamCharacter::Input_AimStart() { SetAimHeld(true); }
void ALFBodycamCharacter::Input_AimStop() { SetAimHeld(false); }
void ALFBodycamCharacter::Input_Compressed() { SetCompressed(!bCompressedReady); }

void ALFBodycamCharacter::Input_RangeLights()
{
	// Lighting is local: each player can check the dark on their own screen.
	if (ALFRangeManager* Range = ALFRangeManager::Find(GetWorld()))
	{
		Range->ToggleNight();
	}
}

void ALFBodycamCharacter::Input_RangeReset()
{
	ShotCount = 0;
	LastShotTime = -1.0;
	LastSplit = 0.f;
	ServerResetRange();
}

void ALFBodycamCharacter::Input_RangeReadout() { bRangeReadout = !bRangeReadout; }
void ALFBodycamCharacter::Input_Laser() { bLaserOn = !bLaserOn; }
void ALFBodycamCharacter::Input_SightView() { SetSightView(!bSightView); }

void ALFBodycamCharacter::SetSightView(bool bOn)
{
	bSightView = bOn;
	if (GConfig)
	{
		GConfig->SetBool(LFSightView::Section, LFSightView::Key, bOn, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

FVector ALFBodycamCharacter::GetSightEye() const
{
	const ULFBodycamSettings* S = GetBodycamSettings();
	const FQuat BodyQ = FRotator(0.f, GetActorRotation().Yaw, 0.f).Quaternion();
	return GetMesh()->GetBoneLocation(TEXT("head")) + BodyQ.RotateVector(S->EyeOffsetFromHead + S->SightViewEyeTrim) + GetSightLeanShift() - GetBodyShift();
}

FVector ALFBodycamCharacter::GetSightLeanShift() const
{
	const float Lean = IsLocallyControlled() && BodycamRig ? BodycamRig->GetCurrentLean() * SightAlpha : 0.f;
	return FRotator(0.f, GetActorRotation().Yaw, 0.f).RotateVector(FVector(0.f, Lean * GetBodycamSettings()->LeanDistanceCm, -4.f * FMath::Abs(Lean)));
}

FVector ALFBodycamCharacter::GetWallPush() const
{
	return IsLocallyControlled() && BodycamRig ? BodycamRig->GetWallPush() : FVector::ZeroVector;
}

FVector ALFBodycamCharacter::GetBodyShift() const
{
	const ULFBodyMeshComponent* Own = Cast<ULFBodyMeshComponent>(GetMesh());
	return Own ? Own->GetBodyShift() : FVector::ZeroVector;
}

FVector ALFBodycamCharacter::GetWallShift() const
{
	const FVector Push = GetWallPush();
	return Push - FVector(0.f, 0.f, 0.7f * Push.Size() * (1.f - SightAlpha));   // not down the sights: they stay on the eye
}

FVector ALFBodycamCharacter::GetSightEyeForView() const
{
	return bHandgunPoseValid ? SightEyeUsed + (GetActorLocation() - PoseActorLocation) : GetSightEye();
}

void ALFBodycamCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	if (LaserDotActor)
	{
		LaserDotActor->Destroy();
		LaserDotActor = nullptr;
	}
	Super::EndPlay(Reason);
}

void ALFBodycamCharacter::SpawnLaserDot()
{
	if (LaserDotActor || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	FActorSpawnParameters P;
	P.Owner = this;
	P.ObjectFlags |= RF_Transient;
	LaserDotActor = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, P);
	if (!LaserDotActor)
	{
		return;
	}
	LaserDotActor->SetReplicates(false);
	LaserDot = NewObject<UStaticMeshComponent>(LaserDotActor, TEXT("LaserDot"));
	LaserDot->SetMobility(EComponentMobility::Movable);
	LaserDot->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	LaserDot->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LaserDot->SetCastShadow(false);
	if (UMaterialInterface* DotMat = GetBodycamSettings()->LaserDotMaterial.LoadSynchronous())
	{
		LaserDot->SetMaterial(0, DotMat);   // now, so its shaders are ready before the first K press
	}
	LaserDotActor->SetRootComponent(LaserDot);
	LaserDot->RegisterComponent();
	LaserGlow = NewObject<UPointLightComponent>(LaserDotActor, TEXT("LaserGlow"));
	LaserGlow->SetMobility(EComponentMobility::Movable);
	LaserGlow->SetIntensityUnits(ELightUnits::Lumens);
	LaserGlow->SetLightColor(FLinearColor(0.12f, 1.f, 0.18f));
	LaserGlow->SetAttenuationRadius(25.f);
	LaserGlow->SetCastShadows(false);
	LaserGlow->SetupAttachment(LaserDot);
	LaserGlow->RegisterComponent();
	LaserDot->SetVisibility(false);
	LaserGlow->SetVisibility(false);
}

void ALFBodycamCharacter::UpdateLaser()
{
	// Green laser module under the dust cover, zeroed to cross the bore at LaserZeroMetres. The dot is where the beam
	// lands; it grows ~1 mm per metre (beam divergence). There is no visible beam: a real one only shows in smoke.
	const ULFBodycamSettings* S = GetBodycamSettings();
	if (!LaserDot || !LaserGlow)
	{
		return;
	}
	const bool bShow = bHandgun && bLaserOn && bGunVisible && IsLocallyControlled();
	bool bDot = false;
	if (bShow)
	{
		FVector Muzzle, Bore;
		GetMuzzle(Muzzle, Bore);
		const FTransform Gun = GunMesh()->GetComponentTransform();
		// Gun mesh frame: +Y barrel, +Z up, -X right.
		const FVector Module = Muzzle + Gun.TransformVectorNoScale(FVector(-S->LaserFromMuzzle.X, S->LaserFromMuzzle.Y, S->LaserFromMuzzle.Z));
		const FVector Beam = ((Muzzle + Bore * S->LaserZeroMetres * 100.f) - Module).GetSafeNormal();
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(LFLaser), true, this);
		if (GetWorld()->LineTraceSingleByChannel(Hit, Module, Module + Beam * 10000.f, ECC_Visibility, Params))
		{
			const float Metres = Hit.Distance * 0.01f;
			const float DotCm = FMath::Max(S->LaserDotBaseCm + S->LaserDotCmPerMetre * Metres, S->LaserBloomMrad * Metres * 0.1f);
			// A ball centred just in front of the surface: from the gun it reads as a flat round dot.
			LaserDot->SetWorldLocation(Hit.ImpactPoint + Hit.ImpactNormal * 0.1f);
			LaserDot->SetWorldScale3D(FVector(DotCm / 100.f));
			LaserGlow->SetWorldLocation(Hit.ImpactPoint + Hit.ImpactNormal * 2.f);
			LaserGlow->SetIntensity(S->LaserGlowLumens);
			bDot = true;
		}
	}
	LaserDot->SetVisibility(bDot);
	LaserGlow->SetVisibility(bDot);
}

void ALFBodycamCharacter::ServerResetRange_Implementation()
{
	for (TActorIterator<ALFRangeTarget> It(GetWorld()); It; ++It)
	{
		It->ClearHoles();
	}
}

void ALFBodycamCharacter::Input_Reload()
{
	TryStartReload();
}

bool ALFBodycamCharacter::TryStartReload()
{
	if (GunState != ELFGunState::Ready)
	{
		return false;
	}
	if (!WeaponDynamics->CanReload())
	{
		ReloadNotice = WeaponDynamics->GetReloadBlockReason();
		ReloadRefusedTime = GetWorld()->GetTimeSeconds();
		return false;
	}
	bReloadTactical = WeaponDynamics->IsTacticalReload();
	SetGunState(ELFGunState::Reloading);
	return true;
}

const FString& ALFBodycamCharacter::GetReloadNotice(float& OutAge) const
{
	OutAge = ReloadRefusedTime < 0.0 ? -1.f : float(GetWorld()->GetTimeSeconds() - ReloadRefusedTime);
	return ReloadNotice;
}

void ALFBodycamCharacter::Input_Holster()
{
	if (!bHandgun)
	{
		return;
	}
	if (GunState == ELFGunState::Ready)
	{
		SetGunState(ELFGunState::Holstering);
	}
	else if (GunState == ELFGunState::Holstered)
	{
		SetGunState(ELFGunState::Drawing);
	}
}

void ALFBodycamCharacter::ServerAmmoReload(bool bTactical)
{
	// Mirror of ULFWeaponDynamicsComponent::Reload for validation.
	int32 Best = INDEX_NONE;
	for (int32 i = 0; i < ServerSpareMags.Num(); ++i)
	{
		if (Best == INDEX_NONE || ServerSpareMags[i] > ServerSpareMags[Best]) { Best = i; }
	}
	if (Best == INDEX_NONE || ServerSpareMags[Best] <= ServerMagRounds)
	{
		return;
	}
	int32 Chamber = ServerRoundsLoaded - ServerMagRounds;
	const int32 NewMag = ServerSpareMags[Best];
	ServerSpareMags.RemoveAt(Best);
	if (ServerMagRounds > 0)
	{
		ServerSpareMags.Add(ServerMagRounds);
	}
	ServerMagRounds = NewMag;
	if (Chamber <= 0 && ServerMagRounds > 0)
	{
		--ServerMagRounds;
		Chamber = 1;
	}
	ServerRoundsLoaded = ServerMagRounds + Chamber;
	if (bInfiniteMagazines)
	{
		ServerSpareMags.Init(WeaponDynamics->GetProfile().MagazineCapacity, FMath::Max(WeaponDynamics->GetProfile().SpareMagazines, 1));
	}
}

void ALFBodycamCharacter::TickGunState(float DeltaSeconds)
{
	const ULFBodycamSettings* S = GetBodycamSettings();
	const ULFWeaponProfile& P = WeaponDynamics->GetProfile();
	GunStateTime += DeltaSeconds;
	switch (GunState)
	{
	case ELFGunState::Drawing:
		if (GunStateTime >= S->DrawSeconds) { GunState = ELFGunState::Ready; GunStateTime = 0.f; }
		break;
	case ELFGunState::Holstering:
		if (GunStateTime >= S->HolsterSeconds) { GunState = ELFGunState::Holstered; GunStateTime = 0.f; }
		break;
	case ELFGunState::Reloading:
	{
		const float Duration = bReloadTactical ? P.TacticalReloadSeconds : P.EmptyReloadSeconds;
		if (!bReloadApplied && GunStateTime >= 0.75f * Duration)
		{
			// Magazine seated (and, from slide lock, the slide released).
			bReloadApplied = true;
			if (IsLocallyControlled())
			{
				WeaponDynamics->Reload();
			}
			if (HasAuthority())
			{
				ServerAmmoReload(bReloadTactical);
			}
		}
		if (GunStateTime >= Duration) { GunState = ELFGunState::Ready; GunStateTime = 0.f; }
		break;
	}
	default:
		break;
	}
}

namespace LFHandgun
{
	struct FPose
	{
		FVector Loc = FVector::ZeroVector;   // grip, body frame
		FQuat Rot = FQuat::Identity;         // gun frame (Y = barrel, Z = up), body frame
	};

	FQuat GunQuat(const FRotator& BarrelRot)
	{
		const FRotationMatrix M(BarrelRot);
		return FRotationMatrix::MakeFromYZ(M.GetUnitAxis(EAxis::X), M.GetUnitAxis(EAxis::Z)).ToQuat();
	}

	FPose Make(const FVector& Loc, const FRotator& BarrelRot)
	{
		return FPose{ Loc, GunQuat(BarrelRot) };
	}

	FPose Blend(const FPose& A, const FPose& B, float T)
	{
		T = FMath::Clamp(T, 0.f, 1.f);
		return FPose{ FMath::Lerp(A.Loc, B.Loc, T), FQuat::Slerp(A.Rot, B.Rot, T).GetNormalized() };
	}

	float Phase(float X, float A, float B)
	{
		return FMath::SmoothStep(0.f, 1.f, FMath::Clamp((X - A) / FMath::Max(B - A, 1e-4f), 0.f, 1.f));
	}
}

/** The reload's beats, as fractions of its length: release, old magazine clear, new one in hand, off the belt, under the well,
 *  seated, hand off it. The rounds count at 0.75 (TickGunState). */
namespace LFReload
{
	constexpr float ReleaseU = 0.13f, DropU = 0.19f, GraspU = 0.31f, LiftU = 0.34f, LinedUpU = 0.52f, SeatU = 0.61f, LetGoU = 0.635f;
}

USkeletalMeshComponent* ALFBodycamCharacter::MakeMagazineOnly(UObject* Outer, FName Name) const
{
	// A copy of the gun mesh in its reference pose (magazine seated) with every part but the magazine hidden.
	USkeletalMeshComponent* M = NewObject<USkeletalMeshComponent>(Outer, Name);
	M->SetSkinnedAssetAndUpdate(PistolMesh->GetSkinnedAsset());
	M->SetAnimationMode(EAnimationMode::AnimationCustomMode);
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->SetGenerateOverlapEvents(false);
	M->SetCastShadow(true);
	const int32 NumSlots = PistolMesh->GetSkinnedAsset()->GetMaterials().Num();
	for (int32 Lod = 0; Lod < FMath::Max(M->GetNumLODs(), 1); ++Lod)
	{
		for (int32 i = 0; i < NumSlots; ++i)
		{
			M->ShowMaterialSection(i, i, i == MagazineSlot, Lod);
		}
	}
	return M;
}

void ALFBodycamCharacter::DropOldMagazine(const FTransform& MeshWorld, const FVector& Velocity)
{
	// The empty magazine falls free of the gun as its own object: a physics box the size of the magazine carrying the
	// magazine-only mesh. It bounces off the floor and is cleaned up after DroppedMagazineLifeSeconds. Cosmetic: each
	// machine drops its own.
	const ULFBodycamSettings* S = GetBodycamSettings();
	UWorld* World = GetWorld();
	if (!World || GetNetMode() == NM_DedicatedServer || MagazineSlot == INDEX_NONE)
	{
		return;
	}
	const FVector Down = S->LF9MagazineDropDir.GetSafeNormal();
	const FQuat MagQ = FRotationMatrix::MakeFromZY(-Down, FVector(0.f, 1.f, 0.f)).ToQuat();   // mag frame in the mesh
	const FVector CentreMesh = S->LF9MagTopCm + Down * (0.5f * S->LF9MagLengthCm);
	const FTransform BoxInMesh(MagQ, CentreMesh);
	const FTransform BoxWorld = BoxInMesh * MeshWorld;

	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.ObjectFlags |= RF_Transient;
	AActor* Mag = World->SpawnActor<AActor>(AActor::StaticClass(), BoxWorld, P);
	if (!Mag)
	{
		return;
	}
	Mag->SetReplicates(false);
	UBoxComponent* Box = NewObject<UBoxComponent>(Mag, TEXT("MagBody"));
	// 27 x 20 mm body (33 x 25 base plate), along the magazine's own axes.
	Box->SetBoxExtent(FVector(1.15f, 1.45f, 0.5f * S->LF9MagLengthCm));
	Box->SetCollisionProfileName(TEXT("PhysicsActor"));
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Box->SetHiddenInGame(true);
	Box->BodyInstance.bUseCCD = true;
	Mag->SetRootComponent(Box);
	Box->SetWorldTransform(BoxWorld);
	Box->RegisterComponent();
	USkeletalMeshComponent* Visual = MakeMagazineOnly(Mag, TEXT("MagVisual"));
	Visual->SetupAttachment(Box);
	Visual->SetRelativeTransform(BoxInMesh.Inverse());
	Visual->RegisterComponent();
	Box->SetSimulatePhysics(true);
	Box->SetMassOverrideInKg(NAME_None, 0.09f, true);   // an empty 17-round steel magazine, ~90 g
	Box->SetPhysicsLinearVelocity(Velocity);
	Box->SetPhysicsAngularVelocityInDegrees(MeshWorld.TransformVectorNoScale(FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-60.f, 60.f), 0.f)));
	Mag->SetLifeSpan(S->DroppedMagazineLifeSeconds);
	MagState.DroppedMag = Mag;
}

void ALFBodycamCharacter::UpdateReloadMagazines(float U, float D, const FTransform& BodyFrame)
{
	// The reload, LF-9 (U = 0..1 over the reload's D seconds):
	//  0.13-0.19  the magazine release: the empty magazine slides out of the well under gravity, then drops free as
	//             its own physics object (DropOldMagazine).
	//  0.36-0.42  the support hand, at the belt pouch, takes the new magazine (HandMagazine shows from here).
	//  0.42-0.60  it brings it up in front of the chest lens and lines it up ReloadMagApproachCm below the magwell.
	//  0.60-0.72  it pushes it up the well, overtravels 1.5 mm as it seats, and lets go. The gun's own magazine
	//             (seated) takes over at 0.72; the rounds count at 0.75 (the slide release if it was locked open).
	const ULFBodycamSettings* S = GetBodycamSettings();
	using namespace LFHandgun;
	const FVector Down = S->LF9MagazineDropDir.GetSafeNormal();
	const FTransform MeshWorld = GetPistolMeshRelative() * HandgunGrip;   // the gun this frame (as the IK will place it)
	const FQuat MagQ = FRotationMatrix::MakeFromZY(-Down, FVector(0.f, 1.f, 0.f)).ToQuat();
	const FTransform MagFrameInMesh(MagQ, S->LF9MagTopCm);   // the magazine's own frame, seated, in the gun mesh

	MagState.Phase = U;
	MagState.bGunMagVisible = true;
	MagState.bHandMagVisible = false;
	MagState.HandMagOutCm = 0.f;
	MagazineDropCm = 0.f;

	using namespace LFReload;
	if (U >= ReleaseU && U < DropU)
	{
		const float Fall = (U - ReleaseU) * D;
		MagazineDropCm = 0.5f * 981.f * Fall * Fall;
	}
	if (U >= DropU && !MagState.bOldMagDropped)
	{
		MagState.bOldMagDropped = true;
		const float Fall = (DropU - ReleaseU) * D;
		const FTransform Out = FTransform(Down * 0.5f * 981.f * Fall * Fall) * MeshWorld;
		DropOldMagazine(Out, MeshWorld.TransformVectorNoScale(Down) * (981.f * Fall) + GetVelocity());
	}
	MagState.bGunMagVisible = U < DropU || U >= LetGoU;

	// The new magazine, as a transform of the magazine-only mesh relative to the gun mesh (identity = seated).
	FTransform Rel = FTransform::Identity;
	bool bShow = false;
	if (U >= GraspU && U < LetGoU)
	{
		bShow = true;
		// At the pouch: upright on the belt, front facing forward, held so the hand point is at MagPouch.
		const FQuat BodyQ = BodyFrame.GetRotation();
		// Magazine frame in the pouch: Z up, Y forward, X to the body's left (as in the gun, muzzle forward).
		const FQuat PouchQ = FRotationMatrix::MakeFromZY(BodyQ.GetUpVector(), BodyQ.GetForwardVector()).ToQuat();
		const FVector HandW = BodyFrame.TransformPosition(S->MagPouch);
		const FVector PouchTop = HandW - PouchQ.RotateVector(S->LF9HandOnMagCm);
		const FTransform PouchMagWorld(PouchQ, PouchTop);
		const FTransform PouchRel = MagFrameInMesh.Inverse() * PouchMagWorld * MeshWorld.Inverse();
		// Lined up below the magwell, and on the way in.
		const float Approach = S->ReloadMagApproachCm;
		float Out = Approach;
		if (U >= LinedUpU)
		{
			const float In = Phase(U, LinedUpU, SeatU);
			Out = FMath::Lerp(Approach, 0.f, In);
			if (U >= SeatU)
			{
				// Seat: a short overtravel past the catch and back.
				Out = -0.15f * FMath::Sin(PI * FMath::Clamp((U - SeatU) / (LetGoU - SeatU), 0.f, 1.f));
			}
		}
		const FTransform LinedRel(Down * Out);
		if (U < LiftU)
		{
			Rel = PouchRel;
		}
		else
		{
			// Up from the belt to below the magwell: a smooth blend, bowed out in front of the chest so neither the
			// hand nor the magazine passes through the body.
			const float A = Phase(U, LiftU, LinedUpU);
			Rel.Blend(PouchRel, LinedRel, A);
			const FVector Bow = MeshWorld.InverseTransformVectorNoScale(BodyFrame.GetRotation().GetForwardVector()) * (14.f * FMath::Sin(PI * A));
			Rel.AddToTranslation(Bow);
		}
		MagState.HandMagOutCm = U >= LiftU ? Out : Approach + 20.f;
	}
	MagState.bHandMagVisible = bShow;

	const FTransform MagMeshWorld = Rel * MeshWorld;
	const FTransform MagFrameWorld = MagFrameInMesh * MagMeshWorld;
	MagState.HandMagTopWorld = MagFrameWorld.GetLocation();
	// Before it has the magazine the hand is on its way to the pouch.
	MagState.HandOnMagWorld = U < GraspU ? BodyFrame.TransformPosition(S->MagPouch) : MagFrameWorld.TransformPosition(S->LF9HandOnMagCm);
	if (!bReloadTactical && U >= LetGoU)
	{
		// From under the seated magazine round the left side to the top of the slide, then back with it.
		const FVector Under = MeshWorld.TransformPosition(MagFrameInMesh.TransformPosition(S->LF9HandOnMagCm));
		const FVector Beside = MeshWorld.TransformPosition(FVector(11.f, -4.f, 3.f));
		const float Pull = Phase(U, 0.71f, 0.75f);
		const FVector Over = MeshWorld.TransformPosition(FVector(6.5f, -4.f - 3.f * Pull, 10.f));
		const float A = Phase(U, LetGoU, 0.71f);
		MagState.HandOnMagWorld = FMath::Lerp(FMath::Lerp(Under, Beside, A), FMath::Lerp(Beside, Over, A), A);
	}
	MagState.HandMagTopInBody = BodyFrame.InverseTransformPosition(MagState.HandMagTopWorld);
	if (HandMagazine)
	{
		HandMagazine->SetRelativeTransform(Rel);
		HandMagazine->SetVisibility(bShow && bGunVisible);
	}
}

FTransform ALFBodycamCharacter::ApplyObstruction(const FTransform& InGrip, const FTransform& BodyFrame, float DeltaSeconds)
{
	const ULFBodycamSettings* S = GetBodycamSettings();
	// Wall tuck first: from the camera, how close the wall ahead is; the gun goes back and tips up into compressed ready.
	float TuckTarget = 0.f;
	const FQuat ViewQ = GetAimRotation().Quaternion();
	if (S->bWallTuck && bGunVisible && BodycamCamera && GetWorld())
	{
		const FVector From = BodycamCamera->GetComponentLocation();
		FCollisionQueryParams P(SCENE_QUERY_STAT(LFWallTuck), false, this);
		FHitResult Hit;
		if (GetWorld()->SweepSingleByChannel(Hit, From, From + ViewQ.GetForwardVector() * S->WallTuckLengthCm, FQuat::Identity,
			ECC_Visibility, FCollisionShape::MakeSphere(S->WallTuckRadiusCm), P))
		{
			TuckTarget = FLFObstruction::TuckAlpha(Hit.bStartPenetrating ? 0.f : Hit.Distance, S->WallTuckNearCm, S->WallTuckLengthCm);
		}
	}
	WallTuckAlpha = FMath::FInterpTo(WallTuckAlpha, TuckTarget, DeltaSeconds, S->ObstructionBlendSpeed * (TuckTarget > WallTuckAlpha ? 1.5f : 1.f));
	const bool bPressOut = GunState == ELFGunState::Ready
		&& (bFireHeld || GetWorld()->GetTimeSeconds() < PendingShotUntil || (LastShotTime >= 0.0 && GetWorld()->GetTimeSeconds() - LastShotTime < 0.8));
	PressOutAlpha = FMath::FInterpTo(PressOutAlpha, bPressOut ? 1.f : 0.f, DeltaSeconds, bPressOut ? 16.f : 4.f);
	// Changing magazines close to a wall, the gun stays in front of the chest (S2-31).
	const float Keep = GunState == ELFGunState::Reloading ? 0.4f : 1.f;
	const float TuckEase = FMath::SmoothStep(0.f, 1.f, WallTuckAlpha) * Keep;
	const FTransform Grip = FLFObstruction::ApplyTuck(InGrip, TuckEase, ViewQ, S->WallTuckOffsetCm, S->WallTuckPitchDeg * FMath::Lerp(1.f, 0.6f, PressOutAlpha));
	FVector MuzzleInGrip(0.f, 18.f, 0.f);
	if (PistolMesh && PistolMesh->GetSkinnedAsset() && PistolMesh->DoesSocketExist(TEXT("Muzzle")))
	{
		MuzzleInGrip = GetPistolMeshRelative().TransformPosition(PistolMesh->GetSocketTransform(TEXT("Muzzle"), RTS_Component).GetLocation());
	}
	UnobstructedMuzzle = Grip.TransformPosition(MuzzleInGrip);
	ObstructionTarget = 0.f;
	if (S->bWeaponObstruction && bGunVisible && GetWorld())
	{
		// From the shoulders (inside the capsule, so never already in a wall) to just past the muzzle.
		const FVector Start = BodyFrame.GetLocation();
		const FVector End = UnobstructedMuzzle + Grip.GetRotation().GetAxisY() * S->ObstructionMarginCm;
		const float PathCm = FVector::Dist(Start, End);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(LFGunObstruction), false, this);
		if (MagState.DroppedMag.IsValid())
		{
			Params.AddIgnoredActor(MagState.DroppedMag.Get());
		}
		FCollisionObjectQueryParams Objects;
		Objects.AddObjectTypesToQuery(ECC_WorldStatic);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		Objects.AddObjectTypesToQuery(ECC_Pawn);
		Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
		TArray<FHitResult> Hits;
		GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, Objects,
			FCollisionShape::MakeSphere(S->ObstructionRadiusCm), Params);
		float HitCm = PathCm;
		for (const FHitResult& Hit : Hits)
		{
			// Small loose things (spent cases, dropped magazines) do not push the gun around.
			const UPrimitiveComponent* C = Hit.GetComponent();
			if (C && C->IsSimulatingPhysics() && C->GetMass() < 5.f)
			{
				continue;
			}
			HitCm = FMath::Min(HitCm, Hit.bStartPenetrating ? 0.f : Hit.Distance);
		}
		ObstructionTarget = FLFObstruction::TargetAlpha(PathCm, HitCm, S->ObstructionMaxRetractCm);
	}
	// Pull in quickly (it must not clip while closing on a wall), ease back out.
	const float Speed = S->ObstructionBlendSpeed * (ObstructionTarget > ObstructionAlpha ? 2.f : 1.f);
	ObstructionAlpha = FMath::FInterpTo(ObstructionAlpha, ObstructionTarget, DeltaSeconds, Speed);
	if (ObstructionAlpha < 1e-3f)
	{
		ObstructionAlpha = 0.f;
	}
	const FTransform Out = FLFObstruction::Apply(Grip, ObstructionAlpha * Keep, S->ObstructionMaxRetractCm,
		S->ObstructionTiltDeg * FMath::Lerp(1.f, 0.5f, PressOutAlpha), S->ObstructionInwardDeg);
	PosedMuzzle = Out.TransformPosition(MuzzleInGrip);
	PosedBarrel = Out.GetRotation().GetAxisY();   // grip frame: +Y along the barrel
	return Out;
}

void ALFBodycamCharacter::UpdateHandgunPose(float DeltaSeconds)
{
	using namespace LFHandgun;
	const ULFBodycamSettings* S = GetBodycamSettings();
	USkeletalMeshComponent* Body = GetMesh();
	const FName UpperL(TEXT("upperarm_l")), UpperR(TEXT("upperarm_r")), HeadBone(TEXT("head"));
	if (Body->GetBoneIndex(UpperL) == INDEX_NONE || Body->GetBoneIndex(UpperR) == INDEX_NONE || Body->GetBoneIndex(HeadBone) == INDEX_NONE)
	{
		bHandgunPoseValid = false;
		return;
	}

	TickFreeAim(DeltaSeconds);
	const FRotator AimView = GetAimRotation();
	// The gun's own aim: the view's, plus the free-aim lead.
	const FRotator Aim(AimView.Pitch + FreeAim.Y, AimView.Yaw + FreeAim.X, AimView.Roll);
	const float AimPitch = FMath::Clamp(FRotator::NormalizeAxis(Aim.Pitch), -80.f, 80.f);
	const FQuat BodyQ = FRotator(0.f, GetActorRotation().Yaw, 0.f).Quaternion();
	// The shoulders as the animation has them: in the wearer's own view they may have been moved (LFBodyMeshComponent).
	const ULFBodyMeshComponent* OwnBody = Cast<ULFBodyMeshComponent>(Body);
	const FVector ArmShift = OwnBody ? OwnBody->GetArmShift() : FVector::ZeroVector;
	const FTransform BodyFrame(BodyQ, 0.5f * (Body->GetBoneLocation(UpperL) + Body->GetBoneLocation(UpperR)) - ArmShift);
	PoseActorLocation = GetActorLocation();
	SightEyeUsed = GetSightEye();

	// Raise to aim / compressed ready: eased ramps of AimRaiseSeconds.
	const bool bCanAim = GunState == ELFGunState::Ready;
	// The reload's last stretch already pushes back out to the aim if it is held, instead of dipping to low ready first.
	const float ReloadDuration = bReloadTactical ? WeaponDynamics->GetProfile().TacticalReloadSeconds : WeaponDynamics->GetProfile().EmptyReloadSeconds;
	const bool bReaim = GunState == ELFGunState::Reloading && GunStateTime >= 0.9f * ReloadDuration;   // the eye goes up to the sights once the gun is nearly there, or the view lifts off it
	// With the aim held the reload starts from the aim and goes back to it: by way of low ready the gun sank out of the picture.
	AimRaw = FMath::FInterpConstantTo(AimRaw, bAimHeld && (bCanAim || GunState == ELFGunState::Reloading) ? 1.f : 0.f, DeltaSeconds, 1.f / FMath::Max(S->AimRaiseSeconds, 0.05f));
	AimAlpha = FMath::SmoothStep(0.f, 1.f, AimRaw);
	CompressedRaw = FMath::FInterpConstantTo(CompressedRaw, bCompressedReady ? 1.f : 0.f, DeltaSeconds, 1.f / 0.3f);
	// Sight view: only while aiming (low ready and walking stay on the chest camera).
	SightRaw = FMath::FInterpConstantTo(SightRaw, bSightView && bAimHeld && (bCanAim || bReaim) && IsLocallyControlled() ? 1.f : 0.f,
		DeltaSeconds, 1.f / FMath::Max(S->SightViewSeconds, 0.05f));
	SightAlpha = FMath::SmoothStep(0.f, 1.f, SightRaw);
	// The sight-view settle: a bump of SightSettleOvershootDeg that peaks ~60 ms after the gun arrives and dies away.
	SightSettleTime = SightRaw >= 1.f ? SightSettleTime + DeltaSeconds : 0.f;
	// The trigger finger pulls through the trigger's travel while fire is held, and lets it reset on release.
	TriggerPull = FMath::FInterpConstantTo(TriggerPull, bFireHeld && bCanAim && AimAlpha > 0.5f ? 1.f : 0.f, DeltaSeconds, 1.f / 0.04f);

	// Low ready: muzzle ~45 deg down, gun low right; the barrel only partly follows the look pitch.
	const float LowFollow = AimPitch * S->LowReadyPitchFollow;
	const FPose Low = Make(FRotator(LowFollow, 0.f, 0.f).RotateVector(S->LowReadyGrip),
		FRotator(S->HandgunLowReadyPitch + LowFollow, S->HandgunLowReadyYaw, 0.f));
	const float CompFollow = AimPitch * 0.8f;
	const FPose Comp = Make(FRotator(CompFollow * 0.5f, 0.f, 0.f).RotateVector(S->CompressedGrip),
		FRotator(S->CompressedPitch + CompFollow, 0.f, 0.f));

	// Aimed: sights AimGunFromCameraCm ahead of the chest lens, AimGunDropCm below the eye line; the barrel converges (with lag) on the point
	// under screen centre. The chest camera sits well below the eyes, so the sights never line up with it.
	FPose Aimed = Low;
	{
		// In sight view the sights come up onto the aiming eye's line, further out (arms nearly straight).
		FVector Eye = FMath::Lerp(Body->GetBoneLocation(HeadBone) - GetBodyShift() + BodyQ.RotateVector(S->EyeOffsetFromHead), GetSightEye(), SightAlpha);
		const FVector Look = Aim.Vector();
		const FVector Up = FRotationMatrix(Aim).GetUnitAxis(EAxis::Z);
		// Chest-camera aim: the sights are placed from the lens, not the head, whose place against the lens differs
		// between bodies (on the GASP body it sits ~5 cm left and ~9 cm higher). Sideways straight in front of the lens
		// (plus AimGunLateralCm); AimSightBelowLensCm below it. The eye stands in for the lens so AimGunDropCm still
		// takes the sights down from it.
		if (BodycamCamera)
		{
			const FVector Right = FRotationMatrix(Aim).GetUnitAxis(EAxis::Y);
			const FVector ToLens = BodycamCamera->GetComponentLocation() - Eye;
			Eye += (Right * (FVector::DotProduct(ToLens, Right) + S->AimGunLateralCm)
				+ Up * (FVector::DotProduct(ToLens, Up) + S->AimGunDropCm - S->AimSightBelowLensCm)) * (1.f - SightAlpha);
		}
		if (!bAimSpringValid || AimRaw <= 0.f)
		{
			AimSpring.Reset(Look);
			bAimSpringValid = true;
		}
		// The sights go out along the eye line (held AimGunDropCm low) as far as the arms reach, at most
		// AimGunFromCameraCm in front of the chest lens. The lens sits a few cm behind or ahead of the eyes along the
		// look (it depends on the stance); that offset is measured while the camera is on the chest.
		if (BodycamCamera && SightAlpha <= 0.f)
		{
			ChestCamAheadOfEyeCm = FVector::DotProduct(BodycamCamera->GetComponentLocation() - Eye, Look);
		}
		const FVector EyeLine = Eye - Up * (S->AimGunDropCm * (1.f - SightAlpha));
		const float MaxSight = FMath::Lerp(FMath::Max(S->AimGunFromCameraCm + ChestCamAheadOfEyeCm, 20.f), S->SightViewSightCm, SightAlpha);
		float SightDistance = MaxSight;
		{
			const FName GripSocket = S->RifleGripSocket;
			const FVector Sh = Body->GetBoneLocation(UpperR), El = Body->GetBoneLocation(TEXT("lowerarm_r")), Wr = Body->GetBoneLocation(TEXT("hand_r"));
			const float UpperLen = FVector::Dist(Sh, El), LowerLen = FVector::Dist(El, Wr), GripLen = FVector::Dist(Wr, Body->GetSocketLocation(GripSocket));
			// With the elbow AimElbowDrop off the shoulder-hand line, each segment covers sqrt(len^2 - drop^2) of the reach.
			const float ElbowDrop = FMath::Lerp(S->AimElbowDrop, FMath::Min(S->AimElbowDrop, 3.f), SightAlpha);
			const float Drop = FMath::Min(ElbowDrop, 0.9f * FMath::Min(UpperLen, LowerLen));
			const float Reach = ElbowDrop > 0.f
				? FMath::Sqrt(FMath::Square(UpperLen) - FMath::Square(Drop)) + FMath::Sqrt(FMath::Square(LowerLen) - FMath::Square(Drop)) + GripLen
				: S->AimArmExtension * (UpperLen + LowerLen + GripLen);
			const FQuat GunPrev = FRotationMatrix::MakeFromYZ(AimSpring.Dir, Up).ToQuat();
			const FVector W = EyeLine - GunPrev.RotateVector(GetPistolSightFromGrip()) - Sh;
			const float B = FVector::DotProduct(W, Look);
			const float Disc = B * B - (W.SizeSquared() - Reach * Reach);
			if (Disc >= 0.f)
			{
				SightDistance = FMath::Clamp(-B + FMath::Sqrt(Disc), 25.f, MaxSight);
			}
			AimSightUsed = SightDistance;
		}
		const FVector Sight = EyeLine + Look * SightDistance;
		FVector AimPoint = Eye + Look * 5000.f;
		if (BodycamCamera)
		{
			const FVector CamLoc = BodycamCamera->GetComponentLocation();
			const FVector Fwd = (BodycamCamera->GetComponentQuat() * FRotator(FreeAim.Y, FreeAim.X, 0.f).Quaternion()).GetForwardVector();
			const FVector End = CamLoc + Fwd * 5000.f;
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(LFAimPoint), false, this);
			// A trace that starts inside a shape hits at the camera itself and would turn the gun round into the lens, and a point
			// nearer than the sights would swing it wide: the gun always aims at least a metre past its own sights.
			const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, CamLoc, End, ECC_Visibility, Params) && !Hit.bStartPenetrating;
#if !UE_BUILD_SHIPPING
			// Some part of the level is solid where the player stands (room 205's walls, 2026-12-13): say which, shots fail there.
			static double LastInside = -10.0;
			if (Hit.bStartPenetrating && FMath::Abs(GetWorld()->GetTimeSeconds() - LastInside) > 1.0)
			{
				LastInside = GetWorld()->GetTimeSeconds();
				UE_LOG(LogTemp, Warning, TEXT("LIVE FEED: camera inside %s at %s"), Hit.GetActor() ? *Hit.GetActor()->GetActorNameOrLabel() : TEXT("?"), *CamLoc.ToCompactString());
			}
#endif
			AimPoint = bHit ? CamLoc + Fwd * FMath::Max(double(Hit.Distance), double(SightDistance) + 100.0) : End;
		}
		// Sight view: the eye, the notch, the front post and the aim are one line.
		AimPoint = FMath::Lerp(AimPoint, Eye + Look * 5000.f, SightAlpha);
		const float AngScale = FMath::Clamp(S->LagAngularScale, 0.05f, 1.f);
		FVector Barrel = S->AimSpringStiffness > 0.f
			? AimSpring.Step(AimPoint - Sight, DeltaSeconds, S->AimSpringStiffness / (AngScale * AngScale), S->AimSpringDamping / AngScale)
			: AimSpring.Step(AimPoint - Sight, DeltaSeconds, S->AimConvergeOmega / AngScale);
		if (SightSettleTime > 0.f && S->SightSettleOvershootDeg > 0.f)
		{
			const float X = SightSettleTime / 0.06f;
			const float Bump = S->SightSettleOvershootDeg * X * FMath::Exp(1.f - X);
			const FVector Side = FVector::CrossProduct(Barrel, Up).GetSafeNormal();
			Barrel = FQuat(Side, FMath::DegreesToRadians(-Bump)).RotateVector(Barrel);
		}
		// The spring's lag in a turn would swing the post out of the notch; the gun's weight is shown below instead.
		Barrel = FMath::Lerp(Barrel.GetSafeNormal(), Look, 0.85f * SightAlpha).GetSafeNormal();
		FVector Sight2 = Sight, Up2 = Up;
		{
			// The gun's weight: it trails the view when turning and drifts with the stride (see FLFAimLag). It turns
			// about the forearms, so in sight view the front sight swings out of the rear notch and settles back.
			const FVector V = GetVelocity();
			const float Pace = V.Size2D() / FMath::Max(S->WalkSpeed, 1.f);
			const float StrideCm = 120.f + 30.f * FMath::Min(Pace, 3.f);
			StridePhase = FMath::Fmod(StridePhase + UE_TWO_PI * V.Size2D() / StrideCm * DeltaSeconds, UE_TWO_PI);
			const float Amp = S->MoveSwayScale * FMath::Min(FMath::Pow(FMath::Min(Pace, 4.f), 1.3f), 3.5f);
			const FVector Right = FRotationMatrix(Aim).GetUnitAxis(EAxis::Y);
			const float Strafe = FMath::Clamp(-1.5f * FVector::DotProduct(V, Right) / FMath::Max(S->WalkSpeed, 1.f), -3.f, 3.f);
			const FVector2D Target = FLFAimLag::Sway(StridePhase, 1.f * Amp, 0.7f * Amp) + FVector2D(Strafe * S->MoveSwayScale, 0.f);
			const FVector2D L = FMath::Lerp(1.f, S->SightViewLagScale, SightAlpha) * AimLag.Step(FVector2D(Aim.Yaw, AimPitch), Target, DeltaSeconds, S->AimLagFreqHz, S->AimLagDamping, S->AimLagMaxDeg);
			const FQuat AimQ = FRotator(AimPitch, Aim.Yaw, 0.f).Quaternion();
			const FQuat LagQ = AimQ * FRotator(L.Y, L.X, 0.f).Quaternion() * AimQ.Inverse();
			// The whole gun trails the turn as it would swinging about the forearms; only LagAngularScale of the lag
			// turns it, about a point near the muzzle, so the grip end swings and the muzzle stays close to the view.
			// In sight view it all swings about the eye, so the sights drift over the target in line, the post only
			// a hair behind the notch.
			const FVector Pivot = FMath::Lerp(Sight - Look * (0.4f * SightDistance), Eye, SightAlpha);
			const FVector Trail = Pivot + LagQ.RotateVector(Sight - Pivot) - Sight;
			const FQuat TurnQ = FQuat::Slerp(FQuat::Identity, LagQ, FMath::Lerp(AngScale, 1.f, SightAlpha));
			const FVector Front = Sight + Barrel.GetSafeNormal() * (S->LagPivotForwardCm * (1.f - SightAlpha));
			// Strafe start / stop: the gun trails the change of sideways speed by up to WeaponStrafeLagCm.
			const float Vy = FVector::DotProduct(V, Right);
			StrafeLagVel = FMath::FInterpTo(StrafeLagVel, Vy, DeltaSeconds, S->WeaponStrafeLagRate);
			const float LagCm = FMath::Clamp((StrafeLagVel - Vy) / FMath::Max(S->WalkSpeed, 1.f), -1.f, 1.f) * S->WeaponStrafeLagCm * (1.f - SightAlpha);
			Sight2 = Front + TurnQ.RotateVector(Sight - Front) + Trail + Right * LagCm;
			Barrel = TurnQ.RotateVector(Barrel);
			Up2 = TurnQ.RotateVector(Up);
		}
		// Natural inward cant (top of the slide towards the body's centre), faded out in sight view.
		Up2 = FQuat(Barrel.GetSafeNormal(), FMath::DegreesToRadians(-S->AimCantDeg * FMath::Lerp(1.f, 0.45f, SightAlpha))).RotateVector(Up2);
		const FQuat GunW = FRotationMatrix::MakeFromYZ(Barrel, Up2).ToQuat();
		const FVector GripW = Sight2 - GunW.RotateVector(GetPistolSightFromGrip());
		Aimed = FPose{ BodyFrame.InverseTransformPosition(GripW), BodyQ.Inverse() * GunW };
	}
	const FPose Ready = Blend(Blend(Low, Comp, FMath::SmoothStep(0.f, 1.f, CompressedRaw)), Aimed, AimAlpha);
	FVector ReloadGrip = S->ReloadGrip;
	FRotator ReloadRotation = S->ReloadRotation;
#if !UE_BUILD_SHIPPING
	static TAutoConsoleVariable<FString> CVarReloadPose(TEXT("lf.ReloadPose"), TEXT(""), TEXT("Test: x,y,z,pitch,yaw,roll instead of DA_Bodycam's reload pose."));
	TArray<FString> Pose;
	if (CVarReloadPose.GetValueOnGameThread().ParseIntoArray(Pose, TEXT(",")) == 6)
	{
		auto V = [&Pose](int32 i) { return FCString::Atof(*Pose[i]); };
		ReloadGrip = FVector(V(0), V(1), V(2));
		ReloadRotation = FRotator(V(3), V(4), V(5));
	}
#endif
	FPose ReloadPose = Make(ReloadGrip, ReloadRotation);
	if (bReloadTactical)
	{
		// Topping up: the gun stays lower and flatter, the eyes on the threat.
		ReloadPose = Make(ReloadGrip + S->TacticalReloadGripOffset, S->TacticalReloadRotation);
	}
	HandlingTurn = FRotator::ZeroRotator;
	HandlingDropCm = 0.f;
	const FPose Holster = Make(S->HolsterGrip, FRotator(-88.f, 0.f, 0.f));
	const FPose Cleared = Make(S->HolsterGrip + FVector(0.f, 0.f, 14.f), FRotator(-88.f, 0.f, 0.f));
	// Where the hands meet on the draw: in front of the breastbone, at the bottom of the chest camera's picture.
	const FPose Chest = Make(S->DrawJoinGrip, FRotator(AimPitch * 0.5f + 4.f, -7.f, 12.f));
	// Pushed out in front of the lens, before it drops to the ready if the aim isn't held.
	const FPose Presented = Blend(Ready, Aimed, 0.75f);

	FPose Out = Ready;
	ElbowTuckAlpha = AimAlpha * (1.f - SightAlpha);
	float OnGun = 1.f;
	FVector Support = S->SupportHandChest;
	bGunVisible = true;
	bMagazineVisible = true;
	MagazineDropCm = 0.f;
	const ULFWeaponProfile& P = WeaponDynamics->GetProfile();
	switch (GunState)
	{
	case ELFGunState::Holstered:
		Out = Holster;
		OnGun = 0.f;
		Support = S->MagPouch;
		bGunVisible = false;
		break;
	case ELFGunState::Drawing:
	{
		// The shoulder drops and the elbow goes back for the grip, the gun comes out and up the side, turns forward and
		// meets the support hand in front of the chest, both push out, and it settles to the ready (or the aim).
		const float U = GunStateTime / FMath::Max(S->DrawSeconds, 0.1f);
		bGunVisible = U >= 0.22f;
		Out = Blend(Holster, Cleared, Phase(U, 0.22f, 0.36f));
		Out = Blend(Out, Chest, Phase(U, 0.33f, 0.55f));
		Out = Blend(Out, Presented, Phase(U, 0.52f, 0.76f));
		Out = Blend(Out, Ready, Phase(U, 0.78f, 1.f));
		// A push that stops hard: the muzzle dips and comes back.
		const float Stop = FMath::Clamp((U - 0.74f) / 0.16f, 0.f, 1.f);
		Out.Rot = (FRotator(-2.5f * FMath::Sin(PI * Stop) * (1.f - Stop), 0.f, 0.f).Quaternion() * Out.Rot).GetNormalized();
		OnGun = Phase(U, 0.46f, 0.6f);
		Support = FMath::Lerp(S->MagPouch, S->DrawJoinGrip + FVector(-5.f, -8.f, -4.f), Phase(U, 0.05f, 0.4f));
		ElbowTuckAlpha = FMath::Max(ElbowTuckAlpha, Phase(U, 0.4f, 0.6f) * (1.f - Phase(U, 0.8f, 1.f)));
		const float Reach = Phase(U, 0.f, 0.17f) * (1.f - Phase(U, 0.28f, 0.52f)), Push = Phase(U, 0.5f, 0.7f) * (1.f - Phase(U, 0.72f, 0.95f));
		HandlingTurn = FRotator(-2.5f * Reach + 1.6f * Push, 4.5f * Reach - 1.2f * Push, 5.f * Reach - 1.f * Push);
		HandlingDropCm = 2.2f * Reach;
		break;
	}
	case ELFGunState::Holstering:
	{
		// Back to the chest in both hands, the support hand lets go, the gun goes down the side and home with a push.
		const float U = GunStateTime / FMath::Max(S->HolsterSeconds, 0.1f);
		Out = Blend(Ready, Chest, Phase(U, 0.f, 0.3f));
		Out = Blend(Out, Cleared, Phase(U, 0.34f, 0.62f));
		Out = Blend(Out, Holster, Phase(U, 0.64f, 0.8f));
		bGunVisible = U < 0.8f;
		OnGun = 1.f - Phase(U, 0.26f, 0.4f);
		Support = FMath::Lerp(S->DrawJoinGrip + FVector(-5.f, -8.f, -4.f), S->MagPouch, Phase(U, 0.5f, 0.95f));
		ElbowTuckAlpha = FMath::Max(ElbowTuckAlpha, Phase(U, 0.f, 0.2f) * (1.f - Phase(U, 0.35f, 0.5f)));
		const float Reach = Phase(U, 0.3f, 0.58f) * (1.f - Phase(U, 0.84f, 1.f));
		const float Home = FMath::Sin(PI * FMath::Clamp((U - 0.74f) / 0.14f, 0.f, 1.f));
		HandlingTurn = FRotator(-3.5f * Reach - 1.f * Home, 4.5f * Reach, 4.5f * Reach + 0.8f * Home);
		HandlingDropCm = 1.8f * Reach + 0.5f * Home;
		break;
	}
	case ELFGunState::Reloading:
	{
		// Gun in close to the lens; the support hand strips/drops the magazine, goes to the pouch and seats a new one.
		const float D = bReloadTactical ? P.TacticalReloadSeconds : P.EmptyReloadSeconds;
		const float U = GunStateTime / FMath::Max(D, 0.1f);
		const float InPose = Phase(U, 0.f, 0.13f) * (1.f - Phase(U, 0.80f, 0.94f));
		Out = Blend(Ready, ReloadPose, InPose);
		ElbowTuckAlpha = FMath::Max(ElbowTuckAlpha, InPose * S->ReloadElbowTuck);
		Support = S->MagPouch;
		{
			// Hands at work are never still: the wrist rolls to shake the old magazine out, then turns the well to meet
			// the new one, over a small unrest of the whole arm.
			const float T = GunStateTime;
			const float Flick = FMath::Sin(PI * FMath::Clamp((U - 0.10f) / 0.14f, 0.f, 1.f)), Meet = Phase(U, 0.22f, 0.5f);
			const float Nose = FMath::PerlinNoise1D(T * 2.3f + 5.f), Side = FMath::PerlinNoise1D(T * 1.9f + 31.f), Turn = FMath::PerlinNoise1D(T * 2.1f + 77.f);
			// Up into the picture while the new magazine goes in, down again before the hand works the slide (its sleeve
			// would cross the lens).
			const float Lift = Phase(U, 0.15f, 0.32f) * (1.f - Phase(U, 0.56f, 0.69f));
			Out.Loc += InPose * FVector(1.2f * Side - 2.5f * Meet, 1.6f * Nose + 1.2f * Meet, 1.4f * Turn + 1.8f * Flick - 2.2f * Meet + 6.5f * Lift);
			Out.Rot = (FRotator(InPose * (6.f * Nose + 7.f * Flick - 5.f * Meet), InPose * (5.f * Side - 4.f * Meet), InPose * (7.f * Turn - 12.f * Flick + 9.f * Meet)).Quaternion()
				* Out.Rot).GetNormalized();
			// The left shoulder goes down to the belt for the new magazine and comes back up with it.
			const float Reach = Phase(U, 0.12f, 0.28f) * (1.f - Phase(U, 0.36f, 0.58f));
			HandlingTurn = FRotator(-1.6f * Reach, -3.2f * Reach + 0.8f * Side * InPose, -3.5f * Reach + 0.8f * Turn * InPose);
			HandlingDropCm = 1.5f * Reach;
		}
		if (bLF9 && HandMagazine)
		{
			// The magazine is slapped home (SeatU in UpdateReloadMagazines): the gun jumps up for an eighth of a second.
			const float SinceSeat = (U - LFReload::SeatU) * D;
			if (SinceSeat > 0.f && SinceSeat < 0.12f)
			{
				const float Jolt = FMath::Sin(PI * FMath::Sqrt(SinceSeat / 0.12f));
				Out.Loc.Z += 2.2f * Jolt;
				HandlingDropCm -= 0.4f * Jolt;
				Out.Rot = (FRotator(5.f * Jolt, 0.f, 2.f * Jolt).Quaternion() * Out.Rot).GetNormalized();
			}
			// The support hand leaves the gun at the magazine release, fetches the new magazine and carries it into the
			// well (UpdateReloadMagazines, once the gun's place is known), then goes back onto the gun.
			if (!bReloadTactical)
			{
				// Empty: the hand goes over the slide, pulls it off the catch and lets it fly (it goes home at 0.75).
				const float Rack = FMath::Clamp((U - 0.70f) / 0.05f, 0.f, 1.f), Home = FMath::Clamp((U - 0.75f) / 0.04f, 0.f, 1.f);
				const float Nose = 3.5f * Rack * (1.f - Home) - 4.f * FMath::Sin(PI * Home);
				Out.Rot = (FRotator(Nose, 0.f, 0.f).Quaternion() * Out.Rot).GetNormalized();
			}
			OnGun = FMath::Clamp(1.f - Phase(U, 0.11f, 0.2f) + (bReloadTactical ? Phase(U, LFReload::LetGoU, 0.8f) : Phase(U, 0.78f, 0.89f)), 0.f, 1.f);
			break;
		}
		OnGun = FMath::Clamp(1.f - Phase(U, 0.15f, 0.3f) + Phase(U, 0.45f, 0.62f), 0.f, 1.f);
		bMagazineVisible = U < 0.2f || U >= 0.6f;
		if (bLF9 && U >= 0.2f && U < 0.36f)
		{
			// The LF-9's magazine falls free down the magwell (g from rest) before it leaves the frame.
			const float Fall = (U - 0.2f) * D;
			MagazineDropCm = 0.5f * 981.f * Fall * Fall;
			bMagazineVisible = true;
		}
		break;
	}
	case ELFGunState::Ready:
	{
		// Refused reload: the support hand leaves the gun, pats the empty pouch and comes back (0.9 s).
		const float Tug = float(GetWorld()->GetTimeSeconds() - ReloadRefusedTime) / 0.9f;
		if (Tug >= 0.f && Tug < 1.f)
		{
			const float Away = FMath::Sin(PI * Tug);
			OnGun = 1.f - Away;
			Support = S->MagPouch;
		}
		break;
	}
	default:
		break;
	}

	// The shot's flip, side kick and cant turn the gun about the grip (the wrist); hold sway turns the whole gun about
	// the shoulders; the shot pushes it back along the barrel. Identical in both aim modes (see FLFHoldMotion).
	const FRotator Dev = WeaponDynamics->GetAimDeviation();
	// While aiming the hold is steadier than the profile's raw sway (AimSwayScale; the camera's own motion is not
	// touched). Shots still go where the barrel points, so they get the same, smaller sway.
	const FRotator RawSway = WeaponDynamics->GetSwayDeviation();
	const FRotator Sway = RawSway * FMath::Lerp(1.f, S->AimSwayScale, AimAlpha) * FMath::Lerp(1.f, S->SightViewSwayScale, SightAlpha);
	AppliedSway = Sway;
	FTransform Grip = FLFHoldMotion::Apply(FTransform(BodyQ * Out.Rot, BodyFrame.TransformPosition(Out.Loc)),
		FRotator(Dev.Pitch - RawSway.Pitch, Dev.Yaw - RawSway.Yaw, 0.f), WeaponDynamics->GetCantDeg(), Sway,
		// In sight view the sway turns the gun about the eye: the sights wander over the target in line.
		FMath::Lerp(S->SwayPivotBackCm, FMath::Max(S->SwayPivotBackCm, float(FVector::Dist(BodyFrame.TransformPosition(Out.Loc), SightEyeUsed))), SightAlpha),
		-WeaponDynamics->GetWeaponOffset().GetLocation().X);
	Grip.AddToTranslation(GetWallShift());
	Grip = ApplyObstruction(Grip, BodyFrame, DeltaSeconds);

	HandgunGrip = Grip;
	SupportHandTarget = BodyFrame.TransformPosition(Support);
	SupportOnGun = OnGun;
	if (GunState == ELFGunState::Reloading && bLF9 && HandMagazine)
	{
		const float D = bReloadTactical ? P.TacticalReloadSeconds : P.EmptyReloadSeconds;
		const float U = GunStateTime / FMath::Max(D, 0.1f);
		UpdateReloadMagazines(U, D, BodyFrame);
		bMagazineVisible = MagState.bGunMagVisible;
		// Off the gun, the hand goes to the pouch, then holds the new magazine wherever it goes, and lets go under the
		// seated magazine before it goes back onto the gun (SupportOnGun).
		SupportHandTarget = MagState.HandOnMagWorld;
	}
	else if (MagState.Phase > 0.f || MagState.bOldMagDropped || (HandMagazine && HandMagazine->IsVisible()))
	{
		// Not reloading (finished, or cut short): the gun's own magazine is in, and the next reload starts afresh.
		const TWeakObjectPtr<AActor> Dropped = MagState.DroppedMag;
		MagState = FReloadMagState();
		MagState.DroppedMag = Dropped;
		if (HandMagazine)
		{
			HandMagazine->SetVisibility(false);
		}
	}
	bHandgunPoseValid = true;
	PistolMesh->SetVisibility(bGunVisible);
	if (PistolVisual)
	{
		PistolVisual->SetVisibility(bGunVisible);
	}
}

bool ALFBodycamCharacter::GetHandgunIK(FTransform& OutGrip, FVector& OutSupportHand, float& OutSupportOnGun) const
{
	if (!bHandgun || !bHandgunPoseValid)
	{
		return false;
	}
	// HandgunGrip is where the gun goes; the hand socket sits PistolInHandOffsetCm away from it (in the gun's frame).
	// Posed before this frame's movement ran: carried along with it, or the gun trails a frame behind the eye while walking.
	const FVector Moved = GetActorLocation() - PoseActorLocation;
	OutGrip = FTransform(FQuat::Identity, -GetBodycamSettings()->PistolInHandOffsetCm) * HandgunGrip;
	OutGrip.AddToTranslation(Moved);
	OutSupportHand = SupportHandTarget + Moved;
	OutSupportOnGun = SupportOnGun;
	return true;
}

bool ALFBodycamCharacter::GetFingerTargets(FVector& OutTrigger, FVector& OutSupportThumb, FVector& OutStrongThumb, float& OutWeight, float& OutThumbWeight) const
{
	const ULFBodycamSettings* S = GetBodycamSettings();
	if (!bHandgun || !bHandgunPoseValid || !S->bFingerGrip || !bGunVisible)
	{
		return false;
	}
	// HandgunGrip is the gun's frame (X left, Y barrel, Z up) at the grip.
	const FTransform& G = HandgunGrip;
	const bool bReady = GunState == ELFGunState::Ready;
	const float OnTrigger = bReady ? AimAlpha : 0.f;
	const FVector Pull(0.f, TriggerPull * S->TriggerPullMm * 0.1f, 0.f);
	if (bLF9)
	{
		// LF-9 frame points (from the grip web) through the mesh's place on the mount.
		const FTransform L = GetPistolMeshRelative() * G;
		const FVector Marker = PistolMesh->GetBoneIndex(TEXT("TriggerFace")) != INDEX_NONE
			? PistolMesh->GetBoneLocationByName(TEXT("TriggerFace"), EBoneSpaces::ComponentSpace) : FVector(0.f, 5.95f, -1.6f);
		const FVector Face = Marker + S->LF9TriggerPadOffsetCm - Pull;
		OutTrigger = L.TransformPosition(FMath::Lerp(S->LF9IndexOnFrameCm, Face, OnTrigger));
		OutSupportThumb = L.TransformPosition(S->LF9SupportThumbTipCm);
		OutStrongThumb = L.TransformPosition(S->LF9StrongThumbTipCm);
		OutWeight = 1.f;
		OutThumbWeight = SupportOnGun;
		return true;
	}
	const FVector Face = S->TriggerFaceCm - Pull;
	OutTrigger = G.TransformPosition(FMath::Lerp(S->IndexOnFrameCm, Face, OnTrigger));
	OutSupportThumb = G.TransformPosition(S->SupportThumbTipCm);
	OutStrongThumb = G.TransformPosition(S->StrongThumbTipCm);
	OutWeight = 1.f;
	OutThumbWeight = SupportOnGun;
	return true;
}

bool ALFBodycamCharacter::GetLF9Grip(FTransform& OutFrame, float& OutStrong, float& OutSupport) const
{
	if (!IsLF9() || !bHandgunPoseValid || !bGunVisible || !GetBodycamSettings()->bFingerGrip)
	{
		return false;
	}
	OutFrame = GetPistolMeshRelative() * HandgunGrip;
	OutStrong = 1.f;
	OutSupport = SupportOnGun;
	return true;
}

bool ALFBodycamCharacter::GetLF9SupportSocket(FVector& OutPalmInMesh) const
{
	static const FName Socket(TEXT("VB_ik_hand_l"));
	if (!bLF9 || !PistolMesh || !PistolMesh->DoesSocketExist(Socket))
	{
		return false;
	}
	OutPalmInMesh = PistolMesh->GetSocketTransform(Socket, RTS_Component).GetLocation();
	return true;
}

FTransform ALFBodycamCharacter::GetPistolMeshRelative() const
{
	const ULFBodycamSettings* S = GetBodycamSettings();
	return bLF9 ? FTransform(S->LF9WebInGunCm) : FTransform(FQuat::Identity, FVector::ZeroVector, FVector(S->PistolMeshScale));
}

FVector ALFBodycamCharacter::GetPistolSightFromGrip() const
{
	return bLF9 ? GetPistolMeshRelative().TransformPosition(LF9NotchInMesh) : GetBodycamSettings()->PistolSightFromGrip;
}

void ALFBodycamCharacter::UpdatePistolBones()
{
	if (!PistolMesh->GetSkinnedAsset())
	{
		return;
	}
	const ULFWeaponProfile& P = WeaponDynamics->GetProfile();
	float SlideCm = 0.f;
	if (IsLocallyControlled())
	{
		SlideCm = WeaponDynamics->GetSlideOffsetCm();
		if (LastShotTime >= 0.0 && GetWorld()->GetTimeSeconds() - LastShotTime < 1e-3)
		{
			// The picture of the shot itself shows what happens during its exposure: the slide is already well back.
			SlideCm = FMath::Max(SlideCm, 0.8f * P.SlideTravelCm);
		}
	}
	else if (P.SlideCycleMs > 0.f)
	{
		// Other players' pistols: one cosmetic slide cycle per multicast shot.
		const double Age = GetWorld()->GetTimeSeconds() - RemoteSlideStart;
		const double Cycle = P.SlideCycleMs * 0.001, Rear = Cycle * P.SlideRearwardFraction;
		SlideCm = Age < 0.0 || Age >= Cycle ? 0.f
			: Age < Rear ? P.SlideTravelCm * float(FMath::SmoothStep(0.0, 1.0, Age / Rear))
			: P.SlideTravelCm * float(1.0 - FMath::SmoothStep(0.0, 1.0, (Age - Rear) / (Cycle - Rear)));
	}
	if (PistolMesh->GetBoneIndex(TEXT("Slide")) != INDEX_NONE)
	{
		// Bone space is the unscaled mesh: convert the real travel.
		const float Scale = FMath::Max(PistolMesh->GetRelativeScale3D().Y, 0.01f);
		PistolMesh->SetBoneLocationByName(TEXT("Slide"), SlideRestLocation + SlideBackAxis * (SlideCm / Scale), EBoneSpaces::ComponentSpace);
	}
	if (PistolMesh->GetBoneIndex(TEXT("Trigger")) != INDEX_NONE)
	{
		// The trigger slides straight back through its travel (bone space is the unscaled mesh).
		const float Scale = FMath::Max(PistolMesh->GetRelativeScale3D().Y, 0.01f);
		PistolMesh->SetBoneLocationByName(TEXT("Trigger"), TriggerRestLocation + SlideBackAxis * (TriggerPull * GetBodycamSettings()->TriggerPullMm * 0.1f / Scale), EBoneSpaces::ComponentSpace);
	}
	if (PistolMesh->GetBoneIndex(TEXT("Barrel")) != INDEX_NONE)
	{
		// The barrel is locked to the slide for its first few millimetres, then unlocks and stops.
		const float Scale = FMath::Max(PistolMesh->GetRelativeScale3D().Y, 0.01f);
		const float BarrelCm = FMath::Min(SlideCm, GetBodycamSettings()->LF9BarrelTravelCm);
		PistolMesh->SetBoneLocationByName(TEXT("Barrel"), BarrelRestLocation + SlideBackAxis * (BarrelCm / Scale), EBoneSpaces::ComponentSpace);
	}
	if (PistolMesh->GetBoneIndex(TEXT("Magazine")) != INDEX_NONE)
	{
		PistolMesh->SetBoneScaleByName(TEXT("Magazine"), FVector(bMagazineVisible ? 1.f : 0.001f), EBoneSpaces::ComponentSpace);
		if (bLF9)
		{
			PistolMesh->SetBoneLocationByName(TEXT("Magazine"), MagazineRestLocation
				+ GetBodycamSettings()->LF9MagazineDropDir.GetSafeNormal() * MagazineDropCm, EBoneSpaces::ComponentSpace);
		}
	}
}

void ALFBodycamCharacter::ShatterTemperedPane(const FHitResult& Probe, const FVector& Dir)
{
	// Realism #75: a car's side and rear windows are tempered glass. One round crazes the whole pane into ~1 cm cubes
	// and it drops out of the frame at once; the windscreen is laminated and stays in (holed, spider-cracked).
	// The pane under the probe's face is cut out by its material and a burst of glass cubes falls from where it was hit.
	const AActor* Car = Probe.GetActor();
	UPrimitiveComponent* Comp = Probe.GetComponent();
	if (!Car || !Comp || !Car->ActorHasTag(TEXT("ParkedCar")) || Probe.FaceIndex < 0)
	{
		return;
	}
	int32 Section = INDEX_NONE;
	const UMaterialInterface* M = Comp->GetMaterialFromCollisionFaceIndex(Probe.FaceIndex, Section);
	if (!M || Section == INDEX_NONE)
	{
		return;
	}
	// Only the side and rear windows (M_CarWindow, set by create_motel_map.py) are tempered; the windscreen keeps City
	// Sample's material and stays in.
	bool bTempered = false;
	for (const UMaterialInterface* It = M; It; )
	{
		bTempered |= It->GetName().Contains(TEXT("M_CarWindow"));
		const UMaterialInstance* MI = Cast<UMaterialInstance>(It);
		It = MI ? MI->Parent.Get() : nullptr;
	}
	if (!bTempered)
	{
		return;
	}
	// All of a car's side and rear panes share one material slot, so the pane is cut out by the material: a hole
	// centred on the hit, as wide as a pane, on surfaces facing the same way (see CAR_WINDOW_HLSL).
	int32 Slot = INDEX_NONE;
	for (int32 i = 0; i < Comp->GetNumMaterials() && Slot == INDEX_NONE; ++i)
	{
		if (Comp->GetMaterial(i) == M)
		{
			Slot = i;
		}
	}
	if (Slot == INDEX_NONE)
	{
		return;
	}
	UMaterialInstanceDynamic* D = Cast<UMaterialInstanceDynamic>(Comp->GetMaterial(Slot));
	if (!D)
	{
		D = Comp->CreateAndSetMaterialInstanceDynamic(Slot);
	}
	if (!D)
	{
		return;
	}
	if (ULFBreakablesSubsystem* Breakables = GetWorld()->GetSubsystem<ULFBreakablesSubsystem>())
	{
		Breakables->ShatterCarPane(Probe, Section, D, Dir);
	}
}

void ALFBodycamCharacter::OnBrassHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	FVector NormalImpulse, const FHitResult& Hit)
{
	static const FName Landed(TEXT("LFLanded"));
	if (!HitComp || HitComp->ComponentHasTag(Landed) || Hit.ImpactNormal.Z < 0.5f)
	{
		return;   // already landed, or glancing off a wall on the way down
	}
	HitComp->ComponentTags.Add(Landed);
	bool bSoft = false;
	if (const UMaterialInterface* M = OtherComp ? OtherComp->GetMaterial(0) : nullptr)
	{
		bSoft = M->GetName().Contains(TEXT("Carpet")) || M->GetName().Contains(TEXT("Rubber"));
	}
	if (bSoft)
	{
		// Realism #66: carpet and rubber matting swallow the bounce (brass on concrete skips and rolls; on carpet it
		// drops dead within a few cm).
		HitComp->SetPhysicsLinearVelocity(HitComp->GetPhysicsLinearVelocity() * 0.2f);
		HitComp->SetPhysicsAngularVelocityInDegrees(HitComp->GetPhysicsAngularVelocityInDegrees() * 0.3f);
	}
	if (ULFSoundSubsystem* Sound = GetWorld()->GetSubsystem<ULFSoundSubsystem>())
	{
		Sound->PlayBrassLanding(Hit.ImpactPoint, float(HitComp->GetPhysicsLinearVelocity().Size()) + 200.f, bSoft);
	}
}

void ALFBodycamCharacter::SpawnBrass()
{
	if (!bHandgun || GetNetMode() == NM_DedicatedServer || !GetWorld())
	{
		return;
	}
	static UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static UMaterialInterface* BrassMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LiveFeed/Weapon/M_Brass.M_Brass"));
	static UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!Cylinder)
	{
		return;
	}
	// Ejection port: right side of the slide, behind the muzzle. Gun frame: +Y barrel, +Z up, -X right.
	const ULFBodycamSettings* S = GetBodycamSettings();
	const FTransform Gun = PistolMesh->GetComponentTransform();
	const FVector Port = bLF9 && PistolMesh->DoesSocketExist(TEXT("ShellEject"))
		? PistolMesh->GetSocketLocation(TEXT("ShellEject")) : Gun.TransformPosition(FVector(-1.5f, 3.f, 3.f));
	// Every case flies a little differently; now and then one kicks back past the lens.
	const float Sp = FMath::Max(S->BrassEjectSpread, 0.34f);   // a hand's width and more apart (S3-26)
	FVector Eject = S->BrassEjectVelocity * FVector(FMath::FRandRange(1.f - Sp, 1.f + Sp), FMath::FRandRange(1.f - Sp, 1.f + Sp), FMath::FRandRange(1.f - Sp, 1.f + Sp));
	if (FMath::FRand() < S->BrassBackKickChance)
	{
		Eject.Z -= FMath::FRandRange(80.f, 200.f);
	}
	const FVector Velocity = Gun.TransformVectorNoScale(FVector(-Eject.X, Eject.Z, Eject.Y)) + GetVelocity();

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* Brass = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform(Port), Params);
	if (!Brass)
	{
		return;
	}
	UStaticMeshComponent* Case = NewObject<UStaticMeshComponent>(Brass, TEXT("Case"));
	Case->SetMobility(EComponentMobility::Movable);
	Case->SetStaticMesh(Cylinder);
	// 9x19 mm case: 9.9 mm across, 19.2 mm long (engine cylinder is 100 cm). Lies across the bore, mouth forward.
	Case->SetWorldScale3D(FVector(0.0099f, 0.0099f, 0.0192f));
	Case->SetWorldLocationAndRotation(Port, (Gun.GetRotation() * FRotator(90.f + FMath::FRandRange(-35.f, 35.f), FMath::FRandRange(-40.f, 40.f), 0.f).Quaternion()));
	if (BrassMat)
	{
		Case->SetMaterial(0, BrassMat);   // polished brass: flashes in the light as it tumbles
	}
	else if (BaseMat)
	{
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(BaseMat, Case);
		Mid->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.62f, 0.42f, 0.14f));
		Case->SetMaterial(0, Mid);
	}
	if (!BrassPhysMat || !FMath::IsNearlyEqual(BrassPhysMat->Restitution, S->BrassBounce))
	{
		BrassPhysMat = NewObject<UPhysicalMaterial>(this);
		BrassPhysMat->Restitution = S->BrassBounce;
		BrassPhysMat->RestitutionCombineMode = EFrictionCombineMode::Max;
		BrassPhysMat->Friction = 0.35f;
	}
	Case->SetPhysMaterialOverride(BrassPhysMat);
	Case->SetCollisionProfileName(TEXT("PhysicsActor"));
	Case->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Case->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Case->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Case->SetCastShadow(true);
	Case->BodyInstance.bUseCCD = true;
	Case->SetNotifyRigidBodyCollision(true);
	Case->OnComponentHit.AddDynamic(this, &ALFBodycamCharacter::OnBrassHit);
	Brass->SetRootComponent(Case);
	Case->RegisterComponent();
	Case->SetSimulatePhysics(true);
	Case->SetMassOverrideInKg(NAME_None, 0.004f, true);
	Case->SetPhysicsLinearVelocity(Velocity);
	// Tumbles end over end (mostly about the gun's barrel axis), with some wobble.
	Case->SetPhysicsAngularVelocityInDegrees(Gun.TransformVectorNoScale(FVector(FMath::FRandRange(-900.f, 900.f), FMath::FRandRange(-600.f, 600.f), FMath::FRandRange(500.f, 3200.f))));
	// Cases stay where they land (the real floor of a range is covered in them); only the oldest beyond the cap goes.
	BrassOnFloor.RemoveAll([](const TWeakObjectPtr<AActor>& A) { return !A.IsValid(); });
	BrassOnFloor.Add(Brass);
	while (BrassOnFloor.Num() > FMath::Max(S->BrassMaxOnFloor, 1))
	{
		if (AActor* Old = BrassOnFloor[0].Get())
		{
			Old->Destroy();
		}
		BrassOnFloor.RemoveAt(0);
	}
}
