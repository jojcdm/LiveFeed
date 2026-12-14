#include "Suspect/LFSuspectGait.h"

void FLFSuspectGait::Start(const FTransform& Root)
{
	*this = FLFSuspectGait();
	for (int32 s = 0; s < 2; ++s)
	{
		Planted[s] = Root.TransformPosition(FVector(s == 0 ? FootX : -FootX, 0.f, 0.f));
	}
}

void FLFSuspectGait::Blocked(const FVector& Normal)
{
	const FVector N = FVector(Normal.X, Normal.Y, 0.f).GetSafeNormal();
	const double Into = Vel | N;
	if (Into < 0.0)
	{
		Vel -= N * Into;
	}
}

FVector FLFSuspectGait::Tick(float Dt, const FTransform& Root, const FVector& Want, float HurtL, float HurtR)
{
	if (Dt <= 0.f)
	{
		return FVector::ZeroVector;
	}
	const float Hurt[2] = { HurtL, HurtR };
	// He catches a shove with his steps: gone in about half a second. His own walking starts and stops a little quicker.
	FVector Flat(Want.X, Want.Y, 0.f);
	// Lame, he goes in lurches: he hangs back while the hurt leg is brought along and falls forward off it onto the good one.
	const float Lame = FMath::Max(HurtL, HurtR);
	if (Lame > 0.3f && Swing >= 0)
	{
		const float A = FMath::Sin(FMath::Clamp(SwingT / SwingLong, 0.f, 1.f) * PI);
		Flat *= 1.f + Lame * (Hurt[Swing] > 0.3f ? -0.45f : 0.75f) * A;
	}
	Vel = Flat + (Vel - Flat) * FMath::Exp((Lame > 0.3f && !Flat.IsNearlyZero() ? -7.f : -2.9f) * Dt);
	if (Vel.SizeSquared() < 4.f && Flat.IsNearlyZero())
	{
		Vel = FVector::ZeroVector;
	}
	const float Speed = float(Vel.Size());
	const bool bMoving = Speed > 9.f;
	Rest = bMoving ? 0.f : Rest + Dt;

	auto Place = [&Root](int32 s) { return Root.TransformPosition(FVector(s == 0 ? FootX : -FootX, 0.f, 0.f)); };
	if (Swing < 0)
	{
		float Off[2];
		for (int32 s = 0; s < 2; ++s)
		{
			Off[s] = float(FVector::Dist2D(Planted[s], Place(s)));
		}
		// The one left further behind goes next, but not the same one twice in a row while he is walking.
		int32 s = Off[0] > Off[1] ? 0 : 1;
		if (bMoving && s == LastSwing && Off[1 - s] > 3.f)
		{
			s = 1 - s;
		}
		const float Allow = bMoving ? FMath::Lerp(5.f, 17.f, FMath::Clamp(Speed / 120.f, 0.f, 1.f)) * (Hurt[1 - s] > 0.3f ? 0.6f : 1.f) : (Rest > 0.25f ? 3.5f : 12.f);
		if (Off[s] > Allow)
		{
			Swing = s;
			LastSwing = s;
			SwingT = 0.f;
			From = Planted[s];
			// A hurt leg is brought along slowly; the good leg hurries, because the hurt one can't carry him for long.
			SwingLong = (Speed > 70.f ? 0.26f : 0.34f) * FMath::Lerp(1.f, 1.6f, Hurt[s]) * FMath::Lerp(1.f, 0.72f, Hurt[1 - s]);
			++Steps;
		}
	}
	float LiftNow = 0.f;
	if (Swing >= 0)
	{
		SwingT += Dt;
		const float A = FMath::Clamp(SwingT / SwingLong, 0.f, 1.f);
		const float E = A * A * (3.f - 2.f * A);
		const float Reach = FMath::Min(Speed * 0.17f, 22.f) * FMath::Lerp(1.f, 0.35f, Hurt[Swing]);
		const FVector To = Place(Swing) + Vel.GetSafeNormal() * Reach;
		Planted[Swing] = FMath::Lerp(From, To, E);
		LiftNow = FMath::Sin(A * PI) * FMath::Clamp(3.f + float(FVector::Dist2D(From, To)) * 0.16f, 2.f, 9.f) * FMath::Lerp(1.f, 0.3f, Hurt[Swing]);
		if (A >= 1.f)
		{
			Swing = -1;
		}
	}
	Slide = 0.f;
	for (int32 s = 0; s < 2; ++s)
	{
		// Never further off than a leg can reach.
		const FVector Home = Place(s);
		FVector D = Planted[s] - Home;
		D.Z = 0.f;
		const float L = float(D.Size());
		if (L > 46.f)
		{
			const FVector Was = Planted[s];
			D *= 46.f / L;
			Planted[s] = Home + D;
			Slide = s == Swing ? Slide : FMath::Max(Slide, float(FVector::Dist2D(Was, Planted[s])));
		}
		const FVector Local = Root.InverseTransformVectorNoScale(D);
		const bool bUp = s == Swing;
		Foot[s].Offset = FVector(Local.X, Local.Y, bUp ? LiftNow : 0.f);
		// Heel off as the foot is left behind; toes up as it lands.
		const float Want2 = bUp ? FMath::Clamp(0.5f * (1.f - 2.f * SwingT / SwingLong), -0.2f, 0.5f) * FMath::Min(Speed / 60.f, 1.f) : FMath::Clamp(-float(D | Vel.GetSafeNormal()) / 46.f, 0.f, 0.5f) * 0.6f;
		Foot[s].Pitch += (Want2 - Foot[s].Pitch) * FMath::Min(Dt * 16.f, 1.f);
	}
	// The weight is over the foot that stands; on a hurt leg the hip drops and he gets off it fast.
	FVector H(0.f, 0.f, 0.f);
	if (Swing >= 0)
	{
		const int32 Stand = 1 - Swing;
		const float Side = Stand == 0 ? 1.f : -1.f;
		const float A = FMath::Sin(FMath::Clamp(SwingT / SwingLong, 0.f, 1.f) * PI);
		H.X = Side * A * FMath::Lerp(3.2f + 2.5f * Hurt[Swing], 6.5f, Hurt[Stand]);
		H.Z = -A * (1.2f + 9.f * Hurt[Stand]) + A * 1.5f * Hurt[Swing];   // up on the good leg, down on the hurt one
	}
	H.Z -= FMath::Min(Speed / 110.f, 1.f) * 2.5f;
	Hips += (H - Hips) * FMath::Min(Dt * 13.f, 1.f);
	return Vel * Dt;
}
