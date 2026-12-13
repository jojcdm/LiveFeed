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
	constexpr int32 MaxSpots = 1600;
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
		const int32 N = Rng.RandRange(5, 11);
		const float Tail = Rng.FRandRange(0.35f, 0.65f);   // the tail leaves at this share of the front's speed
		const FVector Side = FVector::CrossProduct(V, Rng.VRand()).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
		const FVector Side2 = FVector::CrossProduct(V, Side);
		const float Wave = Rng.FRandRange(0.f, UE_TWO_PI), Twist = Rng.FRandRange(0.6f, 1.6f), Sway = Speed * Rng.FRandRange(0.02f, 0.07f);
		for (int32 i = 0; i < N; ++i)
		{
			const float A = float(i) / float(N - 1);   // 0 = the front
			FBead B;
			B.Vel = V * (Speed * FMath::Lerp(1.f, Tail, A)) + Side * (FMath::Sin(Wave + i * Twist) * Sway) + Side2 * (FMath::Cos(Wave * 1.7f + i * Twist * 0.8f) * Sway * 0.7f);
			B.Pos = Pos + V * (0.8f * (N - 1 - i));   // it comes out as a jet: the front is already on its way
			B.Last = B.Pos;
			B.Radius = Thick * Rng.FRandRange(0.6f, 1.15f) * (i == 0 ? 1.5f : 1.f);
			B.bLinked = i > 0;
			if (i < N - 1)
			{
				const float T = Thick * Rng.FRandRange(0.55f, 0.95f);
				B.Thread = UE_PI * T * T * 3.f;         // as thick as that when 3 cm long
				B.Snap = Rng.FRandRange(5.f, 17.f);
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
		P.Pos = Pos + Rng.VRand() * 1.5f;
		P.Vel = Rng.VRandCone(Dir.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector), 0.45f) * (Speed * Rng.FRandRange(0.25f, 1.f));
		P.Life = Rng.FRandRange(0.22f, 0.55f);
		P.Size = Size * Rng.FRandRange(0.5f, 1.1f);
		P.Grow = Size * Rng.FRandRange(4.f, 8.f);
		P.Dense = Dense * Rng.FRandRange(0.5f, 1.f);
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
		P.Vel *= FMath::Exp(-7.f * Dt);   // fine droplets stop in the air almost at once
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
		if (L > A.Snap || ThreadRadius(i) < 0.028f)
		{
			// Surface tension gathers what was in the thread: some on each bead, and a small drop left between them.
			const float Third = A.Thread / 3.f;
			for (FBead* X : { &A, &B })
			{
				X->Radius = FMath::Pow(FMath::Cube(X->Radius) + Third * 3.f / (4.f * UE_PI), 1.f / 3.f);
			}
			A.Thread = 0.f;
			B.bLinked = false;
			continue;
		}
		if (L > 0.2f)
		{
			const FVector Pull = D / L * (FMath::Min(L, 8.f) * 26.f * Dt);
			A.Vel += Pull;
			B.Vel -= Pull;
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
		const float Terminal = FMath::Clamp(1900.f * FMath::Sqrt(FMath::Max(B.Radius, 0.01f)), 180.f, 900.f);
		const float Speed = float(B.Vel.Size());
		B.Vel.Z -= 980.f * Dt;
		// Beads strung on a rope fly in each other's slipstream.
		const bool bStrung = B.Thread > 0.f || B.bLinked;
		B.Vel /= 1.f + 980.f * Speed / FMath::Square(Terminal) * (bStrung ? 0.4f : 1.f) * Dt;
		B.Pos += B.Vel * Dt;
		FLFBloodContact C;
		bool bKeep = B.Age < 4.f;
		if (bKeep && Trace(B.Last, B.Pos, C))
		{
			bKeep = false;
			// The spot: wider than the drop, longer the flatter it came in, the long way along its path.
			const FVector N = C.Normal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
			const float V = FMath::Max(float(B.Vel.Size()), 1.f);
			const float Sin = FMath::Clamp(FMath::Abs(float(B.Vel | N)) / V, 0.16f, 1.f);
			FMark M;
			M.Pos = C.Point;
			M.Normal = N;
			M.Along = (B.Vel - N * (B.Vel | N)).GetSafeNormal(UE_SMALL_NUMBER, FVector::CrossProduct(N, FMath::Abs(N.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector).GetSafeNormal());
			M.Wide = FMath::Clamp(B.Radius * FMath::Lerp(1.7f, 2.9f, FMath::Clamp(V / 700.f, 0.f, 1.f)), 0.10f, 1.7f);
			M.Long = FMath::Min(M.Wide / Sin, M.Wide * 5.f);
			// A rope still whole when it lands is laid down along itself: a streak, not a round spot.
			if (B.Thread > 0.f && i + 1 < Beads.Num())
			{
				const FVector Lie = FVector::VectorPlaneProject(Beads[i + 1].Pos - B.Pos, N);
				// Some links stay whole on the floor, the others draw back into drops; all alike would look stitched.
				const float Streak = FMath::Min3(float(Lie.Size()) * 0.55f, M.Wide * (Rng.FRand() < 0.4f ? 9.f : 2.f), 6.f);
				if (Streak > M.Long)
				{
					M.Long = Streak;
					M.Along = Lie.GetSafeNormal(UE_SMALL_NUMBER, M.Along);
				}
			}
			OutMarks.Add(M);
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
		// Never thinner on screen than about a pixel: a camera's sharpening shows a wet thread long before it is a pixel wide.
		const float Px = Pixel * float(FVector::Dist(B[i].Pos, Cam));
		const bool bRope = B[i].bLinked || B[i].Thread > 0.f;
		const float R = FMath::Max(B[i].Radius, FMath::Min(Px * (bRope ? 0.75f : 0.6f), 0.55f));
		const float Speed = float(B[i].Vel.Size());
		const FVector V = Speed > 1.f ? B[i].Vel / Speed : -Up;
		const float Long = R * (1.f + FMath::Min(Speed / 450.f, 1.6f));
		D.Add(FTransform(FRotationMatrix::MakeFromZ(V).ToQuat(), B[i].Pos, FVector(R, R, Long) / 50.f));
		if (B[i].Thread > 0.f && i + 1 < B.Num())
		{
			const FVector L = B[i + 1].Pos - B[i].Pos;
			const float Len = float(L.Size());
			if (Len > 0.1f)
			{
				const float W = FMath::Max(Sim.ThreadRadius(i), FMath::Min(Px * 0.8f, 0.42f));
				// A wet strand bends, it has no corners: a curve through the beads before and after it.
				const FVector P0 = i > 0 && B[i - 1].Thread > 0.f ? FVector(B[i - 1].Pos) : FVector(B[i].Pos) - L;
				const FVector P3 = B[i + 1].Thread > 0.f && i + 2 < B.Num() ? FVector(B[i + 2].Pos) : FVector(B[i + 1].Pos) + L;
				const FVector TanA = ((FVector(B[i + 1].Pos) - P0) * 0.5).GetClampedToMaxSize(Len * 1.2), TanB = ((P3 - FVector(B[i].Pos)) * 0.5).GetClampedToMaxSize(Len * 1.2);
				const int32 Parts = Len > Px * 6.f ? 4 : 2;
				FVector Last = B[i].Pos;
				for (int32 k = 1; k <= Parts; ++k)
				{
					const FVector Next = FMath::CubicInterp(FVector(B[i].Pos), TanA, FVector(B[i + 1].Pos), TanB, double(k) / Parts);
					const FVector S = Next - Last;
					const float SLen = FMath::Max(float(S.Size()), 0.01f);
					T.Add(FTransform(FRotationMatrix::MakeFromZ(S / SLen).ToQuat(), (Last + Next) * 0.5, FVector(W / 50.f, W / 50.f, (SLen + W) / 100.f)));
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
		H.Add(FTransform(FRotationMatrix::MakeFromZ(To).ToQuat() * FQuat(Up, X.Turn), X.Pos, FVector(S / 100.f)));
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
	// Back towards the shooter: a small puff and a few short strings.
	const FVector Back = -D + FVector(0.f, 0.f, 0.15f);
	A->Sim.Mist(Entry - D * 3.f, Back, N(8), 190.f, 8.f, 0.9f);
	A->Sim.Ropes(Entry - D, Back, N(12), 100.f, 380.f, 44.f, 0.19f);
	A->Sim.Drops(Entry - D, Back, N(22), 80.f, 440.f, 48.f, 0.04f, 0.19f);
	if (!bExit)
	{
		return;
	}
	// Out of the far side, with the bullet.
	const FVector On = D + FVector(0.f, 0.f, 0.10f);
	A->Sim.Mist(Exit + D * 3.f, On, N(16), 620.f, 11.f, 1.0f);
	A->Sim.Ropes(Exit + D, On, N(22), 170.f, 820.f, 32.f, 0.22f);
	A->Sim.Drops(Exit + D, On, N(55), 150.f, 980.f, 32.f, 0.05f, 0.26f);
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
