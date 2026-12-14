#include "Weapon/LFImpactDebris.h"

#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "UObject/ConstructorHelpers.h"

// ---------------------------------------------------------------------------------------------------------------
// Recipes. All values are estimates [E] tuned by eye in the bodycam picture: the pieces are a little larger than the
// real fragments (most real chips are 1-5 mm, under a pixel at 10 m), so they read at 5-15 m the way they do in real
// footage, where motion blur and compression smear them into visible specks and streaks.

int32 FLFDebrisSim::GetBursts(ELFImpactSurface Surface, FLFDebrisBurst Out[3])
{
	auto Chips = [](ELFDebrisLook Look, int32 N)
	{
		FLFDebrisBurst B;
		B.Look = Look; B.Count = N; B.SizeMin = 0.12f; B.SizeMax = 0.65f; B.Shape = FVector(1.f, 0.8f, 0.6f);
		B.SpeedMin = 250.f; B.SpeedMax = 900.f; B.ConeDeg = 50.f; B.ReflectWeight = 0.35f; B.Drag = 0.4f; B.Bounce = 0.3f;
		B.Life = 1.6f; B.Persist = 6.f; B.SpinMax = 40.f;
		return B;
	};
	auto Grit = [](ELFDebrisLook Look, int32 N)
	{
		FLFDebrisBurst B;
		B.Look = Look; B.Count = N; B.SizeMin = 0.05f; B.SizeMax = 0.18f; B.Shape = FVector(1.f, 0.8f, 0.7f);
		B.SpeedMin = 400.f; B.SpeedMax = 1500.f; B.ConeDeg = 35.f; B.ReflectWeight = 0.4f; B.Drag = 1.5f; B.Bounce = 0.2f;
		B.Life = 0.8f; B.Persist = 0.f; B.SpinMax = 30.f;
		return B;
	};
	auto Flakes = [](ELFDebrisLook Look, int32 N, float SizeMin, float SizeMax, float Thick)
	{
		FLFDebrisBurst B;
		B.Look = Look; B.Count = N; B.SizeMin = SizeMin; B.SizeMax = SizeMax; B.Shape = FVector(1.f, 0.85f, Thick);
		B.SpeedMin = 150.f; B.SpeedMax = 600.f; B.ConeDeg = 55.f; B.ReflectWeight = 0.1f; B.Drag = 3.5f; B.Bounce = 0.1f;
		B.Flutter = 500.f; B.Life = 2.5f; B.Persist = 8.f; B.SpinMax = 25.f;
		return B;
	};

	switch (Surface)
	{
	case ELFImpactSurface::Dust:
		Out[0] = Chips(ELFDebrisLook::Concrete, 16);
		Out[1] = Grit(ELFDebrisLook::Concrete, 20);
		return 2;
	case ELFImpactSurface::Concrete:
		Out[0] = Chips(ELFDebrisLook::Concrete, 20);
		Out[1] = Grit(ELFDebrisLook::Concrete, 26);
		return 2;
	case ELFImpactSurface::Paper:
	{
		Out[0] = Flakes(ELFDebrisLook::Paper, 20, 0.6f, 1.8f, 0.04f);
		FLFDebrisBurst Card = Flakes(ELFDebrisLook::Cardboard, 6, 0.4f, 1.0f, 0.15f);
		Card.Drag = 2.f; Card.Flutter = 200.f; Card.Life = 2.f;
		Out[1] = Card;
		return 2;
	}
	case ELFImpactSurface::Wood:
	{
		FLFDebrisBurst S = Chips(ELFDebrisLook::Wood, 9);
		S.SizeMin = 0.7f; S.SizeMax = 2.4f; S.Shape = FVector(1.f, 0.18f, 0.12f); S.SpeedMin = 250.f; S.SpeedMax = 900.f;
		S.ConeDeg = 45.f; S.Drag = 0.6f; S.SpinMax = 50.f; S.Persist = 8.f;
		Out[0] = S;
		Out[1] = Grit(ELFDebrisLook::Wood, 12);
		return 2;
	}
	case ELFImpactSurface::Drywall:
	{
		FLFDebrisBurst C = Chips(ELFDebrisLook::Drywall, 12);
		C.SizeMin = 0.12f; C.SizeMax = 0.8f; C.Shape = FVector(1.f, 0.8f, 0.5f); C.SpeedMin = 200.f; C.SpeedMax = 800.f;
		C.ConeDeg = 55.f; C.ReflectWeight = 0.2f; C.Drag = 0.5f; C.Bounce = 0.25f; C.Persist = 8.f;
		Out[0] = C;
		FLFDebrisBurst G = Grit(ELFDebrisLook::Drywall, 20);
		G.Drag = 2.f;
		Out[1] = G;
		return 2;
	}
	case ELFImpactSurface::Steel:
	{
		FLFDebrisBurst S;
		S.Look = ELFDebrisLook::Spark; S.Count = 6; S.SizeMin = 0.06f; S.SizeMax = 0.14f; S.Shape = FVector(1.f, 1.f, 1.f);
		S.SpeedMin = 1500.f; S.SpeedMax = 4500.f; S.ConeDeg = 35.f; S.ReflectWeight = 0.75f; S.Drag = 1.2f; S.Bounce = 0.45f;
		S.Life = 0.14f; S.Persist = 0.f; S.SpinMax = 0.f;
		Out[0] = S;
		return 1;
	}
	case ELFImpactSurface::SheetMetal:
	{
		FLFDebrisBurst S;
		S.Look = ELFDebrisLook::Spark; S.Count = 4; S.SizeMin = 0.05f; S.SizeMax = 0.12f;
		S.SpeedMin = 500.f; S.SpeedMax = 1900.f; S.ConeDeg = 45.f; S.ReflectWeight = 0.5f; S.Drag = 7.f; S.Bounce = 0.4f;
		S.Life = 0.13f; S.SpinMax = 0.f;
		Out[0] = S;
		FLFDebrisBurst P = Flakes(ELFDebrisLook::Paint, 9, 0.08f, 0.3f, 0.12f);
		P.Drag = 2.f; P.Flutter = 150.f; P.Life = 1.5f; P.Persist = 6.f; P.SpeedMax = 800.f;
		Out[1] = P;
		return 2;
	}
	case ELFImpactSurface::Rubber:
	{
		FLFDebrisBurst C = Chips(ELFDebrisLook::Rubber, 14);
		C.Count = 8; C.SizeMin = 0.08f; C.SizeMax = 0.3f; C.SpeedMin = 150.f; C.SpeedMax = 600.f; C.ReflectWeight = 0.2f;
		C.Drag = 0.6f; C.Bounce = 0.55f; C.Life = 1.4f; C.Persist = 6.f;
		Out[0] = C;
		return 1;
	}
	case ELFImpactSurface::Glass:
	{
		FLFDebrisBurst C = Chips(ELFDebrisLook::Glass, 26);
		C.SizeMin = 0.15f; C.SizeMax = 0.6f; C.Shape = FVector(1.f, 1.f, 0.2f); C.SpeedMin = 300.f; C.SpeedMax = 1200.f;
		C.ConeDeg = 60.f; C.ReflectWeight = 0.3f; C.Drag = 0.8f; C.Bounce = 0.35f; C.Life = 1.4f; C.Persist = 8.f; C.SpinMax = 60.f;
		Out[0] = C;
		return 1;
	}
	case ELFImpactSurface::Ceramic:
	{
		FLFDebrisBurst C = Chips(ELFDebrisLook::Ceramic, 22);
		C.SizeMin = 0.4f; C.SizeMax = 2.6f; C.Shape = FVector(1.f, 0.7f, 0.22f); C.SpeedMin = 150.f; C.SpeedMax = 850.f;
		C.ConeDeg = 60.f; C.ReflectWeight = 0.2f; C.Persist = 40.f;
		Out[0] = C;
		Out[1] = Grit(ELFDebrisLook::Ceramic, 24);
		return 2;
	}
	case ELFImpactSurface::Fabric:
	{
		FLFDebrisBurst L = Flakes(ELFDebrisLook::Lint, 14, 0.15f, 0.7f, 0.15f);
		L.Shape = FVector(1.f, 0.25f, 0.15f); L.SpeedMin = 60.f; L.SpeedMax = 260.f; L.Drag = 5.f; L.Flutter = 350.f; L.Life = 3.f; L.Persist = 4.f;
		Out[0] = L;
		return 1;
	}
	case ELFImpactSurface::Plastic:
	{
		FLFDebrisBurst C = Chips(ELFDebrisLook::Plastic, 9);
		C.SizeMin = 0.3f; C.SizeMax = 1.5f; C.Shape = FVector(1.f, 0.6f, 0.15f); C.Persist = 25.f;
		Out[0] = C;
		Out[1] = Grit(ELFDebrisLook::Plastic, 8);
		return 2;
	}
	case ELFImpactSurface::Water:
	{
		// A few drops up and a low crown round them, with dark grains of the ground.
		FLFDebrisBurst J = Grit(ELFDebrisLook::Water, 26);
		J.SizeMin = 0.12f; J.SizeMax = 0.45f; J.Shape = FVector(1.8f, 0.5f, 0.5f); J.SpeedMin = 100.f; J.SpeedMax = 430.f;
		J.ConeDeg = 24.f; J.ReflectWeight = 0.12f; J.Drag = 0.9f; J.Life = 1.1f; J.SpinMax = 4.f;
		Out[0] = J;
		FLFDebrisBurst K = J;
		K.Count = 18; K.ConeDeg = 58.f; K.SpeedMin = 80.f; K.SpeedMax = 320.f; K.SizeMax = 0.4f;
		Out[1] = K;
		Out[2] = Grit(ELFDebrisLook::Rubber, 14);
		return 3;
	}
	default:
		return 0;   // flesh keeps its faint mist only; None shows nothing
	}
}

