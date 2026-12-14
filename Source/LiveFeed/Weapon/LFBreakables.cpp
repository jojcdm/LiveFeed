#include "Weapon/LFBreakables.h"

#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/LightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/UObjectIterator.h"
#include "Weapon/LFImpactDebris.h"

// ------------------------------------------------------------------------------------------------------------------
// The crack pattern

void FLFPaneCracks::Build(const FVector2D& InHalf, const FVector2D& Hit, FRandomStream& R)
{
	Half = InHalf;
	Shards.Reset();
	Hits = { Hit };
	// Seeds on broken rings round the hit, few per ring: their cells are long and radial, small near the hole.
	TArray<FVector2D> Seeds;
	const double Far = Half.Size() * 2.0;
	const int32 Rays = R.RandRange(9, 12);
	const double Turn = R.FRandRange(0.f, UE_TWO_PI);
	for (double Ring = R.FRandRange(1.2f, 1.8f); Ring < Far; Ring *= R.FRandRange(2.1f, 2.8f))
	{
		for (int32 i = 0; i < Rays; ++i)
		{
			const double A = Turn + (i + R.FRandRange(-0.22f, 0.22f)) * UE_TWO_PI / Rays;
			const FVector2D P = Hit + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Ring * R.FRandRange(0.75f, 1.3f);
			if (FMath::Abs(P.X) < Half.X - 0.5 && FMath::Abs(P.Y) < Half.Y - 0.5)
			{
				Seeds.Add(P);
			}
		}
	}
	for (int32 i = 0; i < Seeds.Num(); ++i)
	{
		// The cell of seed i: the pane's rectangle, cut by the line halfway to every other seed.
		TArray<FVector2D> Poly = { FVector2D(-Half.X, -Half.Y), FVector2D(Half.X, -Half.Y), FVector2D(Half.X, Half.Y), FVector2D(-Half.X, Half.Y) };
		for (int32 k = 0; k < Seeds.Num() && Poly.Num() > 2; ++k)
		{
			if (k == i)
			{
				continue;
			}
			const FVector2D N = Seeds[k] - Seeds[i];
			const double C = 0.5 * (Seeds[k] + Seeds[i]).Dot(N);
			TArray<FVector2D> Next;
			for (int32 v = 0; v < Poly.Num(); ++v)
			{
				const FVector2D A = Poly[v], B = Poly[(v + 1) % Poly.Num()];
				const double Da = A.Dot(N) - C, Db = B.Dot(N) - C;
				if (Da <= 0.0)
				{
					Next.Add(A);
				}
				if ((Da < 0.0 && Db > 0.0) || (Da > 0.0 && Db < 0.0))
				{
					Next.Add(A + (B - A) * (Da / (Da - Db)));
				}
			}
			Poly = MoveTemp(Next);
		}
		if (Poly.Num() < 3)
		{
			continue;
		}
		FShard S;
		for (const FVector2D& V : Poly)
		{
			S.Centre += V / Poly.Num();
			S.bAtFrame |= FMath::Abs(V.X) > Half.X - 0.1 || FMath::Abs(V.Y) > Half.Y - 0.1;
		}
		S.Poly = MoveTemp(Poly);
		// The bullet's own hole.
		S.bGone = S.bHole = FVector2D::Distance(S.Centre, Hit) < 1.3;
		Shards.Add(MoveTemp(S));
	}
	// Whatever its size, the piece the bullet went through is open.
	if (const int32 Under = Find(Hit); Under != INDEX_NONE)
	{
		Shards[Under].bGone = Shards[Under].bHole = true;
	}
}

int32 FLFPaneCracks::Find(const FVector2D& P) const
{
	for (int32 i = 0; i < Shards.Num(); ++i)
	{
		const TArray<FVector2D>& V = Shards[i].Poly;
		bool bIn = true;
		for (int32 k = 0; k < V.Num() && bIn; ++k)
		{
			bIn = FVector2D::CrossProduct(V[(k + 1) % V.Num()] - V[k], P - V[k]) >= -1e-6;
		}
		if (bIn)
		{
			return Shards[i].bGone ? INDEX_NONE : i;
		}
	}
	return INDEX_NONE;
}

TArray<int32> FLFPaneCracks::Drop(const FVector2D& Hit, FRandomStream& R)
{
	Hits.Add(Hit);
	TArray<int32> Out;
	const double Reach = (0.28 + 0.16 * (Hits.Num() - 2)) * FMath::Max(Half.X, Half.Y) * 2.0;
	for (int32 i = 0; i < Shards.Num(); ++i)
	{
		FShard& S = Shards[i];
		if (S.bGone)
		{
			continue;
		}
		const double D = FMath::Min(FVector2D::Distance(S.Centre, Hit), FVector2D::Distance(S.Centre, Hits[0]) * 1.3);
		// The putty holds half of the pieces it touches; what hangs from nothing falls.
		const float Chance = D > Reach ? 0.f : S.bAtFrame ? 0.45f : 0.97f;
		if (D < 4.0 || R.FRand() < Chance)
		{
			S.bGone = true;
			Out.Add(i);
		}
	}
	return Out;
}

