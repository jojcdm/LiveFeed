#include "Bodycam/LFMetaHumanPoseComponent.h"

#include "Engine/SkinnedAsset.h"
#include "ReferenceSkeleton.h"

ULFMetaHumanPoseComponent::ULFMetaHumanPoseComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After physics, so a ragdoll or a physical hit reaction on the source (blended in after its own tick) is copied.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	bEnableUpdateRateOptimizations = false;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	CanCharacterStepUpOn = ECB_No;
}

void ULFMetaHumanPoseComponent::SetPoseSource(USkeletalMeshComponent* InSource)
{
	if (Source.IsValid())
	{
		PrimaryComponentTick.RemovePrerequisite(Source.Get(), Source->PrimaryComponentTick);
	}
	Source = InSource;
	CachedMesh = nullptr;
	if (InSource)
	{
		// The source's final pose (its IK runs in FinalizeBoneTransform) must be ready before this one copies it.
		PrimaryComponentTick.AddPrerequisite(InSource, InSource->PrimaryComponentTick);
	}
	// The MetaHuman body's own post-process graph would only be overwritten.
	SetDisablePostProcessBlueprint(true);
}

void ULFMetaHumanPoseComponent::SetOutfit(USkeletalMesh* OutfitMesh)
{
	if (!OutfitMesh)
	{
		if (Outfit)
		{
			Outfit->DestroyComponent();
			Outfit = nullptr;
		}
		return;
	}
	if (!Outfit)
	{
		Outfit = NewObject<USkeletalMeshComponent>(GetOwner() ? static_cast<UObject*>(GetOwner()) : static_cast<UObject*>(this), TEXT("MetaHumanOutfit"));
		Outfit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Outfit->SetGenerateOverlapEvents(false);
		Outfit->SetOwnerNoSee(bOwnerNoSee);
		Outfit->bCastHiddenShadow = bCastHiddenShadow;
		Outfit->SetupAttachment(this);
		if (GetWorld())
		{
			Outfit->RegisterComponent();
		}
		Outfit->AttachToComponent(this, FAttachmentTransformRules::SnapToTargetIncludingScale);
	}
	Outfit->SetSkeletalMesh(OutfitMesh);
	Outfit->SetLeaderPoseComponent(this);
	Outfit->SetVisibility(IsVisible());
}

void ULFMetaHumanPoseComponent::SetAllMaterials(UMaterialInterface* Material)
{
	for (USkeletalMeshComponent* M : { static_cast<USkeletalMeshComponent*>(this), Outfit.Get() })
	{
		if (M && Material)
		{
			for (int32 i = 0; i < M->GetNumMaterials(); ++i)
			{
				M->SetMaterial(i, Material);
			}
		}
	}
}

namespace LFMetaHumanPose
{
	TArray<FTransform> RefComponentSpace(const FReferenceSkeleton& R)
	{
		TArray<FTransform> CS;
		CS.SetNum(R.GetNum());
		for (int32 i = 0; i < R.GetNum(); ++i)
		{
			const int32 P = R.GetParentIndex(i);
			CS[i] = P == INDEX_NONE ? R.GetRefBonePose()[i] : R.GetRefBonePose()[i] * CS[P];
		}
		return CS;
	}

	/** Which local axis of a bone (in its reference pose) runs along the given component-space direction. */
	int32 AxisAlong(const FTransform& BoneRef, const FVector& Dir)
	{
		const FVector L = BoneRef.InverseTransformVectorNoScale(Dir).GetAbs();
		return L.X >= L.Y && L.X >= L.Z ? 0 : (L.Y >= L.Z ? 1 : 2);
	}
}

