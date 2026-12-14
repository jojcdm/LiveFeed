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

void FLFSuspectMind::ChooseHolds()
{
	HoldWhich[0] = HoldWhich[1] = -1;
	bHoldSecond[0] = bHoldSecond[1] = false;
	// The latest wound first: it hurts most. An arm is held by the other hand, a leg by the hand on its side, the trunk by the
	// nearer one with the other on top.
	for (int32 i = Held.Num() - 1; i >= 0; --i)
	{
		const int32 Near = Held[i].At.X >= 0.f ? 0 : 1;
		const int32 Want = Held[i].Place == ELFWoundPlace::Arm || Held[i].Place == ELFWoundPlace::Shoulder ? 1 - Near : Near;
		const bool bEither = Held[i].Place == ELFWoundPlace::Gut || Held[i].Place == ELFWoundPlace::Chest || Held[i].Place == ELFWoundPlace::Head;
		for (const int32 h : { Want, 1 - Want })
		{
			if ((h == Want || bEither) && HoldWhich[h] < 0 && ArmLimp[h] < 0.5f)
			{
				HoldWhich[h] = i;
				break;
			}
		}
	}
	// A hand with nothing to hold goes on top of the one that does, if it is the trunk or a leg.
	for (int32 h = 0; h < 2; ++h)
	{
		const int32 i = HoldWhich[1 - h];
		if (HoldWhich[h] < 0 && ArmLimp[h] < 0.5f && i >= 0 && Held[i].Place != ELFWoundPlace::Arm && Held[i].Place != ELFWoundPlace::Shoulder)
		{
			HoldWhich[h] = i;
			bHoldSecond[h] = true;
		}
	}
}

void FLFSuspectMind::Hurt(const FVector& At, ELFWoundPlace Place, const FVector& Dir, bool bForearm)
{
	if (Held.Num() == 4)
	{
		Held.RemoveAt(0);
	}
	FHurtAt New;
	New.Place = Place;
	New.At = At;
	New.bForearm = bForearm;
	Held.Add(New);
	TrunkHits += Place == ELFWoundPlace::Leg || Place == ELFWoundPlace::Arm ? 0 : 1;
	Wound = At;
	HitAt = Place;
	HurtLeft = 1.e6f;   // nobody goes back to standing about with a bullet in him
	HurtFor = 0.f;
	++Hits;
	FlinchTarget = 1.f;
	Fear = 1.f;
	const int32 Hs = At.X >= 0.f ? 0 : 1;   // his left is +X
	const float Across = FMath::Clamp(At.X / 18.f, -1.f, 1.f);
	// The trunk turns away from the push at the side that was hit, and gives with it.
	const float Turned = float(Dir.Y) * Across;    // from the front (Dir.Y < 0) on his left: the left shoulder goes back
	switch (Place)
	{
	case ELFWoundPlace::Shoulder:
		TwistE.V += Turned * 13.f;
		JoltBend.V += float(Dir.Y) * 3.f;
		ArmLimp[Hs] = FMath::Max(ArmLimp[Hs], 0.85f);
		break;
	case ELFWoundPlace::Arm:
		TwistE.V += Turned * 5.f;
		JoltSide.V += (Hs == 0 ? 1.f : -1.f) * 2.f;
		ArmLimp[Hs] = bForearm ? FMath::Max(ArmLimp[Hs], 0.3f) : 1.f;   // a shot forearm is drawn in to the belly, an upper arm hangs
		break;
	case ELFWoundPlace::Leg:
		LegHurt[Hs] = 1.f;
		Buckle.V += 14.f;
		JoltBend.V += 3.f;
		KneelFor = FMath::Max(KneelFor, Rng.FRandRange(0.45f, 0.7f));   // it gives way, he is nearly down on it, and pushes himself up again
		break;
	case ELFWoundPlace::Gut:
		JoltBend.V += 7.f;
		TwistE.V += Turned * 3.f;
		break;
	default:   // chest, or a graze of the head
		JoltBend.V += float(Dir.Y) * 6.f;
		TwistE.V += Turned * 7.f;
		Buckle.V += 5.f;
		break;
	}
	WalkFor = Place == ELFWoundPlace::Gut ? 0.8f : Place == ELFWoundPlace::Leg ? Rng.FRandRange(5.5f, 8.f) : Rng.FRandRange(2.2f, 3.6f);   // away from where it came from
	if (Hits == 1)
	{
		Veer = Rng.FRandRange(-0.45f, 0.45f);
		bGivesUp = Rng.FRand() < 0.6f;
	}
	// Both legs shot: nothing left to stand on. Two in the trunk, or three anywhere, and he stays down too.
	if (LegHurt[0] > 0.5f && LegHurt[1] > 0.5f)
	{
		Level = 2;
	}
	else if (TrunkHits >= 2 || Hits >= 3)
	{
		Level = FMath::Max(Level, 1);
	}
	ChooseHolds();
}