// ------------------------------------------------------------------------------------------------------------------
// The pane in the world

struct FLFPaneMesh
{
	UE::Geometry::FDynamicMesh3 M;
	FLFPaneMesh()
	{
		M.EnableAttributes();
		M.Attributes()->EnableMaterialID();
	}
	/** A flat polygon (a fan). */
	void Poly(const TArray<FVector>& V, const TArray<FVector2f>& UV, const FVector& N, int32 Slot)
	{
		TArray<int32> Vi, Ui, Ni;
		for (int32 i = 0; i < V.Num(); ++i)
		{
			Vi.Add(M.AppendVertex(V[i]));
			Ui.Add(M.Attributes()->PrimaryUV()->AppendElement(UV[i]));
			Ni.Add(M.Attributes()->PrimaryNormals()->AppendElement(FVector3f(N)));
		}
		for (int32 i = 1; i + 1 < V.Num(); ++i)
		{
			// Unreal's front faces turn the other way round.
			int32 A = 0, B = i + 1, C = i;
			if (((V[i] - V[0]) ^ (V[i + 1] - V[0])).Dot(N) < 0.0)
			{
				Swap(B, C);
			}
			const int32 T = M.AppendTriangle(Vi[A], Vi[B], Vi[C]);
			if (T >= 0)
			{
				M.Attributes()->PrimaryUV()->SetTriangle(T, UE::Geometry::FIndex3i(Ui[A], Ui[B], Ui[C]));
				M.Attributes()->PrimaryNormals()->SetTriangle(T, UE::Geometry::FIndex3i(Ni[A], Ni[B], Ni[C]));
				M.Attributes()->GetMaterialID()->SetValue(T, Slot);
			}
		}
	}
};

ALFBrokenPane::ALFBrokenPane()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	auto Make = [this](const TCHAR* Name)
	{
		UDynamicMeshComponent* C = CreateDefaultSubobject<UDynamicMeshComponent>(Name);
		C->SetupAttachment(GetRootComponent());
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		return C;
	};
	Standing = Make(TEXT("Standing"));
	FallingMesh = Make(TEXT("Falling"));
}

void ALFBrokenPane::Init(const FTransform& Frame, const FVector2D& Half, float ThickCm, UMaterialInterface* Glass, const FLinearColor& Backing, float BackCm)
{
	SetActorTransform(Frame);
	R.Initialize(FMath::Rand());
	Cracks.Half = Half;
	Thick = ThickCm;
	Back = BackCm;
	UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LiveFeed/Weapon/M_Debris.M_Debris"));
	auto Flat = [this, Plain](const FLinearColor& C, float Rough) -> UMaterialInterface*
	{
		UMaterialInstanceDynamic* D = Plain ? UMaterialInstanceDynamic::Create(Plain, this) : nullptr;
		if (D)
		{
			D->SetVectorParameterValue(TEXT("Color"), C);
			D->SetScalarParameterValue(TEXT("Roughness"), Rough);
			D->SetVectorParameterValue(TEXT("Emissive"), FLinearColor::Black);
		}
		return D;
	};
	UMaterialInterface* Edge = Flat(FLinearColor(0.55f, 0.60f, 0.58f), 0.25f);   // the broken edge: white, a little green
	// A window keeps what hangs behind it: the glass works its curtain or blind out from where the whole pane stood (S3-01),
	// draws the round hole with its crushed rim and short cracks, and the same room is seen without the glass in the gaps.
	UMaterialInterface* Behind = nullptr;
	if (Pane.IsValid() && Glass && Glass->GetMaterial() && Glass->GetMaterial()->GetName().Contains(TEXT("MotelGlass")))
	{
		for (int32 i = 0; i < 2; ++i)
		{
			UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Glass, this);
			D->SetVectorParameterValue(TEXT("PaneAt"), FLinearColor(Pane->Bounds.Origin));
			D->SetScalarParameterValue(TEXT("PaneOn"), 1.f);
			D->SetScalarParameterValue(TEXT("Open"), float(i));
			WindowMIDs.Add(D);
		}
		Glass = WindowMIDs[0];
		Behind = WindowMIDs[1];
	}
	for (UDynamicMeshComponent* C : { Standing.Get(), FallingMesh.Get() })
	{
		C->SetMaterial(0, Glass);
		C->SetMaterial(1, Edge);
		C->SetMaterial(2, Behind ? Behind : Flat(Backing, 1.f));
	}
	FHitResult Floor;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(LFPaneFloor), false, this);
	const FVector From = Frame.GetLocation() + Frame.GetUnitAxis(EAxis::X) * 15.f;
	FloorZ = GetWorld()->LineTraceSingleByObjectType(Floor, From, From - FVector(0.0, 0.0, 600.0), FCollisionObjectQueryParams(ECC_WorldStatic), Q)
		? Floor.ImpactPoint.Z : From.Z - 300.f;
}

