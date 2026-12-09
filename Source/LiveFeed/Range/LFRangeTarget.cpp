#include "Range/LFRangeTarget.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapon/LFImpactDebris.h"

namespace LFRange
{
	// Engine cube: 100 cm, centred. The paper is a 2 mm slab facing -X (the firing line is at lower X).
	constexpr float PaperThicknessCm = 0.2f;
	constexpr float BackerThicknessCm = 1.0f;
	// Pivots, cm above the actor origin (the floor): the stand rocks on the base bar's top, the paper hangs from its top.
	constexpr float StandPivotZ = 6.f;
	constexpr float PaperTopZ = ALFRangeTarget::PaperCentreHeightCm + ALFRangeTarget::PaperHeightCm * 0.5f;

	// Silhouette and zones, in cm from the paper centre (X right, Y up). M_RangeTarget draws the same shapes.
	bool InEllipse(const FVector2D& P, const FVector2D& C, const FVector2D& R)
	{
		return FMath::Square((P.X - C.X) / R.X) + FMath::Square((P.Y - C.Y) / R.Y) <= 1.0;
	}

	bool InSilhouette(const FVector2D& P)
	{
		if (InEllipse(P, FVector2D(0, 27), FVector2D(8.5, 11)))
		{
			return true;   // head
		}
		if (FMath::Abs(P.X) < 5.0 && P.Y > 13.0 && P.Y < 18.0)
		{
			return true;   // neck
		}
		if (P.Y < -44.0 || P.Y > 15.0)
		{
			return false;
		}
		const double HalfW = FMath::Lerp(19.0, 21.0, (P.Y + 44.0) / 59.0);
		const double AX = FMath::Abs(P.X);
		if (AX > HalfW)
		{
			return false;
		}
		// Rounded shoulders (radius 8).
		const double CornerX = HalfW - 8.0, CornerY = 7.0;
		return !(AX > CornerX && P.Y > CornerY && FMath::Square(AX - CornerX) + FMath::Square(P.Y - CornerY) > 64.0);
	}
}

ALFRangeTarget::ALFRangeTarget()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;   // only while it swings after a hit
	bReplicates = true;
	SetNetUpdateFrequency(10.f);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	PaperMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/LiveFeed/Range/M_RangeTarget.M_RangeTarget")));
	HoleMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/LiveFeed/Range/M_BulletHole.M_BulletHole")));
	HoleRingMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/LiveFeed/Range/M_BulletHoleRing.M_BulletHoleRing")));
	WoodMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/LiveFeed/Range/MI_Range_Wood.MI_Range_Wood")));
	CardboardMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/LiveFeed/Range/MI_Range_Cardboard.MI_Range_Cardboard")));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// Root (floor) > Stand (rocks on the base) > PaperPivot (the paper stapled to its cardboard, swinging from the top). Every position below is
	// written in the actor's frame and offset by its parent pivot, so the unmoved target is laid out as before.
	Stand = CreateDefaultSubobject<USceneComponent>(TEXT("Stand"));
	Stand->SetupAttachment(Root);
	Stand->SetRelativeLocation(FVector(0, 0, LFRange::StandPivotZ));
	PaperPivot = CreateDefaultSubobject<USceneComponent>(TEXT("PaperPivot"));
	PaperPivot->SetupAttachment(Stand);
	PaperPivot->SetRelativeLocation(FVector(0, 0, LFRange::PaperTopZ - LFRange::StandPivotZ));
	auto ParentZ = [this](USceneComponent* Parent)
	{
		return Parent == PaperPivot ? LFRange::PaperTopZ : Parent == Stand ? LFRange::StandPivotZ : 0.f;
	};

	UStaticMesh* Cube = CubeMesh.Object;
	auto MakeBox = [this, Cube, &ParentZ](const TCHAR* Name, const FVector& Centre, const FVector& SizeCm, USceneComponent* Parent)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Parent);
		C->SetStaticMesh(Cube);
		C->SetRelativeLocation(Centre - FVector(0, 0, ParentZ(Parent)));
		C->SetRelativeScale3D(SizeCm / 100.f);
		C->SetCollisionProfileName(TEXT("BlockAll"));
		return C;
	};

	const float Zc = PaperCentreHeightCm;
	Paper = MakeBox(TEXT("Paper"), FVector(0, 0, Zc), FVector(LFRange::PaperThicknessCm, PaperWidthCm, PaperHeightCm), PaperPivot);
	Paper->SetCastShadow(true);
	// Cardboard backer just behind the paper, a little larger.
	Backer = MakeBox(TEXT("Backer"), FVector(LFRange::PaperThicknessCm * 0.5f + LFRange::BackerThicknessCm * 0.5f, 0, Zc),
		FVector(LFRange::BackerThicknessCm, PaperWidthCm + 6.f, PaperHeightCm + 6.f), PaperPivot);
	// Two 4 x 4 cm wooden posts down to a base bar on the floor.
	const float PostTop = Zc + PaperHeightCm * 0.5f + 3.f;
	const float PostX = LFRange::PaperThicknessCm + LFRange::BackerThicknessCm + 2.f;
	PostL = MakeBox(TEXT("PostL"), FVector(PostX, -(PaperWidthCm * 0.5f + 5.f), PostTop * 0.5f), FVector(4.f, 4.f, PostTop), Stand);
	PostR = MakeBox(TEXT("PostR"), FVector(PostX, PaperWidthCm * 0.5f + 5.f, PostTop * 0.5f), FVector(4.f, 4.f, PostTop), Stand);
	Base = MakeBox(TEXT("Base"), FVector(PostX, 0, 3.f), FVector(40.f, PaperWidthCm + 30.f, 6.f), Root);

	// Hole and staple instances are written in the actor's frame: their components sit at the frame's origin.
	auto MakeMarks = [this](const TCHAR* Name, UStaticMesh* Mesh)
	{
		UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		C->SetupAttachment(PaperPivot);
		C->SetRelativeLocation(FVector(0, 0, -LFRange::PaperTopZ));
		C->SetStaticMesh(Mesh ? Mesh : CylinderMesh.Object.Get());
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		return C;
	};

	HoleMarks = MakeMarks(TEXT("HoleMarks"), nullptr);   // first: tests find the holes as the first instanced mesh
	HoleRings = MakeMarks(TEXT("HoleRings"), nullptr);
	HoleWipes = MakeMarks(TEXT("HoleWipes"), nullptr);
	Staples = MakeMarks(TEXT("Staples"), Cube);
}

