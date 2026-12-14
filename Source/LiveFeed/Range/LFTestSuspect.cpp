#include "Range/LFTestSuspect.h"

#include "Animation/AnimationAsset.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Net/UnrealNetwork.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/PhysicalAnimationComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Bodycam/LFMetaHumanPoseComponent.h"
#include "EngineUtils.h"
#include "Animation/AnimSequenceBase.h"
#include "Bodycam/LFBodycamCharacter.h"
#include "Components/SpotLightComponent.h"
#include "Suspect/LFBlood.h"
#include "Suspect/LFSuspectAnim.h"
#include "Weapon/LFImpactDebris.h"
#include "GroomAsset.h"
#include "Components/LODSyncComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "GroomBindingAsset.h"
#include "GroomComponent.h"
#include "Materials/MaterialInterface.h"

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs GLFSuspectRevive(TEXT("lf.SuspectRevive"), TEXT("Stands every suspect up again, whole (for the test routes)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
	{
		for (TActorIterator<ALFTestSuspect> It(World); It; ++It)
		{
			It->Revive();
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GLFSuspectLook(TEXT("lf.SuspectLook"), TEXT("lf.SuspectLook <bone> [cm up] [cm to his left]: turns the player's view to that part of the nearest suspect, where it is now, dead or alive."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		const ALFTestSuspect* Best = nullptr;
		for (TActorIterator<ALFTestSuspect> It(World); It && Pawn; ++It)
		{
			Best = !Best || FVector::DistSquared(It->GetActorLocation(), Pawn->GetActorLocation()) < FVector::DistSquared(Best->GetActorLocation(), Pawn->GetActorLocation()) ? *It : Best;
		}
		if (Best && Args.Num() > 0)
		{
			const FVector At = Best->GetBody()->GetBoneLocation(FName(*Args[0])) + FVector(0.f, 0.f, Args.Num() > 1 ? FCString::Atof(*Args[1]) : 0.f) + Best->GetBody()->GetForwardVector() * (Args.Num() > 2 ? FCString::Atof(*Args[2]) : 0.f);
			PC->SetControlRotation((At - (Pawn->GetActorLocation() + FVector(0.f, 0.f, 60.f))).Rotation());   // as the route step "suspect" does it
		}
	}));
#endif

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
	// Bullets (Visibility) hit the physics-asset bodies, so a hit knows its bone. The officer and his lens meet the capsule
	// instead (P2-01, P2-02): the officer's own capsule ignored the bodies alive, and threw them about dead (P2-07).
	Body->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Body->SetCollisionObjectType(ECC_PhysicsBody);
	Body->SetCollisionResponseToAllChannels(ECR_Block);
	Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Body->SetGenerateOverlapEvents(false);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	Blocker = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Blocker"));
	Blocker->SetupAttachment(Body);
	Blocker->InitCapsuleSize(30.f, 88.f);
	Blocker->SetRelativeLocation(FVector(0.f, 0.f, 90.f));
	Blocker->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Blocker->SetCollisionObjectType(ECC_WorldDynamic);   // the officer Blueprint's capsule ignores pawns, but not things like doors
	Blocker->SetCollisionResponseToAllChannels(ECR_Ignore);
	Blocker->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Blocker->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
	Blocker->SetGenerateOverlapEvents(false);
	Blocker->SetCanEverAffectNavigation(false);
	Blocker->CanCharacterStepUpOn = ECB_No;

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
	const TCHAR* Male = TEXT("/Game/MetaHumans/Common/Male/Medium/NormalWeight/");
	DressedBodyMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/MetaHumans/Kellan/Male/Medium/NormalWeight/Body/m_med_nrw_body.m_med_nrw_body")));
	TopMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(FString(Male) + TEXT("Tops/Hoodie/Meshes/m_med_nrw_top_hoodie_nrm_High.m_med_nrw_top_hoodie_nrm_High")));
	LegsMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(FString(Male) + TEXT("Bottoms/Cargopants/m_med_nrw_btm_cargopants_High.m_med_nrw_btm_cargopants_High")));
	FeetMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(FString(Male) + TEXT("Shoes/RunningShoes/m_med_nrw_shs_runningshoes_High.m_med_nrw_shs_runningshoes_High")));
}

int32 ALFTestSuspect::PickOutfit() const
{
	if (Outfit >= 0)
	{
		return Outfit % 3;
	}
	// His place among the level's suspects, west to east.
	int32 Before = 0, All = 0;
	for (TActorIterator<ALFTestSuspect> It(GetWorld()); It; ++It)
	{
		const FVector A = It->GetActorLocation(), B = GetActorLocation();
		++All;
		Before += *It != this && (A.X < B.X || (A.X == B.X && A.Y < B.Y)) ? 1 : 0;
	}
	return (Before + (All == 1 ? 1 : 0)) % 3;   // alone (the range): the second man
}

ULFMetaHumanPoseComponent* ALFTestSuspect::Wear(FName Name, USkeletalMesh* Mesh, const TCHAR* Material)
{
	UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, Material);
	if (!Mesh || !M)
	{
		return nullptr;
	}
	ULFMetaHumanPoseComponent* C = NewObject<ULFMetaHumanPoseComponent>(this, Name);
	C->SetupAttachment(Body);
	C->SetSkeletalMesh(Mesh);
	for (int32 i = 0; i < FMath::Max(C->GetNumMaterials(), 1); ++i)
	{
		C->SetMaterial(i, M);
	}
	C->RegisterComponent();
	C->SetPoseSource(Body);
	Garments.Add(C);
	return C;
}

static TAutoConsoleVariable<int32> CVarLFSuspectSecondFace(
	TEXT("lf.SuspectSecondFace"), 0,
	TEXT("1 = outfit B also gets the second man's head. Off: his hair doesn't draw and his skin comes out brick red (realism round 1)."));