void ULFMetaHumanPoseComponent::BuildMap()
{
	USkinnedAsset* Mesh = GetSkinnedAsset();
	USkinnedAsset* SrcMesh = Source.IsValid() ? Source->GetSkinnedAsset() : nullptr;
	CachedMesh = Mesh;
	CachedSourceMesh = SrcMesh;
	SourceIndex.Reset();
	RefRotOffset.Reset();
	LocalRef.Reset();
	Parent.Reset();
	Stretches.Reset();
	MappedCount = 0;
	if (!Mesh || !SrcMesh)
	{
		return;
	}
	const FReferenceSkeleton& R = Mesh->GetRefSkeleton();
	const FReferenceSkeleton& SR = SrcMesh->GetRefSkeleton();
	const TArray<FTransform> RefCS = LFMetaHumanPose::RefComponentSpace(R);
	const TArray<FTransform> SrcRefCS = LFMetaHumanPose::RefComponentSpace(SR);
	const int32 N = R.GetNum();
	SourceIndex.Init(INDEX_NONE, N);
	RefRotOffset.Init(FQuat::Identity, N);
	LocalRef = R.GetRefBonePose();
	Parent.SetNum(N);
	for (int32 i = 0; i < N; ++i)
	{
		Parent[i] = R.GetParentIndex(i);
		const int32 j = SR.FindBoneIndex(R.GetBoneName(i));
		if (j != INDEX_NONE)
		{
			SourceIndex[i] = j;
			// current = source current * (source ref^-1 * this ref): the source bone's motion from its reference pose.
			RefRotOffset[i] = SrcRefCS[j].GetRotation().Inverse() * RefCS[i].GetRotation();
			++MappedCount;
		}
	}
	static const TCHAR* Limbs[][2] = {
		{ TEXT("upperarm_l"), TEXT("lowerarm_l") }, { TEXT("lowerarm_l"), TEXT("hand_l") },
		{ TEXT("upperarm_r"), TEXT("lowerarm_r") }, { TEXT("lowerarm_r"), TEXT("hand_r") },
		{ TEXT("thigh_l"), TEXT("calf_l") }, { TEXT("calf_l"), TEXT("foot_l") },
		{ TEXT("thigh_r"), TEXT("calf_r") }, { TEXT("calf_r"), TEXT("foot_r") } };
	for (const auto& Limb : Limbs)
	{
		FStretch St;
		St.Bone = R.FindBoneIndex(Limb[0]);
		St.End = R.FindBoneIndex(Limb[1]);
		if (St.Bone == INDEX_NONE || St.End == INDEX_NONE || SourceIndex[St.Bone] == INDEX_NONE || SourceIndex[St.End] == INDEX_NONE)
		{
			continue;
		}
		const FVector Seg = RefCS[St.End].GetLocation() - RefCS[St.Bone].GetLocation();
		St.RefLength = FMath::Max(Seg.Size(), 1.f);
		St.Axis = LFMetaHumanPose::AxisAlong(RefCS[St.Bone], Seg);
		for (int32 i = 0; i < N; ++i)
		{
			if (Parent[i] == St.Bone && SourceIndex[i] != INDEX_NONE && R.GetBoneName(i).ToString().Contains(TEXT("twist")))
			{
				St.Twists.Add({ i, LFMetaHumanPose::AxisAlong(RefCS[i], Seg) });
			}
		}
		Stretches.Add(MoveTemp(St));
	}
}

void ULFMetaHumanPoseComponent::CopyPose(TArray<FTransform>& Pose, const TArray<FTransform>& SourcePose, const FTransform& SourceToThis)
{
	const int32 N = SourceIndex.Num();
	if (Pose.Num() != N)
	{
		return;
	}
	// 1. Shared bones: the source bone's place and motion.
	for (int32 i = 0; i < N; ++i)
	{
		const int32 j = SourceIndex[i];
		if (j != INDEX_NONE && SourcePose.IsValidIndex(j))
		{
			const FTransform X = SourcePose[j] * SourceToThis;
			Pose[i] = FTransform((X.GetRotation() * RefRotOffset[i]).GetNormalized(), X.GetLocation(), FVector::OneVector);
		}
	}
	// 2. Limbs stretch to the source's segment length (and their twist bones with them).
	for (const FStretch& St : Stretches)
	{
		const float K = FMath::Clamp(FVector::Dist(Pose[St.End].GetLocation(), Pose[St.Bone].GetLocation()) / St.RefLength, 0.5f, 2.f);
		FVector S(1.f);
		S[St.Axis] = K;
		Pose[St.Bone].SetScale3D(S);
		for (const TPair<int32, int32>& T : St.Twists)
		{
			FVector TS(1.f);
			TS[T.Value] = K;
			Pose[T.Key].SetScale3D(TS);
		}
	}
	// 3. Bones only this mesh has follow their parent in their reference pose (stretched along with it).
	for (int32 i = 0; i < N; ++i)
	{
		if ((SourceIndex[i] == INDEX_NONE || !SourcePose.IsValidIndex(SourceIndex[i])) && Parent[i] != INDEX_NONE)
		{
			FTransform T = LocalRef[i] * Pose[Parent[i]];
			T.SetScale3D(FVector::OneVector);
			Pose[i] = T;
		}
	}
	++PoseCopies;
}

void ULFMetaHumanPoseComponent::FinalizeBoneTransform()
{
	USkeletalMeshComponent* Src = Source.Get();
	if (Src && GetSkinnedAsset() && Src->GetSkinnedAsset())
	{
		if (CachedMesh.Get() != GetSkinnedAsset() || CachedSourceMesh.Get() != Src->GetSkinnedAsset())
		{
			BuildMap();
		}
		const TArray<FTransform>& SourcePose = Src->GetComponentSpaceTransforms();
		if (SourcePose.Num() == Src->GetSkinnedAsset()->GetRefSkeleton().GetNum())
		{
			CopyPose(GetEditableComponentSpaceTransforms(), SourcePose, Src->GetComponentTransform().GetRelativeTransform(GetComponentTransform()));
		}
	}
	Super::FinalizeBoneTransform();
}