bool ALFBrokenPane::Hit(const FVector& World, const FVector& Dir)
{
	const FVector L = GetActorTransform().InverseTransformPosition(World);
	const FVector2D P(L.Y, L.Z);
	if (Cracks.Shards.Num() == 0)
	{
		Cracks.Build(Cracks.Half, P, R);
		for (int32 i = 0; i < Cracks.Shards.Num(); ++i)
		{
			// Each piece now sits at its own slight angle, so the reflection breaks up along the cracks.
			const float Off = WindowMIDs.Num() ? 0.25f : 0.5f;
			Tilt.Add(FRotator(R.FRandRange(-Off, Off), R.FRandRange(-Off, Off), 0.f).Quaternion());
		}
		AddHole(World);
		TArray<int32> Loose;
		if (WindowMIDs.Num())
		{
			// Thin window glass seldom keeps everything: a few small pieces beside the hole drop out at once.
			for (int32 i = 0; i < Cracks.Shards.Num() && Loose.Num() < 4; ++i)
			{
				FLFPaneCracks::FShard& S = Cracks.Shards[i];
				const double D = FVector2D::Distance(S.Centre, P);
				if (!S.bGone && D > 2.5 && D < 13.0 && R.FRand() < 0.28f)
				{
					S.bGone = true;
					Loose.Add(i);
				}
			}
		}
		LetFall(Loose, P, Dir);
		return true;
	}
	if (Cracks.Find(P) == INDEX_NONE)
	{
		return false;
	}
	AddHole(World);
	LetFall(Cracks.Drop(P, R), P, Dir);
	return true;
}

void ALFBrokenPane::AddHole(const FVector& World)
{
	for (UMaterialInstanceDynamic* D : WindowMIDs)
	{
		D->SetVectorParameterValue(FName(*FString::Printf(TEXT("Hole%d"), Holes % 4)), FLinearColor(World.X, World.Y, World.Z, 1.f + float(Holes) * 1.7f));
	}
	++Holes;
	ShakeTime = 0.f;
	SetActorTickEnabled(true);
}

void ALFBrokenPane::LetFall(const TArray<int32>& Loose, const FVector2D& P, const FVector& Dir)
{
	const FVector N = GetActorTransform().GetUnitAxis(EAxis::X);
	for (int32 i : Loose)
	{
		const FLFPaneCracks::FShard& S = Cracks.Shards[i];
		FFalling F;
		F.Shard = i;
		F.Pos = GetActorTransform().TransformPosition(FVector(0.0, S.Centre.X, S.Centre.Y));
		F.Rot = GetActorQuat() * Tilt[i];
		const double Near = FMath::Exp(-FVector2D::Distance(S.Centre, P) / 12.0);
		// The pieces at the hole are punched through with the bullet; the rest lose their hold and drop, some a moment later.
		F.Vel = Dir * (260.0 * Near) + N * R.FRandRange(5.f, 45.f) + R.VRand() * 12.0;
		F.Spin = R.VRand() * R.FRandRange(0.5f, 4.f) + FVector(0.0, 0.0, 0.0);
		F.Wait = Near > 0.4 ? 0.f : R.FRandRange(0.f, 0.22f);
		Falling.Add(F);
	}
	SetActorTickEnabled(Falling.Num() > 0 || WindowMIDs.Num() > 0);
	Rebuild();
}

void ALFBrokenPane::AppendShard(const FLFPaneCracks::FShard& S, const FTransform& X, FLFPaneMesh& Out) const
{
	const double H = Thick * 0.5;
	TArray<FVector> Front, Rear;
	TArray<FVector2f> UV;
	for (const FVector2D& V : S.Poly)
	{
		// A hair of a gap along the cracks shows the bright edges.
		const FVector2D E = V - S.Centre, In = E - E.GetSafeNormal() * FMath::Min(0.07, E.Size() * 0.3);
		Front.Add(X.TransformPosition(FVector(H, In.X, In.Y)));
		Rear.Add(X.TransformPosition(FVector(-H, In.X, In.Y)));
		UV.Add(FVector2f(float(0.5 + V.X / (2.0 * Cracks.Half.X)), float(0.5 - V.Y / (2.0 * Cracks.Half.Y))));
	}
	const FVector N = X.TransformVectorNoScale(FVector::ForwardVector);
	Out.Poly(Front, UV, N, 0);
	Out.Poly(Rear, UV, -N, 0);
	const TArray<FVector2f> EdgeUV = { FVector2f(0, 0), FVector2f(1, 0), FVector2f(1, 1), FVector2f(0, 1) };
	for (int32 i = 0; i < Front.Num(); ++i)
	{
		const int32 k = (i + 1) % Front.Num();
		const FVector Side = ((Front[i] + Front[k]) * 0.5 - X.GetLocation()).GetSafeNormal();
		Out.Poly({ Front[i], Front[k], Rear[k], Rear[i] }, EdgeUV, Side, 1);
	}
}