void ALFTestSuspect::AddHair(const TCHAR* Groom, const TCHAR* Binding)
{
	const FString Dir = TEXT("/Game/MetaHumans/Kellan/MaleHair/");
	UGroomAsset* G = LoadObject<UGroomAsset>(nullptr, *(Dir + TEXT("Hair/") + Groom));
	UGroomBindingAsset* B = LoadObject<UGroomBindingAsset>(nullptr, *(Dir + TEXT("GroomBinding/") + Binding));
	if (G && B)
	{
		UGroomComponent* C = NewObject<UGroomComponent>(this, Groom);
		C->SetupAttachment(MetaHumanFace);
		C->SetGroomAsset(G, B);
		C->RegisterComponent();
	}
}

void ALFTestSuspect::SetupMetaHuman()
{
	const bool bVisuals = GetNetMode() != NM_DedicatedServer;
	// Dressed: the hoodie, trousers and shoes cover everything but the hands and the head.
	const int32 Who = PickOutfit();
	const TCHAR* Letter = Who == 0 ? TEXT("A") : Who == 1 ? TEXT("B") : TEXT("C");
	USkeletalMesh* Dressed = bVisuals ? DressedBodyMesh.LoadSynchronous() : nullptr;
	if (Dressed)
	{
		auto Cloth = [Letter](const TCHAR* Part) { return FString::Printf(TEXT("/Game/LiveFeed/Suspect/MI_Suspect_%s_%s"), Part, Letter); };
		const bool bAll = Wear(TEXT("Top"), TopMesh.LoadSynchronous(), *Cloth(TEXT("Top"))) && Wear(TEXT("Legs"), LegsMesh.LoadSynchronous(), *Cloth(TEXT("Legs")))
			&& Wear(TEXT("Feet"), FeetMesh.LoadSynchronous(), *Cloth(TEXT("Feet")));
		if (!bAll)
		{
			for (ULFMetaHumanPoseComponent* C : Garments)
			{
				C->DestroyComponent();
			}
			Garments.Reset();
			Dressed = nullptr;
		}
	}
	USkeletalMesh* SecondFace = Dressed && Who == 1 && CVarLFSuspectSecondFace.GetValueOnGameThread() != 0 ? LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/MetaHumans/Kellan/Face/Kellan_FaceMesh")) : nullptr;
	if (SecondFace)
	{
		bMetaHuman = true;
		MetaHumanBody->SetSkeletalMesh(Dressed);
		MetaHumanBody->SetPoseSource(Body);
		MetaHumanFace->SetSkeletalMesh(SecondFace);
		MetaHumanFace->SetPoseSource(MetaHumanBody);
		AddHair(TEXT("Hair_S_360Waves"), TEXT("Hair_S_360Waves_m_med_nrw_head_skmesh_Face_Archetype_Binding"));
		AddHair(TEXT("Eyebrows_M_Full"), TEXT("Eyebrows_M_Full_m_head_Archetype_Binding"));
		AddHair(TEXT("Mustache_S_Stubble"), TEXT("Mustache_S_Stubble_m_head_Archetype_Binding"));
		Body->SetHiddenInGame(true);
		Body->SetCastShadow(false);
		return;
	}
	USkeletalMesh* BodyMesh = !bVisuals ? nullptr : Dressed ? Dressed : MetaHumanBodyMesh.LoadSynchronous();
	USkeletalMesh* OwnBody = BodyMesh ? MetaHumanBodyMesh.LoadSynchronous() : nullptr;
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
		// Hair as cards: the strands broke up into speckles on a moving head at this range (R0-29).
		TArray<UGroomComponent*> Hairs;
		int32 CardsFrom = 0;
		Look->GetComponents(Hairs);
		for (UGroomComponent* H : Hairs)
		{
			H->SetUseCards(true);
			H->SetReceivesDecals(false);   // a decal blackens the whole head of hair
			if (const UGroomAsset* G = H->GroomAsset)
			{
				for (const FHairGroupsLOD& Group : G->GetHairGroupsLOD())
				{
					for (int32 i = 0; i < Group.LODs.Num(); ++i)
					{
						if (Group.LODs[i].GeometryType == EGroomGeometryType::Cards)
						{
							CardsFrom = FMath::Max(CardsFrom, i);
							break;
						}
					}
				}
			}
		}
		UE_LOG(LogTemp, Log, TEXT("LIVE FEED: suspect hair at level %d"), CardsFrom);
		// Past five metres his grey hair turned into the far model's brown helmet: he keeps the near one, he is never far off.
		if (ULODSyncComponent* Sync = Look->FindComponentByClass<ULODSyncComponent>())
		{
			Sync->ForcedLOD = CardsFrom;
		}
		for (UGroomComponent* H : Hairs)
		{
			H->SetForcedLOD(CardsFrom);
		}
		TArray<USkeletalMeshComponent*> Meshes;
		Look->GetComponents(Meshes);
		for (USkeletalMeshComponent* M : Meshes)
		{
			ULFMetaHumanPoseComponent* Leader = M->GetSkeletalMeshAsset() == FaceMesh && FaceMesh ? MetaHumanFace.Get()
				: (M->GetSkeletalMeshAsset() == OwnBody || M->GetSkeletalMeshAsset() == OutfitMesh ? MetaHumanBody.Get() : nullptr);
			if (Leader == MetaHumanBody && Dressed)
			{
				M->SetVisibility(false);   // bare arms and legs and the underwear
			}
			else if (Leader)
			{
				M->SetLeaderPoseComponent(Leader);
				++Followers;
			}
		}
	}
	if (Followers > 0)
	{
		MetaHumanLook = Look;
		MetaHumanBody->SetHiddenInGame(!Dressed, false);   // dressed, its hands show
		MetaHumanFace->SetHiddenInGame(true);
	}
	else
	{
		if (Look)
		{
			Look->Destroy();
		}
		MetaHumanBody->SetOutfit(Dressed ? nullptr : OutfitMesh);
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
	if (ULFImpactDebrisSubsystem* Impacts = GetWorld() ? GetWorld()->GetSubsystem<ULFImpactDebrisSubsystem>() : nullptr)
	{
		Impacts->OnImpactFX.Remove(ImpactHandle);
	}
	Super::EndPlay(Reason);
}

