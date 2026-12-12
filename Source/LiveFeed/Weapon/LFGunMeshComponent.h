// LIVE FEED - what the camera sees of the pistol: an ordinary skeletal mesh that copies the bones of the poseable gun.
// A UPoseableMeshComponent gives the renderer no previous-frame bones, so its motion vectors were wrong and the
// temporal upscaler threw its history away every frame: the gun's outline was saw-toothed while the hands holding it
// (skeletal meshes) were smooth (realism finding R0-10). The poseable mesh still carries the sockets and the moving
// slide, trigger, barrel and magazine bones; it is just not drawn.
#pragma once

#include "Components/SkeletalMeshComponent.h"
#include "LFGunMeshComponent.generated.h"

class UPoseableMeshComponent;

UCLASS()
class ULFGunMeshComponent : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	ULFGunMeshComponent();

	/** Shows Driver's mesh and materials in Driver's pose, attached to it, and hides Driver. */
	void Follow(UPoseableMeshComponent* Driver);

protected:
	virtual void FinalizeBoneTransform() override;

private:
	TWeakObjectPtr<UPoseableMeshComponent> Source;
};
