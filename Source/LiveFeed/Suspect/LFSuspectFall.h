// LIVE FEED - how a shot man falls: the ragdoll's masses, joints and friction, and the last of his muscle tone.
//
// Why it is needed (R0-04): the mannequin's physics asset has soft joint limits (a spring that stores the energy of the
// fall and gives it back), so a trunk that folded down onto the knees was pushed up again, and nothing in the joints
// used that energy up. Here the limits are hard and dead, and every joint has a brake: an angular VELOCITY drive with
// target zero and no spring, so it can slow a joint but can never pull it towards a pose. The brake fades as he falls.

#pragma once

#include "CoreMinimal.h"

class USkeletalMeshComponent;

class LIVEFEED_API FLFSuspectFall
{
public:
	/** The body is already simulating. Dir: the killing bullet's direction. */
	void Begin(USkeletalMeshComponent& Body, const FVector& Dir, int32 Seed);
	void Tick(USkeletalMeshComponent& Body, float Dt);
	/** Puts the physics asset's own values back (before he stands up again). */
	void End(USkeletalMeshComponent& Body);

	bool IsSettled() const { return bSettled; }
	float GetAge() const { return Age; }
	/** The most the head has come back up from its lowest point so far, cm: the measure of a sit-up. */
	float GetHeadRise() const { return HeadRise; }
	float GetHeadHeight() const { return HeadZ; }

	/** Share of the body's mass in each part (Dempster), by the mannequin's bone name; 0 = not listed. */
	static float MassShare(const FString& Bone);
	static constexpr float BodyMassKg = 82.f;

private:
	void SetBrake(USkeletalMeshComponent& Body, float Tone);

	float Age = 0.f;
	float Quiet = 0.f;
	float HeadLow = 1.e6f;
	float HeadRise = 0.f;
	float HeadZ = 0.f;
	float FloorZ = 0.f;
	float WeakLeg = 1.f;
	bool bSettled = false;
	float LastTone = -1.f;
};