void ALFTestSuspect::BeginPlay()
{
	Super::BeginPlay();
	Impact12.Prepare(*Body);
	Health = MaxHealth;
	HomeTransform = GetActorTransform();
	PhysicalAnimation->SetSkeletalMeshComponent(Body);
	SetupMetaHuman();
	Wounds.Start(Garments);
	if (bMetaHuman)
	{
		MetaHumanFace->AfterCopy = [this](const FReferenceSkeleton& Skeleton, TArray<FTransform>& Pose) { PoseFace(Skeleton, Pose); };
	}
	Spot = GetActorLocation();
	if (ULFImpactDebrisSubsystem* Impacts = GetWorld()->GetSubsystem<ULFImpactDebrisSubsystem>())
	{
		ImpactHandle = Impacts->OnImpactFX.AddUObject(this, &ALFTestSuspect::OnImpact);
	}
	FHitResult Floor;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(LFSuspectFloor), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Floor, Spot + FVector(0.f, 0.f, 40.f), FVector(Spot) - FVector(0.f, 0.f, 60.f), ECC_Pawn, Q))
	{
		FloorGap = float(Spot.Z - Floor.ImpactPoint.Z);
	}
	if (ULFBloodSubsystem* World = GetWorld()->GetSubsystem<ULFBloodSubsystem>())
	{
		World->GetActor();
	}
	StartMind();
}

void ALFTestSuspect::StartMind()
{
	Gait.Start(Body->GetComponentTransform());
	const int32 Seed = int32(GetTypeHash(HomeTransform.GetLocation().ToString()) & 0x7fffffff);
	Mind.Start(Seed);
	Body->SetAnimInstanceClass(ULFSuspectAnimInstance::StaticClass());
	if (ULFSuspectAnimInstance* A = Cast<ULFSuspectAnimInstance>(Body->GetAnimInstance()))
	{
		A->Idle = Cast<UAnimSequenceBase>(IdleAnim);
		A->StartTime = float(Seed % 300) * 0.01f;
		A->PlayRate = 0.9f + float(Seed % 7) * 0.03f;
	}
}

void ALFTestSuspect::Sense()
{
	const FTransform Me = Body->GetComponentTransform();
	const FVector Eyes = Me.TransformPosition(FVector(0.f, 12.f, 168.f));
	Senses = FLFSuspectSenses();
	const ALFBodycamCharacter* Officer = nullptr;
	double Best = FMath::Square(1500.0);
	for (TActorIterator<ALFBodycamCharacter> It(GetWorld()); It; ++It)
	{
		const double D = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
		if (D < Best)
		{
			Best = D;
			Officer = *It;
		}
	}
	if (!Officer)
	{
		return;
	}
	const FVector OfficerEyes = Officer->GetActorLocation() + FVector(0.f, 0.f, 68.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(LFSuspectSees), false, this);
	Params.AddIgnoredActor(Officer);
	FHitResult Block;
	if (GetWorld()->LineTraceSingleByChannel(Block, Eyes, OfficerEyes, ECC_Visibility, Params))
	{
		return;   // he is behind a wall or a door
	}
	Senses.bOfficer = true;
	Senses.OfficerEyes = Me.InverseTransformPosition(OfficerEyes);
	TArray<USpotLightComponent*> Lights;
	Officer->GetComponents(Lights);
	for (const USpotLightComponent* Li : Lights)
	{
		if (!Li->IsVisible() || Li->Intensity <= 0.f)
		{
			continue;
		}
		const FVector To = Eyes - Li->GetComponentLocation();
		const float Deg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float(To.GetSafeNormal() | Li->GetForwardVector()), -1.f, 1.f)));
		// A weapon light dazzles from its edge inwards; a wide, weak spill only a little.
		const float In = 1.f - FMath::SmoothStep(8.f, FMath::Max(FMath::Min(Li->OuterConeAngle, 24.f), 9.f), Deg);
		if (In > Senses.LightInFace)
		{
			Senses.LightInFace = In;
			Senses.Light = Me.InverseTransformPosition(Li->GetComponentLocation());
		}
	}
	FVector Muzzle, Dir;
	Officer->GetMuzzle(Muzzle, Dir);
	const FVector Chest = Me.TransformPosition(FVector(0.f, 8.f, 125.f));
	const float Off = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float((Chest - Muzzle).GetSafeNormal() | Dir), -1.f, 1.f)));
	Senses.bGunOnHim = Officer->GetAimAlpha() > 0.5f && Off < 12.f;
}

