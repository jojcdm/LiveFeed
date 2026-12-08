#include "Range/LFTestSuspect.h"

#include "Animation/AnimationAsset.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Net/UnrealNetwork.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/PhysicalAnimationComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Bodycam/LFMetaHumanPoseComponent.h"

ALFTestSuspect::ALFTestSuspect()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	AutoPossessAI = EAutoPossessAI::Disabled;
	AIControllerClass = nullptr;
	SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;   // feet on the floor count as touching

	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshFinder(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	if (MeshFinder.Succeeded())
	{
		Body->SetSkeletalMeshAsset(MeshFinder.Object);
	}
	static ConstructorHelpers::FObjectFinder<UAnimationAsset> IdleFinder(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
	if (IdleFinder.Succeeded())
	{
		IdleAnim = IdleFinder.Object;
	}
	// Bullets (Visibility) hit the physics-asset bodies, so a hit knows its bone. The player can't walk through it.
	Body->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Body->SetCollisionObjectType(ECC_PhysicsBody);
	Body->SetCollisionResponseToAllChannels(ECR_Block);
	Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Body->SetGenerateOverlapEvents(false);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	PhysicalAnimation = CreateDefaultSubobject<UPhysicalAnimationComponent>(TEXT("PhysicalAnimation"));

	MetaHumanBody = CreateDefaultSubobject<ULFMetaHumanPoseComponent>(TEXT("MetaHumanBody"));
	MetaHumanBody->SetupAttachment(Body);
	MetaHumanFace = CreateDefaultSubobject<ULFMetaHumanPoseComponent>(TEXT("MetaHumanFace"));
	MetaHumanFace->SetupAttachment(MetaHumanBody);
	const TCHAR* MH = TEXT("/Game/MetaHumans/MH_Officer/");
	MetaHumanBodyMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(FString(MH) + TEXT("Body/SKM_MH_Officer_BodyMesh.SKM_MH_Officer_BodyMesh")));
	MetaHumanOutfitMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(FString(MH) + TEXT("Clothing/MH_Officer_Outfits.MH_Officer_Outfits")));
	MetaHumanFaceMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(FString(MH) + TEXT("Face/SKM_MH_Officer_FaceMesh.SKM_MH_Officer_FaceMesh")));
	MetaHumanBlueprint = TSoftClassPtr<AActor>(FSoftObjectPath(FString(MH) + TEXT("BP_MH_Officer.BP_MH_Officer_C")));
}

void ALFTestSuspect::SetupMetaHuman()
{
	USkeletalMesh* BodyMesh = GetNetMode() == NM_DedicatedServer ? nullptr : MetaHumanBodyMesh.LoadSynchronous();
	USkeletalMesh* FaceMesh = BodyMesh ? MetaHumanFaceMesh.LoadSynchronous() : nullptr;
	USkeletalMesh* OutfitMesh = BodyMesh ? MetaHumanOutfitMesh.LoadSynchronous() : nullptr;
	bMetaHuman = BodyMesh != nullptr;
	if (!bMetaHuman)
	{
		MetaHumanBody->SetVisibility(false, true);
		MetaHumanBody->SetComponentTickEnabled(false);
		MetaHumanFace->SetComponentTickEnabled(false);
		return;
	}
	MetaHumanBody->SetSkeletalMesh(BodyMesh);
	MetaHumanBody->SetPoseSource(Body);
	if (FaceMesh)
	{
		// The face follows the MetaHuman body's head and neck; its own joints keep their neutral pose.
		MetaHumanFace->SetSkeletalMesh(FaceMesh);
		MetaHumanFace->SetPoseSource(MetaHumanBody);
	}
	else
	{
		MetaHumanFace->SetComponentTickEnabled(false);
	}
	// The MetaHuman's own blueprint draws it (its hair is set up there and only draws on its own face component):
	// its body, clothes and face follow the posed meshes above bone for bone, and those stay hidden.
	UClass* BlueprintClass = MetaHumanBlueprint.LoadSynchronous();
	AActor* Look = nullptr;
	if (BlueprintClass && GetWorld())
	{
		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Look = GetWorld()->SpawnActor<AActor>(BlueprintClass, Body->GetComponentTransform(), Params);
	}
	int32 Followers = 0;
	if (Look)
	{
		Look->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		Look->SetActorEnableCollision(false);
		TArray<USkeletalMeshComponent*> Meshes;
		Look->GetComponents(Meshes);
		for (USkeletalMeshComponent* M : Meshes)
		{
			ULFMetaHumanPoseComponent* Leader = M->GetSkeletalMeshAsset() == FaceMesh && FaceMesh ? MetaHumanFace.Get()
				: (M->GetSkeletalMeshAsset() == BodyMesh || M->GetSkeletalMeshAsset() == OutfitMesh ? MetaHumanBody.Get() : nullptr);
			if (Leader)
			{
				M->SetLeaderPoseComponent(Leader);
				++Followers;
			}
		}
	}
	if (Followers > 0)
	{
		MetaHumanLook = Look;
		MetaHumanBody->SetHiddenInGame(true, true);
	}
	else
	{
		if (Look)
		{
			Look->Destroy();
		}
		MetaHumanBody->SetOutfit(OutfitMesh);
	}
	// The mannequin keeps its animation, physics bodies and hits, out of sight.
	Body->SetHiddenInGame(true);
	Body->SetCastShadow(false);
}