float FLFDebrisSim::EnergyScale(float EnergyJ)
{
	return EnergyJ > 0.f ? FMath::Clamp(FMath::Sqrt(EnergyJ / 500.f), 0.4f, 2.f) : 1.f;
}

int32 FLFDebrisSim::Emit(const FVector& Pos, const FVector& Normal, const FVector& Dir, ELFImpactSurface Surface,
	float EnergyJ, float FloorZ, bool bInkFace)
{
	FLFDebrisBurst Bursts[3];
	const int32 N = GetBursts(Surface, Bursts);
	const float Scale = EnergyScale(EnergyJ);
	int32 Added = 0;
	for (int32 i = 0; i < N; ++i)
	{
		// A pistol bullet through thin sheet throws sparks only now and then (S3-22).
		if (Surface == ELFImpactSurface::SheetMetal && Bursts[i].Look == ELFDebrisLook::Spark && Rng.FRand() > 0.25f)
		{
			continue;
		}
		if (bInkFace && Bursts[i].Look == ELFDebrisLook::Paper)
		{
			// The printed face: most flakes carry the silhouette's ink (the paper's back is white).
			FLFDebrisBurst Ink = Bursts[i];
			Ink.Look = ELFDebrisLook::Ink;
			Ink.Count = Bursts[i].Count * 2 / 3;
			Bursts[i].Count -= Ink.Count;
			Added += EmitBurst(Ink, Pos, Normal, Dir, Scale, FloorZ);
		}
		Added += EmitBurst(Bursts[i], Pos, Normal, Dir, Scale, FloorZ);
	}
	return Added;
}

