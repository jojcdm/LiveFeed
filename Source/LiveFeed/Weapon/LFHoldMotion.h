// LIVE FEED - how hold sway and recoil move the pistol in the hands. The same function places the gun in the chest
// camera and in sight view, so the shake, flip and push-back are identical in both (LiveFeed.Weapon.Pistol.HoldParity).
//
// - Recoil (the shot's flip, side kick and cant) turns the gun about the grip: the wrist breaks, so in sight view the
//   front sight jumps out of the rear notch.
// - Hold sway (postural drift, breathing, tremor, heartbeat) turns the whole gun about a point PivotBackCm behind the
//   grip (the shoulders): the sights move over the target together, as a real shooter sees them wander.
// - The shot pushes the gun BackCm back along its barrel.
// Either way the barrel ends up pointing exactly where the deviations say, so bullets go where the gun points.

#pragma once

#include "CoreMinimal.h"

struct FLFHoldMotion
{
	/**
	 * Grip: the gun frame in the world (Y = barrel, Z = up) before any shake. Kick: the recoil deviation (pitch up,
	 * yaw right, deg). CantDeg: roll about the bore. Sway: the hold-sway deviation (deg).
	 */
	static FTransform Apply(const FTransform& Grip, const FRotator& Kick, float CantDeg, const FRotator& Sway, float PivotBackCm, float BackCm)
	{
		FTransform Out = Grip;
		const FRotator BarrelRot = Grip.GetRotation().GetAxisY().Rotation();
		// Recoil about the grip.
		const FRotator Kicked(BarrelRot.Pitch + Kick.Pitch, BarrelRot.Yaw + Kick.Yaw, 0.f);
		const FQuat KickQ = Kicked.Quaternion() * BarrelRot.Quaternion().Inverse();
		const FQuat Cant(Kicked.Vector(), FMath::DegreesToRadians(CantDeg));
		Out.SetRotation((Cant * KickQ * Out.GetRotation()).GetNormalized());
		// Sway about the shoulders, behind the grip along the (unkicked) barrel.
		const FRotator Swayed(Kicked.Pitch + Sway.Pitch, Kicked.Yaw + Sway.Yaw, 0.f);
		const FQuat SwayQ = Swayed.Quaternion() * Kicked.Quaternion().Inverse();
		const FVector Pivot = Grip.GetLocation() - BarrelRot.Vector() * PivotBackCm;
		Out.SetLocation(Pivot + SwayQ.RotateVector(Out.GetLocation() - Pivot));
		Out.SetRotation((SwayQ * Out.GetRotation()).GetNormalized());
		// The push back along the barrel.
		Out.AddToTranslation(-Swayed.Vector() * BackCm);
		return Out;
	}
};