void ALFBrokenPane::Rebuild()
{
	FLFPaneMesh Out;
	bool bOpen = false;
	for (int32 i = 0; i < Cracks.Shards.Num(); ++i)
	{
		const FLFPaneCracks::FShard& S = Cracks.Shards[i];
		bOpen |= S.bGone;
		// The first bullet's own hole is drawn by the glass (round, not the shape of a piece).
		if (!S.bGone || (S.bHole && Cracks.Hits.Num() == 1 && WindowMIDs.Num()))
		{
			AppendShard(S, FTransform(Tilt[i], FVector(0.0, S.Centre.X, S.Centre.Y)), Out);
		}
	}
	// Behind: white crushed glass shows in the cracks, and the dark room through the gaps.
	const FVector2D H = Cracks.Half;
	const TArray<FVector2f> UV = { FVector2f(0, 0), FVector2f(1, 0), FVector2f(1, 1), FVector2f(0, 1) };
	Out.Poly({ FVector(-Back, -H.X, -H.Y), FVector(-Back, H.X, -H.Y), FVector(-Back, H.X, H.Y), FVector(-Back, -H.X, H.Y) }, UV, FVector::ForwardVector, 2);
	for (int32 i = 0; i < Cracks.Shards.Num(); ++i)
	{
		const FLFPaneCracks::FShard& S = Cracks.Shards[i];
		if (S.bGone)
		{
			continue;
		}
		for (int32 k = 0; k < S.Poly.Num(); ++k)
		{
			// Cracks thin out away from the hits; the outer ones are hairlines.
			const FVector2D A = S.Poly[k], B = S.Poly[(k + 1) % S.Poly.Num()];
			double D = 1e9;
			for (const FVector2D& P : Cracks.Hits)
			{
				D = FMath::Min(D, FVector2D::Distance(0.5 * (A + B), P));
			}
			double W = FMath::GetMappedRangeValueClamped(FVector2D(2.0, 45.0), FVector2D(0.09, 0.03), D);
			if (WindowMIDs.Num())
			{
				// Cracks run out from the hole. The ones across them, which made it a spider's web, are mostly left out, and no
				// two have the same width.
				const FVector2D Out2 = (0.5 * (A + B) - Cracks.Hits[0]).GetSafeNormal();
				const double Along = FMath::Abs((B - A).GetSafeNormal().Dot(Out2));
				const uint32 H2 = GetTypeHash(FIntPoint(FMath::RoundToInt32((A.X + B.X) * 10.0), FMath::RoundToInt32((A.Y + B.Y) * 10.0)));
				const double Rnd = double(H2 % 1000) / 1000.0;
				if (Along < 0.75 && Rnd < 0.85)
				{
					continue;
				}
				W *= 0.4 + 1.1 * Rnd;
			}
			const FVector2D Side = FVector2D(-(B - A).Y, (B - A).X).GetSafeNormal() * W;
			const double X = Thick * 0.5 + 0.06;
			Out.Poly({ FVector(X, A.X, A.Y), FVector(X, B.X, B.Y), FVector(X, B.X + Side.X, B.Y + Side.Y), FVector(X, A.X + Side.X, A.Y + Side.Y) },
				UV, FVector::ForwardVector, 1);
		}
	}
	Standing->SetMesh(MoveTemp(Out.M));
}

