// LIVE FEED - the suspect's animation: the idle plus procedural layers worked out in the suspect's own tick and eased
// there (breathing, weight shift with planted feet, the look at the officer, arms placed by IK, a bend at the waist).
// It is an anim instance, not a change to the finished pose, so the physics bodies, the hit reactions and the ragdoll's
// starting pose all follow it. Component space of the mannequin: +Y is ahead, +X is its left, +Z is up.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Suspect/LFSuspectGait.h"
#include "LFSuspectAnim.generated.h"

class UAnimSequenceBase;

/** Where one hand goes: Weight 0 = the idle's own arm. Positions and directions are in component space. */
struct FLFSuspectArm
{
	float Weight = 0.f;
	FVector Hand = FVector::ZeroVector;
	FVector Fingers = FVector::UpVector;     // where the fingers point
	FVector Palm = FVector::ForwardVector;   // where the palm faces
	FVector Elbow = FVector::ZeroVector;     // the side the elbow bends to (a point)
	float Open = 0.f;                        // fingers straightened
	float Hang = 0.f;                        // 0..1: no muscle in it: it hangs straight down from the shoulder
};

struct FLFSuspectPose
{
	float LookYaw = 0.f;      // radians, a turn about +Z: + = to its right
	float LookPitch = 0.f;    // radians, + = up
	float ChestYaw = 0.f;     // the same way
	float Bend = 0.f;         // radians, + = forward at the waist
	float SideBend = 0.f;     // radians, + = to its left
	float Breath = 0.f;       // -1..1
	float BreathDepth = 1.f;
	FVector Hips = FVector::ZeroVector;   // cm, moved with the feet left where they are
	float RootLift = 0.f;     // cm, the soles of the shoes
	FLFSuspectArm ArmL, ArmR;
	FLFSuspectFoot Feet[2];   // left, right: steps (LFSuspectGait)
	float Kneel = 0.f;        // 0..1, down on one knee
	int32 KneelSide = 0;      // the knee on the floor: 0 = left
	float Sit = 0.f;          // 0..1, with Kneel: both knees down and the hips back on the heels
	float LegSlack = 0.f;     // 0..1: the heel of SlackSide comes up, the knee falls forward: no weight on that leg
	int32 SlackSide = 0;
};

USTRUCT()
struct FLFSuspectAnimProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FLFSuspectAnimProxy() {}
	FLFSuspectAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	/** The layers on a component-space pose (public and static for tests). Index: bone name -> index in the pose. */
	static void Layer(const FLFSuspectPose& P, TArray<FTransform>& Local, const TArray<int32>& Parent,
		const TArray<FTransform>& RefLocal, TFunctionRef<int32(const TCHAR*)> Index);

private:
	FLFSuspectPose Pose;
	const UAnimSequenceBase* Idle = nullptr;
	double Time = 0.0;
	float Rate = 1.f;
};

UCLASS(Transient, NotBlueprintable)
class LIVEFEED_API ULFSuspectAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** Set by the suspect every tick. */
	FLFSuspectPose Pose;
	float PlayRate = 1.f;
	float StartTime = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequenceBase> Idle;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FLFSuspectAnimProxy(this); }
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override { delete InProxy; }
};
