#pragma once

#include "Components/SkeletalMeshComponent.h"
#include "LFBodyMeshComponent.generated.h"

UCLASS()
class ULFBodyMeshComponent : public USkeletalMeshComponent
{
	GENERATED_BODY()

protected:
	virtual void FinalizeBoneTransform() override;

private:
	struct FLeg
	{
		int32 Thigh, Shin, Foot;
		TArray<int32> ThighBones, ShinBones;
	};
	void ApplyCrouch(TArray<FTransform>& Pose, float Drop) const;
	TArray<FLeg> Legs;
	TArray<int32> UpperBody;
	float CrouchDrop = 0.f;
	TWeakObjectPtr<USkeletalMesh> CachedMesh;
	TArray<int32> ArmBones;
	int32 LeftShoulder = INDEX_NONE;
	int32 RightShoulder = INDEX_NONE;
};
