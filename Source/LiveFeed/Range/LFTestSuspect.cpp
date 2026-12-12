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
#include "EngineUtils.h"
#include "Animation/AnimSequenceBase.h"
#include "Bodycam/LFBodycamCharacter.h"
#include "Components/SpotLightComponent.h"
#include "Suspect/LFSuspectAnim.h"
#include "GroomAsset.h"
#include "GroomBindingAsset.h"
#include "GroomComponent.h"
#include "Materials/MaterialInterface.h"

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
		Look->GetComponents(Hairs);
		for (UGroomComponent* H : Hairs)
		{
			H->SetUseCards(true);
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
	Super::EndPlay(Reason);
}

void ALFTestSuspect::BeginPlay()
{
	Super::BeginPlay();
	Health = MaxHealth;
	HomeTransform = GetActorTransform();
	PhysicalAnimation->SetSkeletalMeshComponent(Body);
	SetupMetaHuman();
	Wounds.Start(Garments);
	if (bMetaHuman)
	{
		MetaHumanFace->AfterCopy = [this](const FReferenceSkeleton& Skeleton, TArray<FTransform>& Pose) { PoseFace(Skeleton, Pose); };
	}
	StartMind();
}

void ALFTestSuspect::StartMind()
{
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
	const float Lids = bDead ? FMath::Min(Fall.GetAge() * 1.2f, 0.42f) : Mind.Lids;
	const int32 Head = Skeleton.FindBoneIndex(TEXT("head"));
	if (!Pose.IsValidIndex(Head))
	{
		return;
	}
	// The first man's own head comes with a broader chest than the hoodie was cut for: drawn in, so no skin shows through it.
	const int32 Chest = Skeleton.FindBoneIndex(TEXT("spine_05")), Neck = Skeleton.FindBoneIndex(TEXT("neck_01"));
	if (Garments.Num() > 0 && MetaHumanLook.IsValid() && Pose.IsValidIndex(Chest) && Neck != INDEX_NONE)
	{
		const FVector C = Pose[Chest].GetLocation();
		for (int32 b = Chest; b < Pose.Num(); ++b)
		{
			if ((b == Chest || Skeleton.BoneIsChildOf(b, Chest)) && b != Neck && !Skeleton.BoneIsChildOf(b, Neck))
			{
				Pose[b].SetLocation(C + (Pose[b].GetLocation() - C) * 0.8f);
				Pose[b].SetScale3D(FVector(0.8f));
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
	if (HasAuthority() && DamageAmount > 0.f && DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& P = static_cast<const FPointDamageEvent&>(DamageEvent);
		MulticastWound(P.HitInfo.BoneName, P.HitInfo.ImpactPoint, P.ShotDirection.GetSafeNormal());
	}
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
		Mind.Hurt(Body->GetComponentTransform().InverseTransformPosition(Point));
	}
	return Dealt;
}

void ALFTestSuspect::MulticastHitReact_Implementation(FName Bone, FVector_NetQuantize Point, FVector_NetQuantizeNormal Dir)
{
	StartReaction(Bone, FVector(Point), FVector(Dir));
}

void ALFTestSuspect::MulticastWound_Implementation(FName Bone, FVector_NetQuantize Point, FVector_NetQuantizeNormal Dir)
{
	FName Root;
	const ELFHitRegion Part = RegionOf(Bone, Root);
	const bool bTrunk = Part == ELFHitRegion::Torso;
	// A fixed spread per place, so it is the same on every machine: 5-8 cm on the trunk, less on an arm or a leg.
	const float Vary = float(GetTypeHash(FVector(Point).ToString()) % 100) * 0.01f;
	Wounds.Add(*Body, Bone, FVector(Point), FVector(Dir), bTrunk, (bTrunk ? 5.f : 3.2f) + 3.f * Vary);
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
	Wounds.Tick(*Body, DeltaSeconds, bRagdoll ? Fall.GetAge() : 0.f);
	if (bRagdoll)
	{
		Fall.Tick(*Body, DeltaSeconds);
		if (Fall.IsSettled() && !bFallLogged)
		{
			bFallLogged = true;
			UE_LOG(LogTemp, Log, TEXT("LIVE FEED: CAPTURE suspect at rest after %.1f s, head %.0f cm up, rose %.1f cm on the way down"),
				Fall.GetAge(), Fall.GetHeadHeight(), Fall.GetHeadRise());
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
		const ELFSuspectMood Before = Mind.GetMood();
		Mind.Tick(DeltaSeconds, Senses);
		if (Mind.GetMood() != Before)
		{
			UE_LOG(LogTemp, Log, TEXT("LIVE FEED: CAPTURE suspect %s: mood %d (light %.2f, gun on him %d)"), *GetName(), int32(Mind.GetMood()), Senses.LightInFace, Senses.bGunOnHim ? 1 : 0);
		}
		if (ULFSuspectAnimInstance* A = Cast<ULFSuspectAnimInstance>(Body->GetAnimInstance()))
		{
			A->Pose = Mind.GetPose();
			A->Pose.RootLift = Garments.Num() > 0 ? 2.f : 0.f;   // the soles of his shoes
		}
	}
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
	// The hit reactions' motors go altogether: their hidden target bodies keep following the idle.
	PhysicalAnimation->SetSkeletalMeshComponent(nullptr);
	Body->SetSimulatePhysics(true);
	Body->SetAllBodiesPhysicsBlendWeight(1.f);
	Body->WakeAllRigidBodies();
	bFallLogged = false;
	Fall.Begin(*Body, Dir, GetTypeHash(HomeTransform.GetLocation().ToString()) + NumTicks);
	Kick(Bone, Point, Dir, DeathKickCmS);
}

void ALFTestSuspect::StandUp()
{
	EndReaction();
	Wounds.Clear();
	if (bRagdoll)
	{
		Fall.End(*Body);
		PhysicalAnimation->SetSkeletalMeshComponent(Body);
	}
	bRagdoll = false;
	Body->SetSimulatePhysics(false);
	Body->SetAllBodiesPhysicsBlendWeight(0.f);
	SetActorTransform(HomeTransform, false, nullptr, ETeleportType::ResetPhysics);
	Body->SetWorldTransform(HomeTransform, false, nullptr, ETeleportType::ResetPhysics);
	StartMind();
}