void ALFTestSuspect::EndPlay(const EEndPlayReason::Type Reason)
{
	if (AActor* Look = MetaHumanLook.Get())
	{
		Look->Destroy();
	}
	Super::EndPlay(Reason);
}

void ALFTestSuspect::BeginPlay()
{
	Super::BeginPlay();
	Health = MaxHealth;
	HomeTransform = GetActorTransform();
	PhysicalAnimation->SetSkeletalMeshComponent(Body);
	SetupMetaHuman();
	if (IdleAnim)
	{
		Body->PlayAnimation(IdleAnim, true);
	}
}

void ALFTestSuspect::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALFTestSuspect, Health);
	DOREPLIFETIME(ALFTestSuspect, bDead);
}

ELFHitRegion ALFTestSuspect::RegionOf(FName Bone, FName& OutRoot) const
{
	// Walk up from the bone that was hit to the first one that names a part.
	for (FName B = Bone; B != NAME_None; B = Body->GetParentBone(B))
	{
		const FString S = B.ToString();
		if (S == TEXT("head") || S.StartsWith(TEXT("neck")))
		{
			OutRoot = FirstBody({ TEXT("neck_01"), TEXT("neck_02"), TEXT("head") });
			return ELFHitRegion::Head;
		}
		if (S.StartsWith(TEXT("upperarm")))
		{
			OutRoot = B;
			return ELFHitRegion::Arm;
		}
		if (S.StartsWith(TEXT("thigh")))
		{
			OutRoot = B;
			return ELFHitRegion::Leg;
		}
		if (S.StartsWith(TEXT("spine")) || S.StartsWith(TEXT("clavicle")) || S == TEXT("pelvis"))
		{
			break;
		}
	}
	OutRoot = FirstBody({ TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03") });   // the upper body; the pelvis stays animated
	return ELFHitRegion::Torso;
}

FName ALFTestSuspect::FirstBody(std::initializer_list<const TCHAR*> Bones) const
{
	for (const TCHAR* B : Bones)
	{
		if (Body->GetBodyInstance(B))
		{
			return B;
		}
	}
	return *Bones.begin();
}

float ALFTestSuspect::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bDead || !HasAuthority() || DamageAmount <= 0.f)
	{
		return 0.f;
	}
	// The pawn's own TakeDamage asks the game mode first (none in tests); health is kept here.
	Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);

	FName Bone = NAME_None;
	FVector Point = GetActorLocation() + FVector(0.f, 0.f, 120.f);
	FVector Dir = DamageCauser ? (GetActorLocation() - DamageCauser->GetActorLocation()).GetSafeNormal2D() : FVector::ForwardVector;
	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& P = static_cast<const FPointDamageEvent&>(DamageEvent);
		Bone = P.HitInfo.BoneName;
		Point = P.HitInfo.ImpactPoint;
		Dir = P.ShotDirection.GetSafeNormal();
	}
	FName Root;
	LastRegion = RegionOf(Bone, Root);
	const float Mult = LastRegion == ELFHitRegion::Head ? HeadDamageMultiplier
		: (LastRegion == ELFHitRegion::Arm || LastRegion == ELFHitRegion::Leg) ? LimbDamageMultiplier : 1.f;
	const float Dealt = DamageAmount * Mult;
	Health = FMath::Max(Health - Dealt, 0.f);
	UE_LOG(LogTemp, Log, TEXT("LIVE FEED: suspect hit in %s (%s) for %.0f, health %.0f"),
		*StaticEnum<ELFHitRegion>()->GetNameStringByValue(int64(LastRegion)), *Bone.ToString(), Dealt, Health);
	if (Health <= 0.f)
	{
		bDead = true;
		MulticastDie(Bone, Point, Dir);
	}
	else
	{
		MulticastHitReact(Bone, Point, Dir);
	}
	return Dealt;
}

void ALFTestSuspect::MulticastHitReact_Implementation(FName Bone, FVector_NetQuantize Point, FVector_NetQuantizeNormal Dir)
{
	StartReaction(Bone, FVector(Point), FVector(Dir));
}

void ALFTestSuspect::MulticastDie_Implementation(FName Bone, FVector_NetQuantize Point, FVector_NetQuantizeNormal Dir)
{
	GoRagdoll(Bone, FVector(Point), FVector(Dir));
}

void ALFTestSuspect::MulticastRevive_Implementation()
{
	StandUp();
}