void ALFRangeTarget::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyLayout();
	ApplyMaterials();
}

void ALFRangeTarget::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	ApplyLayout();
	ApplyMaterials();
}

void ALFRangeTarget::ApplyLayout()
{
	// Targets saved in a map before the stand and paper pivots existed keep their components attached to the root,
	// which would leave the paper under the floor. Re-attach everything to its pivot, at the constructor's place.
	struct FPlace { USceneComponent* C; USceneComponent* Parent; float ParentZ; };
	const FPlace Places[] = {
		{ Paper, PaperPivot, LFRange::PaperTopZ }, { HoleMarks, PaperPivot, LFRange::PaperTopZ },
		{ HoleRings, PaperPivot, LFRange::PaperTopZ }, { HoleWipes, PaperPivot, LFRange::PaperTopZ },
		{ Staples, PaperPivot, LFRange::PaperTopZ }, { Backer, PaperPivot, LFRange::PaperTopZ },
		{ PostL, Stand, LFRange::StandPivotZ }, { PostR, Stand, LFRange::StandPivotZ } };
	ALFRangeTarget* CDO = GetMutableDefault<ALFRangeTarget>();
	for (const FPlace& P : Places)
	{
		if (!P.C || !P.Parent || P.C->GetAttachParent() == P.Parent)
		{
			continue;
		}
		// The class default's relative place is in its parent's frame already.
		const USceneComponent* Def = Cast<USceneComponent>(CDO->GetDefaultSubobjectByName(P.C->GetFName()));
		P.C->AttachToComponent(P.Parent, FAttachmentTransformRules::KeepRelativeTransform);
		if (Def)
		{
			P.C->SetRelativeLocation(Def->GetRelativeLocation());
		}
	}
}

void ALFRangeTarget::BuildStaples()
{
	if (!Staples || Staples->GetInstanceCount() > 0)
	{
		return;
	}
	const float Zc = PaperCentreHeightCm;
	// Staples: four corners and the middle of each side, through the paper into the cardboard (12 x 1.2 mm crowns).
	const float SX = -(LFRange::PaperThicknessCm * 0.5f + 0.03f);
	const float HW = PaperWidthCm * 0.5f - 1.2f, HH = PaperHeightCm * 0.5f - 1.2f;
	const struct { float Y, Z, Roll; } StapleAt[] = {
		{ -HW, HH, 45.f }, { HW, HH, -45.f }, { -HW, -HH, -45.f }, { HW, -HH, 45.f },
		{ 0.f, HH, 0.f }, { 0.f, -HH, 0.f }, { -HW, 0.f, 90.f }, { HW, 0.f, 90.f } };
	for (const auto& S : StapleAt)
	{
		Staples->AddInstance(FTransform(FRotator(0.f, 0.f, S.Roll), FVector(SX, S.Y, Zc + S.Z), FVector(0.0006f, 0.012f, 0.0012f)));
	}
}

