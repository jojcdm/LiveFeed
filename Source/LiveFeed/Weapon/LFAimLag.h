// LIVE FEED - the gun's inertia against the view while aiming (look lag and movement sway).
//
// The gun is a mass held by the arms: a spring-damper pulls its yaw/pitch back onto the aim, with the damping on the
// gun's own angular speed. So a steady turn leaves the gun trailing by 2 * Damping * TurnRate / Omega (about 2.7 deg
// at 90 deg/s with 7 Hz and 0.65), and when the turn stops it swings back with a small overshoot. Walking adds a
// figure-eight on the footstep phase and strafing pushes the gun against the movement: both are targets the spring
// follows, so they come through smoothed. Fixed 1 ms sub-steps make it frame-rate independent.
//
// Lag is in degrees, X = yaw (positive right), Y = pitch (positive up), relative to the aim.

#pragma once

#include "CoreMinimal.h"

struct FLFAimLag
{
	FVector2D Lag = FVector2D::ZeroVector;     // gun minus aim, deg
	FVector2D GunRate = FVector2D::ZeroVector; // gun's own angular speed, deg/s
	FVector2D LastAim = FVector2D::ZeroVector; // aim yaw/pitch of the last step, deg
	bool bValid = false;
	double Remainder = 0.0;

	void Reset(const FVector2D& AimYawPitch)
	{
		Lag = GunRate = FVector2D::ZeroVector;
		LastAim = AimYawPitch;
		bValid = true;
		Remainder = 0.0;
	}

	/**
	 * AimYawPitch: the view's yaw/pitch now (deg). Target: where the spring pulls the lag to (sway, strafe), deg.
	 * FreqHz / Damping: the spring's natural frequency and damping ratio. MaxDeg: the largest lag.
	 */
	const FVector2D& Step(const FVector2D& AimYawPitch, const FVector2D& Target, float DeltaSeconds, float FreqHz, float Damping, float MaxDeg)
	{
		if (!bValid)
		{
			Reset(AimYawPitch);
		}
		const FVector2D AimDelta(FRotator::NormalizeAxis(AimYawPitch.X - LastAim.X), AimYawPitch.Y - LastAim.Y);
		LastAim = AimYawPitch;
		const double Dt = FMath::Clamp(double(DeltaSeconds), 0.0, 0.25);
		if (Dt <= 0.0)
		{
			return Lag;
		}
		const FVector2D AimRate = AimDelta / Dt;
		const double W = 2.0 * UE_DOUBLE_PI * FMath::Clamp(double(FreqHz), 0.5, 40.0);
		const double Z = FMath::Clamp(double(Damping), 0.05, 2.0);
		const double Max = FMath::Max(double(MaxDeg), 0.0);
		constexpr double H = 0.001;
		Remainder += Dt;
		while (Remainder >= H - 1e-9)
		{
			Remainder -= H;
			const FVector2D Accel = (Target - Lag) * (W * W) - GunRate * (2.0 * Z * W);
			GunRate += Accel * H;
			Lag += (GunRate - AimRate) * H;
			const double Size = Lag.Size();
			if (Size > Max)
			{
				// Against the stop: the arms drag the gun round with the view.
				const FVector2D N = Lag / Size;
				Lag = N * Max;
				const double Out = FVector2D::DotProduct(GunRate - AimRate, N);
				if (Out > 0.0)
				{
					GunRate -= N * Out;
				}
			}
		}
		return Lag;
	}

	/** The walking figure-eight (deg): one side-to-side swing per stride, two bobs. Phase in radians (2 pi per stride). */
	static FVector2D Sway(float StridePhase, float SideDeg, float BobDeg)
	{
		return FVector2D(SideDeg * FMath::Sin(StridePhase), BobDeg * FMath::Sin(2.f * StridePhase));
	}
};
