#include "Weapon/LFBreakables.h"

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
		S.bGone = FVector2D::Distance(S.Centre, Hit) < 1.3;
		Shards.Add(MoveTemp(S));
	}
	// Whatever its size, the piece the bullet went through is open.
	if (const int32 Under = Find(Hit); Under != INDEX_NONE)
	{
		Shards[Under].bGone = true;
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
	for (UDynamicMeshComponent* C : { Standing.Get(), FallingMesh.Get() })
	{
		C->SetMaterial(0, Glass);
		C->SetMaterial(1, Edge);
		C->SetMaterial(2, Flat(Backing, 1.f));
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
			Tilt.Add(FRotator(R.FRandRange(-0.5f, 0.5f), R.FRandRange(-0.5f, 0.5f), 0.f).Quaternion());
		}
		Rebuild();
		return true;
	}
	if (Cracks.Find(P) == INDEX_NONE)
	{
		return false;
	}
	const FVector N = GetActorTransform().GetUnitAxis(EAxis::X);
	for (int32 i : Cracks.Drop(P, R))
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
	SetActorTickEnabled(Falling.Num() > 0);
	Rebuild();
	return true;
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
		if (!S.bGone)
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
			const double W = FMath::GetMappedRangeValueClamped(FVector2D(2.0, 45.0), FVector2D(0.09, 0.03), D);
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
	SetActorTickEnabled(Falling.Num() > 0);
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

void ULFBreakablesSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	for (const TWeakObjectPtr<ULightComponent>& L : Dead)
	{
		if (L.IsValid() && L->IsVisible())
		{
			L->SetVisibility(false);
		}
	}
}

bool ULFBreakablesSubsystem::Hit(const FHitResult& Probe, const FVector& Dir)
{
	bLastWasPane = bLastWasGap = false;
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