namespace
{
	// The bevelled box Scripts/lf_bevel.py made for this size, if any (its name: SM_Box_<w>x<d>x<h>_b<bevel>, cm,
	// "." written "p", no trailing ".0").
	UStaticMesh* LoadBevelBox(const FVector& SizeCm, float BevelCm)
	{
		auto F = [](float V)
		{
			FString S = FString::Printf(TEXT("%.1f"), V);
			if (S.EndsWith(TEXT(".0")))
			{
				S.LeftChopInline(2);
			}
			return S.Replace(TEXT("."), TEXT("p"));
		};
		const FString Name = FString::Printf(TEXT("SM_Box_%sx%sx%s_b%s"), *F(SizeCm.X), *F(SizeCm.Y), *F(SizeCm.Z), *F(BevelCm));
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/LiveFeed/Bevel/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

void ALFRangeTarget::ApplyMaterials()
{
	// Soft edges (2026-12-09, Jack's soft-edges batch): the wooden posts and base take 6 mm chamfered boxes, when the
	// range map script has made them. The paper and its cardboard keep their cut edges.
	for (UStaticMeshComponent* C : { PostL.Get(), PostR.Get(), Base.Get() })
	{
		if (C && C->GetStaticMesh() && !C->GetStaticMesh()->GetName().StartsWith(TEXT("SM_Box_")))
		{
			const FVector Size = C->GetRelativeScale3D() * 100.f;
			if (UStaticMesh* Soft = LoadBevelBox(Size, 0.6f))
			{
				C->SetStaticMesh(Soft);
				C->SetRelativeScale3D(FVector::OneVector);
			}
		}
	}
	BuildStaples();
	auto Apply = [](UStaticMeshComponent* C, const TSoftObjectPtr<UMaterialInterface>& M)
	{
		if (UMaterialInterface* Mat = M.LoadSynchronous())
		{
			C->SetMaterial(0, Mat);
		}
	};
	Apply(Paper, PaperMaterial);
	Apply(Backer, CardboardMaterial);
	Apply(PostL, WoodMaterial);
	Apply(PostR, WoodMaterial);
	Apply(Base, WoodMaterial);
	Apply(HoleMarks, HoleMaterial);
	Apply(HoleRings, HoleRingMaterial);
	if (UMaterialInterface* Ring = HoleRingMaterial.LoadSynchronous())
	{
		// The same ring, in the bullet-wipe grey, for holes on the white paper.
		UMaterialInstanceDynamic* Wipe = UMaterialInstanceDynamic::Create(Ring, this);
		Wipe->SetVectorParameterValue(TEXT("Color"), BulletWipeColor);
		HoleWipes->SetMaterial(0, Wipe);
	}
	if (UMaterialInterface* Steel = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LiveFeed/Range/MI_Range_Steel.MI_Range_Steel")))
	{
		Staples->SetMaterial(0, Steel);
	}
}

void ALFRangeTarget::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALFRangeTarget, Holes);
}

void ALFRangeTarget::Kick(float Flutter, float Rock)
{
	// A new kick adds to what is still swinging (capped), restarting the phase so the paper first moves away.
	const float FlutterNow = FlutterAmp * FMath::Exp(-FlutterDecay * FlutterT);
	const float RockNow = RockAmp * FMath::Exp(-RockDecay * RockT);
	FlutterAmp = FMath::Min(FlutterNow + FlutterDeg * Flutter, FlutterDeg * 2.5f);
	RockAmp = FMath::Min(RockNow + RockDeg * Rock, RockDeg * 4.f);
	FlutterT = 0.f;
	RockT = 0.f;
	SetActorTickEnabled(true);
}

void ALFRangeTarget::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	FlutterT += DeltaSeconds;
	RockT += DeltaSeconds;
	const float FlutterEnv = FlutterAmp * FMath::Exp(-FlutterDecay * FlutterT);
	const float RockEnv = RockAmp * FMath::Exp(-RockDecay * RockT);
	FlutterAngle = FlutterEnv * FMath::Sin(UE_TWO_PI * FlutterHz * FlutterT);
	// The stand: the top leans away from the shot first (negative pitch tips +Z towards +X).
	RockAngle = -RockEnv * FMath::Sin(UE_TWO_PI * RockHz * RockT);
	// The paper: positive pitch swings its bottom edge away (+X) from the stapled top. A slight sideways twist rides
	// on it at a higher frequency, as a sheet held at a few points ripples rather than swinging flat.
	const float Twist = 0.25f * FlutterEnv * FMath::Sin(UE_TWO_PI * FlutterHz * 1.7f * FlutterT + 1.1f);
	PaperPivot->SetRelativeRotation(FRotator(FlutterAngle, Twist, 0.f));
	Stand->SetRelativeRotation(FRotator(RockAngle, 0.f, 0.f));
	if (FlutterEnv < 0.005f && RockEnv < 0.005f)
	{
		FlutterAmp = RockAmp = FlutterAngle = RockAngle = 0.f;
		PaperPivot->SetRelativeRotation(FRotator::ZeroRotator);
		Stand->SetRelativeRotation(FRotator::ZeroRotator);
		SetActorTickEnabled(false);
	}
}