void ALFTestSuspect::PoseFace(const FReferenceSkeleton& Skeleton, TArray<FTransform>& Pose) const
{
	// The lids are joints at the centre of each eye: turning them about it closes the eye. Dead: half shut, the eyes still.
	const float Lids = bDead ? FMath::Min(Fall.GetAge() * 1.2f, 0.15f + 0.55f * float(GetTypeHash(GetFName()) % 100) * 0.01f) : Impact12.Lid(Mind.Lids);
	const int32 Head = Skeleton.FindBoneIndex(TEXT("head"));
	if (!Pose.IsValidIndex(Head))
	{
		return;
	}
	// The first man's own head comes with a broader chest than the hoodie was cut for: drawn in, so no skin shows through it.
	// (The skin under the collarbones hangs on spine_04 too: left out, it stood through the cloth as a square hole, P3-06.)
	const int32 Chest = Skeleton.FindBoneIndex(TEXT("spine_04")), Neck = Skeleton.FindBoneIndex(TEXT("neck_01"));
	const int32 Mid = Skeleton.FindBoneIndex(TEXT("spine_05"));
	if (Garments.Num() > 0 && MetaHumanLook.IsValid() && Pose.IsValidIndex(Chest) && Pose.IsValidIndex(Mid) && Neck != INDEX_NONE)
	{
		const FVector C = Pose[Mid].GetLocation();
		for (int32 b = Chest; b < Pose.Num(); ++b)
		{
			if ((b == Chest || Skeleton.BoneIsChildOf(b, Chest)) && b != Neck && !Skeleton.BoneIsChildOf(b, Neck))
			{
				Pose[b].SetLocation(C + (Pose[b].GetLocation() - C) * 0.55f);
				Pose[b].SetScale3D(FVector(0.55f));
			}
		}
	}
	FTransform Ref = FTransform::Identity;
	for (int32 b = Head; b != INDEX_NONE; b = Skeleton.GetParentIndex(b))
	{
		Ref = Ref * Skeleton.GetRefBonePose()[b];
	}
	const FQuat Turn = Pose[Head].GetRotation() * Ref.GetRotation().Inverse();
	const FVector Left = Turn.RotateVector(FVector::ForwardVector), Up = Turn.RotateVector(FVector::UpVector);
	for (const TCHAR* S : { TEXT("L"), TEXT("R") })
	{
		const int32 Eye = Skeleton.FindBoneIndex(FName(FString::Printf(TEXT("FACIAL_%s_Eye"), S)));
		if (!Pose.IsValidIndex(Eye))
		{
			continue;
		}
		const FVector Centre = Pose[Eye].GetLocation();
		auto Rotate = [&](const FString& Bone, const FQuat& Q)
		{
			const int32 b = Skeleton.FindBoneIndex(FName(Bone));
			if (Pose.IsValidIndex(b))
			{
				Pose[b].SetLocation(Centre + Q.RotateVector(Pose[b].GetLocation() - Centre));
				Pose[b].SetRotation(Q * Pose[b].GetRotation());
			}
		};
		const FQuat Look = FQuat(Up, Mind.EyeYaw) * FQuat(Left, Mind.EyePitch);
		Rotate(FString::Printf(TEXT("FACIAL_%s_Eye"), S), Look);
		Rotate(FString::Printf(TEXT("FACIAL_%s_EyeParallel"), S), Look);
		const FQuat Down(Left, -FMath::DegreesToRadians(31.f) * Lids + Mind.EyePitch * 0.5f * (1.f - Lids));
		const FQuat Rise(Left, FMath::DegreesToRadians(6.f) * Lids);
		for (const TCHAR* N : { TEXT("A"), TEXT("A1"), TEXT("A2"), TEXT("A3"), TEXT("B"), TEXT("B1"), TEXT("B2"), TEXT("B3") })
		{
			Rotate(FString::Printf(TEXT("FACIAL_%s_EyelidUpper%s"), S, N), Down);
			Rotate(FString::Printf(TEXT("FACIAL_%s_EyelidLower%s"), S, N), Rise);
		}
	}
}

void ALFTestSuspect::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALFTestSuspect, Health);
	DOREPLIFETIME(ALFTestSuspect, bDead);
	DOREPLIFETIME(ALFTestSuspect, Blood);
	DOREPLIFETIME(ALFTestSuspect, Spot);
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

ELFWoundPlace ALFTestSuspect::PlaceOf(FName Bone, const FVector& Point) const
{
	FName Root;
	switch (RegionOf(Bone, Root))
	{
	case ELFHitRegion::Head: return ELFWoundPlace::Head;
	case ELFHitRegion::Arm:  return ELFWoundPlace::Arm;
	case ELFHitRegion::Leg:  return ELFWoundPlace::Leg;
	default: break;
	}
	const FString S = Bone.ToString();
	// How far off his middle, measured on the part itself, so that it holds when he is bent over.
	const FTransform B = Body->GetBoneTransform(Bone);
	const double Off = FMath::Abs((Point - B.GetLocation()) | Body->GetForwardVector());
	if (S.StartsWith(TEXT("clavicle")))
	{
		return ELFWoundPlace::Shoulder;
	}
	if (S == TEXT("pelvis"))
	{
		return Off > 9.0 ? ELFWoundPlace::Leg : ELFWoundPlace::Gut;   // the hip joint carries the leg
	}
	if (S == TEXT("spine_01") || S == TEXT("spine_02"))
	{
		return ELFWoundPlace::Gut;
	}
	return Off > 12.0 ? ELFWoundPlace::Shoulder : ELFWoundPlace::Chest;
}

float ALFTestSuspect::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	FName Bone = NAME_None;
	FVector Point = GetActorLocation() + FVector(0.f, 0.f, 120.f);
	FVector Dir = DamageCauser ? (GetActorLocation() - DamageCauser->GetActorLocation()).GetSafeNormal2D() : FVector::ForwardVector;
	const bool bBullet = DamageEvent.IsOfType(FPointDamageEvent::ClassID);
	if (bBullet)
	{
		const FPointDamageEvent& P = static_cast<const FPointDamageEvent&>(DamageEvent);
		Bone = P.HitInfo.BoneName;
		Point = P.HitInfo.ImpactPoint;
		Dir = P.ShotDirection.GetSafeNormal();
	}
	const ELFWoundPlace Place = PlaceOf(Bone, Point);
	// The same on every machine and every run for the same hit: did it cut an artery, did it meet the spine?
	const int32 Luck = int32(GetTypeHash(Point.ToCompactString()) % 100);
	const FString S = Bone.ToString();
	const bool bNeck = S.StartsWith(TEXT("neck"));
	const bool bArtery = bNeck ? Luck < 70 : Place == ELFWoundPlace::Leg ? Luck < 35 && (S.StartsWith(TEXT("thigh")) || S == TEXT("pelvis")) : (Place == ELFWoundPlace::Arm && S.StartsWith(TEXT("upperarm"))) || Place == ELFWoundPlace::Shoulder ? Luck < 22 : Place == ELFWoundPlace::Gut && Luck < 10;
	if (HasAuthority() && DamageAmount > 0.f && bBullet)
	{
		MulticastWound(Bone, Point, Dir, uint8(Place), bArtery);
	}
	if (bDead || !HasAuthority() || DamageAmount <= 0.f)
	{
		return 0.f;
	}
	// The pawn's own TakeDamage asks the game mode first (none in tests); health is kept here.
	Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);

	FName Root;
	LastRegion = RegionOf(Bone, Root);
	const float Mult = LastRegion == ELFHitRegion::Head ? HeadDamageMultiplier
		: (LastRegion == ELFHitRegion::Arm || LastRegion == ELFHitRegion::Leg) ? LimbDamageMultiplier : 1.f;
	const float Dealt = DamageAmount * Mult;
	Health = FMath::Max(Health - Dealt, 0.f);
	// How fast it empties him, in shares of what he has to lose a second. A lung or the liver: ten seconds; a calf: minutes.
	const float Rate = Place == ELFWoundPlace::Chest ? 0.075f : Place == ELFWoundPlace::Head ? 0.12f : Place == ELFWoundPlace::Gut ? 0.034f : Place == ELFWoundPlace::Shoulder ? 0.018f : 0.013f;
	BleedPerSecond += (Rate + (bArtery ? 0.045f : 0.f)) * FMath::Clamp(Dealt / 18.f, 0.2f, 1.4f);
	UE_LOG(LogTemp, Log, TEXT("LIVE FEED: suspect hit in %s (%s) for %.0f, health %.0f, place %d%s"),
		*StaticEnum<ELFHitRegion>()->GetNameStringByValue(int64(LastRegion)), *Bone.ToString(), Dealt, Health, int32(Place), bArtery ? TEXT(", artery") : TEXT(""));
	if (Health <= 0.f)
	{
		const bool bSpine = (Place == ELFWoundPlace::Chest || Place == ELFWoundPlace::Gut) && Luck < 35
			&& FMath::Abs((Point - Body->GetBoneLocation(Bone)) | Body->GetForwardVector()) < 4.0;
		Die(Bone, Point, Dir, Place == ELFWoundPlace::Head ? ELFFallCause::Head : bSpine ? ELFFallCause::Spine : Place == ELFWoundPlace::Gut ? ELFFallCause::Gut
			: Place == ELFWoundPlace::Arm || Place == ELFWoundPlace::Leg ? ELFFallCause::Faint : ELFFallCause::Chest);
	}
	else
	{
		MulticastHitReact(Bone, Point, Dir, uint8(Place));
	}
	return Dealt;
}