int32 FLFDebrisSim::EmitBurst(const FLFDebrisBurst& B, const FVector& Pos, const FVector& Normal, const FVector& Dir,
	float Scale, float FloorZ)
{
	const int32 Count = FMath::RoundToInt(B.Count * Scale);
	if (Count <= 0)
	{
		return 0;
	}
	const FVector N = Normal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	const FVector D = Dir.GetSafeNormal(UE_SMALL_NUMBER, -N);
	const FVector R = D - 2.0 * FVector::DotProduct(D, N) * N;   // the bullet's mirror direction
	FVector Base = (N * (1.f - B.ReflectWeight) + R * B.ReflectWeight).GetSafeNormal(UE_SMALL_NUMBER, N);
	if (FVector::DotProduct(Base, N) < 0.2)
	{
		Base = (Base + N * 0.6).GetSafeNormal(UE_SMALL_NUMBER, N);
	}
	const float SpeedScale = FMath::Sqrt(Scale);
	const float Cone = FMath::DegreesToRadians(B.ConeDeg);

	for (int32 i = 0; i < Count; ++i)
	{
		FPiece P;
		FVector V = Rng.VRandCone(Base, Cone);
		const double VN = FVector::DotProduct(V, N);
		if (VN < 0.05)
		{
			V = (V - (VN - 0.05) * 2.0 * N).GetSafeNormal(UE_SMALL_NUMBER, N);   // never back into the surface
		}
		// More slow pieces than fast ones.
		const float Speed = FMath::Lerp(B.SpeedMin, B.SpeedMax, FMath::Pow(Rng.FRand(), 1.5f)) * SpeedScale;
		P.Vel = V * Speed;
		P.Pos = Pos + N * 0.5;
		P.PlaneP = Pos;
		P.PlaneN = N;
		P.FloorZ = FloorZ;
		P.Size = B.Shape * Rng.FRandRange(B.SizeMin, B.SizeMax);
		P.Rot = FRotationMatrix::MakeFromX(V).ToQuat() * FQuat(FVector::ForwardVector, Rng.FRandRange(0.f, UE_TWO_PI));
		P.Spin = Rng.VRand() * Rng.FRandRange(0.3f, 1.f) * B.SpinMax;
		P.Life = B.Life * Rng.FRandRange(0.6f, 1.2f);
		P.Persist = B.Persist * Rng.FRandRange(0.7f, 1.2f);
		P.Drag = B.Drag;
		P.Bounce = B.Bounce;
		P.Flutter = B.Flutter;
		P.Look = B.Look;
		Pieces.Add(P);
	}

	// Caps: the oldest go first.
	if (Pieces.Num() > MaxPieces)
	{
		Pieces.RemoveAt(0, Pieces.Num() - MaxPieces, EAllowShrinking::No);
	}
	return Count;
}

int32 FLFDebrisSim::NumMoving() const
{
	int32 N = 0;
	for (const FPiece& P : Pieces)
	{
		N += P.bResting ? 0 : 1;
	}
	return N;
}

