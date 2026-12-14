// LIVE FEED - how a shot man falls: the ragdoll's masses, joints and friction, and the last of his muscle tone.
//
// Why it is needed (R0-04): the mannequin's physics asset has soft joint limits (a spring that stores the energy of the
// fall and gives it back), so a trunk that folded down onto the knees was pushed up again, and nothing in the joints
// used that energy up. Here the limits are hard and dead, and every joint has a brake: an angular VELOCITY drive with
// target zero and no spring, so it can slow a joint but can never pull it towards a pose.
//
// Round 2 (P2-04, P2-05): that brake was strong and slow to fade, so he squatted on his feet, dead, and tipped over in slow
// motion. Now the tone is a matter of where the last bullet went: the head drops everything at once, the spine only the
// legs, a chest hit leaves half a second of buckling knees and a step, a faint sags. It is gone in a third of a second, the
// trunk is always on its way to one side, and once he is down the body is loose and heavy and comes to rest.

#pragma once

#include "CoreMinimal.h"

class USkeletalMeshComponent;

enum class ELFFallCause : uint8 { Head, Spine, Chest, Gut, Faint };

class LIVEFEED_API FLFSuspectFall
{
public:
	/** The body is already simulating. Dir: the killing bullet's direction. */
	void Begin(USkeletalMeshComponent& Body, const FVector& Dir, int32 Seed, ELFFallCause InCause = ELFFallCause::Chest, const FVector& Moving = FVector::ZeroVector);
	void Tick(USkeletalMeshComponent& Body, float Dt);
	/** Puts the physics asset's own values back (before he stands up again). */
	void End(USkeletalMeshComponent& Body);

	/** A bullet into the body on the floor: the part jumps a little, the rest stays where it is. */
	void Hit(USkeletalMeshComponent& Body, FName Bone, const FVector& Point, const FVector& Dir);
	/** An officer's boots at Feet (the bottom of his capsule), moving at Vel: they nudge a limb, they don't throw it.
	 *  Returns true while he stands in or against the body. */
	bool Boots(USkeletalMeshComponent& Body, const FVector& Feet, const FVector& Vel);

	bool IsSettled() const { return bSettled; }
	float GetAge() const { return Age; }
	ELFFallCause GetCause() const { return Cause; }
	/** The most the head has come back up from its lowest point so far, cm: the measure of a sit-up. */
	float GetHeadRise() const { return HeadRise; }
	float GetHeadHeight() const { return HeadZ; }
	/** Seconds from the shot to pelvis and head on the floor (below 35 cm); 0 = not yet. */
	float GetDownTime() const { return DownTime; }

	/** Share of the body's mass in each part (Dempster), by the mannequin's bone name; 0 = not listed. */
	static float MassShare(const FString& Bone);
	static constexpr float BodyMassKg = 82.f;

private:
	void SetBrake(USkeletalMeshComponent& Body, float Tone);
	/** Gives the joints the reach of a limp man's: the asset's own hold an arm up in the air (P3-02). */
	static void Loosen(USkeletalMeshComponent& Body);

	float Age = 0.f;
	float Quiet = 0.f;
	float HeadLow = 1.e6f;
	float HeadRise = 0.f;
	float HeadZ = 0.f;
	float FloorZ = 0.f;
	float WeakLeg = 1.f;
	float DownTime = 0.f;
	float Stirred = 0.f;       // when something last moved him
	float Damp = -1.f;
	FVector Over = FVector::ForwardVector;   // the way his trunk goes
	ELFFallCause Cause = ELFFallCause::Chest;
	bool bSettled = false;
	float LastTone = -1.f;
};