void ALFTestSuspect::Die(FName Bone, const FVector& Point, const FVector& Dir, ELFFallCause Cause)
{
	Health = 0.f;
	bDead = true;
	MulticastDie(Bone, Point, Dir, uint8(Cause));
}

void ALFTestSuspect::MulticastHitReact_Implementation(FName Bone, FVector_NetQuantize Point, FVector_NetQuantizeNormal Dir, uint8 InPlace)
{
	const ELFWoundPlace Place = ELFWoundPlace(FMath::Min<uint8>(InPlace, uint8(ELFWoundPlace::Leg)));
	StartReaction(Bone, FVector(Point), FVector(Dir));
	const FTransform Me = Body->GetComponentTransform();
	bool bForearm = false;
	if (Place == ELFWoundPlace::Arm)
	{
		for (FName B = Bone; B != NAME_None && !bForearm; B = Body->GetParentBone(B))
		{
			const FString S = B.ToString();
			bForearm = S.StartsWith(TEXT("hand")) || S.StartsWith(TEXT("lowerarm"));
		}
	}
	Mind.Hurt(Me.InverseTransformPosition(FVector(Point)), Place, Me.InverseTransformVectorNoScale(FVector(Dir)), bForearm);
	if (HeldWounds.Num() == 4)
	{
		HeldWounds.RemoveAt(0);
	}
	const FTransform Part = Body->GetBoneTransform(Bone);
	HeldWounds.Add({ Bone, Part.InverseTransformPosition(FVector(Point)), Part.InverseTransformVectorNoScale(-FVector(Dir)) });
	if (Place == ELFWoundPlace::Leg)
	{
		FindSupport();
	}
	// The steps he has to take: a bullet hardly pushes, but a man who is hit throws himself away from it.
	const float Shove = Place == ELFWoundPlace::Chest ? 105.f : Place == ELFWoundPlace::Shoulder ? 85.f : Place == ELFWoundPlace::Gut ? 60.f : Place == ELFWoundPlace::Arm ? 50.f : 35.f;
	const FVector Flat = FVector(Dir.X, Dir.Y, 0.f).GetSafeNormal();
	const float Aside = FMath::Clamp(float((FVector(Point) - GetActorLocation()) | Body->GetForwardVector()) / 15.f, -1.f, 1.f);
	Gait.Push(Flat * Shove - Body->GetForwardVector() * (Aside * Shove * 0.35f));
}

void ALFTestSuspect::MulticastWound_Implementation(FName Bone, FVector_NetQuantize Point, FVector_NetQuantizeNormal Dir, uint8 InPlace, bool bArtery)
{
	Impact12.Burst(*Body, Bone, FVector(Point), FVector(Dir), bRagdoll);
	const ELFWoundPlace Place = ELFWoundPlace(FMath::Min<uint8>(InPlace, uint8(ELFWoundPlace::Leg)));
	const FVector P(Point), D = FVector(Dir).GetSafeNormal();
	if (bRagdoll)
	{
		Fall.Hit(*Body, Bone, P, D);
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bTrunk = Place != ELFWoundPlace::Arm && Place != ELFWoundPlace::Leg;
	if (bTrunk && Now - LastWoundTime < 0.03 && FMath::PointDistToLine(P, LastWoundDir, LastWoundAt) < 4.0)
	{
		return;   // the same bullet, further in
	}
	if (bTrunk)
	{
		LastWoundTime = Now;
		LastWoundAt = P;
		LastWoundDir = D;
	}
	FLFWoundHit W;
	W.Bone = Bone;
	W.Point = P;
	W.Dir = D;
	W.Place = Place;
	W.bArtery = bArtery;
	// Where it comes out: look back along its path from behind him. A limb ends where that limb ends; the trunk is one.
	FHitResult Back;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(LFWoundExit), false);
	const float Deep = bTrunk ? 48.f : 22.f;
	if (Body->LineTraceComponent(Back, P + D * Deep, P + D, Q) && !Back.bStartPenetrating)
	{
		W.bExit = true;
		W.Exit = Back.ImpactPoint;
		W.ExitBone = Back.BoneName != NAME_None ? Back.BoneName : Bone;
		const ELFHitRegion Other = [&]() { FName R; return RegionOf(W.ExitBone, R); }();
		if (bTrunk && Place != ELFWoundPlace::Head && Other == ELFHitRegion::Arm)
		{
			W.ExitBone = Bone;   // an arm behind him is not his back
			W.Exit = P + D * 24.f;
		}
	}
	Wounds.Add(*Body, W);
}

