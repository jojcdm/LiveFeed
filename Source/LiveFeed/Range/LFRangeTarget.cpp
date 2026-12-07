#include "Range/LFRangeTarget.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace LFRange
{
	// Engine cube: 100 cm, centred. The paper is a 2 mm slab facing -X (the firing line is at lower X).
	constexpr float PaperThicknessCm = 0.2f;
	constexpr float BackerThicknessCm = 1.0f;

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
	PrimaryActorTick.bCanEverTick = false;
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

	UStaticMesh* Cube = CubeMesh.Object;
	auto MakeBox = [this, Cube](const TCHAR* Name, const FVector& Centre, const FVector& SizeCm)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Root);
		C->SetStaticMesh(Cube);
		C->SetRelativeLocation(Centre);
		C->SetRelativeScale3D(SizeCm / 100.f);
		C->SetCollisionProfileName(TEXT("BlockAll"));
		return C;
	};

	const float Zc = PaperCentreHeightCm;
	Paper = MakeBox(TEXT("Paper"), FVector(0, 0, Zc), FVector(LFRange::PaperThicknessCm, PaperWidthCm, PaperHeightCm));
	Paper->SetCastShadow(true);
	// Cardboard backer just behind the paper, a little larger.
	Backer = MakeBox(TEXT("Backer"), FVector(LFRange::PaperThicknessCm * 0.5f + LFRange::BackerThicknessCm * 0.5f, 0, Zc),
		FVector(LFRange::BackerThicknessCm, PaperWidthCm + 6.f, PaperHeightCm + 6.f));
	// Two 4 x 4 cm wooden posts down to a base bar on the floor.
	const float PostTop = Zc + PaperHeightCm * 0.5f + 3.f;
	const float PostX = LFRange::PaperThicknessCm + LFRange::BackerThicknessCm + 2.f;
	PostL = MakeBox(TEXT("PostL"), FVector(PostX, -(PaperWidthCm * 0.5f + 5.f), PostTop * 0.5f), FVector(4.f, 4.f, PostTop));
	PostR = MakeBox(TEXT("PostR"), FVector(PostX, PaperWidthCm * 0.5f + 5.f, PostTop * 0.5f), FVector(4.f, 4.f, PostTop));
	Base = MakeBox(TEXT("Base"), FVector(PostX, 0, 3.f), FVector(40.f, PaperWidthCm + 30.f, 6.f));

	HoleMarks = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("HoleMarks"));
	HoleMarks->SetupAttachment(Root);
	HoleMarks->SetStaticMesh(CylinderMesh.Object);
	HoleMarks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HoleMarks->SetCastShadow(false);

	HoleRings = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("HoleRings"));
	HoleRings->SetupAttachment(Root);
	HoleRings->SetStaticMesh(CylinderMesh.Object);
	HoleRings->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HoleRings->SetCastShadow(false);
}

void ALFRangeTarget::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyMaterials();
}

void ALFRangeTarget::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	ApplyMaterials();
}

void ALFRangeTarget::ApplyMaterials()
{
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
}

void ALFRangeTarget::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALFRangeTarget, Holes);
}

float ALFRangeTarget::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float Applied = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& Point = static_cast<const FPointDamageEvent&>(DamageEvent);
		if (Point.HitInfo.GetComponent() == Paper || Point.HitInfo.GetComponent() == Backer)
		{
			AddHitWorld(Point.HitInfo.ImpactPoint);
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
	RebuildMarks();
	return true;
}

void ALFRangeTarget::ClearHoles()
{
	Holes.Reset();
	RebuildMarks();
}

void ALFRangeTarget::OnRep_Holes()
{
	LastHitTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	RebuildMarks();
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
	// Engine cylinder: 100 cm across, 100 cm tall along Z. Lay it along X through the paper so the hole shows on
	// both faces, just proud of the paper (and dark on the backer behind it).
	const float D = HoleDiameterCm / 100.f;
	const float Depth = (LFRange::PaperThicknessCm + 0.08f) / 100.f;
	const FQuat AlongX = FRotator(90.f, 0.f, 0.f).Quaternion();
	TArray<FTransform> Xf;
	Xf.Reserve(Holes.Num());
	for (const FVector2D& P : Holes)
	{
		Xf.Add(FTransform(AlongX, FVector(0.f, P.X, P.Y + PaperCentreHeightCm), FVector(D, D, Depth)));
	}
	HoleMarks->AddInstances(Xf, false, false);
	if (HoleRings)
	{
		// The ring sits a little less proud of the paper than the hole, so the dark hole shows in its middle.
		const float R = HoleRingDiameterCm / 100.f;
		const float RingDepth = (LFRange::PaperThicknessCm + 0.04f) / 100.f;
		for (FTransform& T : Xf)
		{
			T.SetScale3D(FVector(R, R, RingDepth));
		}
		HoleRings->AddInstances(Xf, false, false);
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
