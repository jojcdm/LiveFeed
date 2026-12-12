// LIVE FEED - a MetaHuman body that copies the pose of the mannequin body that drives the character.
// The mannequin keeps doing all the work (animation, the gun on its HandGrip_R socket, the arm and finger IK, crouch,
// physical animation on the range suspect) and is hidden; this mesh shows a MetaHuman in exactly that pose.
// Every bone the two skeletons share (same name) is put at the mannequin bone's position with the mannequin bone's
// rotation (corrected for the two reference poses), so the hands are exactly where the mannequin's are, on the gun.
// The limb bones are stretched along their length where the mannequin's segment is longer (its arms are lengthened
// for the gun hold). MetaHuman-only bones (correctives, helpers) follow their parents in their reference pose.

#pragma once

#include "Components/SkeletalMeshComponent.h"
#include "LFMetaHumanPoseComponent.generated.h"

class UMaterialInstanceDynamic;

UCLASS(ClassGroup=(LiveFeed), meta=(BlueprintSpawnableComponent))
class ULFMetaHumanPoseComponent : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	ULFMetaHumanPoseComponent();

	/** The mesh whose pose this one copies (the character's or suspect's mannequin). Ticks after it. */
	void SetPoseSource(USkeletalMeshComponent* InSource);
	USkeletalMeshComponent* GetPoseSource() const { return Source.Get(); }

	/** Shared bones found in the source (by name), and how many times the pose has been copied. */
	int32 GetMappedBoneCount() const { return MappedCount; }
	int32 GetPoseCopyCount() const { return PoseCopies; }

	/** The MetaHuman's clothes (its assembled body has no skin under them): a mesh on the same skeleton that follows
	 *  this one bone for bone. Null removes it. */
	void SetOutfit(USkeletalMesh* OutfitMesh);
	USkeletalMeshComponent* GetOutfit() const { return Outfit; }
	/** The officer's long-sleeved duty uniform and boots: another follower on the same skeleton, with its own
	 *  materials (SetAllMaterials leaves it alone). Null does nothing. */
	void SetUniform(USkeletalMesh* UniformMesh);
	/** This body and its outfit. */
	void SetAllMaterials(UMaterialInterface* Material);
	/** This body only (not the outfit): a material with WristL/R and DirL/R parameters (the gloves' cuffs), set from
	 *  this mesh's reference skeleton (M_UniformGloved). */
	void SetGloveMaterial(UMaterialInterface* Material, bool bHideHands = false);

	/** Puts a glove material (Scripts/create_glove_material.py) on every slot of Comp, with the wrist planes taken
	 *  from Comp's own reference skeleton. Returns the instance, or null if the mesh has no hand_/lowerarm_ bones. */
	static UMaterialInstanceDynamic* ApplyGloveMaterial(USkeletalMeshComponent* Comp, UMaterialInterface* Material);

	/** Sets the source and builds the bone map now (normally done on the first copy). For tests. */
	void PrepareForTest(USkeletalMeshComponent* InSource) { Source = InSource; BuildMap(); }
	int32 GetHandBoneCount() const { return HandBones.Num(); }

	/** Copies the pose now from the given component-space source pose (source component space). Public for tests. */
	/** Optional: changes the copied component-space pose before it is shown (the test suspect's eyes and lids).
	 *  Unset for the player. */
	TFunction<void(const FReferenceSkeleton& Skeleton, TArray<FTransform>& Pose)> AfterCopy;
	void CopyPose(TArray<FTransform>& Pose, const TArray<FTransform>& SourcePose, const FTransform& SourceToThis);

protected:
	virtual void FinalizeBoneTransform() override;

private:
	void BuildMap();

	TWeakObjectPtr<USkeletalMeshComponent> Source;
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Outfit;
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Uniform;
	TWeakObjectPtr<USkinnedAsset> CachedMesh;
	TWeakObjectPtr<USkinnedAsset> CachedSourceMesh;

	/** Per bone of this mesh: the source bone, the rotation from the source's reference to this mesh's reference,
	 *  and this bone's local reference pose (for bones the source doesn't have). */
	TArray<int32> SourceIndex;
	TArray<FQuat> RefRotOffset;
	TArray<FTransform> LocalRef;
	TArray<int32> Parent;

	/** Limb bones stretched to the source's segment length: bone, the joint at the far end, its axis, ref length;
	 *  and the twist bones that take the same stretch. */
	struct FStretch
	{
		int32 Bone = INDEX_NONE, End = INDEX_NONE, Axis = 0;
		float RefLength = 1.f;
		TArray<TPair<int32, int32>> Twists;   // bone, its axis along the segment
	};
	TArray<FStretch> Stretches;

	/** The hands and fingers, thinned across their length (not along it, so the joints stay on the mannequin's):
	 *  bone and its axis along the hand or finger. */
	TArray<TPair<int32, int32>> HandBones;
public:
	/** Thickness of the hands and fingers against the MetaHuman's own (its hands are bulkier than the mannequin's
	 *  they are posed by, and swallowed the gun). */
	float HandThickness = 1.f;
private:

	int32 MappedCount = 0;
	int32 PoseCopies = 0;
};