void ALFTestSuspect::MulticastDie_Implementation(FName Bone, FVector_NetQuantize Point, FVector_NetQuantizeNormal Dir, uint8 InCause)
{
	GoRagdoll(Bone, FVector(Point), FVector(Dir), ELFFallCause(FMath::Min<uint8>(InCause, uint8(ELFFallCause::Faint))));
}

void ALFTestSuspect::OnImpact(const FVector& Pos, const FVector& Normal, ELFImpactSurface Surface, float EnergyJ)
{
	if (bDead || Surface == ELFImpactSurface::Flesh)
	{
		return;
	}
	const ALFBodycamCharacter* Officer = nullptr;
	double Best = FMath::Square(3000.0);
	for (TActorIterator<ALFBodycamCharacter> It(GetWorld()); It; ++It)
	{
		const double D = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
		if (D < Best)
		{
			Best = D;
			Officer = *It;
		}
	}
	HearShot(Officer ? Officer->GetActorLocation() + FVector(0.f, 0.f, 45.f) : Pos, Pos);
}

void ALFTestSuspect::HearShot(const FVector& From, const FVector& To)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (bDead || Now - LastScare < 0.05)
	{
		return;
	}
	LastScare = float(Now);
	const FVector Feet = GetActorLocation();
	FVector A, B;
	FMath::SegmentDistToSegmentSafe(From, To, Feet, Feet + FVector(0.f, 0.f, 175.f), A, B);
	const float Past = float(FVector::Dist(A, B)), Away = float(FVector::Dist(From, Feet));
	const float Near = Past < 150.f ? 1.f - 0.3f * Past / 150.f : 0.f;                        // it went past him or struck at his feet
	const float Loud = Away < 2000.f ? 0.30f + 0.40f * (1.f - Away / 2000.f) : 0.f;           // it only went off
	Mind.Scare(FMath::Max(Near, Loud));
}

void ALFTestSuspect::MulticastRevive_Implementation()
{
	StandUp();
}

void ALFTestSuspect::OnRep_Dead()
{
	if (bDead && !bRagdoll)
	{
		GoRagdoll(NAME_None, GetActorLocation(), -GetActorRightVector(), ELFFallCause::Chest);
	}
}

void ALFTestSuspect::Revive()
{
	if (!HasAuthority())
	{
		return;
	}
	Health = MaxHealth;
	Blood = 1.f;
	BleedPerSecond = 0.f;
	Spot = HomeTransform.GetLocation();
	bDead = false;
	LastRegion = ELFHitRegion::None;
	MulticastRevive();
}

