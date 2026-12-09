// LIVE FEED - weapon obstruction. When a wall, door or person is closer than the muzzle (plus a margin), the gun comes
// back along its barrel toward the chest and tips its muzzle up (and a little in), so it never goes through them.
// The character sweeps from the shoulders to where the muzzle would be (FLFObstruction::TargetAlpha turns the hit into
// how obstructed the gun is), smooths that, and places the gun with FLFObstruction::Apply. Tested in
// LiveFeed.Weapon.Obstruction.

#pragma once

#include "CoreMinimal.h"

struct FLFObstruction
{
	/**
	 * How obstructed the gun is, 0..1. PathCm: shoulders to the muzzle plus the margin. HitCm: where the sweep stopped
	 * (PathCm or more = nothing in the way). 1 = the gun is fully back (MaxRetractCm) and tipped up.
	 */
	static float TargetAlpha(float PathCm, float HitCm, float MaxRetractCm)
	{
		const float Intrusion = PathCm - HitCm;
		return Intrusion <= 0.f ? 0.f : FMath::Clamp(Intrusion / FMath::Max(MaxRetractCm, 1.f), 0.f, 1.f);
	}

	/**
	 * Grip: the gun frame in the world (X = the gun's left, Y = barrel, Z = up). Alpha: 0..1 from TargetAlpha (smoothed).
	 * The gun comes back Alpha * MaxRetractCm along its barrel; the tilt eases in so a slight touch mostly pulls back.
	 */
	static FTransform Apply(const FTransform& Grip, float Alpha, float MaxRetractCm, float TiltDeg, float InwardDeg)
	{
		if (Alpha <= 0.f)
		{
			return Grip;
		}
		const FQuat Q = Grip.GetRotation();
		const FVector Bore = Q.GetAxisY(), Up = Q.GetAxisZ(), Left = Q.GetAxisX();
		const float Tilt = FMath::DegreesToRadians(TiltDeg * FMath::SmoothStep(0.f, 1.f, Alpha));
		const float In = FMath::DegreesToRadians(InwardDeg);
		// Tip the barrel up, leaning the tip slightly toward the gun's left (in, across the body).
		const FVector Lean = (Up * FMath::Cos(In) + Left * FMath::Sin(In)).GetSafeNormal();
		const FVector NewBore = (Bore * FMath::Cos(Tilt) + Lean * FMath::Sin(Tilt)).GetSafeNormal();
		const FQuat Turn = FQuat::FindBetweenNormals(Bore, NewBore);
		FTransform Out = Grip;
		Out.SetRotation((Turn * Q).GetNormalized());
		Out.SetLocation(Grip.GetLocation() - Bore * (Alpha * MaxRetractCm));
		return Out;
	}

	/** Wall tuck, from a sweep straight out of the camera: a wall at NearCm or closer = 1 (fully tucked), at LengthCm
	 *  or further = 0, linear between. */
	static float TuckAlpha(float HitCm, float NearCm, float LengthCm)
	{
		return 1.f - FMath::Clamp((HitCm - NearCm) / FMath::Max(LengthCm - NearCm, 1.f), 0.f, 1.f);
	}

	/** The tucked "compressed ready": the gun moves by OffsetCm in the view's frame (X ahead, Y right, Z up) and its
	 *  muzzle tips up PitchDeg about the view's right axis, both scaled by Alpha. Grip as in Apply. */
	static FTransform ApplyTuck(const FTransform& Grip, float Alpha, const FQuat& View, const FVector& OffsetCm, float PitchDeg)
	{
		if (Alpha <= 0.f)
		{
			return Grip;
		}
		const FQuat Turn(View.GetAxisY(), FMath::DegreesToRadians(-PitchDeg * Alpha));
		FTransform Out = Grip;
		Out.SetRotation((Turn * Grip.GetRotation()).GetNormalized());
		Out.SetLocation(Grip.GetLocation() + View.RotateVector(OffsetCm * Alpha));
		return Out;
	}

	/** How far ahead the muzzle (MuzzleInGrip, in the gun's frame) reaches along the original barrel after Apply. */
	static float MuzzleReach(const FTransform& Grip, const FTransform& Applied, const FVector& MuzzleInGrip)
	{
		return FVector::DotProduct(Applied.TransformPosition(MuzzleInGrip) - Grip.GetLocation(), Grip.GetRotation().GetAxisY());
	}
};
