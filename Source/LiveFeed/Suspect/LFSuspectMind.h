// LIVE FEED - what the test suspect does with himself: pure timing and easing, no world access, so it is tested directly.
// He breathes, shifts his weight and looks at the officer; a weapon light in the face makes him squint, turn his head and
// put a hand up against it; a gun on him for a moment makes him raise both hands (how soon depends on the man); a hit
// folds him over the wound. Every channel is a critically damped spring, so nothing snaps.

#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "Suspect/LFSuspectAnim.h"

/** A critically damped ease towards a target (exact step, any frame rate). Speed: ~ 4 / seconds to settle. */
struct FLFEase
{
	float X = 0.f;
	float V = 0.f;
	float To(float Target, float Speed, float Dt)
	{
		const float Y = X - Target;
		const float J = (V + Speed * Y) * Dt;
		const float E = FMath::Exp(-Speed * Dt);
		V = (V - Speed * J) * E;
		X = Target + (Y + J) * E;
		return X;
	}
};

/** What he can tell about the officer this tick, in his own component space (+Y ahead, +X his left). */
struct FLFSuspectSenses
{
	bool bOfficer = false;
	FVector OfficerEyes = FVector(0.f, 400.f, 160.f);
	FVector Light = FVector(0.f, 400.f, 130.f);
	float LightInFace = 0.f;   // 0..1
	bool bGunOnHim = false;
};

enum class ELFSuspectMood : uint8 { Calm, Shielding, Surrender, Hurt };

class LIVEFEED_API FLFSuspectMind
{
public:
	void Start(int32 Seed);
	void Tick(float Dt, const FLFSuspectSenses& S);
	/** A hit that did not kill: he folds over it. Where: the wound in component space. */
	void Hurt(const FVector& Where);
	/** Something sudden (0..1): a duck of the head and shoulders. */
	void Startle(float Amount) { FlinchTarget = FMath::Max(FlinchTarget, Amount); }

	const FLFSuspectPose& GetPose() const { return Pose; }
	ELFSuspectMood GetMood() const { return Mood; }
	float HandsUp() const { return FMath::Min(UpL.X, UpR.X); }
	float GetShield() const { return Shield.X; }

	// The face.
	float Lids = 0.f;       // 0 open .. 1 closed (blink and squint together)
	float Squint = 0.f;     // 0..1, the brows
	float EyeYaw = 0.f;     // radians, + = to his right
	float EyePitch = 0.f;

	/** Seconds with a gun on him before the hands go up. */
	float SurrenderAfter = 0.9f;
	/** 1 = the right hand goes up against the light, -1 = the left. */
	float ShieldHand = 1.f;

private:
	FRandomStream Rng;
	FLFSuspectPose Pose;
	ELFSuspectMood Mood = ELFSuspectMood::Calm;
	double Time = 0.0;
	float NoiseAt = 0.f;
	float AimedFor = 0.f, AimedAgo = 100.f, LitFor = 0.f, UnlitFor = 100.f;
	float BreathPhase = 0.f;
	float ShiftTarget = 1.f, NextShift = 3.f;
	float NextBlink = 1.f, BlinkAge = 10.f;
	float NextGlance = 2.f;
	FVector2f Glance = FVector2f::ZeroVector;
	float FlinchTarget = 0.f;
	float HurtLeft = 0.f;
	FVector Wound = FVector(0.f, 12.f, 120.f);

	FLFEase Yaw, Pitch, Turn, Shift, Drop, Bend, Side, UpL, UpR, Shield, Clutch, SquintE, Breathing, Flinch, EyeY, EyeP;
	FLFEase LightX, LightZ;
};