void ALFBrokenPane::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ULFImpactDebrisSubsystem* Debris = GetWorld()->GetSubsystem<ULFImpactDebrisSubsystem>();
	// The curtain twitches where the bullet went through it.
	ShakeTime += DeltaSeconds;
	const float Shake = ShakeTime < 1.2f ? 2.2f * FMath::Exp(-3.5f * ShakeTime) * FMath::Sin(17.f * ShakeTime) : 0.f;
	for (UMaterialInstanceDynamic* D : WindowMIDs)
	{
		D->SetScalarParameterValue(TEXT("Shake"), Shake);
	}
	FLFPaneMesh Out;
	const FTransform Inv = GetActorTransform();
	for (int32 i = Falling.Num() - 1; i >= 0; --i)
	{
		FFalling& F = Falling[i];
		F.Wait -= DeltaSeconds;
		if (F.Wait <= 0.f)
		{
			F.Vel.Z -= 980.0 * DeltaSeconds;
			F.Pos += F.Vel * DeltaSeconds;
			const double W = F.Spin.Size();
			F.Rot = (FQuat(F.Spin / FMath::Max(W, 1e-3), W * DeltaSeconds) * F.Rot).GetNormalized();
		}
		if (F.Pos.Z < FloorZ + 1.5f)
		{
			// It lands and breaks again: the crumbs stay on the floor.
			if (Debris && i % 2 == 0)
			{
				Debris->EmitImpact(FVector(F.Pos.X, F.Pos.Y, FloorZ + 1.0), FVector::UpVector, FVector(0.0, 0.0, -1.0), ELFImpactSurface::Glass, 90.f, false, false);
			}
			Falling.RemoveAtSwap(i);
			continue;
		}
		AppendShard(Cracks.Shards[F.Shard], FTransform(F.Rot, F.Pos).GetRelativeTransform(Inv), Out);
	}
	FallingMesh->SetMesh(MoveTemp(Out.M));
	SetActorTickEnabled(Falling.Num() > 0 || (WindowMIDs.Num() > 0 && ShakeTime < 1.2f));
}

// ------------------------------------------------------------------------------------------------------------------
// The subsystem

bool ULFBreakablesSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId ULFBreakablesSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(ULFBreakablesSubsystem, STATGROUP_Tickables);
}

void ULFBreakablesSubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	int32 N = 0;
	TArray<UStaticMeshComponent*> Wheels;
	for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
	{
		if (It->GetWorld() == &World && It->GetOwner() && It->GetOwner()->ActorHasTag(TEXT("ParkedCar")) && It->GetStaticMesh()
			&& It->GetStaticMesh()->GetName().Contains(TEXT("Wheel_")) && !It->GetStaticMesh()->GetName().Contains(TEXT("No_Wheel")))
		{
			Wheels.Add(*It);
		}
	}
	// The wheel meshes are set to block but hold no collision faces: bullets went through to the asphalt. Each tyre gets a
	// ring of boxes, open in the middle where the spokes are.
	for (UStaticMeshComponent* Wheel : Wheels)
	{
		Wheel->SetReceivesDecals(true);
		const FBox Box = Wheel->GetStaticMesh()->GetBoundingBox();
		const FVector C = Box.GetCenter(), E = Box.GetExtent();
		const int32 Axle = E.X < E.Y ? 0 : 1;   // the thin way through
		const double Radius = E.Z, Wall = 0.2 * Radius;
		const int32 Parts = 16;
		for (int32 i = 0; i < Parts; ++i)
		{
			const double A = 2.0 * PI * i / Parts;
			const FVector Side = Axle == 0 ? FVector::YAxisVector : FVector::XAxisVector;
			const FVector Out = Side * FMath::Cos(A) + FVector::ZAxisVector * FMath::Sin(A);
			UBoxComponent* Part = NewObject<UBoxComponent>(Wheel->GetOwner());
			Part->SetBoxExtent(FVector(Wall, Axle == 0 ? E.X : E.Y, Radius * FMath::Tan(PI / Parts)), false);
			Part->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Part->SetCollisionResponseToAllChannels(ECR_Ignore);
			Part->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
			Part->ComponentTags.Add(TEXT("LF_Mat_Rubber"));
			Part->ComponentTags.Add(TEXT("LF_Tyre"));
			Part->SetupAttachment(Wheel);
			Part->SetRelativeLocationAndRotation(C + Out * (Radius - Wall), FRotationMatrix::MakeFromXY(Out, Axle == 0 ? FVector::XAxisVector : FVector::YAxisVector).Rotator());
			Part->RegisterComponent();
		}
		++N;
	}
	UE_CLOG(N > 0, LogTemp, Log, TEXT("LIVE FEED: %d car tyres made solid"), N);
}

void ULFBreakablesSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	for (FCarPane& P : CarPanes)
	{
		if (P.Age > 3.f || !P.Mat.IsValid())
		{
			continue;
		}
		P.Age += DeltaTime;
		SendCarPane(P);
		// The crumbs pour out of the opening, first round the hole, then from the top of the frame.
		ULFImpactDebrisSubsystem* Debris = GetWorld()->GetSubsystem<ULFImpactDebrisSubsystem>();
		while (Debris && P.Bursts < 12 && P.Age > CarPaneFalls + 0.035f * P.Bursts)
		{
			const int32 k = FMath::RandRange(0, 15);
			const float A = k * UE_TWO_PI / 16.f, R = P.Edge[k] * FMath::FRandRange(0.1f, 0.9f);
			const FVector At = P.At + (P.U * FMath::Cos(A) + P.V * FMath::Sin(A)) * R;
			const FVector Out = P.Bursts % 3 == 0 ? P.N : -P.N;
			Debris->EmitImpact(At, (Out * 0.25 - FVector::UpVector).GetSafeNormal(), -FVector::UpVector, ELFImpactSurface::Glass, 120.f, false, false);
			++P.Bursts;
		}
	}
	for (const TWeakObjectPtr<ULightComponent>& L : Dead)
	{
		if (L.IsValid() && L->IsVisible())
		{
			L->SetVisibility(false);
		}
	}
}

