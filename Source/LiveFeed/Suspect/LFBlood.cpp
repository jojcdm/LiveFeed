#include "Suspect/LFBlood.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

static TAutoConsoleVariable<float> CVarBlood(TEXT("lf.Blood"), 1.f, TEXT("How much blood a hit throws (0 = none, 1 = as designed)."));

namespace LFBlood
{
	const TCHAR* Dir = TEXT("/Game/LiveFeed/Blood/");
	constexpr int32 MaxSpots = 2600;
	constexpr int32 MaxSplashes = 14;
	constexpr int32 MaxSmears = 40;
	constexpr int32 MaxPools = 14;

	UMaterialInterface* Material(const TCHAR* Name)
	{
		const FString Path = FString(Dir) + Name;
		return FPackageName::DoesPackageExist(Path) ? LoadObject<UMaterialInterface>(nullptr, *(Path + TEXT(".") + Name)) : nullptr;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// The simulation

void FLFBloodSim::Ropes(const FVector& Pos, const FVector& Dir, int32 Count, float SpeedMin, float SpeedMax, float ConeDeg, float Thick)
{
	const FVector D = Dir.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	for (int32 c = 0; c < Count; ++c)
	{
		const FVector V = Rng.VRandCone(D, FMath::DegreesToRadians(ConeDeg));
		// Few fast ones, many slower: the fast ones carry furthest.
		const float Speed = FMath::Lerp(SpeedMin, SpeedMax, FMath::Pow(Rng.FRand(), 1.6f));
		const int32 N = Rng.RandRange(7, 15);
		const float Tail = Rng.FRandRange(0.30f, 0.62f);   // the tail leaves at this share of the front's speed
		// Its line is straight or bent one way, once: every point is on its own smooth arc, so nothing can curl.
		const FVector Side = FVector::CrossProduct(V, Rng.VRand()).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
		const float Bow = Speed * Rng.FRandRange(0.f, 0.16f);
		const float Fat = Thick * FMath::Lerp(0.55f, 1.7f, FMath::Square(Rng.FRand())), Holds = Rng.FRandRange(0.17f, 0.31f);
		for (int32 i = 0; i < N; ++i)
		{
			const float A = float(i) / float(N - 1);   // 0 = the front
			FBead B;
			B.Vel = V * (Speed * FMath::Lerp(1.f, Tail, FMath::Pow(A, 0.85f))) + Side * (Bow * A * A);
			B.Pos = Pos + V * (0.45f * (N - 1 - i));   // it comes out as a jet: the front is already on its way
			B.Last = B.Pos;
			// A fat head, a thin tail, and lumps between: that is where it will part.
			B.Radius = FMath::Min(Fat * FMath::Lerp(1.15f, 0.42f, FMath::Sqrt(A)) * Rng.FRandRange(0.6f, 1.35f), 0.40f);   // a bigger head reads as a match, not as a strand
			B.bLinked = i > 0;
			if (i < N - 1)
			{
				const float T = B.Radius * Rng.FRandRange(0.6f, 0.9f);
				B.Thread = UE_PI * T * T * 1.1f;         // as thick as that when 1.1 cm long
				B.Snap = Rng.FRandRange(9.f, 24.f);
				B.Until = Holds * Rng.FRandRange(0.6f, 1.15f);
			}
			Beads.Add(B);
		}
	}
	if (Beads.Num() > MaxBeads)
	{
		Beads.RemoveAt(0, Beads.Num() - MaxBeads, EAllowShrinking::No);
		Beads[0].bLinked = false;
	}
}

void FLFBloodSim::Lobes(const FVector& Pos, const FVector& Dir, int32 HowMany, int32 Count, float SpeedMin, float SpeedMax, float LeanMin, float LeanMax, float Thick)
{
	const FVector D = Dir.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector Any = FVector::CrossProduct(D, FMath::Abs(D.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector).GetSafeNormal();
	float Round = Rng.FRandRange(0.f, 360.f);
	for (int32 i = 0; i < HowMany; ++i)
	{
		// Each goes off on another side, none opposite another: 70 to 150 degrees on.
		Round += Rng.FRandRange(70.f, 150.f);
		const FVector Off = Any.RotateAngleAxis(Round, D);
		const FVector Way = D.RotateAngleAxis(Rng.FRandRange(LeanMin, LeanMax), FVector::CrossProduct(D, Off));
		const int32 N = i + 1 < HowMany ? FMath::Max(FMath::RoundToInt(float(Count) / HowMany * Rng.FRandRange(0.5f, 1.5f)), 1) : FMath::Max(Count / HowMany, 1);
		const float Pace = Rng.FRandRange(0.65f, 1.f);
		Ropes(Pos, Way, N, SpeedMin * Pace, SpeedMax * Pace, Rng.FRandRange(6.f, 13.f), Thick);
	}
}

void FLFBloodSim::Spray(const FVector& Pos, const FVector& Dir, int32 Count, float Speed, float ConeDeg)
{
	const int32 First = Beads.Num();
	Drops(Pos, Dir, Count, Speed * 0.15f, Speed, ConeDeg, 0.018f, 0.06f);
	for (int32 i = FMath::Max(First, Beads.Num() - Count); i < Beads.Num(); ++i)
	{
		Beads[i].Life = Rng.FRandRange(0.10f, 0.32f);
	}
}

void FLFBloodSim::Drops(const FVector& Pos, const FVector& Dir, int32 Count, float SpeedMin, float SpeedMax, float ConeDeg, float RadiusMin, float RadiusMax)
{
	const FVector D = Dir.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	for (int32 c = 0; c < Count; ++c)
	{
		FBead B;
		B.Pos = B.Last = Pos + Rng.VRand() * 0.6f;
		B.Vel = Rng.VRandCone(D, FMath::DegreesToRadians(ConeDeg)) * FMath::Lerp(SpeedMin, SpeedMax, FMath::Pow(Rng.FRand(), 1.8f));
		B.Radius = FMath::Lerp(RadiusMin, RadiusMax, FMath::Square(Rng.FRand()));
		Beads.Add(B);
	}
	if (Beads.Num() > MaxBeads)
	{
		Beads.RemoveAt(0, Beads.Num() - MaxBeads, EAllowShrinking::No);
		Beads[0].bLinked = false;
	}
}

void FLFBloodSim::Mist(const FVector& Pos, const FVector& Dir, int32 Count, float Speed, float Size, float Dense)
{
	for (int32 i = 0; i < Count; ++i)
	{
		FPuff P;
		P.Vel = Rng.VRandCone(Dir.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector), 0.5f) * (Speed * Rng.FRandRange(0.1f, 1.f));
		P.Pos = Pos + P.Vel * 0.006f + Rng.VRand() * 0.8f;
		P.Life = Rng.FRandRange(0.10f, 0.34f);
		P.Size = Size * Rng.FRandRange(0.45f, 1.1f);
		P.Grow = Size * Rng.FRandRange(5.f, 10.f);
		P.Dense = Dense * Rng.FRandRange(0.4f, 1.f);
		P.Turn = Rng.FRandRange(0.f, UE_TWO_PI);
		Puffs.Add(P);
	}
}

float FLFBloodSim::ThreadRadius(int32 I) const
{
	if (!Beads.IsValidIndex(I + 1) || Beads[I].Thread <= 0.f)
	{
		return 0.f;
	}
	const float L = FMath::Max(float(FVector::Dist(Beads[I].Pos, Beads[I + 1].Pos)), 0.5f);
	return FMath::Min(FMath::Sqrt(Beads[I].Thread / (UE_PI * L)), FMath::Max(Beads[I].Radius, Beads[I + 1].Radius));
}

int32 FLFBloodSim::NumThreads() const
{
	int32 N = 0;
	for (const FBead& B : Beads)
	{
		N += B.Thread > 0.f ? 1 : 0;
	}
	return N;
}

void FLFBloodSim::Step(float Dt, FLFBloodTrace Trace, TArray<FMark>& OutMarks)
{
	if (Dt <= 0.f)
	{
		return;
	}
	for (int32 i = 0; i < Puffs.Num(); ++i)
	{
		FPuff& P = Puffs[i];
		P.Age += Dt;
		P.Vel *= FMath::Exp(-13.f * Dt);   // fine droplets stop in the air almost at once
		P.Vel.Z -= 60.f * Dt;
		P.Pos += P.Vel * Dt;
	}
	Puffs.RemoveAll([](const FPuff& P) { return P.Age >= P.Life; });

	// Threads pull, stretch and snap.
	for (int32 i = 0; i + 1 < Beads.Num(); ++i)
	{
		FBead& A = Beads[i];
		FBead& B = Beads[i + 1];
		if (A.Thread <= 0.f)
		{
			continue;
		}
		const FVector D = B.Pos - A.Pos;
		const float L = float(D.Size());
		if (L > A.Snap || A.Age > A.Until || ThreadRadius(i) < 0.016f)
		{
			// Surface tension gathers what was in the thread: some on each bead, and a small drop left between them.
			const float Third = A.Thread / 3.f;
			for (FBead* X : { &A, &B })
			{
				X->Radius = FMath::Pow(FMath::Cube(X->Radius) + Third * 3.f / (4.f * UE_PI), 1.f / 3.f);
			}
			A.Thread = 0.f;
			B.bLinked = false;
			// The tear throws them apart, and many a small one is swallowed by the drop before it: what lands is scattered, not a dotted line.
			A.Vel += Rng.VRand() * Rng.FRandRange(10.f, 75.f);
			if (B.Radius < A.Radius && Rng.FRand() < 0.55f)
			{
				A.Radius = FMath::Pow(FMath::Cube(A.Radius) + FMath::Cube(B.Radius), 1.f / 3.f);
				B.Life = 0.f;
			}
			continue;
		}
	}
	int32 W = 0;
	bool bLastKept = true;
	for (int32 i = 0; i < Beads.Num(); ++i)
	{
		FBead B = Beads[i];
		if (!bLastKept)
		{
			B.bLinked = false;
		}
		B.Age += Dt;
		B.Last = B.Pos;
		// Air drag: a 4 mm drop falls at about 8 m/s at most, a fine one far slower.
		const float Terminal = FMath::Clamp(1900.f * FMath::Sqrt(FMath::Max(B.Radius, 0.01f)), 150.f, 900.f);
		const float Speed = float(B.Vel.Size());
		B.Vel.Z -= 980.f * Dt;
		// Beads strung on a rope fly in each other's slipstream.
		const bool bStrung = B.Thread > 0.f || B.bLinked;
		B.Vel /= 1.f + 980.f * Speed / FMath::Square(Terminal) * (bStrung ? 0.4f : 1.f) * Dt;
		B.Pos += B.Vel * Dt;
		FLFBloodContact C;
		bool bKeep = B.Age < B.Life;
		if (bKeep && B.Life > 1.f && Trace(B.Last, B.Pos, C))
		{
			bKeep = false;
			// The spot: wider than the drop, longer the flatter it came in, the long way along its path.
			const FVector N = C.Normal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
			const float V = FMath::Max(float(B.Vel.Size()), 1.f);
			const float Sin = FMath::Clamp(FMath::Abs(float(B.Vel | N)) / V, 0.28f, 1.f);
			FMark M;
			M.Pos = C.Point;
			M.Normal = N;
			M.Along = (B.Vel - N * (B.Vel | N)).GetSafeNormal(UE_SMALL_NUMBER, FVector::CrossProduct(N, FMath::Abs(N.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector).GetSafeNormal());
			M.Wide = FMath::Clamp(B.Radius * FMath::Lerp(1.7f, 2.9f, FMath::Clamp(V / 700.f, 0.f, 1.f)), 0.10f, 1.7f);
			M.Long = FMath::Min(M.Wide / Sin, M.Wide * 3.6f);
			// A rope still whole when it lands is laid down along itself: a streak, not a round spot.
			if (B.Thread > 0.f && i + 1 < Beads.Num())
			{
				const FVector Lie = FVector::VectorPlaneProject(Beads[i + 1].Pos - B.Pos, N);
				// Some links stay whole on the floor, the others draw back into drops; all alike would look stitched.
				const float Streak = FMath::Min3(float(Lie.Size()) * 0.55f, M.Wide * (Rng.FRand() < 0.25f ? 6.f : 1.6f), 4.5f);
				if (Streak > M.Long)
				{
					M.Long = Streak;
					M.Along = Lie.GetSafeNormal(UE_SMALL_NUMBER, M.Along);
				}
			}
			OutMarks.Add(M);
			// A fat drop breaks up as it lands: small ones round it, most of them further on along its path.
			if (M.Wide > 0.42f && V > 200.f)
			{
				const FVector Across = FVector::CrossProduct(N, M.Along);
				for (int32 k = Rng.RandRange(1, 5); k > 0; --k)
				{
					FMark F;
					F.Normal = N;
					const float Round = Rng.FRandRange(-1.9f, 1.9f), Out = M.Wide * Rng.FRandRange(1.5f, 4.2f);
					F.Along = (M.Along * FMath::Cos(Round) + Across * FMath::Sin(Round)).GetSafeNormal();
					F.Pos = M.Pos + F.Along * Out + M.Along * (M.Long - M.Wide);
					F.Wide = FMath::Max(M.Wide * Rng.FRandRange(0.08f, 0.3f), 0.06f);   // finer than half a millimetre nobody can see
					F.Long = F.Wide * Rng.FRandRange(1.f, 2.4f);
					OutMarks.Add(F);
				}
			}
		}
		if (bKeep)
		{
			Beads[W++] = B;
		}
		else if (W > 0 && B.bLinked)
		{
			Beads[W - 1].Thread = 0.f;
		}
		bLastKept = bKeep;
	}
	Beads.SetNum(W, EAllowShrinking::No);
	if (W > 0)
	{
		Beads[W - 1].Thread = 0.f;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Drawing

ALFBloodActor::ALFBloodActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	SetCanBeDamaged(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cyl(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Ball(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Flat(TEXT("/Engine/BasicShapes/Plane.Plane"));
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	auto Make = [this](const TCHAR* Name, UStaticMesh* Mesh)
	{
		UInstancedStaticMeshComponent* G = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		G->SetupAttachment(GetRootComponent());
		G->SetStaticMesh(Mesh);
		G->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		G->SetCastShadow(false);
		G->SetMobility(EComponentMobility::Movable);
		G->SetVisibleInRayTracing(false);
		G->bAffectDistanceFieldLighting = false;
		G->bReceivesDecals = false;
		G->SetAbsolute(true, true, true);
		return G;
	};
	Threads = Make(TEXT("Threads"), Cyl.Object);
	Threads->SetHasPerInstancePrevTransforms(true);
	Drops = Make(TEXT("Drops"), Ball.Object);
	Drops->SetHasPerInstancePrevTransforms(true);
	Spots = Make(TEXT("Spots"), Cyl.Object);
	Haze = Make(TEXT("Haze"), Flat.Object);
	Haze->SetNumCustomDataFloats(2);
}

UDecalComponent* ALFBloodActor::Decal(const TCHAR* Material, const FVector& At, const FVector& Normal, const FVector& Up, const FVector& Size)
{
	UMaterialInterface* M = LFBlood::Material(Material);
	if (!M)
	{
		return nullptr;
	}
	UDecalComponent* D = NewObject<UDecalComponent>(this);
	D->SetDecalMaterial(M);
	D->DecalSize = Size;
	D->SetFadeScreenSize(0.0005f);
	D->SortOrder = 2;
	D->SetUsingAbsoluteLocation(true);
	D->SetUsingAbsoluteRotation(true);
	D->SetUsingAbsoluteScale(true);
	D->SetWorldLocationAndRotation(At, FRotationMatrix::MakeFromXZ(-Normal, Up).Rotator());
	D->RegisterComponent();
	if (UMaterialInstanceDynamic* Mid = D->CreateDynamicMaterialInstance())
	{
		Mid->SetScalarParameterValue(TEXT("Seed"), FMath::FRandRange(0.f, 40.f));
	}
	return D;
}

void ALFBloodActor::Land(const TArray<FLFBloodSim::FMark>& Marks)
{
	for (const FLFBloodSim::FMark& M : Marks)
	{
		if (Landed.Num() < LFBlood::MaxSpots)
		{
			Landed.Add(M);
			LandedNext = Landed.Num() % LFBlood::MaxSpots;
		}
		else
		{
			Landed[LandedNext] = M;
			LandedNext = (LandedNext + 1) % LFBlood::MaxSpots;
		}
		++LandedTotal;
	}
	if (Marks.Num() == 0)
	{
		return;
	}
	TArray<FTransform> X;
	X.Reserve(Landed.Num());
	for (const FLFBloodSim::FMark& M : Landed)
	{
		// A flat disc, long way along the drop's path; 0.5 mm of it stands out of the surface.
		X.Add(FTransform(FRotationMatrix::MakeFromXZ(M.Along, M.Normal).ToQuat(), M.Pos, FVector(M.Long / 50.f, M.Wide / 50.f, 0.001f)));
	}
	if (Spots->GetInstanceCount() == X.Num())
	{
		Spots->BatchUpdateInstancesTransforms(0, X, true, true, true);
	}
	else
	{
		Spots->ClearInstances();
		Spots->AddInstances(X, false, true);
	}
	Spots->UpdateBounds();
}

void ALFBloodActor::BeginPlay()
{
	Super::BeginPlay();
	// Set before the first hit, so that the shaders are ready for it (the first burst came out grey).
	{
		if (UMaterialInterface* M = LFBlood::Material(TEXT("M_Blood")))
		{
			Threads->SetMaterial(0, M);
			Drops->SetMaterial(0, M);
		}
		if (UMaterialInterface* M = LFBlood::Material(TEXT("M_BloodSpot")))
		{
			Spots->SetMaterial(0, M);
		}
		if (UMaterialInterface* M = LFBlood::Material(TEXT("M_BloodMist")))
		{
			Haze->SetMaterial(0, M);
		}
	}
}

void ALFBloodActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Sim.GetBeads().Num() > 0 || Sim.GetPuffs().Num() > 0)
	{
		TArray<FLFBloodSim::FMark> Marks;
		const FCollisionObjectQueryParams Solid(FCollisionObjectQueryParams::InitType::AllStaticObjects);
		const FCollisionQueryParams Q(SCENE_QUERY_STAT(LFBlood), false, this);
		UWorld* World = GetWorld();
		Sim.Step(DeltaSeconds, [&](const FVector& A, const FVector& B, FLFBloodContact& Out)
		{
			FHitResult H;
			if (!World->LineTraceSingleByObjectType(H, A, B, Solid, Q) || H.bStartPenetrating)
			{
				return false;
			}
			Out.Point = H.ImpactPoint;
			Out.Normal = H.ImpactNormal;
			return true;
		}, Marks);
		Land(Marks);
	}
	for (int32 i = 0; i < Growing.Num(); ++i)
	{
		FGrowing& G = Growing[i];
		G.Age += DeltaSeconds;
		UMaterialInstanceDynamic* M = G.Mid.Get();
		UDecalComponent* D = G.Decal.Get();
		if (!M || !D)
		{
			continue;
		}
		const float T = G.Age - G.Delay;
		if (G.Delay > 0.f)
		{
			D->SetVisibility(T >= 0.f);
		}
		if (T >= 0.f && T < G.Slow * 8.f)
		{
			// Blood spreads fast at first and ever slower: it is a fixed amount getting thinner.
			const float A = FMath::Sqrt(1.f - FMath::Exp(-T / G.Slow));
			M->SetScalarParameterValue(TEXT("Grow"), G.bPool ? 1.5f + G.Most * A : G.Most * A);
			M->SetScalarParameterValue(TEXT("Dry"), FMath::Clamp(T / 240.f, 0.f, 1.f));
		}
	}
	Draw();
}

void ALFBloodActor::Draw()
{
	const TArray<FLFBloodSim::FBead>& B = Sim.GetBeads();
	const TArray<FLFBloodSim::FPuff>& P = Sim.GetPuffs();
	if (B.Num() == 0 && P.Num() == 0 && Threads->GetInstanceCount() == 1 && Drops->GetInstanceCount() == 1 && Haze->GetInstanceCount() == 1)
	{
		return;
	}
	FVector Cam = FVector::ZeroVector;
	float Pixel = 0.f;   // cm per cm of distance
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController(); PC && PC->PlayerCameraManager)
	{
		Cam = PC->PlayerCameraManager->GetCameraLocation();
		Pixel = 2.f * FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(PC->PlayerCameraManager->GetFOVAngle(), 10.f, 160.f) * 0.5f)) / 1920.f;
	}
	const FVector Up = FVector::UpVector;
	TArray<FTransform> T, D, H;
	TArray<float> Data;
	T.Reserve(B.Num());
	D.Reserve(B.Num());
	for (int32 i = 0; i < B.Num(); ++i)
	{
		// Never thinner on screen than half a pixel or so: a camera's sharpening shows a wet thread before it is a pixel wide.
		const float Px = Pixel * float(FVector::Dist(B[i].Pos, Cam));
		const bool bNext = B[i].Thread > 0.f && i + 1 < B.Num(), bPrev = B[i].bLinked && i > 0;
		const bool bFine = B[i].Life < 1.f;
		const float Fade = bFine ? 1.f - 0.7f * B[i].Age / B[i].Life : 1.f;
		const float R = FMath::Max(B[i].Radius * Fade, FMath::Min(Px * (bFine ? 0.32f * Fade : 0.42f), 0.4f));
		const float Speed = float(B[i].Vel.Size());
		// A lump on a strand is drawn out along it towards its neighbours, so the strand swells and thins; a free drop is round.
		const FVector A0 = bPrev ? FVector(B[i - 1].Pos) : FVector(B[i].Pos), A1 = bNext ? FVector(B[i + 1].Pos) : FVector(B[i].Pos);
		const FVector Line = A0 - A1;
		const float Gap = float(Line.Size());
		const bool bRope = (bNext || bPrev) && Gap > 0.1f;
		const FVector V = bRope ? Line / Gap : Speed > 1.f ? B[i].Vel / Speed : -Up;
		float Long = R * (1.f + FMath::Min(Speed / 900.f, 0.9f));
		if (bRope)
		{
			const float Reach = Gap * (bNext && bPrev ? 0.42f : 0.62f);
			const float Ease = 1.f - FMath::Clamp(B[i].Age / FMath::Max(bNext ? B[i].Until : B[i - 1].Until, 0.02f), 0.f, 1.f);
			Long = FMath::Max(Long, FMath::Min(Reach * (0.55f + 0.6f * Ease), R * 9.f));
		}
		D.Add(FTransform(FRotationMatrix::MakeFromZ(V).ToQuat(), B[i].Pos, FVector(R, R, Long) / 50.f));
		if (bNext)
		{
			const FVector L = B[i + 1].Pos - B[i].Pos;
			const float Len = float(L.Size());
			if (Len > 0.1f)
			{
				// The neck between two lumps: it thins in the middle and is gone when it pinches off.
				const float Ease = FMath::Sqrt(FMath::Clamp(1.f - B[i].Age / FMath::Max(B[i].Until, 0.02f), 0.f, 1.f));
				const float W = FMath::Max(Sim.ThreadRadius(i) * Ease, Px * 0.26f);
				const FVector P0 = bPrev ? FVector(B[i - 1].Pos) : FVector(B[i].Pos) - L;
				const FVector P3 = B[i + 1].Thread > 0.f && i + 2 < B.Num() ? FVector(B[i + 2].Pos) : FVector(B[i + 1].Pos) + L;
				const FVector TanA = ((FVector(B[i + 1].Pos) - P0) * 0.5).GetClampedToMaxSize(Len), TanB = ((P3 - FVector(B[i].Pos)) * 0.5).GetClampedToMaxSize(Len);
				const int32 Parts = Len > Px * 5.f ? 4 : 2;
				const float End0 = FMath::Min(R * 0.85f, W * 2.6f), End1 = FMath::Min(FMath::Max(B[i + 1].Radius, W) * 0.85f, W * 2.6f);
				FVector Last = B[i].Pos;
				for (int32 k = 1; k <= Parts; ++k)
				{
					const FVector Next = FMath::CubicInterp(FVector(B[i].Pos), TanA, FVector(B[i + 1].Pos), TanB, double(k) / Parts);
					const FVector S = Next - Last;
					const float SLen = FMath::Max(float(S.Size()), 0.01f);
					const float U = (k - 0.5f) / Parts;
					const float Wk = FMath::Max(W, U < 0.5f ? FMath::Lerp(End0, W, FMath::Sqrt(U * 2.f)) : FMath::Lerp(W, End1, FMath::Square(U * 2.f - 1.f)));
					T.Add(FTransform(FRotationMatrix::MakeFromZ(S / SLen).ToQuat(), (Last + Next) * 0.5, FVector(Wk / 50.f, Wk / 50.f, (SLen + Wk * 0.6f) / 100.f)));
					Last = Next;
				}
			}
		}
	}
	for (const FLFBloodSim::FPuff& X : P)
	{
		const float A = X.Age / X.Life;
		const float S = X.Size + X.Grow * X.Age;
		const FVector To = (Cam - X.Pos).GetSafeNormal(UE_SMALL_NUMBER, Up);
		// Drawn out along the way it flies: fine droplets leave streaks, not a ball of smoke.
		const float Fast = float(X.Vel.Size());
		FVector Way = Fast > 20.f ? FVector::VectorPlaneProject(X.Vel / Fast, To) : FVector::ZeroVector;
		const float Seen = float(Way.Size());
		const FQuat Face = Seen > 0.1f ? FRotationMatrix::MakeFromZX(To, Way).ToQuat() : FRotationMatrix::MakeFromZ(To).ToQuat() * FQuat(Up, X.Turn);
		H.Add(FTransform(Face, X.Pos, FVector(S * (1.f + Seen * FMath::Min(Fast / 350.f, 1.6f)), S, S) / 100.f));
		Data.Add(X.Dense * FMath::Square(1.f - A));
		Data.Add(X.Turn);
	}
	// One speck too small to see always stays: with nothing to draw the engine would only start on the shaders at the first hit,
	// and show grey for some frames.
	const FTransform Speck(FQuat::Identity, GetActorLocation(), FVector(0.0001f));
	T.Add(Speck);
	D.Add(Speck);
	H.Add(Speck);
	Data.Add(0.f);
	Data.Add(0.f);
	auto Put = [](UInstancedStaticMeshComponent* G, const TArray<FTransform>& X, TArray<FTransform>* Prev)
	{
		const bool bSame = G->GetInstanceCount() == X.Num();
		if (!bSame)
		{
			G->ClearInstances();
			if (X.Num() > 0)
			{
				G->AddInstances(X, false, true);
			}
		}
		if (X.Num() > 0)
		{
			// The list shifts when a bead lands, so last frame's place is only good while the count stands still.
			if (Prev)
			{
				G->BatchUpdateInstancesTransforms(0, X, bSame && Prev->Num() == X.Num() ? *Prev : X, true, false, false);
				*Prev = X;
			}
			else
			{
				G->BatchUpdateInstancesTransforms(0, X, true, false, false);
			}
			G->UpdateBounds();
		}
		G->MarkRenderStateDirty();
	};
	Put(Threads, T, &PrevThreads);
	Put(Drops, D, &PrevDrops);
	Put(Haze, H, nullptr);
	for (int32 i = 0; i < H.Num(); ++i)
	{
		Haze->SetCustomDataValue(i, 0, Data[i * 2], false);
		Haze->SetCustomDataValue(i, 1, Data[i * 2 + 1], i + 1 == H.Num());
	}
}

void ALFBloodActor::ClearAll()
{
	Sim.Clear();
	Landed.Reset();
	LandedNext = 0;
	Spots->ClearInstances();
	for (const FGrowing& G : Growing)
	{
		if (UDecalComponent* D = G.Decal.Get()) { D->DestroyComponent(); }
	}
	Growing.Reset();
	for (TArray<TWeakObjectPtr<UDecalComponent>>* L : { &Splashes, &Smears })
	{
		for (const TWeakObjectPtr<UDecalComponent>& W : *L)
		{
			if (UDecalComponent* D = W.Get()) { D->DestroyComponent(); }
		}
		L->Reset();
	}
	Draw();
}

// ---------------------------------------------------------------------------------------------------------------

bool ULFBloodSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

ALFBloodActor* ULFBloodSubsystem::GetActor(bool bMake)
{
	UWorld* World = GetWorld();
	if (!Actor && bMake && World && World->GetNetMode() != NM_DedicatedServer && CVarBlood.GetValueOnGameThread() > 0.f)
	{
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		Actor = World->SpawnActor<ALFBloodActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}
	return Actor;
}

void ULFBloodSubsystem::Burst(const FVector& Entry, const FVector& Exit, bool bExit, const FVector& Dir, float Strength, const AActor* Body)
{
	ALFBloodActor* A = GetActor();
	if (!A)
	{
		return;
	}
	const FVector D = Dir.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	const float S = Strength * CVarBlood.GetValueOnGameThread();
	auto N = [S](float Count) { return FMath::Max(FMath::RoundToInt(Count * S), 1); };
	// Back towards the shooter: a short fine cone, a few drops and one or two short strands that fall away to a side.
	const FVector Back = -D + FVector(0.f, 0.f, 0.12f);
	A->Sim.Mist(Entry - D * 2.f, Back, N(22), 900.f, 8.f, 0.95f);
	A->Sim.Spray(Entry - D, Back, N(120), 1100.f, 38.f);
	A->Sim.Lobes(Entry - D, Back, 4, N(27), 110.f, 500.f, 18.f, 60.f, 0.36f);
	A->Sim.Drops(Entry - D, Back, N(36), 70.f, 560.f, 50.f, 0.035f, 0.27f);
	if (!bExit)
	{
		return;
	}
	// Out of the far side, with the bullet.
	const FVector On = D + FVector(0.f, 0.f, 0.10f);
	A->Sim.Mist(Exit + D * 3.f, On, N(34), 1500.f, 11.f, 1.f);
	A->Sim.Spray(Exit + D, On, N(170), 1900.f, 32.f);
	A->Sim.Lobes(Exit + D, On, 5, N(48), 170.f, 800.f, 12.f, 36.f, 0.40f);
	A->Sim.Drops(Exit + D, On, N(90), 150.f, 1050.f, 34.f, 0.04f, 0.34f);
	// And on the wall behind him, if there is one near enough.
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(LFBloodWall), false, Body);
	if (GetWorld()->LineTraceSingleByObjectType(H, Exit, Exit + D * 260.f, FCollisionObjectQueryParams(FCollisionObjectQueryParams::InitType::AllStaticObjects), Q) && FMath::Abs(H.ImpactNormal.Z) < 0.6)
	{
		const float Far = H.Distance;
		const float Half = (15.f + Far * 0.13f) * FMath::Sqrt(FMath::Max(Strength, 0.2f));
		if (UDecalComponent* Dc = A->Decal(TEXT("M_BloodSplash"), H.ImpactPoint - FVector(0.f, 0.f, Half * 0.35f), H.ImpactNormal, FVector::UpVector, FVector(7.f, Half, Half)))
		{
			UMaterialInstanceDynamic* M = Cast<UMaterialInstanceDynamic>(Dc->GetDecalMaterial());
			if (M)
			{
				M->SetScalarParameterValue(TEXT("Thin"), FMath::Clamp(Far / 260.f, 0.f, 1.f));
			}
			ALFBloodActor::FGrowing G;
			G.Decal = Dc;
			G.Mid = M;
			G.Delay = Far / 700.f;
			G.Most = 1.f;
			G.Slow = 9.f;
			A->Growing.Add(G);
			Dc->SetVisibility(false);
			A->Splashes.Add(Dc);
			if (A->Splashes.Num() > LFBlood::MaxSplashes)
			{
				if (UDecalComponent* Old = A->Splashes[0].Get()) { Old->DestroyComponent(); }
				A->Splashes.RemoveAt(0);
			}
		}
	}
}

void ULFBloodSubsystem::Spurt(const FVector& Pos, const FVector& Dir, float Strength)
{
	if (ALFBloodActor* A = GetActor())
	{
		const FVector Up(0.f, 0.f, 0.25f);
		A->Sim.Ropes(Pos, Dir + Up, 1 + (Strength > 0.6f ? 1 : 0), 110.f * Strength + 30.f, 230.f * Strength + 40.f, 9.f, 0.15f);
		A->Sim.Drops(Pos, Dir + Up, FMath::RoundToInt(5.f * Strength), 60.f, 240.f * Strength + 60.f, 18.f, 0.05f, 0.17f);
	}
}

void ULFBloodSubsystem::Drip(const FVector& Pos, const FVector& Vel, float Radius)
{
	if (ALFBloodActor* A = GetActor())
	{
		A->Sim.Drops(Pos, Vel.IsNearlyZero() ? -FVector::UpVector : Vel, 1, float(Vel.Size()), float(Vel.Size()) + 6.f, 6.f, Radius * 0.7f, Radius);
	}
}

int32 ULFBloodSubsystem::StartPool(const FVector& At, float MostCm, float Slow, const AActor* Body)
{
	ALFBloodActor* A = GetActor();
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(LFBloodPool), false, Body);
	if (!A || !GetWorld()->LineTraceSingleByObjectType(H, At + FVector(0.f, 0.f, 12.f), At - FVector(0.f, 0.f, 60.f), FCollisionObjectQueryParams(FCollisionObjectQueryParams::InitType::AllStaticObjects), Q))
	{
		return -1;
	}
	int32 Pools = 0;
	for (const ALFBloodActor::FGrowing& G : A->Growing)
	{
		Pools += G.bPool && G.Decal.IsValid() ? 1 : 0;
	}
	if (Pools >= LFBlood::MaxPools)
	{
		return -1;
	}
	const float Box = FMath::Max(MostCm * 1.7f, 30.f);
	UDecalComponent* D = A->Decal(TEXT("M_BloodPool"), H.ImpactPoint, H.ImpactNormal, FVector::ForwardVector, FVector(5.f, Box, Box));
	if (!D)
	{
		return -1;
	}
	ALFBloodActor::FGrowing G;
	G.Decal = D;
	G.Mid = Cast<UMaterialInstanceDynamic>(D->GetDecalMaterial());
	G.Most = MostCm;
	G.Slow = Slow;
	G.bPool = true;
	if (G.Mid.IsValid())
	{
		G.Mid->SetScalarParameterValue(TEXT("Box"), Box);
		G.Mid->SetScalarParameterValue(TEXT("Grow"), 1.5f);
	}
	return A->Growing.Add(G);
}