void FLFDebrisSim::Step(float Dt)
{
	if (Dt <= 0.f || Pieces.Num() == 0)
	{
		return;
	}
	int32 Resting = 0;
	int32 W = 0;
	for (int32 i = 0; i < Pieces.Num(); ++i)
	{
		FPiece P = Pieces[i];
		P.Age += Dt;
		bool bKeep = true;
		if (P.bResting)
		{
			P.RestAge += Dt;
			bKeep = P.RestAge < P.Persist;
		}
		else
		{
			P.Vel.Z -= Gravity * Dt;
			P.Vel *= FMath::Exp(-P.Drag * Dt);
			if (P.Flutter > 0.f)
			{
				P.Vel += Rng.VRand() * (P.Flutter * Dt);
			}
			P.Pos += P.Vel * Dt;
			const float SpinRate = P.Spin.Size();
			if (SpinRate > UE_KINDA_SMALL_NUMBER)
			{
				P.Rot = (FQuat(P.Spin / SpinRate, SpinRate * Dt) * P.Rot).GetNormalized();
			}

			// Off the struck surface (it is a plane here: close enough for the few cm a piece can come back).
			const double Dp = FVector::DotProduct(P.Pos - P.PlaneP, P.PlaneN);
			if (Dp < 0.0)
			{
				P.Pos -= Dp * P.PlaneN;
				const double Vn = FVector::DotProduct(P.Vel, P.PlaneN);
				if (Vn < 0.0)
				{
					P.Vel -= (1.0 + P.Bounce) * Vn * P.PlaneN;
					P.Vel *= 0.7;
				}
			}

			// The floor: bounce, scrub speed, and settle.
			const float Half = FMath::Min3(P.Size.X, P.Size.Y, P.Size.Z) * 0.5f;
			if (P.Pos.Z < P.FloorZ + Half)
			{
				P.Pos.Z = P.FloorZ + Half;
				if (P.Vel.Z < 0.0)
				{
					P.Vel.Z = -P.Vel.Z * P.Bounce;
					P.Vel.X *= 0.4;   // chips skid and tumble to a stop within a metre or two of landing
					P.Vel.Y *= 0.4;
					P.Spin *= 0.6;
				}
				if (P.Vel.Size() < 40.0 || P.Look == ELFDebrisLook::Paper || P.Look == ELFDebrisLook::Ink)
				{
					if (P.Persist > 0.f && P.Look != ELFDebrisLook::Spark)
					{
						// Lie flat (the thinnest side down), keeping the heading.
						P.bResting = true;
						P.Vel = FVector::ZeroVector;
						P.Spin = FVector::ZeroVector;
						P.Rot = FQuat(FVector::UpVector, P.Rot.Rotator().Yaw * UE_PI / 180.f);
					}
					else
					{
						bKeep = false;
					}
				}
			}
			// Pieces that will rest fly until they land (or a few seconds past their life, if stuck on a ledge);
			// the rest (grit, sparks) end with their life.
			if (bKeep && !P.bResting && P.Age > P.Life + (P.Persist > 0.f ? 5.f : 0.f))
			{
				bKeep = false;
			}
			if (P.Pos.Z < P.FloorZ - 50.f)
			{
				bKeep = false;
			}
		}
		if (bKeep)
		{
			Resting += P.bResting ? 1 : 0;
			Pieces[W++] = P;
		}
	}
	Pieces.SetNum(W, EAllowShrinking::No);

	// Resting cap: the oldest resting pieces go first.
	for (int32 i = 0; i < Pieces.Num() && Resting > MaxResting; )
	{
		if (Pieces[i].bResting)
		{
			Pieces.RemoveAt(i, 1, EAllowShrinking::No);
			--Resting;
		}
		else
		{
			++i;
		}
	}
}

float FLFDebrisSim::Heat(const FPiece& P)
{
	if (P.Look != ELFDebrisLook::Spark)
	{
		return 1.f;
	}
	const float T = FMath::Clamp(1.f - P.Age / FMath::Max(P.Life, 0.01f), 0.f, 1.f);
	return T * T;
}

FTransform FLFDebrisSim::PieceTransform(const FPiece& P, float MinSizeCm) const
{
	if (P.Look == ELFDebrisLook::Spark)
	{
		// A streak behind the spark: its travel over one shutter, at least its own size.
		const double Speed = P.Vel.Size();
		const FVector X = Speed > 1.0 ? P.Vel / Speed : FVector::UpVector;
		const float Len = FMath::Max(P.Size.X * 2.f, float(Speed) * StreakSeconds);
		const float Thick = FMath::Max(P.Size.Y, MinSizeCm * 0.7f) * FMath::Lerp(0.5f, 1.f, Heat(P));
		return FTransform(FRotationMatrix::MakeFromX(X).ToQuat(), P.Pos - X * (Len * 0.5f), FVector(Len, Thick, Thick) / 100.f);
	}
	float F = 1.f;
	if (P.bResting)
	{
		F = FMath::Clamp((P.Persist - P.RestAge) / 0.5f, 0.f, 1.f);
	}
	else
	{
		const float End = P.Life + (P.Persist > 0.f ? 5.f : 0.f);
		F = FMath::Clamp((End - P.Age) / FMath::Max(0.25f * P.Life, 0.05f), 0.f, 1.f);
	}
	const float Longest = P.Size.GetMax();
	const float Grow = Longest > 0.f && Longest < MinSizeCm ? MinSizeCm / Longest : 1.f;
	return FTransform(P.Rot, P.Pos, P.Size * (F * Grow / 100.f));
}

