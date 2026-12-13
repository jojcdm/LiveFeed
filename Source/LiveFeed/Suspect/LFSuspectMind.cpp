#include "Suspect/LFSuspectMind.h"

namespace LFSuspectMind
{
	// The mannequin's own standing figure, cm, component space.
	const FVector Eyes(0.f, 11.f, 168.f);

	/** Adds one posture to an arm, weighted; the caller divides by the total. */
	struct FArmSum
	{
		float Sum = 0.f, Most = 0.f, Open = 0.f;
		FVector Hand = FVector::ZeroVector, Fingers = FVector::ZeroVector, Palm = FVector::ZeroVector, Elbow = FVector::ZeroVector;
		void Add(float W, const FVector& InHand, const FVector& InFingers, const FVector& InPalm, const FVector& InElbow, float InOpen)
		{
			W = FMath::Clamp(W, 0.f, 1.f);
			Sum += W;
			Most = 1.f - (1.f - Most) * (1.f - W);
			Hand += InHand * W;
			Fingers += InFingers.GetSafeNormal() * W;
			Palm += InPalm.GetSafeNormal() * W;
			Elbow += InElbow * W;
			Open += InOpen * W;
		}
		void Out(FLFSuspectArm& A) const
		{
			A.Weight = Sum > 1e-3f ? Most : 0.f;
			if (Sum > 1e-3f)
			{
				A.Hand = Hand / Sum;
				A.Fingers = Fingers.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
				A.Palm = Palm.GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
				A.Elbow = Elbow / Sum;
				A.Open = Open / Sum;
			}
		}
	};
}

void FLFSuspectMind::Start(int32 Seed)
{
	*this = FLFSuspectMind();
	Rng.Initialize(Seed);
	NoiseAt = Rng.FRandRange(0.f, 500.f);
	BreathPhase = Rng.FRandRange(0.f, 2.f * PI);
	ShiftTarget = Rng.FRand() < 0.5f ? -1.f : 1.f;
	Shift.X = ShiftTarget;
	NextShift = Rng.FRandRange(2.f, 5.f);
	NextBlink = Rng.FRandRange(0.3f, 2.5f);
	ShieldHand = Rng.FRand() < 0.75f ? 1.f : -1.f;
	SurrenderAfter = Rng.FRandRange(0.7f, 1.6f);
}

void FLFSuspectMind::Hurt(const FVector& Where)
{
	Wound = Where;
	HurtLeft = 6.f;
	FlinchTarget = 1.f;
}