void ULFBloodSubsystem::FeedPool(int32 Pool, float MostCm)
{
	ALFBloodActor* A = GetActor(false);
	if (A && A->Growing.IsValidIndex(Pool) && A->Growing[Pool].bPool)
	{
		A->Growing[Pool].Most = FMath::Max(A->Growing[Pool].Most, MostCm);
	}
}

void ULFBloodSubsystem::Smear(const FVector& From, const FVector& To, float WidthCm, const AActor* Body)
{
	ALFBloodActor* A = GetActor();
	const FVector Mid = (From + To) * 0.5;
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(LFBloodSmear), false, Body);
	if (!A || !GetWorld()->LineTraceSingleByObjectType(H, Mid + FVector(0.f, 0.f, 10.f), Mid - FVector(0.f, 0.f, 40.f), FCollisionObjectQueryParams(FCollisionObjectQueryParams::InitType::AllStaticObjects), Q))
	{
		return;
	}
	const FVector L = FVector::VectorPlaneProject(To - From, H.ImpactNormal);
	if (UDecalComponent* D = A->Decal(TEXT("M_BloodSmear"), H.ImpactPoint, H.ImpactNormal, L.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector), FVector(4.f, WidthCm, float(L.Size()) * 0.5f + WidthCm * 1.7f)))
	{
		A->Smears.Add(D);
		if (A->Smears.Num() > LFBlood::MaxSmears)
		{
			if (UDecalComponent* Old = A->Smears[0].Get()) { Old->DestroyComponent(); }
			A->Smears.RemoveAt(0);
		}
	}
}

UDecalComponent* ULFBloodSubsystem::SkinWound(USceneComponent* On, FName Bone, const FVector& Point, const FVector& Out, float SizeCm)
{
	ALFBloodActor* A = GetActor();
	UDecalComponent* D = A && On ? A->Decal(TEXT("M_BloodSkin"), Point - FVector(0.f, 0.f, SizeCm * 0.5f), Out, FVector::UpVector, FVector(5.f, SizeCm, SizeCm)) : nullptr;
	if (D)
	{
		D->SetUsingAbsoluteLocation(false);
		D->SetUsingAbsoluteRotation(false);
		D->AttachToComponent(On, FAttachmentTransformRules::KeepWorldTransform, Bone);
		ALFBloodActor::FGrowing G;
		G.Decal = D;
		G.Mid = Cast<UMaterialInstanceDynamic>(D->GetDecalMaterial());
		G.Most = 1.f;
		G.Slow = 7.f;
		A->Growing.Add(G);
	}
	return D;
}

void ULFBloodSubsystem::Clear()
{
	if (Actor)
	{
		Actor->ClearAll();
	}
}