float ALFRangeTarget::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float Applied = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& Point = static_cast<const FPointDamageEvent&>(DamageEvent);
		const UPrimitiveComponent* Hit = Point.HitInfo.GetComponent();
		if (Hit == Paper || Hit == Backer)
		{
			AddHitWorld(Point.HitInfo.ImpactPoint);
		}
		else if (Hit == PostL || Hit == PostR || Hit == Base)
		{
			Kick(0.5f, 3.f);   // a hit on the wood shakes the whole stand
		}
	}
	return Applied;
}

bool ALFRangeTarget::WorldToPaper(const FVector& WorldPoint, FVector2D& OutPaper) const
{
	const FVector Local = GetActorTransform().InverseTransformPosition(WorldPoint);
	OutPaper = FVector2D(Local.Y, Local.Z - PaperCentreHeightCm);
	return FMath::Abs(OutPaper.X) <= PaperWidthCm * 0.5f && FMath::Abs(OutPaper.Y) <= PaperHeightCm * 0.5f;
}

FVector ALFRangeTarget::PaperToWorld(const FVector2D& P) const
{
	return GetActorTransform().TransformPosition(FVector(0.f, P.X, P.Y + PaperCentreHeightCm));
}

bool ALFRangeTarget::AddHitWorld(const FVector& WorldPoint)
{
	FVector2D P;
	if (!WorldToPaper(WorldPoint, P))
	{
		return false;
	}
	if (Holes.Num() >= MaxHoles)
	{
		Holes.RemoveAt(0);
	}
	Holes.Add(P);
	LastHitTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	LastHoleCount = Holes.Num();
	RebuildMarks();
	Kick(1.f, 1.f);
	return true;
}

void ALFRangeTarget::ClearHoles()
{
	Holes.Reset();
	LastHoleCount = 0;
	RebuildMarks();
	ClearDebris();
}

void ALFRangeTarget::OnRep_Holes()
{
	LastHitTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (Holes.Num() > LastHoleCount)
	{
		Kick(1.f, 1.f);
	}
	else if (Holes.Num() == 0)
	{
		ClearDebris();   // the range was reset
	}
	LastHoleCount = Holes.Num();
	RebuildMarks();
}

void ALFRangeTarget::ClearDebris()
{
	if (UWorld* World = GetWorld())
	{
		if (ULFImpactDebrisSubsystem* Debris = World->GetSubsystem<ULFImpactDebrisSubsystem>())
		{
			Debris->Clear();
		}
	}
}

