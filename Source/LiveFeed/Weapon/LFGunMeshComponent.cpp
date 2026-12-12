#include "Weapon/LFGunMeshComponent.h"

#include "Components/PoseableMeshComponent.h"
#include "Engine/SkinnedAsset.h"

ULFGunMeshComponent::ULFGunMeshComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	bEnableUpdateRateOptimizations = false;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	CanCharacterStepUpOn = ECB_No;
}

void ULFGunMeshComponent::Follow(UPoseableMeshComponent* Driver)
{
	Source = Driver;
	if (!Driver)
	{
		return;
	}
	SetSkinnedAssetAndUpdate(Driver->GetSkinnedAsset());
	for (int32 i = 0; i < Driver->GetNumMaterials(); ++i)
	{
		SetMaterial(i, Driver->GetMaterial(i));
	}
	SetCastShadow(Driver->CastShadow);
	PrimaryComponentTick.AddPrerequisite(Driver, Driver->PrimaryComponentTick);
	// Not drawn, but its bones and sockets must keep updating.
	Driver->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Driver->bCastHiddenShadow = false;
	Driver->SetHiddenInGame(true, false);
}

void ULFGunMeshComponent::FinalizeBoneTransform()
{
	UPoseableMeshComponent* Src = Source.Get();
	if (Src && GetSkinnedAsset() && Src->GetSkinnedAsset() == GetSkinnedAsset())
	{
		TArray<FTransform>& Pose = GetEditableComponentSpaceTransforms();
		for (int32 i = 0; i < Pose.Num(); ++i)
		{
			Pose[i] = Src->GetBoneTransformByName(GetBoneName(i), EBoneSpaces::ComponentSpace);
		}
	}
	Super::FinalizeBoneTransform();
}
