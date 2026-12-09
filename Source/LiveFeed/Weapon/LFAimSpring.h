// LIVE FEED - the arms carrying the barrel onto the aim point, with lag.
//
// A critically damped spring on a unit direction, integrated in fixed 1 ms sub-steps so the result does not depend
// on the frame rate. Used by the handgun pose: the barrel converges on the point under screen centre.

#pragma once

#include "CoreMinimal.h"

struct FLFAimSpring
{
	FVector Dir = FVector::ForwardVector;
	FVector Vel = FVector::ZeroVector;
	double Remainder = 0.0;

	void Reset(const FVector& InDir)
	{
		Dir = InDir.GetSafeNormal();
		Vel = FVector::ZeroVector;
		Remainder = 0.0;
	}

	/** Omega in rad/s (settles to ~2% in about 5.8 / Omega seconds). */
	const FVector& Step(const FVector& Target, float DeltaSeconds, float Omega)
	{
		return Step(Target, DeltaSeconds, Omega * Omega, 2.f * Omega);
	}

	/** A spring of the given stiffness (1/s^2) and damping (1/s): below 2 * sqrt(Stiffness) it overshoots a little. */
	const FVector& Step(const FVector& Target, float DeltaSeconds, float Stiffness, float Damping)
	{
		constexpr double Dt = 0.001;
		const FVector T = Target.GetSafeNormal();
		if (T.IsNearlyZero())
		{
			return Dir;
		}
		Remainder += FMath::Clamp(double(DeltaSeconds), 0.0, 0.25);
		while (Remainder >= Dt - 1e-9)
		{
			Remainder -= Dt;
			const FVector Accel = (T - Dir) * double(Stiffness) - Vel * double(Damping);
			Vel += Accel * Dt;
			Dir = (Dir + Vel * Dt).GetSafeNormal();
			Vel -= Dir * FVector::DotProduct(Vel, Dir);   // stay on the unit sphere
		}
		return Dir;
	}
};