float ULFBreakablesSubsystem::FCarPane::Reach(const FVector& World) const
{
	const FVector D = World - At;
	if (FMath::Abs(D.Dot(N)) > 12.0)
	{
		return 100.f;
	}
	const double X = D.Dot(U), Y = D.Dot(V);
	double K = FMath::Atan2(Y, X) / UE_TWO_PI * 16.0;
	K += K < 0.0 ? 16.0 : 0.0;
	const int32 i = int32(K) % 16;
	return float(FMath::Sqrt(X * X + Y * Y) / FMath::Max(FMath::Lerp(Edge[i], Edge[(i + 1) % 16], float(K - FMath::FloorToDouble(K))), 1.f));
}

void ULFBreakablesSubsystem::SendCarPane(const FCarPane& P) const
{
	UMaterialInstanceDynamic* M = P.Mat.Get();
	if (!M)
	{
		return;
	}
	M->SetVectorParameterValue(FName(*FString::Printf(TEXT("HoleC%d"), P.Slot)), FLinearColor(P.At.X, P.At.Y, P.At.Z, FMath::Max(P.Age, 0.001f)));
	M->SetVectorParameterValue(FName(*FString::Printf(TEXT("HoleN%d"), P.Slot)), FLinearColor(P.N.X, P.N.Y, P.N.Z, P.Seed));
}

void ULFBreakablesSubsystem::ShatterCarPane(const FHitResult& Probe, int32 Section, UMaterialInstanceDynamic* Mat, const FVector& Dir)
{
	UPrimitiveComponent* Comp = Probe.GetComponent();
	if (!Comp || !Mat)
	{
		return;
	}
	int32 Used = 0;
	for (FCarPane& P : CarPanes)
	{
		Used += P.Mat.Get() == Mat ? 1 : 0;
		if (P.Comp.Get() == Comp && P.Reach(Probe.ImpactPoint) < 1.05f)
		{
			P.Age = FMath::Max(P.Age, CarPaneFalls);   // a second round: it lets go now
			return;
		}
	}
	if (Used >= 4)
	{
		return;
	}
	FCarPane& P = CarPanes.AddDefaulted_GetRef();
	P.Mat = Mat;
	P.Comp = Comp;
	P.Slot = Used;
	P.At = Probe.ImpactPoint;
	P.N = Probe.ImpactNormal.GetSafeNormal();
	P.U = FVector::CrossProduct(P.N, FVector::UpVector).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	P.V = FVector::CrossProduct(P.U, P.N);
	P.Seed = FMath::FRandRange(1.f, 50.f);
	P.Dir = Dir;
	// How far this pane goes: feel along it until the face under the probe is no longer this glass.
	FCollisionQueryParams Q(SCENE_QUERY_STAT(LFCarPane), true);
	Q.bReturnFaceIndex = true;
	for (int32 k = 0; k < 16; ++k)
	{
		const double A = k * UE_TWO_PI / 16.0;
		const FVector D = P.U * FMath::Cos(A) + P.V * FMath::Sin(A);
		float R = 2.f;
		FVector N = P.N, At = P.At;
		for (; R < 110.f; R += 2.f)
		{
			// Side glass is curved: each step starts from the last one's own face.
			const FVector Next = At + FVector::VectorPlaneProject(D, N).GetSafeNormal() * 2.0;
			FHitResult H;
			int32 S = INDEX_NONE;
			if (!Comp->LineTraceComponent(H, Next + N * 3.0, Next - N * 3.0, Q) || H.FaceIndex < 0
				|| !Comp->GetMaterialFromCollisionFaceIndex(H.FaceIndex, S) || S != Section || H.ImpactNormal.Dot(N) < 0.9)
			{
				break;
			}
			At = H.ImpactPoint;
			N = H.ImpactNormal;
		}
		P.Edge[k] = FMath::Max(float(FVector::Dist(FVector::VectorPlaneProject(At - P.At, P.N), FVector::ZeroVector)), 3.f);
	}
	for (int32 k = 0; k < 4; ++k)
	{
		Mat->SetVectorParameterValue(FName(*FString::Printf(TEXT("Edge%d%d"), P.Slot, k)), FLinearColor(P.Edge[k * 4], P.Edge[k * 4 + 1], P.Edge[k * 4 + 2], P.Edge[k * 4 + 3]));
	}
	SendCarPane(P);
	UE_LOG(LogTemp, Log, TEXT("CAPTURE shatter %s pane %d at %s, reach %.0f %.0f %.0f %.0f cm"), *GetNameSafe(Probe.GetActor()), P.Slot, *P.At.ToString(),
		P.Edge[0], P.Edge[4], P.Edge[8], P.Edge[12]);
}

