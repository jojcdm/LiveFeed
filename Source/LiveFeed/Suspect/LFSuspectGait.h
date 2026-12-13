// LIVE FEED - the suspect's feet and weight: a push (a bullet, a bump) or a wish to walk moves his body, and his feet follow
// in real steps: each stays where it was put down until it is left too far behind, then swings to where the body is going.
// A hurt leg takes short, low, dragged steps, carries weight only for a moment and lets the hip drop on it: a limp.
// Plain C++, no world access: the caller moves the actor by the returned step and tells how much of it was possible.

#pragma once

#include "CoreMinimal.h"

struct FLFSuspectFoot
{
	FVector Offset = FVector::ZeroVector;   // cm from its place under the standing body, component space
	float Pitch = 0.f;                      // radians, + = heel up
};

class LIVEFEED_API FLFSuspectGait
{
public:
	void Start(const FTransform& Root);

	/** A shove, cm/s in world space (flat). */
	void Push(const FVector& V) { Vel += FVector(V.X, V.Y, 0.f); }
	/** Root: the actor now. Want: the velocity he wants, world cm/s. Hurt: 0..1 for the left and the right leg.
	 *  Returns how far the body goes this tick (world, flat). */
	FVector Tick(float Dt, const FTransform& Root, const FVector& Want, float HurtL, float HurtR);
	/** Something solid is in the way along Normal. */
	void Blocked(const FVector& Normal);

	const FLFSuspectFoot& GetFoot(int32 Side) const { return Foot[Side]; }   // 0 = left
	/** The hips' sway (+X his left) and drop with the steps and the limp, cm. */
	FVector GetHips() const { return Hips; }
	const FVector& GetVelocity() const { return Vel; }
	int32 NumSteps() const { return Steps; }
	bool IsStepping() const { return Swing >= 0; }
	/** The furthest a planted foot has moved over the ground in one tick (for the tests), cm. */
	float GetSlide() const { return Slide; }

	static constexpr float FootX = 11.f;   // the feet's distance from the middle line

private:
	FVector Planted[2], From = FVector::ZeroVector;
	FLFSuspectFoot Foot[2];
	FVector Vel = FVector::ZeroVector, Hips = FVector::ZeroVector;
	int32 Swing = -1, LastSwing = 1, Steps = 0;
	float SwingT = 0.f, SwingLong = 0.3f, Rest = 0.f, Slide = 0.f;
};