void ALFRangeTarget::HoleShape(const TArray<FVector2D>& Points, int32 Index, float TearRadius, float MaxTear,
	FVector2D& OutScale, float& OutRollDeg)
{
	const FVector2D P = Points[Index];
	int32 Near = 0;
	FVector2D Toward = FVector2D::ZeroVector;
	for (int32 j = 0; j < Points.Num(); ++j)
	{
		const double D = FVector2D::Distance(P, Points[j]);
		if (j != Index && D < TearRadius)
		{
			++Near;
			Toward += (Points[j] - P);
		}
	}
	// A stable per-hole wobble so no two holes are the same circle: torn paper is never round.
	const uint32 H = GetTypeHash(FIntPoint(FMath::RoundToInt(P.X * 1000.0), FMath::RoundToInt(P.Y * 1000.0)));
	const float W0 = float(H & 0xFFFF) / 65535.f, W1 = float((H >> 16) & 0xFFFF) / 65535.f;
	OutRollDeg = W0 * 180.f;
	OutScale = FVector2D(0.9f + 0.2f * W1, 1.1f - 0.2f * W1);
	if (Near > 0)
	{
		// Torn into its neighbours: larger, and drawn out towards them.
		const float Grow = FMath::Min(1.f + 0.45f * Near, MaxTear);
		OutScale *= Grow;
		OutScale.Y *= 1.25f;
		if (!Toward.IsNearlyZero())
		{
			OutRollDeg = FMath::RadiansToDegrees(FMath::Atan2(Toward.Y, Toward.X)) - 90.f + (W0 - 0.5f) * 30.f;
		}
	}
}

void ALFRangeTarget::RebuildMarks()
{
	if (!HoleMarks)
	{
		return;
	}
	HoleMarks->ClearInstances();
	if (HoleRings)
	{
		HoleRings->ClearInstances();
	}
	if (HoleWipes)
	{
		HoleWipes->ClearInstances();
	}
	// Engine cylinder: 100 cm across, 100 cm tall along Z. Lay it along X through the paper so the hole shows on
	// both faces, just proud of the paper (and dark on the backer behind it).
	const float D = HoleDiameterCm / 100.f;
	const float Depth = (LFRange::PaperThicknessCm + 0.08f) / 100.f;
	const FQuat AlongX = FRotator(90.f, 0.f, 0.f).Quaternion();
	TArray<FTransform> Xf, OnInk, OnPaper;
	TArray<FVector2D> Scales;
	Xf.Reserve(Holes.Num());
	Scales.Reserve(Holes.Num());
	TArray<bool> Ink;
	for (int32 i = 0; i < Holes.Num(); ++i)
	{
		const FVector2D& P = Holes[i];
		FVector2D S;
		float Roll;
		HoleShape(Holes, i, TearRadiusCm, MaxTearScale, S, Roll);
		Scales.Add(S);
		Ink.Add(ScoreAt(P) > 0);
		// Cylinder axis (Z) along X through the paper; the roll turns the torn outline in the paper's plane.
		const FQuat Q = FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Roll)) * AlongX;
		Xf.Add(FTransform(Q, FVector(0.f, P.X, P.Y + PaperCentreHeightCm), FVector(D * S.X, D * S.Y, Depth)));
	}
	HoleMarks->AddInstances(Xf, false, false);
	if (HoleRings && HoleWipes)
	{
		// The ring sits a little less proud of the paper than the hole, so the dark hole shows in its middle. On the
		// printed silhouette it is the pale torn fibre; on white paper the grey wipe of the bullet's skin.
		const float R = HoleRingDiameterCm / 100.f;
		const float RingDepth = (LFRange::PaperThicknessCm + 0.04f) / 100.f;
		for (int32 i = 0; i < Xf.Num(); ++i)
		{
			FTransform T = Xf[i];
			T.SetScale3D(FVector(R * Scales[i].X, R * Scales[i].Y, RingDepth));
			(Ink[i] ? OnInk : OnPaper).Add(T);
		}
		HoleRings->AddInstances(OnInk, false, false);
		HoleWipes->AddInstances(OnPaper, false, false);
	}
}

float ALFRangeTarget::ExtremeSpread(const TArray<FVector2D>& Points)
{
	double Best = 0.0;
	for (int32 i = 0; i < Points.Num(); ++i)
	{
		for (int32 j = i + 1; j < Points.Num(); ++j)
		{
			Best = FMath::Max(Best, FVector2D::DistSquared(Points[i], Points[j]));
		}
	}
	return float(FMath::Sqrt(Best));
}

int32 ALFRangeTarget::ScoreAt(const FVector2D& P)
{
	using namespace LFRange;
	if (!InSilhouette(P))
	{
		return 0;
	}
	if (InEllipse(P, FVector2D(0, -2), FVector2D(7.5, 11)) || (FMath::Abs(P.X) < 4.5 && P.Y > 23.0 && P.Y < 31.0))
	{
		return 5;
	}
	if (InEllipse(P, FVector2D(0, -4), FVector2D(13, 20)))
	{
		return 4;
	}
	if (InEllipse(P, FVector2D(0, -6), FVector2D(17.5, 30)))
	{
		return 3;
	}
	return 2;
}
