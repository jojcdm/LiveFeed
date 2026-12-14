// LIVE FEED - what the test suspect does with himself: pure timing and easing, no world access, so it is tested directly.
// He breathes, shifts his weight and looks at the officer; a weapon light in the face makes him squint, turn his head and
// put a hand up against it; a gun on him for a moment makes him raise both hands (how soon depends on the man); a hit
// folds him over the wound. What a hit does depends on where it lands: a leg gives way and limps from then on, an arm goes
// limp and is held by the other, a shoulder is twisted round, a belly folds him, a chest drives him back and takes his
// strength in seconds. Shots and near misses make him duck. As he loses blood he sags and goes down on a knee. Every channel is a critically damped spring, so nothing snaps.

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

/** Where his body really is this tick, component space (the owner reads it off the posed bones): the hands go by this. */
struct FLFSuspectBodyNow
{
	bool bValid = false;
	FVector Shoulder[2], Hip[2], Knee[2];      // left, right
	FVector Wound[4], WoundOut[4];             // the last wounds, in the order of the hits (GetNumHeld)
};

/** Where a bullet went in, as far as his body cares. */
enum class ELFWoundPlace : uint8 { Head, Chest, Gut, Shoulder, Arm, Leg };

enum class ELFSuspectMood : uint8 { Calm, Shielding, Surrender, Hurt };

class LIVEFEED_API FLFSuspectMind
{
public:
	void Start(int32 Seed);
	void Tick(float Dt, const FLFSuspectSenses& S);
	/** A hit that did not kill: he folds over it. At: the wound in component space. */
	void Hurt(const FVector& At) { Hurt(At, ELFWoundPlace::Gut, FVector(0.f, -1.f, 0.f)); }
	/** Dir: the bullet's direction in component space. */
	void Hurt(const FVector& At, ELFWoundPlace Place, const FVector& Dir, bool bForearm = false);
	/** Where his joints and his wounds are now. Without it the hands go by the standing figure. */
	void SetBody(const FLFSuspectBodyNow& B) { Now = B; }
	/** Something he could hold on to (a wall, a post), component space: the nearest point of it and the way it faces. */
	void SetSupport(bool bHave, const FVector& Point, const FVector& Normal) { bSupport = bHave; SupportAt = Point; SupportOut = Normal; }
	/** 0 on his feet, 1 down on a knee, 2 down on both and sitting back on his heels. It only ever goes up. */
	int32 GetLevel() const { return Level; }
	bool IsHobbling() const { return bHobble; }
	float GetSit() const { return Sit.X; }
	/** A shot close by (1 = through his hair, 0.3 = across the room): he ducks, and gets jumpy for a while. */
	void Scare(float Amount);
	/** 0 = all his blood .. 1 = about to pass out. */
	void SetWeak(float W) { Weak = W; }
	/** Where he would go, in component space (unit vector), and how fast, cm/s. Zero = stand. */
	FVector GetWish() const { return Wish; }
	/** His steps, worked out by the owner's gait. */
	void SetFeet(const FLFSuspectFoot& L, const FLFSuspectFoot& R, const FVector& GaitHips) { Pose.Feet[0] = L; Pose.Feet[1] = R; Steps = GaitHips; }
	float GetLegHurt(int32 Leg) const { return LegHurt[Leg]; }
	float GetArmLimp(int32 Arm) const { return ArmLimp[Arm]; }
	float GetKneel() const { return Kneel.X; }
	float GetFear() const { return Fear; }
	int32 NumHits() const { return Hits; }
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
	float HurtLeft = 0.f, HurtFor = 0.f;
	ELFWoundPlace HitAt = ELFWoundPlace::Gut;
	int32 Hits = 0;
	float LegHurt[2] = { 0.f, 0.f }, ArmLimp[2] = { 0.f, 0.f };
	float Weak = 0.f, Fear = 0.f, Duck = 0.f, WalkFor = 0.f, KneelFor = 0.f;
	int32 Level = 0, TrunkHits = 0;
	float FoldMost = 0.f, LeanTo = 0.f, FidgetAt = 5.f, FidgetFor = 0.f, UpFor = 0.f;
	FVector FidgetDir = FVector::ZeroVector;
	bool bHobble = false, bGivesUp = false, bSupport = false;
	FVector SupportAt = FVector::ZeroVector, SupportOut = FVector(0.f, 1.f, 0.f);
	float Veer = 0.f;
	FLFSuspectBodyNow Now;
	struct FHurtAt { ELFWoundPlace Place = ELFWoundPlace::Gut; FVector At = FVector::ZeroVector; bool bForearm = false; };
	TArray<FHurtAt, TInlineAllocator<4>> Held;       // the last four wounds
	int32 HoldWhich[2] = { -1, -1 };                 // the wound each hand is on (left, right)
	bool bHoldSecond[2] = { false, false };          // ... on top of the other hand
	void ChooseHolds();
	struct FHand { FLFEase X, Y, Z, Grip; FVector Fingers = FVector::UpVector, Palm = -FVector::RightVector; bool bSet = false; } Hands[2];
	FLFEase Sit, Brace, Balance;
	FVector Wish = FVector::ZeroVector, Steps = FVector::ZeroVector;
	float Rock = 0.f;
	FVector Wound = FVector(0.f, 12.f, 120.f);

	FLFEase Yaw, Pitch, Turn, Shift, Drop, Bend, Side, UpL, UpR, Shield, Clutch, SquintE, Breathing, Flinch, EyeY, EyeP;
	FLFEase LightX, LightZ;
	FLFEase TwistE, JoltBend, JoltSide, Buckle, Kneel, Cover, LimpL, LimpR, Lean, SagE;
};