bool ULFBreakablesSubsystem::Hit(const FHitResult& Probe, const FVector& Dir)
{
	bLastWasPane = bLastWasGap = false;
	for (const FCarPane& P : CarPanes)
	{
		if (P.Comp.Get() == Probe.GetComponent() && P.Age > CarPaneFalls + 0.3f && P.Reach(Probe.ImpactPoint) < 0.95f)
		{
			bLastWasPane = bLastWasGap = true;   // the window is out
			return false;
		}
	}
	UStaticMeshComponent* Comp = Cast<UStaticMeshComponent>(Probe.GetComponent());
	if (!Comp || !Comp->GetStaticMesh() || GetWorld()->GetNetMode() == NM_DedicatedServer)
	{
		return true;
	}
	for (ALFBrokenPane* P : Panes)
	{
		if (P && P->Pane.Get() == Comp)
		{
			bLastWasPane = true;
			bLastWasGap = !P->Hit(Probe.ImpactPoint, Dir);
			return !bLastWasGap;
		}
	}
	int32 Section = INDEX_NONE;
	UMaterialInterface* Mat = Probe.FaceIndex >= 0 ? Comp->GetMaterialFromCollisionFaceIndex(Probe.FaceIndex, Section) : nullptr;
	Mat = Mat ? Mat : Comp->GetMaterial(0);
	FString Names = Comp->GetStaticMesh()->GetName();
	for (const UMaterialInterface* It = Mat; It; )
	{
		Names += TEXT(" ") + It->GetName();
		const UMaterialInstance* MI = Cast<UMaterialInstance>(It);
		It = MI ? MI->Parent.Get() : nullptr;
	}

	const FVector N = Probe.ImpactNormal.GetSafeNormal();
	const bool bWindow = Names.Contains(TEXT("MotelGlass")) && FMath::Abs(N.Z) < 0.3;
	const bool bMirror = Names.Contains(TEXT("MirrorGlass")) && FMath::Abs(N.Z) < 0.5;
	if (bWindow || bMirror)
	{
		// The pane: the component's box seen along the hit face.
		const FTransform X(Comp->GetComponentQuat(), Comp->GetComponentLocation());
		const FBox Box = Comp->CalcBounds(FTransform(FQuat::Identity, FVector::ZeroVector, Comp->GetComponentScale())).GetBox();
		const FVector LN = X.InverseTransformVectorNoScale(N);
		const FVector Y = FVector::CrossProduct(FVector::UpVector, N).GetSafeNormal();
		const FVector LY = X.InverseTransformVectorNoScale(Y);
		const FVector E = Box.GetExtent();
		const double HalfY = FMath::Abs(LY.X) * E.X + FMath::Abs(LY.Y) * E.Y + FMath::Abs(LY.Z) * E.Z;
		const double HalfN = FMath::Abs(LN.X) * E.X + FMath::Abs(LN.Y) * E.Y + FMath::Abs(LN.Z) * E.Z;
		FVector C = X.TransformPosition(Box.GetCenter());
		C -= N * N.Dot(C - Probe.ImpactPoint);   // onto the struck face
		// A window's pane is replaced by its pieces; a mirror is the front of a cabinet, so its pieces lie a hair in front of it.
		const double Trim = bMirror ? 1.2 : 0.0;
		ALFBrokenPane* P = GetWorld()->SpawnActor<ALFBrokenPane>();
		if (P)
		{
			P->Pane = Comp;
			const FTransform Frame(FRotationMatrix::MakeFromXY(N, Y).ToQuat(), C + N * (bMirror ? 0.35 : -0.2));
			P->Init(Frame, FVector2D(FMath::Max(HalfY - Trim, 5.0), FMath::Max(E.Z - Trim, 5.0)), 0.4f, Mat,
				bMirror ? FLinearColor(0.10f, 0.075f, 0.05f) : FLinearColor(0.012f, 0.011f, 0.010f), bMirror ? 0.25f : FMath::Max(float(HalfN), 0.6f));
			if (bWindow)
			{
				Comp->SetVisibility(false);
			}
			P->Hit(Probe.ImpactPoint, Dir);
			Panes.Add(P);
			bLastWasPane = true;
		}
		return true;
	}

	static const TCHAR* Lit[] = { TEXT("Lamp"), TEXT("Bulb"), TEXT("Tube"), TEXT("Fixture"), TEXT("Crt"), TEXT("Glow"), TEXT("Sign"), TEXT("Light"), TEXT("Soda") };
	for (const TCHAR* W : Lit)
	{
		if (Names.Contains(W))
		{
			KillLights(Probe, Names);
			break;
		}
	}
	return true;
}