void FLFSuspectMind::Scare(float Amount)
{
	Amount = FMath::Clamp(Amount, 0.f, 1.f);
	// The tenth shot startles less than the first, a near one always.
	const float A = Amount * FMath::Lerp(1.f, 0.65f, FMath::Min(Fear, 1.f) * (Amount < 0.7f ? 1.f : 0.f));
	FlinchTarget = FMath::Max(FlinchTarget, A);
	Duck = FMath::Max(Duck, A > 0.25f ? 0.5f + 0.9f * A : 0.f);
	Fear = FMath::Min(Fear + 0.5f * Amount, 1.f);
	NextBlink = 0.f;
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
	HurtFor += Dt;
	Fear = FMath::Max(Fear - Dt / 20.f, 0.f);
	Duck = FMath::Max(Duck - Dt, 0.f);
	WalkFor = FMath::Max(WalkFor - Dt, 0.f);
	KneelFor = FMath::Max(KneelFor - Dt, 0.f);

	// Once the hands are up they stay up for as long as the gun is on him and some seconds more.
	const bool bWasUp = Mood == ELFSuspectMood::Surrender;
	if (HurtLeft > 0.f) Mood = ELFSuspectMood::Hurt;
	else if (AimedFor > SurrenderAfter || (bWasUp && AimedAgo < 7.f)) Mood = ELFSuspectMood::Surrender;
	else if (LitFor > 0.22f || (Mood == ELFSuspectMood::Shielding && UnlitFor < 0.5f)) Mood = ELFSuspectMood::Shielding;
	else Mood = ELFSuspectMood::Calm;
	const bool bUp = Mood == ELFSuspectMood::Surrender, bShield = Mood == ELFSuspectMood::Shielding, bHurt = Mood == ELFSuspectMood::Hurt;

	// Breathing: 14 a minute at rest, faster and deeper when he is scared or hurt. Breathing out takes longer.
	const float Stress = Breathing.To(bHurt ? 1.f : FMath::Max(Fear * 0.8f, bUp ? 0.75f : (bLit || S.bGunOnHim) ? 0.45f : 0.f), 1.2f, Dt);
	BreathPhase = FMath::Fmod(BreathPhase + Dt * 2.f * PI * FMath::Lerp(14.f, bHurt ? 33.f : 27.f, Stress) / 60.f, 2.f * PI);
	Pose.Breath = FMath::Sin(BreathPhase + 0.35f * FMath::Sin(BreathPhase));
	Pose.BreathDepth = FMath::Lerp(1.f, bHurt ? 2.6f : 1.7f, Stress);

	// Weight from one leg to the other, every few seconds; he stands stiller with his hands up.
	NextShift -= Dt;
	if (NextShift <= 0.f)
	{
		ShiftTarget = -FMath::Sign(ShiftTarget) * Rng.FRandRange(0.35f, 1.f);
		NextShift = Rng.FRandRange(3.5f, 9.f);
	}
	const float Still = 1.f - 0.6f * UpL.X;
	UpFor = UpL.X > 0.5f ? UpFor + Dt : FMath::Max(UpFor - 3.f * Dt, 0.f);
	// Off a hurt leg and onto the other one, for good.
	const float Off = LegHurt[1] - LegHurt[0];   // + = the weight goes to his left
	const float Sh = Shift.To(FMath::Abs(Off) > 0.3f ? Off * 1.5f : ShiftTarget, 2.4f, Dt);
	const float Fl = Flinch.To(FlinchTarget, 16.f, Dt);
	FlinchTarget = FMath::Max(FlinchTarget - Dt * 2.6f, 0.f);

	// What the wound does to him: how far he folds, sags, how long he can stand.
	const bool bChest = HitAt == ELFWoundPlace::Chest || HitAt == ELFWoundPlace::Head, bGut = HitAt == ELFWoundPlace::Gut;
	const bool bLeg = HitAt == ELFWoundPlace::Leg, bArm = HitAt == ELFWoundPlace::Arm || HitAt == ELFWoundPlace::Shoulder;
	const float Tired = SagE.To(bHurt ? Weak : 0.f, 1.5f, Dt);
	if (bHurt)
	{
		Level = FMath::Max(Level, Weak > 0.74f ? 2 : Weak > 0.45f ? 1 : 0);
	}
	// Down is down: only the one time a leg gives way does he push himself up again, slowly.
	const bool bKneel = bHurt && (KneelFor > 0.f || Level > 0);
	const float Kn = Kneel.To(Level > 0 ? 1.f : bKneel ? 0.85f : 0.f, bKneel ? 8.f : 2.6f, Dt);
	Pose.Kneel = FMath::Clamp(Kn, 0.f, 1.f);
	Pose.Sit = FMath::Clamp(Sit.To(Level > 1 && Kn > 0.6f ? 1.f : 0.f, 4.5f, Dt), 0.f, 1.f);
	if (Kn < 0.05f)
	{
		Pose.KneelSide = LegHurt[0] > LegHurt[1] ? 0 : LegHurt[1] > LegHurt[0] ? 1 : (Wound.X >= 0.f ? 0 : 1);
	}
	const float Bk = FMath::Max(Buckle.To(0.f, 5.f, Dt), 0.f);
	Rock = FMath::Fmod(Rock + Dt * (1.6f + 1.2f * Noise(0.2f, 21.f)), 2.f * PI);
	const float Rocking = (bHurt ? 1.f : 0.f) * FMath::Min(HurtFor, 1.f) * FMath::Sin(Rock);
	const float Sag = Drop.To(bHurt ? (bLeg ? 0.35f : bArm ? 0.4f : 1.f) + Tired * 1.2f : 0.f, 5.f, Dt);
	const float Dk = Cover.To(Duck > 0.f && !bHurt ? FMath::Min(Duck, 1.f) : 0.f, Duck > 0.f ? 13.f : 3.5f, Dt);
	Pose.SlackSide = LegHurt[0] > LegHurt[1] ? 0 : 1;
	Pose.LegSlack = FMath::Clamp(FMath::Max(LegHurt[0], LegHurt[1]) * 0.75f, 0.f, 1.f);
	Pose.Hips = FVector(
		(Sh * 3.6f + Noise(0.23f, 1.f) * 1.1f) * Still + Steps.X + Rocking * 1.2f,
		Noise(0.19f, 2.f) * 1.2f - 2.f * Shield.X - 2.5f * Fl - 6.f * Sag * (bGut || bChest ? 1.f : 0.4f) - 9.f * Dk,
		-FMath::Abs(Sh) * 0.5f - 0.8f - 4.5f * Fl - 8.f * Sag - 11.f * Bk - 15.f * Dk + Steps.Z - 2.f * Tired * (1.f + FMath::Sin(Rock * 2.f)));

	// The trunk: leans away from the light, folds over a wound.
	// Upright again after the first shock when he has to walk; never straighter than the worst wound so far lets him.
	const float Walking = bHobble ? 1.f : 0.f;
	float Fold = !bHurt ? 0.f : bGut ? 0.74f : bChest ? 0.36f : bLeg ? FMath::Lerp(Wound.Z < 80.f ? 0.62f : 0.46f, 0.26f, Walking) : 0.20f;
	if (bHurt && !bLeg)
	{
		FoldMost = FMath::Max(FoldMost, Fold);
	}
	Fold = FMath::Max(Fold + (bHurt ? LeanTo : 0.f), FMath::Min(FoldMost, 0.6f)) + 0.22f * Pose.Sit;
	const float Late = !bHurt ? 0.f : 0.25f * Tired + 0.05f * Rocking;
	Pose.Bend = Bend.To(bHurt ? Fold + Late : bShield ? -0.07f : bUp ? -0.03f : 0.f, bHurt ? 7.f : 4.f, Dt) + 0.16f * Fl + 0.012f * Noise(0.3f, 3.f)
		+ JoltBend.To(0.f, 9.f, Dt) + 0.42f * Dk - 0.12f * Pose.Kneel;
	Pose.SideBend = Side.To(bHurt ? FMath::Clamp(Wound.X * 0.012f, -0.2f, 0.2f) : 0.f, 5.f, Dt) + 0.01f * Noise(0.27f, 4.f) - 0.012f * Sh
		+ JoltSide.To(0.f, 8.f, Dt) + 0.03f * Rocking * (bHurt ? 1.f : 0.f)
		+ FMath::Clamp(float(Steps.X) * 0.028f, -0.26f, 0.26f)      // he throws his trunk over the leg he stands on
		+ 0.16f * Pose.Sit * (Pose.KneelSide == 0 ? 1.f : -1.f);

	// Where he would go: away from the officer after a hit, for a few steps, as long as he can stand.
	Wish = FVector::ZeroVector;
	bHobble = false;
	if (bHurt && Level == 0 && HurtFor > 0.45f && Pose.Kneel < 0.45f)
	{
		const bool bLame = FMath::Max(LegHurt[0], LegHurt[1]) > 0.5f;
		const FVector Off3 = S.bOfficer ? -FVector(S.OfficerEyes.X, S.OfficerEyes.Y, 0.f).GetSafeNormal() : FVector(0.f, -1.f, 0.f);
		const FVector To = FVector(SupportAt.X, SupportAt.Y, 0.f);
		const bool bThere = bSupport && To.Size() < 48.f;
		if (bLame && WalkFor > 0.f && !bThere)
		{
			// To the nearest thing that will hold him up, or just away from the gun.
			Wish = (bSupport ? To.GetSafeNormal() : FQuat(FVector::UpVector, Veer).RotateVector(Off3)) * 62.f * (1.f - 0.6f * Weak);
			bHobble = true;
		}
		else if (!bLame && WalkFor > 0.f && S.bOfficer)
		{
			Wish = Off3 * 42.f * (1.f - 0.6f * Weak);
		}
		else if (bLame && WalkFor <= 0.f && !bThere && bGivesUp)
		{
			Level = 1;   // the leg has had enough, and there is nothing to hold on to
		}
	}
	else if (!bHurt && Duck > 0.2f && S.bOfficer)
	{
		Wish = -FVector(S.OfficerEyes.X, S.OfficerEyes.Y, 0.f).GetSafeNormal() * 55.f * Dk;   // a step back from it
	}
	else if (!bHurt)
	{
		// Nobody stands on the same two spots: now and then a foot is put somewhere else.
		FidgetAt -= Dt;
		FidgetFor -= Dt;
		if (FidgetAt <= 0.f)
		{
			FidgetAt = Rng.FRandRange(3.f, 8.f);
			FidgetFor = Rng.FRandRange(0.35f, 0.6f);
			const float Way = Rng.FRandRange(-1.f, 1.f);
			FidgetDir = FVector(Way > 0.f ? 1.f : -1.f, Rng.FRandRange(-0.8f, 0.5f), 0.f);
		}
		if (FidgetFor > 0.f)
		{
			Wish = FidgetDir * 24.f;
		}
	}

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
	Pose.ChestYaw = Turn.To(FMath::Clamp(WantYaw * 0.25f, -0.3f, 0.3f), 2.2f, Dt) + FMath::Clamp(TwistE.To(0.f, 8.f, Dt), -0.55f, 0.55f);
	const float HeadYaw = Yaw.To(FMath::Clamp(WantYaw, -Reach, Reach) * 0.85f - Pose.ChestYaw - Away, 6.5f, Dt);
	const float HeadPitch = Pitch.To(FMath::Clamp(WantPitch, -0.5f, 0.45f) * 0.8f - (bShield ? 0.16f : 0.f) - (bHurt ? (HurtFor < 1.2f || Tired > 0.4f ? 0.30f : 0.12f) + 0.3f * Tired : 0.f) - 0.35f * Dk + (bUp ? 0.02f : 0.f), 6.5f, Dt);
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
	Lids = FMath::Clamp(FMath::Max(Blink, FMath::Min(Squint, 1.f) * 0.5f + Fl * 0.7f + 0.35f * Tired), 0.f, 1.f);

	// The arms. Each posture has its own ease; the second hand comes up a moment after the first.
	const float First = AimedFor - SurrenderAfter;
	const bool bBoth = !bUp || !S.bGunOnHim || First > 0.16f;   // the gun leaving him must not drop the second hand early
	const float WantR = bUp ? (ShieldHand > 0.f || bBoth ? 1.f : 0.f) : 0.f;
	const float WantL = bUp ? (ShieldHand < 0.f || bBoth ? 1.f : 0.f) : 0.f;
	UpR.To(WantR * (1.f - ArmLimp[1]), WantR > 0.f ? 6.2f : bHurt ? 9.f : 3.5f, Dt);
	UpL.To(WantL * (1.f - ArmLimp[0]), WantL > 0.f ? 5.6f : bHurt ? 9.f : 3.2f, Dt);
	LimpL.To(ArmLimp[0], 11.f, Dt);
	LimpR.To(ArmLimp[1], 11.f, Dt);
	Shield.To(bShield ? 1.f : 0.f, bShield ? 7.5f : 4.5f, Dt);
	Clutch.To(bHurt ? 1.f : 0.f, 8.f, Dt);

	const FVector ToLight = (S.Light - Eyes).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
	const FVector Beam = FVector(LightX.To(ToLight.X, 6.f, Dt), 1.f, LightZ.To(ToLight.Z, 6.f, Dt)).GetSafeNormal();
	const FVector Body = Pose.Hips;
	const FVector Over(0.f, Pose.Bend * 40.f, -Pose.Bend * 12.f);   // the shoulders carried forward by the bend
	FArmSum L, R;
	float Short = -20.f;   // what a hand lacks to get at a shot thigh: he stoops until it does
	for (int32 i = 0; i < 2; ++i)
	{
		const float Sd = i == 0 ? 1.f : -1.f;   // his left is +X
		const float Ch = 10.f + 5.f * i;
		FArmSum& A = i == 0 ? L : R;
		const FVector Shake = FVector(Noise(0.55f, Ch), Noise(0.5f, Ch + 1.f), Noise(0.6f, Ch + 2.f)) * 1.8f + FVector(Noise(4.5f, Ch + 3.f), 0.f, Noise(5.f, Ch + 4.f)) * 0.35f;
		// Hands up: open palms beside the head, elbows low and out. One hand a little higher than the other.
		const float Up = i == 0 ? UpL.X : UpR.X;
		// Raised arms get heavy: each sinks on its own and is put up again.
		const float Heavy = FMath::Clamp((UpFor - 2.f) / 6.f, 0.f, 1.f) * 17.f * FMath::Clamp(0.45f + 1.1f * Noise(0.13f, Ch + 6.f), 0.f, 1.f);
		A.Add(Up, FVector(Sd * (33.f + Heavy * 0.2f), 19.f + Heavy * 0.35f, (i == 0 ? 163.f : 167.f) - Heavy) + Shake + Body + Over, FVector(Sd * 0.22f, 0.10f, 1.f), FVector(-Sd * 0.12f, 1.f, 0.08f),
			FVector(Sd * 46.f, 2.f, 112.f) + Body, 0.85f);
		// One hand up against the light, between it and the eyes; the other stays down.
		if (ShieldHand * Sd < 0.f)
		{
			A.Add(Shield.X * (1.f - Up), Eyes + Beam * 27.f + FVector(Sd * 5.f, 0.f, 1.f) + Shake + Body, FVector(-Sd * 0.75f, 0.05f, 0.75f), Beam + FVector(0.f, 0.f, 0.1f),
				FVector(Sd * 44.f, 20.f, 122.f) + Body, 0.7f);
		}
		const float Good = 1.f - (i == 0 ? LimpL.X : LimpR.X);
		// Ducking: both hands come up round the head.
		A.Add(Dk * (1.f - Up) * Good, FVector(Sd * 13.f, 24.f, 158.f) + Body + Over + Shake, FVector(-Sd * 0.35f, 0.1f, 1.f), FVector(-Sd * 0.5f, 0.75f, 0.f), FVector(Sd * 34.f, 24.f, 122.f) + Body, 0.5f);
		// Over the wound: the hand goes to where it is now, lies on it, follows it, and slides off as he weakens.
		const FVector Shoulder = Now.bValid ? Now.Shoulder[i] : FVector(Sd * 17.f, 50.f * FMath::Sin(Pose.Bend), 144.f - 50.f * (1.f - FMath::Cos(Pose.Bend)) - Sd * 17.f * Pose.SideBend * (bHurt ? 1.f : 0.f)) + Body;
		const FVector Waist = Now.bValid ? (Now.Hip[0] + Now.Hip[1]) * 0.5 : FVector(0.f, 0.f, 96.f) + Body;
		FHand& Hd = Hands[i];
		const float Limp = i == 0 ? LimpL.X : LimpR.X;
		const bool bOwnForearm = ArmLimp[i] > 0.2f && ArmLimp[i] < 0.5f;
		const float LetGo = 1.f - FMath::SmoothStep(0.52f, 0.86f, Weak);
		FVector At = FVector::ZeroVector;
		float Want = 0.f;
		const int32 h = HoldWhich[i];
		const bool bSecond = bHoldSecond[i];
		if (bHurt && Held.IsValidIndex(h))
		{
			const FHurtAt& H = Held[h];
			const bool bOnLeg = H.Place == ELFWoundPlace::Leg, bOnArm = H.Place == ELFWoundPlace::Arm || H.Place == ELFWoundPlace::Shoulder;
			const bool bOtherFore = bOnArm && H.bForearm;
			const FVector Spot = Now.bValid ? Now.Wound[h] : H.At + (bOnLeg ? Body * FMath::Clamp(H.At.Z / 94.f, 0.f, 1.f) : Body + Over * (bOnArm ? 0.1f : 0.5f));   // the foot stays where it is, the thigh goes half the way
			// Which way the body faces there; shot from behind he can only get at the side of it.
			FVector Face = Now.bValid ? Now.WoundOut[h] : FVector(0.f, 1.f, 0.f);
			if (bOnArm)
			{
				Face = FVector(H.At.X >= 0.f ? 0.75f : -0.75f, 0.65f, 0.f);
			}
			Face.Y = FMath::Max(Face.Y, 0.15);
			Face = Face.GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
			FVector Run = bOnLeg || bOnArm ? Spot - Shoulder : FVector(-Sd, 0.2f, 0.15f);
			Run = FVector::VectorPlaneProject(Run, Face).GetSafeNormal(UE_SMALL_NUMBER, FVector(-Sd, 0.f, 0.f));
			// The wrist: a palm's length back from the wound, a cloth's and a hand's thickness off it.
			At = Spot + Face * (bOnArm ? 4.f : 5.5f) - Run * 8.f;
			if (bSecond)
			{
				At += FVector(Sd * 3.f, 2.5f, bOnLeg ? 7.f : -5.f);
			}
			Want = 1.f;
			const float Arm = 53.f;
			if (bOnLeg && !bSecond)
			{
				const FVector Aim = H.At.Z > 58.f ? At : At + FVector(0.f, 0.f, 66.f - H.At.Z);
				Short = float(FVector::Dist(Aim, Shoulder)) - Arm + 3.f;
			}
			if (bOnLeg && FVector::Dist(At, Shoulder) > Arm)
			{
				// Out of reach below the knee: he props himself on that thigh instead.
				const int32 Lg = H.At.X >= 0.f ? 0 : 1;
				const FVector Hip = Now.bValid ? Now.Hip[Lg] : FVector(Lg == 0 ? 10.f : -10.f, 0.f, 94.f) + Body, Knee = Now.bValid ? Now.Knee[Lg] : FVector(Lg == 0 ? 11.f : -11.f, 4.f, 52.f) + Body;
				const FVector Front = FVector::VectorPlaneProject(FVector::RightVector, (Knee - Hip).GetSafeNormal()).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
				Want = 0.f;
				for (float T2 = 0.8f; T2 > 0.25f; T2 -= 0.06f)
				{
					const FVector P = FMath::Lerp(Hip, Knee, T2) + Front * 10.f;
					if (FVector::Dist(P, Shoulder) < Arm)
					{
						At = P;
						Face = Front;
						Want = bSecond ? 0.f : 1.f;
						break;
					}
				}
			}
			// Never through the chest, round the back or past the other side of him.
			const float Past = float(-Sd * (At.X - Waist.X));
			if (At.Y < Waist.Y - 6.f || Past > (bOnArm ? 34.f : 20.f) || FVector::Dist(At, Shoulder) > Arm + 5.f)
			{
				Want = 0.f;
			}
			if (bSecond && (HurtFor > 1.6f && bOnLeg))
			{
				Want = 0.f;   // after the first shock one hand does
			}
			if (bOtherFore)
			{
				Run = FVector(-Sd, 0.1f, 0.35f);
			}
			if (Want > 0.f)
			{
				const float Near = Hd.bSet ? FMath::Min(Dt * 10.f, 1.f) : 1.f;
				Hd.Fingers = FMath::Lerp(Hd.Fingers, Run, Near).GetSafeNormal(UE_SMALL_NUMBER, Run);
				Hd.Palm = FMath::Lerp(Hd.Palm, -Face, Near).GetSafeNormal(UE_SMALL_NUMBER, -Face);
			}
		}
		if (bHurt && bOwnForearm)
		{
			// His own shot forearm, held in against the belly.
			At = Waist + FVector(Sd * 3.f, 21.f, 20.f);
			Want = 1.f;
			Hd.Fingers = FVector(-Sd, 0.25f, 0.05f).GetSafeNormal();
			Hd.Palm = FVector(0.f, -1.f, 0.1f).GetSafeNormal();
		}
		if (Want > 0.f)
		{
			if (!Hd.bSet)
			{
				Hd.X.X = At.X; Hd.Y.X = At.Y; Hd.Z.X = At.Z;
				Hd.bSet = true;
			}
			At = FVector(Hd.X.To(At.X, 18.f, Dt), Hd.Y.To(At.Y, 18.f, Dt), Hd.Z.To(At.Z, 18.f, Dt));
		}
		else
		{
			At = FVector(Hd.X.X, Hd.Y.X, Hd.Z.X);
		}
		const float Grip = FMath::Clamp(Hd.Grip.To(Want * LetGo * (bSecond ? 0.9f : 1.f), Want > 0.f ? 8.5f : 4.f, Dt), 0.f, 1.f);
		const float Free = (1.f - Up) * (bOwnForearm ? 1.f : Good);
		A.Add(Grip * Free, At + Shake * 0.3f, Hd.Fingers, Hd.Palm, Shoulder + FVector(Sd * 26.f, -10.f, -30.f), 0.35f);
		const float Spare = (1.f - Grip) * Free * (Limp < 0.2f ? 1.f : 0.f);
		// Hobbling, the free arm goes out for balance; at a wall it goes against it.
		const float SideOfWall = float(SupportAt.X) * Sd;
		const bool bAtWall = bHurt && bSupport && Level == 0 && SupportAt.Size2D() < 78.f && (SideOfWall > 4.f || (FMath::Abs(SupportAt.X) <= 4.f && i == 1));
		const float Br = i == 0 ? Brace.To(bHurt && bSupport && Level == 0 && SupportAt.Size2D() < 78.f ? 1.f : 0.f, 5.f, Dt) : Brace.X;
		const float Ba = i == 0 ? Balance.To(bHobble ? 1.f : 0.f, 5.f, Dt) : Balance.X;
		if (bAtWall)
		{
			const FVector P = FVector(SupportAt.X, SupportAt.Y, Shoulder.Z - 12.f) + SupportOut * 3.f;
			if (FVector::Dist(P, Shoulder) < 56.f)
			{
				A.Add(Br * Spare, P, FVector(0.f, 0.15f, 1.f), -SupportOut, Shoulder + FVector(Sd * 20.f, -8.f, -30.f), 0.8f);
			}
		}
		else if (Level == 0)
		{
			A.Add(Ba * Spare * 0.8f, Shoulder + FVector(Sd * 24.f, 12.f + float(Steps.X) * Sd * 1.2f, -40.f + float(Steps.X) * Sd * 1.5f), FVector(Sd * 0.5f, 0.5f, -0.6f), FVector(0.f, -0.2f, -1.f),
				Shoulder + FVector(Sd * 26.f, -14.f, -24.f), 0.6f);
		}
		// Down: a free hand props him, on the knee that is up or, sitting, on the floor beside him. It slides away as he fades.
		if (Pose.Kneel > 0.01f)
		{
			const FVector OnKnee(Sd * 13.f, 36.f, 58.f), OnFloor(Shoulder.X + Sd * 12.f, FMath::Max(Shoulder.Y + 8.f, 24.f), 9.f);
			A.Add(Pose.Kneel * Spare * LetGo, FMath::Lerp(OnKnee, OnFloor, Pose.Sit), FMath::Lerp(FVector(-Sd * 0.5f, 0.8f, -0.4f), FVector(Sd * 0.3f, 1.f, -0.1f), Pose.Sit), FVector(0.f, -0.1f, -1.f),
				Shoulder + FVector(Sd * 26.f, -12.f, -26.f), 0.6f);
		}
	}
	LeanTo = FMath::Clamp(LeanTo + FMath::Clamp(Short, -10.f, 10.f) * 0.09f * Dt, 0.f, 0.48f);
	L.Out(Pose.ArmL);
	R.Out(Pose.ArmR);
	Pose.ArmL.Hang = FMath::Clamp(LimpL.X, 0.f, 1.f);
	Pose.ArmR.Hang = FMath::Clamp(LimpR.X, 0.f, 1.f);
}