void ALFTestSuspect::Kick(FName Bone, const FVector& Point, const FVector& Dir, float SpeedCmS)
{
	FBodyInstance* BI = Bone != NAME_None ? Body->GetBodyInstance(Bone) : nullptr;
	if (!BI || !BI->IsInstanceSimulatingPhysics())
	{
		Bone = Reactions.Num() > 0 ? Reactions.Last().Root : FName(TEXT("spine_03"));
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
	// Inside a part that is loose already (an arm while the trunk swings): that one starts again. Around one: it takes it over.
	// Anything else goes its own way beside it.
	auto Within = [this](FName Child, FName Parent) { for (FName B = Child; B != NAME_None; B = Body->GetParentBone(B)) { if (B == Parent) { return true; } } return false; };
	for (FReaction& R : Reactions)
	{
		if (R.Root != Root && Within(Root, R.Root))
		{
			R.Age = 0.f;
			Kick(Bone, Point, Dir, HitKickCmS * (Region == ELFHitRegion::Arm ? 1.5f : 1.2f));
			return;
		}
	}
	Reactions.RemoveAll([&](const FReaction& R) { return Within(R.Root, Root); });
	Reactions.Add({ Root, 0.f });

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

void ALFTestSuspect::EndReaction(FName Root)
{
	Body->SetAllBodiesBelowSimulatePhysics(Root, false, true);
	Body->SetAllBodiesBelowPhysicsBlendWeight(Root, 0.f, false, true);
	PhysicalAnimation->ApplyPhysicalAnimationSettingsBelow(Root, FPhysicalAnimationData(), true);
}

void ALFTestSuspect::EndReactions()
{
	for (const FReaction& R : Reactions)
	{
		EndReaction(R.Root);
	}
	Reactions.Reset();
}

void ALFTestSuspect::TickReactions(float Dt)
{
	for (int32 i = Reactions.Num() - 1; i >= 0; --i)
	{
		FReaction& R = Reactions[i];
		R.Age += Dt;
		const float T = R.Age - ReactHoldSeconds;
		if (T >= ReactBlendSeconds)
		{
			EndReaction(R.Root);
			Reactions.RemoveAt(i);
			continue;
		}
		const float A = T <= 0.f ? 0.f : T / ReactBlendSeconds;
		Body->SetAllBodiesBelowPhysicsBlendWeight(R.Root, 1.f - A * A * (3.f - 2.f * A), false, true);   // smooth back to animation
	}
}

void ALFTestSuspect::FeelBody()
{
	const FTransform Me = Body->GetComponentTransform();
	auto At = [&](const TCHAR* Bone) { return Me.InverseTransformPosition(Body->GetBoneLocation(Bone)); };
	FLFSuspectBodyNow B;
	B.bValid = true;
	B.Shoulder[0] = At(TEXT("upperarm_l")); B.Shoulder[1] = At(TEXT("upperarm_r"));
	B.Hip[0] = At(TEXT("thigh_l"));         B.Hip[1] = At(TEXT("thigh_r"));
	B.Knee[0] = At(TEXT("calf_l"));         B.Knee[1] = At(TEXT("calf_r"));
	for (int32 i = 0; i < HeldWounds.Num(); ++i)
	{
		const FTransform Part = Body->GetBoneTransform(HeldWounds[i].Bone);
		B.Wound[i] = Me.InverseTransformPosition(Part.TransformPosition(HeldWounds[i].Local));
		B.WoundOut[i] = Me.InverseTransformVectorNoScale(Part.TransformVectorNoScale(HeldWounds[i].LocalOut));
	}
	Mind.SetBody(B);
	Mind.SetSupport(bSupport, Me.InverseTransformPosition(SupportPoint), Me.InverseTransformVectorNoScale(SupportNormal));
}

void ALFTestSuspect::FindSupport()
{
	bSupport = false;
	const FVector From = GetActorLocation() + FVector(0.f, 0.f, 112.f);
	const FVector Officer = Body->GetComponentTransform().TransformPosition(Senses.OfficerEyes);
	const FVector ToHim = Senses.bOfficer ? ((Officer - From) * FVector(1.f, 1.f, 0.f)).GetSafeNormal() : FVector::ZeroVector;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(LFSuspectSupport), false, this);
	float Best = 330.f;
	for (int32 i = 0; i < 24; ++i)
	{
		const FVector D = FVector(1.f, 0.f, 0.f).RotateAngleAxis(i * 15.f, FVector::UpVector);
		FHitResult H, Low;
		if ((D | ToHim) > 0.35 || !GetWorld()->LineTraceSingleByChannel(H, From, From + D * Best, ECC_Visibility, Q) || H.bStartPenetrating || FMath::Abs(H.ImpactNormal.Z) > 0.3
			|| !H.GetComponent() || H.GetComponent()->Mobility == EComponentMobility::Movable || (D | H.ImpactNormal) > -0.6)
		{
			continue;
		}
		// Solid from the hip up: not the edge of a table, not a hanging sign.
		const FVector Down(0.f, 0.f, -30.f), UpBy(0.f, 0.f, 32.f);
		if (GetWorld()->LineTraceSingleByChannel(Low, From + Down, From + Down + D * (H.Distance + 15.f), ECC_Visibility, Q) && GetWorld()->LineTraceSingleByChannel(Low, From + UpBy, From + UpBy + D * (H.Distance + 15.f), ECC_Visibility, Q))
		{
			Best = H.Distance;
			bSupport = true;
			SupportPoint = H.ImpactPoint;
			SupportNormal = H.ImpactNormal;
		}
	}
}

void ALFTestSuspect::TurnAbout(float Dt)
{
	// Lame, he half turns the way he is going and looks back over his shoulder; standing he comes round to the gun again.
	if (!Senses.bOfficer || Mind.GetLevel() > 0)
	{
		return;
	}
	const FTransform Me = Body->GetComponentTransform();
	const FVector Wish = Me.TransformVectorNoScale(Mind.GetWish());
	const FVector ToHim = (Me.TransformPosition(Senses.OfficerEyes) - Me.GetLocation()) * FVector(1.f, 1.f, 0.f);
	const float Now = float(Me.TransformVectorNoScale(FVector::RightVector).Rotation().Yaw), Him = float(ToHim.Rotation().Yaw);
	float Want, Rate;
	if (Mind.IsHobbling())
	{
		Want = Him + FMath::Clamp(FMath::FindDeltaAngleDegrees(Him, float(Wish.Rotation().Yaw)), -105.f, 105.f);
		Rate = 95.f;
	}
	else
	{
		Want = Him + FMath::Clamp(FMath::FindDeltaAngleDegrees(Him, Now), -40.f, 40.f);
		Rate = 45.f;
	}
	const float D = FMath::FindDeltaAngleDegrees(Now, Want);
	if (FMath::Abs(D) > 1.f)
	{
		SetActorRotation(GetActorRotation() + FRotator(0.f, FMath::Clamp(D, -Rate * Dt, Rate * Dt) * FMath::Min(FMath::Abs(D) / 15.f, 1.f), 0.f));
	}
}

void ALFTestSuspect::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Impact12.Update(*Body, DeltaSeconds, bRagdoll);
	++NumTicks;
	Wounds.Tick(*Body, DeltaSeconds, bRagdoll ? Fall.GetAge() : 0.f, !bRagdoll || Fall.GetAge() < 1.6f);
	if (HasAuthority() && !bDead && BleedPerSecond > 0.f)
	{
		Blood = FMath::Max(Blood - BleedPerSecond * DeltaSeconds, 0.f);
		if (Blood <= 0.2f)
		{
			UE_LOG(LogTemp, Log, TEXT("LIVE FEED: CAPTURE suspect %s bled out"), *GetName());
			Die(TEXT("pelvis"), Body->GetBoneLocation(TEXT("pelvis")), -Body->GetRightVector(), ELFFallCause::Faint);
		}
	}
	Bump(DeltaSeconds);
	if (bRagdoll)
	{
		Fall.Tick(*Body, DeltaSeconds);
		if (Fall.IsSettled() && !bFallLogged)
		{
			bFallLogged = true;
			UE_LOG(LogTemp, Log, TEXT("LIVE FEED: CAPTURE suspect at rest after %.1f s (down at %.2f s, cause %d), head %.0f cm up, rose %.1f cm on the way down"),
				Fall.GetAge(), Fall.GetDownTime(), int32(Fall.GetCause()), Fall.GetHeadHeight(), Fall.GetHeadRise());
		}
	}
	if (!bRagdoll)
	{
		NextLook -= DeltaSeconds;
		if (NextLook <= 0.f)
		{
			NextLook = 0.05f;
			Sense();
		}
		TurnAbout(DeltaSeconds);
		Walk(DeltaSeconds);
		FeelBody();
		Mind.SetWeak(FMath::Clamp((1.f - Blood) / 0.8f, 0.f, 1.f));
		const ELFSuspectMood Before = Mind.GetMood();
		Mind.Tick(DeltaSeconds, Senses);
		if (Mind.GetMood() != Before)
		{
			UE_LOG(LogTemp, Log, TEXT("LIVE FEED: CAPTURE suspect %s: mood %d (light %.2f, gun on him %d)"), *GetName(), int32(Mind.GetMood()), Senses.LightInFace, Senses.bGunOnHim ? 1 : 0);
		}
		if (ULFSuspectAnimInstance* A = Cast<ULFSuspectAnimInstance>(Body->GetAnimInstance()))
		{
			A->Pose = Mind.GetPose();
	Impact12.Animate(A->Pose);
			A->Pose.RootLift = Garments.Num() > 0 ? 2.f : 0.f;   // the soles of his shoes
		}
	}
	if (!bRagdoll)
	{
		TickReactions(DeltaSeconds);
	}
}