void ULFBreakablesSubsystem::KillLights(const FHitResult& Probe, const FString& What)
{
	UPrimitiveComponent* Comp = Probe.GetComponent();
	const FVector P = Probe.ImpactPoint;
	const FBox Near = Comp->Bounds.GetBox().ExpandBy(14.0);
	int32 Out = 0;
	for (TObjectIterator<ULightComponent> It; It; ++It)
	{
		ULightComponent* L = *It;
		if (L->GetWorld() != GetWorld() || !L->IsRegistered() || L->IsA<UDirectionalLightComponent>() || !L->IsVisible() || Dead.Contains(L))
		{
			continue;
		}
		const AActor* Owner = L->GetOwner();
		if (!Owner || Owner->IsA<APawn>())
		{
			continue;   // the officer's own weapon light and flash
		}
		// The light belongs to the thing that was hit if it sits in or right at it, and the bullet passed within reach of it.
		const FVector At = L->GetComponentLocation();
		double Reach = 45.0;
		if (const URectLightComponent* Rect = Cast<URectLightComponent>(L))
		{
			Reach += 0.5 * FMath::Max(Rect->SourceWidth, Rect->SourceHeight);
		}
		if (!(Near.IsInsideOrOn(At) || FVector::Dist(At, P) < 45.0) || FVector::Dist(At, P) > Reach)
		{
			continue;
		}
		L->SetVisibility(false);
		Dead.Add(L);
		++Out;
	}
	if (Out == 0)
	{
		return;
	}
	// What glowed is now dead glass: every glowing material on the parts round here goes dark.
	UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LiveFeed/Weapon/M_Debris.M_Debris"));
	TSet<UPrimitiveComponent*> Comps = { Comp };
	for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
	{
		if (It->GetWorld() == GetWorld() && It->IsRegistered() && It->Bounds.SphereRadius < 130.f && It->Bounds.GetBox().ComputeSquaredDistanceToPoint(P) < FMath::Square(22.0))
		{
			Comps.Add(*It);
		}
	}
	for (UPrimitiveComponent* C : Comps)
	{
		for (int32 i = 0; i < C->GetNumMaterials(); ++i)
		{
			const UMaterialInterface* M = C->GetMaterial(i);
			const FString Name = M ? M->GetName() : FString();
			const bool bGlass = Name.Contains(TEXT("Bulb")) || Name.Contains(TEXT("Tube")) || Name.Contains(TEXT("Crt")) || Name.Contains(TEXT("Glow"))
				|| Name.Contains(TEXT("Diffuser")) || Name.Contains(TEXT("Emissive"));
			if (bGlass)
			{
				if (UMaterialInstanceDynamic* D = Plain ? UMaterialInstanceDynamic::Create(Plain, C) : nullptr)
				{
					const bool bCrt = Name.Contains(TEXT("Crt"));
					D->SetVectorParameterValue(TEXT("Color"), bCrt ? FLinearColor(0.008f, 0.009f, 0.009f) : FLinearColor(0.16f, 0.16f, 0.15f));
					D->SetScalarParameterValue(TEXT("Roughness"), bCrt ? 0.15f : 0.5f);
					D->SetVectorParameterValue(TEXT("Emissive"), FLinearColor::Black);
					C->SetMaterial(i, D);
				}
			}
			else if (Name.Contains(TEXT("Shade")))
			{
				if (UMaterialInstanceDynamic* D = C->CreateAndSetMaterialInstanceDynamic(i))
				{
					D->SetScalarParameterValue(TEXT("Emissive"), 0.f);
				}
			}
		}
	}
	if (ULFImpactDebrisSubsystem* Debris = GetWorld()->GetSubsystem<ULFImpactDebrisSubsystem>())
	{
		Debris->EmitImpact(P, Probe.ImpactNormal, -Probe.ImpactNormal, ELFImpactSurface::Glass, 900.f, false, false);
		Debris->EmitImpact(P, Probe.ImpactNormal, -Probe.ImpactNormal, ELFImpactSurface::SheetMetal, 120.f, false, false);   // the short: a few sparks
	}
	UE_LOG(LogTemp, Log, TEXT("LIVE FEED: shot out %d light(s) at %s (%s)"), Out, *P.ToCompactString(), *What);
}