void FLFSuspectMind::Tick(float Dt, const FLFSuspectSenses& S)
{
	using namespace LFSuspectMind;
	if (Dt <= 0.f)
	{
		return;
	}
	Time += Dt;
	const float T = float(Time) + NoiseAt;
	auto Noise = [T](float Hz, float Channel) { return FMath::PerlinNoise1D(T * Hz + Channel * 37.7f); };

	const bool bLit = S.bOfficer && S.LightInFace > 0.25f;
	AimedFor = S.bGunOnHim ? AimedFor + Dt : FMath::Max(AimedFor - 2.f * Dt, 0.f);
	AimedAgo = S.bGunOnHim ? 0.f : AimedAgo + Dt;
	LitFor = bLit ? LitFor + Dt : 0.f;
	UnlitFor = bLit ? 0.f : UnlitFor + Dt;
	HurtLeft = FMath::Max(HurtLeft - Dt, 0.f);

	// Once the hands are up they stay up for as long as the gun is on him and some seconds more.
	const bool bWasUp = Mood == ELFSuspectMood::Surrender;
	if (HurtLeft > 0.f) Mood = ELFSuspectMood::Hurt;
	else if (AimedFor > SurrenderAfter || (bWasUp && AimedAgo < 7.f)) Mood = ELFSuspectMood::Surrender;
	else if (LitFor > 0.22f || (Mood == ELFSuspectMood::Shielding && UnlitFor < 0.5f)) Mood = ELFSuspectMood::Shielding;
	else Mood = ELFSuspectMood::Calm;
	const bool bUp = Mood == ELFSuspectMood::Surrender, bShield = Mood == ELFSuspectMood::Shielding, bHurt = Mood == ELFSuspectMood::Hurt;

	// Breathing: 14 a minute at rest, faster and deeper when he is scared or hurt. Breathing out takes longer.
	const float Stress = Breathing.To(bHurt ? 1.f : bUp ? 0.75f : (bLit || S.bGunOnHim) ? 0.45f : 0.f, 1.2f, Dt);
	BreathPhase = FMath::Fmod(BreathPhase + Dt * 2.f * PI * FMath::Lerp(14.f, 27.f, Stress) / 60.f, 2.f * PI);
	Pose.Breath = FMath::Sin(BreathPhase + 0.35f * FMath::Sin(BreathPhase));
	Pose.BreathDepth = FMath::Lerp(1.f, 1.7f, Stress);

	// Weight from one leg to the other, every few seconds; he stands stiller with his hands up.
	NextShift -= Dt;
	if (NextShift <= 0.f)
	{
		ShiftTarget = -FMath::Sign(ShiftTarget) * Rng.FRandRange(0.35f, 1.f);
		NextShift = Rng.FRandRange(3.5f, 9.f);
	}
	const float Still = 1.f - 0.6f * UpL.X;
	const float Sh = Shift.To(ShiftTarget, 2.4f, Dt);
	const float Fl = Flinch.To(FlinchTarget, 16.f, Dt);
	FlinchTarget = FMath::Max(FlinchTarget - Dt * 2.6f, 0.f);
	const float Sag = Drop.To(bHurt ? 1.f : 0.f, 5.f, Dt);
	Pose.Hips = FVector(
		(Sh * 2.6f + Noise(0.23f, 1.f) * 1.1f) * Still,
		Noise(0.19f, 2.f) * 1.2f - 2.f * Shield.X - 2.5f * Fl - 6.f * Sag,
		-FMath::Abs(Sh) * 0.5f - 0.8f - 4.5f * Fl - 8.f * Sag);

	// The trunk: leans away from the light, folds over a wound.
	Pose.Bend = Bend.To(bHurt ? 0.50f : bShield ? -0.07f : bUp ? -0.03f : 0.f, bHurt ? 7.f : 4.f, Dt) + 0.16f * Fl + 0.012f * Noise(0.3f, 3.f);
	Pose.SideBend = Side.To(bHurt ? FMath::Clamp(Wound.X * 0.012f, -0.16f, 0.16f) : 0.f, 5.f, Dt) + 0.01f * Noise(0.27f, 4.f) - 0.012f * Sh;

	// The look: at the officer's face; the eyes lead, the head follows, the chest comes round last.
	float WantYaw = 0.f, WantPitch = 0.f;
	if (S.bOfficer)
	{
		const FVector D = (S.OfficerEyes - Eyes).GetSafeNormal();
		WantYaw = FMath::Atan2(-D.X, D.Y);   // a turn about +Z, + towards -X (his right)
		WantPitch = FMath::Asin(FMath::Clamp(D.Z, -1.0, 1.0));
	}
	// Behind him he only turns as far as a neck goes.
	const float Reach = 1.15f;
	const float Away = (bShield ? 1.f : 0.f) * 0.30f * ShieldHand;   // the face turns off the beam, away from the raised hand
	Pose.ChestYaw = Turn.To(FMath::Clamp(WantYaw * 0.25f, -0.3f, 0.3f), 2.2f, Dt);
	const float HeadYaw = Yaw.To(FMath::Clamp(WantYaw, -Reach, Reach) * 0.85f - Pose.ChestYaw - Away, 6.5f, Dt);
	const float HeadPitch = Pitch.To(FMath::Clamp(WantPitch, -0.5f, 0.45f) * 0.8f - (bShield ? 0.16f : 0.f) - (bHurt ? 0.25f : 0.f) + (bUp ? 0.02f : 0.f), 6.5f, Dt);
	Pose.LookYaw = HeadYaw + 0.035f * Noise(0.35f, 5.f) + 0.012f * Noise(1.1f, 6.f);
	Pose.LookPitch = HeadPitch + 0.025f * Noise(0.4f, 7.f) + 0.05f * Pose.Bend - 0.22f * Fl;

	// The eyes: what the head leaves over, plus small glances.
	NextGlance -= Dt;
	if (NextGlance <= 0.f)
	{
		const bool bAway = Rng.FRand() < 0.4f;
		Glance = bAway ? FVector2f(Rng.FRandRange(-0.22f, 0.22f), Rng.FRandRange(-0.14f, 0.04f)) : FVector2f(Rng.FRandRange(-0.03f, 0.03f), Rng.FRandRange(-0.02f, 0.02f));
		NextGlance = bAway ? Rng.FRandRange(0.25f, 0.7f) : Rng.FRandRange(0.7f, 2.6f);
	}
	EyeYaw = EyeY.To(FMath::Clamp(WantYaw - (Pose.LookYaw + Pose.ChestYaw) + Glance.X, -0.5f, 0.5f), 45.f, Dt);
	EyePitch = EyeP.To(FMath::Clamp(WantPitch - Pose.LookPitch + Glance.Y, -0.35f, 0.3f), 45.f, Dt);

	// Blinks: 15 a minute, more with a light in the eyes.
	NextBlink -= Dt;
	BlinkAge += Dt;
	if (NextBlink <= 0.f)
	{
		BlinkAge = 0.f;
		NextBlink = Rng.FRand() < 0.15f ? 0.28f : Rng.FRandRange(1.6f, 6.f) * (bLit ? 0.5f : 1.f);
	}
	const float Blink = BlinkAge < 0.07f ? BlinkAge / 0.07f : (BlinkAge < 0.11f ? 1.f : FMath::Max(1.f - (BlinkAge - 0.11f) / 0.15f, 0.f));
	Squint = SquintE.To(S.bOfficer ? FMath::Clamp(S.LightInFace * 1.2f, 0.f, 1.f) * (bShield ? 1.f : 0.7f) + (bHurt ? 0.5f : 0.f) : 0.f, 9.f, Dt);
	Lids = FMath::Clamp(FMath::Max(Blink, FMath::Min(Squint, 1.f) * 0.5f + Fl * 0.7f), 0.f, 1.f);

	// The arms. Each posture has its own ease; the second hand comes up a moment after the first.
	const float UpTo = bUp ? 1.f : 0.f;
	const float First = AimedFor - SurrenderAfter;
	const bool bBoth = !bUp || !S.bGunOnHim || First > 0.16f;   // the gun leaving him must not drop the second hand early
	UpR.To(ShieldHand > 0.f || bBoth ? UpTo : 0.f, bUp ? 6.2f : 3.5f, Dt);
	UpL.To(ShieldHand < 0.f || bBoth ? UpTo : 0.f, bUp ? 5.6f : 3.2f, Dt);
	Shield.To(bShield ? 1.f : 0.f, bShield ? 7.5f : 4.5f, Dt);
	Clutch.To(bHurt ? 1.f : 0.f, 8.f, Dt);

	const FVector ToLight = (S.Light - Eyes).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
	const FVector Beam = FVector(LightX.To(ToLight.X, 6.f, Dt), 1.f, LightZ.To(ToLight.Z, 6.f, Dt)).GetSafeNormal();
	const FVector Body = Pose.Hips;
	const FVector Over(0.f, Pose.Bend * 40.f, -Pose.Bend * 12.f);   // the shoulders carried forward by the bend
	FArmSum L, R;
	for (int32 i = 0; i < 2; ++i)
	{
		const float Sd = i == 0 ? 1.f : -1.f;   // his left is +X
		const float Ch = 10.f + 5.f * i;
		FArmSum& A = i == 0 ? L : R;
		const FVector Shake = FVector(Noise(0.55f, Ch), Noise(0.5f, Ch + 1.f), Noise(0.6f, Ch + 2.f)) * 1.8f + FVector(Noise(4.5f, Ch + 3.f), 0.f, Noise(5.f, Ch + 4.f)) * 0.35f;
		// Hands up: open palms beside the head, elbows low and out. One hand a little higher than the other.
		const float Up = i == 0 ? UpL.X : UpR.X;
		A.Add(Up, FVector(Sd * 33.f, 19.f, i == 0 ? 163.f : 167.f) + Shake + Body + Over, FVector(Sd * 0.22f, 0.10f, 1.f), FVector(-Sd * 0.12f, 1.f, 0.08f),
			FVector(Sd * 46.f, 2.f, 112.f) + Body, 0.85f);
		// One hand up against the light, between it and the eyes; the other stays down.
		if (ShieldHand * Sd < 0.f)
		{
			A.Add(Shield.X * (1.f - Up), Eyes + Beam * 27.f + FVector(Sd * 5.f, 0.f, 1.f) + Shake + Body, FVector(-Sd * 0.75f, 0.05f, 0.75f), Beam + FVector(0.f, 0.f, 0.1f),
				FVector(Sd * 44.f, 20.f, 122.f) + Body, 0.7f);
		}
		// Over the wound: the hand nearest to it presses on it, the other comes in lower.
		const bool bNear = (Wound.X >= 0.f) == (Sd > 0.f) || FMath::Abs(Wound.X) < 4.f;
		const FVector W(FMath::Clamp(Wound.X, -14.f, 14.f), FMath::Clamp(Wound.Y, 8.f, 14.f) + 5.f, FMath::Clamp(Wound.Z, 110.f, 134.f));
		A.Add(Clutch.X * (bNear ? 1.f : 0.75f), W + (bNear ? FVector::ZeroVector : FVector(Sd * 7.f, 3.f, -6.f)) + Body + Over * 0.5f + Shake * 0.4f,
			FVector(-Sd * 1.f, 0.15f, 0.25f), FVector(0.f, -1.f, 0.1f), FVector(Sd * 42.f, 4.f, 104.f) + Body, 0.35f);
	}
	L.Out(Pose.ArmL);
	R.Out(Pose.ArmR);
}