// ---------------------------------------------------------------------------------------------------------------

ALFImpactDebrisActor::ALFImpactDebrisActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	SetCanBeDamaged(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	for (int32 i = 0; i < int32(ELFDebrisLook::Count); ++i)
	{
		UInstancedStaticMeshComponent* G = CreateDefaultSubobject<UInstancedStaticMeshComponent>(*FString::Printf(TEXT("Debris%d"), i));
		G->SetupAttachment(Root);
		G->SetStaticMesh(CubeMesh.Object);
		G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		G->SetCastShadow(false);   // pieces are a few mm: shadows would cost more than they show
		G->SetMobility(EComponentMobility::Movable);
		G->SetVisibleInRayTracing(false);
		G->bAffectDistanceFieldLighting = false;
		G->SetAbsolute(true, true, true);
		if (i == int32(ELFDebrisLook::Spark))
		{
			G->SetNumCustomDataFloats(1);
		}
		else
		{
			G->SetHasPerInstancePrevTransforms(true);   // motion blur on the flying pieces
		}
		Groups.Add(G);
	}
}

void ALFImpactDebrisActor::LookParams(ELFDebrisLook Look, FLinearColor& C, float& Rough, float& Metal, FLinearColor& Em)
{
	Rough = 0.85f; Metal = 0.f; Em = FLinearColor::Black;
	switch (Look)
	{
	case ELFDebrisLook::Concrete:  C = FLinearColor(0.26f, 0.25f, 0.24f); break;   // broken block inside, darker than the paint
	case ELFDebrisLook::Paper:     C = FLinearColor(0.80f, 0.78f, 0.72f); Rough = 0.95f; break;
	case ELFDebrisLook::Ink:       C = FLinearColor(0.10f, 0.11f, 0.15f); Rough = 0.9f; break;
	case ELFDebrisLook::Cardboard: C = FLinearColor(0.50f, 0.39f, 0.26f); Rough = 0.95f; break;
	case ELFDebrisLook::Wood:      C = FLinearColor(0.62f, 0.48f, 0.30f); Rough = 0.8f; break;   // fresh-cut, paler than the stand's face
	case ELFDebrisLook::Drywall:   C = FLinearColor(0.86f, 0.85f, 0.82f); Rough = 0.95f; break;
	case ELFDebrisLook::Rubber:    C = FLinearColor(0.05f, 0.05f, 0.05f); Rough = 0.9f; break;
	case ELFDebrisLook::Glass:     C = FLinearColor(0.06f, 0.07f, 0.07f); Rough = 0.05f; break;
	case ELFDebrisLook::Paint:     C = FLinearColor(0.35f, 0.36f, 0.38f); Rough = 0.4f; break;
	case ELFDebrisLook::Ceramic:   C = FLinearColor(0.78f, 0.77f, 0.73f); Rough = 0.35f; break;
	case ELFDebrisLook::Lint:      C = FLinearColor(0.62f, 0.60f, 0.56f); Rough = 1.f; break;
	case ELFDebrisLook::Plastic:   C = FLinearColor(0.30f, 0.29f, 0.27f); Rough = 0.5f; break;
	case ELFDebrisLook::Water:     C = FLinearColor(0.42f, 0.44f, 0.46f); Rough = 0.08f; break;   // a drop in a light is a bright speck
	case ELFDebrisLook::Spark:     C = FLinearColor::Black; Rough = 1.f; Em = FLinearColor(1.f, 0.42f, 0.08f) * 60.f; break;   // 400 -> 60 (S2-18): a hit on steel 20 m off glowed larger than the muzzle flash
	default:                       C = FLinearColor(0.5f, 0.5f, 0.5f); break;
	}
}

void ALFImpactDebrisActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Sim.Step(DeltaSeconds);
	UpdateInstances();
}