void ALFTestSuspect::Walk(float Dt)
{
	const FTransform Me = Body->GetComponentTransform();
	FVector Step = Gait.Tick(Dt, Me, Me.TransformVectorNoScale(Mind.GetWish()), Mind.GetLegHurt(0), Mind.GetLegHurt(1));
	Mind.SetFeet(Gait.GetFoot(0), Gait.GetFoot(1), Gait.GetHips());
	FVector At = GetActorLocation();
	if (!HasAuthority() && !FVector(Spot).IsZero())
	{
		Step += (FVector(Spot) - At) * FMath::Min(Dt * 5.f, 1.f);   // the server says where he is; his feet are worked out here
	}
	if (Step.SizeSquared() < 1.e-6)
	{
		return;
	}
	FCollisionQueryParams Q(SCENE_QUERY_STAT(LFSuspectWalk), false, this);
	FHitResult H;
	const FVector Mid(0.f, 0.f, 102.f);   // the lowest 20 cm are steps, kerbs and litter
	if (GetWorld()->SweepSingleByChannel(H, At + Mid, At + Mid + Step, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(27.f, 80.f), Q))
	{
		if (!H.bStartPenetrating)
		{
			Gait.Blocked(H.ImpactNormal);
			Step = FVector::VectorPlaneProject(Step, FVector(H.ImpactNormal.X, H.ImpactNormal.Y, 0.f).GetSafeNormal()) * 0.5f;
		}
		else if ((Step | (At + Mid - H.ImpactPoint)) < 0.0)
		{
			Step = FVector::ZeroVector;
		}
	}
	const FVector To = At + FVector(Step.X, Step.Y, 0.f);
	if (!GetWorld()->LineTraceSingleByChannel(H, To + FVector(0.f, 0.f, 40.f), To - FVector(0.f, 0.f, 40.f), ECC_Pawn, Q) || FVector::Dist2D(To, HomeTransform.GetLocation()) > 450.0)
	{
		Gait.Blocked(-Step.GetSafeNormal());   // an edge, or far enough
		return;
	}
	At = FVector(To.X, To.Y, FMath::FInterpTo(At.Z, H.ImpactPoint.Z + FloorGap, Dt, 12.f));
	SetActorLocation(At, false, nullptr, ETeleportType::None);
	if (HasAuthority())
	{
		Spot = At;
	}
}

void ALFTestSuspect::Bump(float Dt)
{
	for (TActorIterator<ALFBodycamCharacter> It(GetWorld()); It; ++It)
	{
		const FVector Vel = It->GetVelocity(), At = It->GetActorLocation();
		if (bRagdoll)
		{
			if (Fall.Boots(*Body, At - FVector(0.f, 0.f, It->GetSimpleCollisionHalfHeight()), Vel))
			{
				It->WadeThroughBody();
			}
			continue;
		}
		// Alive: chest to chest. He is pushed a step back and starts; the officer is stopped by the capsule.
		const FVector To = (GetActorLocation() - At) * FVector(1.f, 1.f, 0.f);
		const float Now = GetWorld()->GetTimeSeconds();
		if (To.Size() < 74.f && FMath::Abs(At.Z - 92.f - GetActorLocation().Z) < 80.f && Now - LastBump > 0.7f && It->GetLastMovementInputVector().SizeSquared() + Vel.SizeSquared2D() > 1.f && ((Vel + It->GetLastMovementInputVector() * 50.f) | To) > 0.0)
		{
			LastBump = Now;
			Gait.Push(To.GetSafeNormal() * 62.f);
			Mind.Startle(0.55f);
			UE_LOG(LogTemp, Log, TEXT("LIVE FEED: CAPTURE officer bumps into %s, %.0f cm apart"), *GetName(), To.Size());
		}
	}
}

void ALFTestSuspect::GoRagdoll(FName Bone, const FVector& Point, const FVector& Dir, ELFFallCause Cause)
{
	if (bRagdoll)
	{
		return;
	}
	EndReactions();
	bRagdoll = true;
	// The hit reactions' motors go altogether: their hidden target bodies keep following the idle.
	PhysicalAnimation->SetSkeletalMeshComponent(nullptr);
	Body->SetSimulatePhysics(true);
	Body->SetAllBodiesPhysicsBlendWeight(1.f);
	Body->WakeAllRigidBodies();
	bFallLogged = false;
	Blocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Fall.Begin(*Body, Dir, GetTypeHash(HomeTransform.GetLocation().ToString()) + NumTicks, Cause, Gait.GetVelocity());
	Kick(Bone, Point, Dir, DeathKickCmS);
}

void ALFTestSuspect::StandUp()
{
	Impact12.Reset();
	EndReactions();
	Wounds.Clear();
	if (bRagdoll)
	{
		Fall.End(*Body);
		PhysicalAnimation->SetSkeletalMeshComponent(Body);
	}
	bRagdoll = false;
	if (ULFBloodSubsystem* World = GetWorld()->GetSubsystem<ULFBloodSubsystem>())
	{
		World->Clear();
	}
	Blocker->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetSimulatePhysics(false);
	Body->SetAllBodiesPhysicsBlendWeight(0.f);
	SetActorTransform(HomeTransform, false, nullptr, ETeleportType::ResetPhysics);
	Body->SetWorldTransform(HomeTransform, false, nullptr, ETeleportType::ResetPhysics);
	Mind = FLFSuspectMind();
	HeldWounds.Reset();
	bSupport = false;
	StartMind();
}