void ALFTestSuspect::OnRep_Dead()
{
	if (bDead && !bRagdoll)
	{
		GoRagdoll(NAME_None, GetActorLocation(), -GetActorRightVector());
	}
}

void ALFTestSuspect::Revive()
{
	if (!HasAuthority())
	{
		return;
	}
	Health = MaxHealth;
	bDead = false;
	LastRegion = ELFHitRegion::None;
	MulticastRevive();
}

void ALFTestSuspect::Kick(FName Bone, const FVector& Point, const FVector& Dir, float SpeedCmS)
{
	FBodyInstance* BI = Bone != NAME_None ? Body->GetBodyInstance(Bone) : nullptr;
	if (!BI || !BI->IsInstanceSimulatingPhysics())
	{
		Bone = ReactRoot != NAME_None ? ReactRoot : FName(TEXT("spine_03"));
		BI = Body->GetBodyInstance(Bone);
	}
	if (BI && BI->IsInstanceSimulatingPhysics())
	{
		Body->AddImpulseAtLocation(Dir.GetSafeNormal() * BI->GetBodyMass() * SpeedCmS, Point, Bone);
	}
}

void ALFTestSuspect::StartReaction(FName Bone, const FVector& Point, const FVector& Dir)
{
	if (bRagdoll)
	{
		return;
	}
	FName Root;
	const ELFHitRegion Region = RegionOf(Bone, Root);
	if (!Body->GetBodyInstance(Root))
	{
		return;
	}
	if (ReactRoot != NAME_None && ReactRoot != Root)
	{
		EndReaction();
	}
	ReactRoot = Root;
	ReactAge = 0.f;

	// Motors pull each simulated part towards its animated orientation relative to its parent (so the part swings
	// and recovers rather than going limp).
	FPhysicalAnimationData Motors;
	Motors.bIsLocalSimulation = true;
	Motors.OrientationStrength = MotorOrientationStrength;
	Motors.AngularVelocityStrength = MotorAngularVelocityStrength;
	Motors.PositionStrength = 0.f;
	Motors.VelocityStrength = 0.f;
	PhysicalAnimation->ApplyPhysicalAnimationSettingsBelow(Root, Motors, true);
	Body->SetAllBodiesBelowSimulatePhysics(Root, true, true);
	Body->SetAllBodiesBelowPhysicsBlendWeight(Root, 1.f, false, true);

	// The upper body is heavy and held by its motors: it needs a bigger push to show a flinch (~5 cm at the head).
	const float Scale = Region == ELFHitRegion::Arm ? 1.5f : Region == ELFHitRegion::Head ? 1.2f : Region == ELFHitRegion::Leg ? 0.8f : 2.2f;
	Kick(Bone, Point, Dir, HitKickCmS * Scale);
}

void ALFTestSuspect::EndReaction()
{
	if (ReactRoot == NAME_None)
	{
		return;
	}
	Body->SetAllBodiesBelowSimulatePhysics(ReactRoot, false, true);
	Body->SetAllBodiesBelowPhysicsBlendWeight(ReactRoot, 0.f, false, true);
	PhysicalAnimation->ApplyPhysicalAnimationSettingsBelow(ReactRoot, FPhysicalAnimationData(), true);
	ReactRoot = NAME_None;
	ReactAge = 0.f;
}

void ALFTestSuspect::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	++NumTicks;
	if (ReactRoot == NAME_None || bRagdoll)
	{
		return;
	}
	ReactAge += DeltaSeconds;
	const float T = ReactAge - ReactHoldSeconds;
	if (T >= ReactBlendSeconds)
	{
		EndReaction();
		return;
	}
	const float A = T <= 0.f ? 0.f : T / ReactBlendSeconds;
	const float W = 1.f - A * A * (3.f - 2.f * A);   // smooth back to animation
	Body->SetAllBodiesBelowPhysicsBlendWeight(ReactRoot, W, false, true);
}

void ALFTestSuspect::GoRagdoll(FName Bone, const FVector& Point, const FVector& Dir)
{
	if (bRagdoll)
	{
		return;
	}
	EndReaction();
	bRagdoll = true;
	PhysicalAnimation->ApplyPhysicalAnimationSettingsBelow(TEXT("pelvis"), FPhysicalAnimationData(), true);
	Body->SetSimulatePhysics(true);
	Body->SetAllBodiesPhysicsBlendWeight(1.f);
	Body->WakeAllRigidBodies();
	Kick(Bone, Point, Dir, DeathKickCmS);
}

void ALFTestSuspect::StandUp()
{
	EndReaction();
	bRagdoll = false;
	Body->SetSimulatePhysics(false);
	Body->SetAllBodiesPhysicsBlendWeight(0.f);
	SetActorTransform(HomeTransform, false, nullptr, ETeleportType::ResetPhysics);
	Body->SetWorldTransform(HomeTransform, false, nullptr, ETeleportType::ResetPhysics);
	if (IdleAnim)
	{
		Body->PlayAnimation(IdleAnim, true);
	}
}