void ALFImpactDebrisActor::UpdateInstances()
{
	if (MIDs.Num() == 0)
	{
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LiveFeed/Weapon/M_Debris.M_Debris"));
		if (!Base)
		{
			Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		}
		for (int32 i = 0; i < Groups.Num(); ++i)
		{
			UMaterialInstanceDynamic* M = Base ? UMaterialInstanceDynamic::Create(Base, this) : nullptr;
			if (M)
			{
				FLinearColor C, Em;
				float R, Mt;
				LookParams(ELFDebrisLook(i), C, R, Mt, Em);
				M->SetVectorParameterValue(TEXT("Color"), C);
				M->SetScalarParameterValue(TEXT("Roughness"), R);
				M->SetScalarParameterValue(TEXT("Metallic"), Mt);
				M->SetVectorParameterValue(TEXT("Emissive"), Em);
				Groups[i]->SetMaterial(0, M);
			}
			MIDs.Add(M);
			// Broken shapes instead of cubes (Scripts/create_debris_meshes.py), where they exist.
			const TCHAR* Shape = nullptr;
			switch (ELFDebrisLook(i))
			{
			case ELFDebrisLook::Concrete: case ELFDebrisLook::Drywall: case ELFDebrisLook::Rubber: Shape = TEXT("SM_DebrisChip"); break;
			case ELFDebrisLook::Glass: case ELFDebrisLook::Ceramic: case ELFDebrisLook::Plastic: case ELFDebrisLook::Paper:
			case ELFDebrisLook::Ink: case ELFDebrisLook::Cardboard: case ELFDebrisLook::Paint: Shape = TEXT("SM_DebrisShard"); break;
			case ELFDebrisLook::Wood: case ELFDebrisLook::Lint: Shape = TEXT("SM_DebrisSplinter"); break;
			default: break;
			}
			const FString Package = Shape ? FString::Printf(TEXT("/Game/LiveFeed/Weapon/Debris/%s"), Shape) : FString();
			if (Shape && FPackageName::DoesPackageExist(Package))
			{
				if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, Shape)))
				{
					Groups[i]->SetStaticMesh(Mesh);
				}
			}
		}
	}

	TArray<FLFDebrisSim::FPiece>& Pieces = Sim.GetPiecesMutable();
	if (Pieces.Num() == 0 && bWasEmpty)
	{
		return;
	}
	// One pixel's width at 1 m from the camera, for the minimum drawn size.
	FVector Cam = FVector::ZeroVector;
	float PixelPerMetreCm = 0.f;
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (PC->PlayerCameraManager)
		{
			Cam = PC->PlayerCameraManager->GetCameraLocation();
			const float HalfFov = FMath::DegreesToRadians(FMath::Clamp(PC->PlayerCameraManager->GetFOVAngle(), 10.f, 170.f) * 0.5f);
			PixelPerMetreCm = 2.f * 100.f * FMath::Tan(HalfFov) / 1920.f;
		}
	}
	bWasEmpty = Pieces.Num() == 0;

	for (int32 g = 0; g < Groups.Num(); ++g)
	{
		UInstancedStaticMeshComponent* G = Groups[g];
		const bool bSpark = g == int32(ELFDebrisLook::Spark);
		Cur.Reset();
		Prev.Reset();
		HeatData.Reset();
		for (FLFDebrisSim::FPiece& P : Pieces)
		{
			if (int32(P.Look) != g)
			{
				continue;
			}
			const float MinCm = PixelPerMetreCm > 0.f ? MinPixels * PixelPerMetreCm * float(FVector::Dist(P.Pos, Cam)) * 0.01f : 0.f;
			const FTransform X = Sim.PieceTransform(P, MinCm);
			Cur.Add(X);
			// Sparks draw their own streak; the rest smear from where they were last frame.
			Prev.Add(bSpark || !P.bDrawn ? X : P.LastXf);
			P.LastXf = X;
			P.bDrawn = true;
			if (bSpark)
			{
				HeatData.Add(FLFDebrisSim::Heat(P));
			}
		}
		if (G->GetInstanceCount() != Cur.Num())
		{
			G->ClearInstances();
			if (Cur.Num() > 0)
			{
				G->AddInstances(Cur, false, true);
			}
		}
		if (Cur.Num() > 0)
		{
			if (bSpark)
			{
				G->BatchUpdateInstancesTransforms(0, Cur, true, false, false);
				for (int32 i = 0; i < HeatData.Num(); ++i)
				{
					G->SetCustomDataValue(i, 0, HeatData[i], false);
				}
			}
			else
			{
				G->BatchUpdateInstancesTransforms(0, Cur, Prev, true, false, false);
			}
			G->UpdateBounds();   // the pieces move: keep the component from being culled at its old box
			G->MarkRenderStateDirty();
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------

bool ULFImpactDebrisSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

ALFImpactDebrisActor* ULFImpactDebrisSubsystem::GetActor()
{
	UWorld* World = GetWorld();
	if (!Actor && World && World->GetNetMode() != NM_DedicatedServer)
	{
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		Actor = World->SpawnActor<ALFImpactDebrisActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}
	return Actor;
}

void ULFImpactDebrisSubsystem::EmitImpact(const FVector& Pos, const FVector& Normal, const FVector& Dir,
	ELFImpactSurface Surface, float EnergyJ, bool bInkFace, bool bMarks)
{
	if (bMarks)
	{
		OnImpactFX.Broadcast(Pos, Normal, Surface, EnergyJ);
		MarkImpact(Pos, Normal, Dir, Surface);
	}
	ALFImpactDebrisActor* A = GetActor();
	if (!A)
	{
		return;
	}
	// The floor below (world-static only: pieces fall through people).
	float FloorZ = Pos.Z - 1000.f;
	FHitResult Hit;
	const FVector From = Pos + Normal.GetSafeNormal() * 3.f;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(LFDebrisFloor), false);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, From, From - FVector(0.f, 0.f, 800.f), FCollisionObjectQueryParams(ECC_WorldStatic), Q))
	{
		FloorZ = Hit.ImpactPoint.Z;
	}
	A->GetSim().Emit(Pos, Normal, Dir, Surface, EnergyJ, FloorZ, bInkFace);
	A->UpdateInstances();   // on screen in the impact's own frame
}

