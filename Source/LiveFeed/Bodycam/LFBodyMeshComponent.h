#pragma once

#include "Components/SkeletalMeshComponent.h"
#include "LFBodyMeshComponent.generated.h"

UCLASS()
class ULFBodyMeshComponent : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	/** How far the shoulders were moved in the wearer's own view (world), see ApplyHandgunIK. */
	/** How far a wall at the lens has moved the whole drawn body back (world): whoever reads the chest or the head to place
	 *  the camera takes it off again. */
	FVector GetBodyShift() const { return GetComponentTransform().TransformVector(BodyShift); }
	FVector GetArmShift() const { return GetComponentTransform().TransformVector(ArmShift); }

protected:
	virtual void FinalizeBoneTransform() override;

private:
	struct FLeg
	{
		int32 Thigh, Shin, Foot;
		TArray<int32> ThighBones, ShinBones;
	};
	void ApplyCrouch(TArray<FTransform>& Pose, float Drop) const;

	/** Full-body locomotion: the anim graph's root-bone offset lets the body lag a turn and then turn in place. The torso is
	 *  turned back to the aim over spine_01..spine_05 (hips stay planted), so the pistol arms and the chest camera face forward. */
	void FaceTorsoToAim(TArray<FTransform>& Pose) const;
	TArray<int32> SpineChain;
	TArray<TArray<int32>> SpineSubtrees;
	/** spine_05 (the chest-camera bone) in the standing calibration pose, component space: the lean that is left alone. */
	FQuat NeutralChestRot = FQuat::Identity;
	/** Full-body locomotion: the run cycle's dropped hips are raised a share of the way back to the standing height
	 *  (ExternalHipLift), the feet kept planted, as far as the legs reach. */
	void LiftHips(TArray<FTransform>& Pose, const class ALFBodycamCharacter& Character);
	int32 PelvisBone = INDEX_NONE;
	/** ExternalSupportHandOnGun turned onto this mesh's hand bones (it was measured on another skeleton). */
	FTransform ExternalSupportGrip(const class ULFBodycamSettings& S);
	TWeakObjectPtr<USkeletalMesh> SupportGripMesh;
	FTransform SupportGrip = FTransform::Identity;
	float NeutralPelvisZ = 0.f;
	float HipLift = 0.f;

	/** One arm for the handgun IK: shoulder, elbow and hand joints plus the bones each one carries along. */
	struct FArm
	{
		int32 Upper = INDEX_NONE, Lower = INDEX_NONE, Hand = INDEX_NONE;
		TArray<int32> UpperOnly, LowerOnly, HandChildren, LowerTwist;
	};
	void BuildArm(FArm& Arm, const TCHAR* Side);
	void SolveArm(TArray<FTransform>& Pose, const FArm& Arm, const FTransform& HandTarget, const FVector& Outward, const class ULFBodycamSettings& S,
		const FVector* Lens = nullptr, float* ElbowTurn = nullptr) const;
	FVector ArmShift = FVector::ZeroVector;   // component space
	FVector BodyShift = FVector::ZeroVector;   // component space
	float ElbowTurnL = 0.f, ElbowTurnR = 0.f;   // how far each elbow is swung aside to clear the lens, rad
	void ApplyHandgunIK(TArray<FTransform>& Pose, const class ALFBodycamCharacter& Character);
	/** A three-joint finger (01, 02, 03) and the bones each joint carries along. */
	struct FFinger
	{
		int32 J[3] = { INDEX_NONE, INDEX_NONE, INDEX_NONE };
		TArray<int32> Carry[3];
		bool IsValid() const { return J[0] != INDEX_NONE && J[1] != INDEX_NONE && J[2] != INDEX_NONE; }
	};
	void BuildFinger(FFinger& Finger, const TCHAR* Name, const TCHAR* Side);
	/** Trigger finger onto the trigger (or indexed on the frame), thumbs forward along the frame. */
	void ApplyFingers(TArray<FTransform>& Pose, const class ALFBodycamCharacter& Character) const;
	FFinger IndexR, MiddleR, ThumbR, ThumbL;
	FFinger RingR, PinkyR, IndexL, MiddleL, RingL, PinkyL;
	/** LF-9: the gun hand's middle, ring and little fingers wrap the grip; the support fingers wrap over them. */
	void WrapGrip(TArray<FTransform>& Pose, const class ALFBodycamCharacter& Character) const;
public:
	/** The middle of a palm (component space): halfway from the wrist to the middle of the four knuckles. */
	FVector PalmCentre(const TArray<FTransform>& Pose, bool bLeft) const;
private:
	FArm ArmL, ArmR;
	int32 ClavicleL = INDEX_NONE, ClavicleR = INDEX_NONE;
	TArray<int32> ClavicleLBones, ClavicleRBones;   // clavicle and everything it carries
	FTransform GripSocketLocal = FTransform::Identity;
	bool bGripSocketOnHand = false;
	bool bCachedArmed = false;
	TArray<FLeg> Legs;
	TArray<int32> UpperBody;
	float CrouchDrop = 0.f;
	TWeakObjectPtr<USkeletalMesh> CachedMesh;
	TArray<int32> ArmBones;
	int32 LeftShoulder = INDEX_NONE;
	int32 RightShoulder = INDEX_NONE;
};