void ULFImpactDebrisSubsystem::EmitMuzzleSparks(const FVector& Muzzle, const FVector& Bore)
{
	ALFImpactDebrisActor* A = GetActor();
	if (!A)
	{
		return;
	}
	FLFDebrisBurst S;
	S.Look = ELFDebrisLook::Spark; S.Count = FMath::RandRange(-2, 6); S.SizeMin = 0.03f; S.SizeMax = 0.07f;
	S.SpeedMin = 400.f; S.SpeedMax = 1900.f; S.ConeDeg = 24.f; S.ReflectWeight = 0.f; S.Drag = 9.f; S.Bounce = 0.2f;
	S.Life = 0.04f; S.SpinMax = 0.f;
	A->GetSim().EmitBurst(S, Muzzle + Bore * 3.0, Bore, Bore, 1.f, Muzzle.Z - 300.f);
	A->UpdateInstances();
}

UDecalComponent* ULFImpactDebrisSubsystem::AddMark(ELFImpactMark Mark, const FVector& Pos, const FVector& Normal, float WidthCm,
	FRandomStream& Rand, AActor* Outer)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return nullptr;
	}
	if (!bMarkLoaded)
	{
		bMarkLoaded = true;
		if (FPackageName::DoesPackageExist(TEXT("/Game/LiveFeed/Range/M_ImpactMark")))
		{
			MarkMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LiveFeed/Range/M_ImpactMark.M_ImpactMark"));
		}
	}
	AActor* Owner = Outer ? Outer : GetActor();
	if (!MarkMaterial || !Owner)
	{
		return nullptr;
	}
	const FVector N = Normal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	const bool bWall = FMath::Abs(N.Z) < 0.7f;
	// Upright on a wall (the picture's top is the decal's +Z), then turned at random. Dust only ever runs down; wood splinters
	// along its grain, which on doors, posts and headboards is upright or level, hardly ever between.
	FRotator Rot = FRotationMatrix::MakeFromXZ(-N, bWall ? FVector::UpVector : FVector::ForwardVector).Rotator();
	float Roll = Rand.FRandRange(0.f, 360.f);
	if (Mark == ELFImpactMark::Dust)
	{
		Roll = Rand.FRandRange(-4.f, 4.f);
	}
	else if (Mark == ELFImpactMark::Wood)
	{
		Roll = Rand.FRandRange(-7.f, 7.f) + (Rand.FRand() < 0.6f ? 90.f : 0.f);
	}
	Rot = (Rot.Quaternion() * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Roll))).Rotator();
	UDecalComponent* D = NewObject<UDecalComponent>(Owner);
	D->SetDecalMaterial(MarkMaterial);
	const float Half = WidthCm * 0.5f;
	// Thin sheet has two faces a few millimetres apart: a mark reaches only a little way in, or the torn exit shows on the front.
	D->DecalSize = FVector(0.7f, Half * Rand.FRandRange(0.85f, 1.15f), Half * (Mark == ELFImpactMark::Dust ? 2.3f : Rand.FRandRange(0.85f, 1.15f)));
	D->SortOrder = -1;   // under the hole itself (M_ImpactDecal)
	D->SetFadeScreenSize(0.0005f);
	D->SetUsingAbsoluteLocation(true);
	D->SetUsingAbsoluteRotation(true);
	D->SetUsingAbsoluteScale(true);
	D->SetWorldLocationAndRotation(Pos + N * 0.3f, Rot);
	D->RegisterComponent();
	if (UMaterialInstanceDynamic* M = D->CreateDynamicMaterialInstance())
	{
		M->SetScalarParameterValue(TEXT("CellU"), float(Rand.RandRange(0, 3)));
		M->SetScalarParameterValue(TEXT("CellV"), float(Mark));
		if (Mark == ELFImpactMark::Steel || Mark == ELFImpactMark::SheetMetal)
		{
			M->SetScalarParameterValue(TEXT("Rough"), 0.6f);
			M->SetScalarParameterValue(TEXT("Metal"), Mark == ELFImpactMark::Steel ? 0.6f : 0.f);
		}
	}
	if (Outer)
	{
		Outer->AddInstanceComponent(D);
	}
	else
	{
		Marks.Add(D);
		while (Marks.Num() > MaxMarks)
		{
			if (UDecalComponent* Old = Marks[0].Get())
			{
				Old->DestroyComponent();
			}
			Marks.RemoveAt(0);
		}
	}
	return D;
}

bool ULFImpactDebrisSubsystem::IsUnderFace(const FVector& Pos, const FVector& Normal)
{
	// The layers behind a face (the board behind the rubber) do not show on it: a decal reaches a little way both ways, so their
	// marks piled up on the face as one splintered wound (S3-10). Only the first layer a bullet meets leaves a mark there.
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bSame = Now - LastFaceTime < 0.02 && FVector::DotProduct(LastFaceNormal, Normal) > 0.5
		&& FVector::DistSquared(LastFacePos, Pos) < FMath::Square(4.5);
	if (!bSame)
	{
		LastFaceTime = Now;
		LastFacePos = Pos;
		LastFaceNormal = Normal;
	}
	return bSame;
}

void ULFImpactDebrisSubsystem::MarkImpact(const FVector& Pos, const FVector& Normal, const FVector& Dir, ELFImpactSurface Surface)
{
	const FVector N = Normal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	// On the way in the bullet meets the face's normal head on; on the way out it goes along with it.
	const bool bExit = FVector::DotProduct(Dir, N) > 0.0;
	FRandomStream& R = MarkRandom;
	FLinearColor Dust(0.f, 0.f, 0.f);
	float DustOpacity = 0.f, Width = 0.f;
	switch (Surface)
	{
	case ELFImpactSurface::Drywall:
		Width = bExit ? R.FRandRange(11.f, 15.f) : R.FRandRange(7.f, 9.5f);
		AddMark(bExit ? ELFImpactMark::DrywallExit : ELFImpactMark::DrywallEntry, Pos, N, Width, R);
		Dust = FLinearColor(0.60f, 0.59f, 0.56f); DustOpacity = 0.55f;
		break;
	case ELFImpactSurface::Dust:
	case ELFImpactSurface::Concrete:
		Width = R.FRandRange(6.f, 12.f);
		AddMark(ELFImpactMark::Concrete, Pos, N, Width, R);
		Dust = FLinearColor(0.36f, 0.35f, 0.33f); DustOpacity = 0.45f;
		break;
	case ELFImpactSurface::Wood:
		Width = bExit ? R.FRandRange(9.f, 13.f) : R.FRandRange(6.f, 9.f);
		AddMark(ELFImpactMark::Wood, Pos, N, Width, R);
		break;
	case ELFImpactSurface::SheetMetal:
		AddMark(ELFImpactMark::SheetMetal, Pos, N, R.FRandRange(4.6f, 5.8f), R);
		break;
	case ELFImpactSurface::Rubber:
		AddMark(ELFImpactMark::Rubber, Pos, N, R.FRandRange(1.6f, 2.3f), R);
		break;
	case ELFImpactSurface::Water:
		AddMark(ELFImpactMark::Concrete, Pos, N, R.FRandRange(9.f, 14.f), R);   // the pale crater in the wet asphalt (S3-12)
		break;
	case ELFImpactSurface::Steel:
		AddMark(ELFImpactMark::Steel, Pos, N, R.FRandRange(5.f, 9.f), R);
		break;
	default:
		break;   // paper tears its own holes, glass is drawn by the hole decal, people by the hit reaction
	}
	if (DustOpacity > 0.f && FMath::Abs(N.Z) < 0.4f)
	{
		const float W = Width * R.FRandRange(0.7f, 1.1f);
		// The run starts at the hole: the picture's top tenth.
		UDecalComponent* D = AddMark(ELFImpactMark::Dust, Pos - FVector(0.f, 0.f, W * 0.95f), N, W, R);
		if (UMaterialInstanceDynamic* M = D ? Cast<UMaterialInstanceDynamic>(D->GetDecalMaterial()) : nullptr)
		{
			M->SetVectorParameterValue(TEXT("Tint"), Dust);
			M->SetScalarParameterValue(TEXT("Opacity"), DustOpacity * R.FRandRange(0.6f, 1.f));
		}
	}
}

void ULFImpactDebrisSubsystem::Clear()
{
	for (const TWeakObjectPtr<UDecalComponent>& M : Marks)
	{
		if (UDecalComponent* D = M.Get())
		{
			D->DestroyComponent();
		}
	}
	Marks.Reset();
	if (Actor)
	{
		Actor->GetSim().Clear();
		Actor->UpdateInstances();
	}
}

const FLFDebrisSim* ULFImpactDebrisSubsystem::GetSim() const
{
	return Actor ? &Actor->GetSim() : nullptr;
}
