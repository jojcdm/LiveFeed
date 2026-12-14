#include "Range/LFRangeManager.h"

#include "Range/LFRangeTarget.h"
#include "Range/LFTestSuspect.h"
#include "Weapon/LFGunSmoke.h"
#include "Weapon/LFImpactDebris.h"
#include "Components/LightComponent.h"
#include "Components/LocalLightComponent.h"
#include "Engine/TextureLightProfile.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/CollisionProfile.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/ExponentialHeightFog.h"

ALFRangeManager::ALFRangeManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

FString ALFRangeManager::ScannedFolder()
{
	FString Set;
	if (FParse::Value(FCommandLine::Get(), TEXT("RangeSet="), Set) && !Set.IsEmpty())
	{
		return FString::Printf(TEXT("/Game/Textures4K/Range/%s"), *Set);
	}
	return TEXT("/Game/LiveFeed/Range/Scanned");
}

UMaterialInterface* ALFRangeManager::ScannedOverride(const TCHAR* Name)
{
	// A trial set's slot first, then the usual scanned instance, so a set only changes what it has.
	for (const FString& Folder : { ScannedFolder(), FString(TEXT("/Game/LiveFeed/Range/Scanned")) })
	{
		const FString Pkg = Folder / Name;
		if (FPackageName::DoesPackageExist(Pkg))
		{
			return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s.%s"), *Pkg, Name));
		}
	}
	return nullptr;
}

int32 ALFRangeManager::ApplyScannedSurfaces(UWorld* World)
{
	if (!World)
	{
		return 0;
	}
	// The procedural instance each scan replaces. Steel and Berm keep their words, so the ballistics still read them as
	// steel and rubber; Floor and Wall read as concrete, Ceiling as drywall, as before.
	static const TCHAR* Pairs[][2] = {
		{ TEXT("MI_Range_Concrete"), TEXT("MI_Scan_Floor") }, { TEXT("MI_Range_Wall"), TEXT("MI_Scan_Wall") },
		{ TEXT("MI_Range_Ceiling"), TEXT("MI_Scan_Ceiling") }, { TEXT("MI_Range_Steel"), TEXT("MI_Scan_Steel") },
		{ TEXT("MI_Range_Berm"), TEXT("MI_Scan_Berm") }, { TEXT("MI_Range_Bench"), TEXT("MI_Scan_BenchMetal") },
		{ TEXT("MI_Range_Wood"), TEXT("MI_Scan_Wood") },
	};
	TMap<FName, UMaterialInterface*> Swap;
	for (const auto& P : Pairs)
	{
		if (UMaterialInterface* M = ScannedOverride(P[1]))
		{
			Swap.Add(FName(P[0]), M);
		}
	}
	int32 Changed = 0;
	if (Swap.Num() == 0)
	{
		return 0;
	}
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		// On the targets only the wooden stand changes: their steel staples, paper and cardboard stay as they are.
		const bool bTarget = Cast<ALFRangeTarget>(*It) != nullptr;
		TArray<UStaticMeshComponent*> Meshes;
		It->GetComponents(Meshes);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			for (int32 i = 0; i < Mesh->GetNumMaterials(); ++i)
			{
				const UMaterialInterface* Cur = Mesh->GetMaterial(i);
				if (bTarget && (!Cur || Cur->GetFName() != FName(TEXT("MI_Range_Wood"))))
				{
					continue;
				}
				if (UMaterialInterface* const* To = Cur ? Swap.Find(Cur->GetFName()) : nullptr)
				{
					Mesh->SetMaterial(i, *To);
					++Changed;
				}
			}
		}
	}
	return Changed;
}

namespace LFRangeDressing
{
	template <class T>
	T* LoadIfPresent(const TCHAR* ObjectPath)
	{
		const FString Path(ObjectPath);
		return FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Path)) ? LoadObject<T>(nullptr, *Path) : nullptr;
	}

	bool HasMaterial(const UStaticMeshComponent* C, const TCHAR* Name)
	{
		const UMaterialInterface* M = C->GetMaterial(0);
		return M && M->GetName() == Name;
	}
}

namespace LFRangeR9
{
    static UMaterialInterface* Finish(const TCHAR* ShortName)
    {
        if (FParse::Param(FCommandLine::Get(), TEXT("LFNoR9"))) { return nullptr; }
        const FString Ref = FString::Printf(TEXT("/Game/LiveFeed/Range/%s.%s"), ShortName, ShortName);
        return LFRangeDressing::LoadIfPresent<UMaterialInterface>(*Ref);
    }
}

int32 ALFRangeManager::DressRange()
{
	using namespace LFRangeDressing;
	UWorld* World = GetWorld();
	if (!World)
	{
		return 0;
	}
	static const TCHAR* MS = TEXT("/Game/Fab/Megascans/3D/");
	UStaticMesh* MatMesh = LoadIfPresent<UStaticMesh>(TEXT("/Game/FloorMat/Meshes/SM_FloorMat.SM_FloorMat"));
	// E3-30: ribbed carpet in a rubber lip (Scripts/lf_props_round4_range.py); the flat scanned doormat is the fallback.
	UStaticMesh* RibbedRunner = LoadIfPresent<UStaticMesh>(TEXT("/Game/LiveFeed/Round4/Mesh/SM_R4_Mat.SM_R4_Mat"));
	UStaticMesh* Runner = RibbedRunner ? RibbedRunner : LoadIfPresent<UStaticMesh>(*FString::Printf(TEXT("%sIndustrial_Abandoned_Factory_Doormat_Rubber_M_xeskajr/High/SM_xeskajr_tier_1/StaticMeshes/SM_xeskajr_tier_1.SM_xeskajr_tier_1"), MS));
	UStaticMesh* Plywood = LoadIfPresent<UStaticMesh>(*FString::Printf(TEXT("%sIndustrial_New_Wood_Sheet_Plywood_S_xmijbhd/High/SM_xmijbhd_tier_1/StaticMeshes/SM_xmijbhd_tier_1.SM_xmijbhd_tier_1"), MS));
	UStaticMesh* Corrugated = LoadIfPresent<UStaticMesh>(*FString::Printf(TEXT("%sCorrugated_Metal_Sheet_vb1kfhv/High/vb1kfhv_tier_1/StaticMeshes/vb1kfhv_tier_1.vb1kfhv_tier_1"), MS));
	UStaticMesh* Chip = LoadIfPresent<UStaticMesh>(*FString::Printf(TEXT("%sConcrete_Debris_vlsscck/High/vlsscck_tier_1/StaticMeshes/vlsscck_tier_1.vlsscck_tier_1"), MS));

	// The range's own layout: shelves (one per booth), dividers behind the firing line, angled overhead baffles, the
	// steel deflector.
	TArray<UStaticMeshComponent*> Shelves, Dividers, Overheads;
	const UStaticMeshComponent* Deflector = nullptr;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (*It == this || Cast<ALFRangeTarget>(*It))
		{
			continue;
		}
		TArray<UStaticMeshComponent*> Meshes;
		It->GetComponents(Meshes);
		for (UStaticMeshComponent* C : Meshes)
		{
			if (!C->GetStaticMesh())
			{
				continue;
			}
			const float Pitch = FMath::Abs(C->GetComponentRotation().Pitch);
			if (HasMaterial(C, TEXT("MI_Range_Bench")))
			{
				Shelves.Add(C);
			}
			else if (HasMaterial(C, TEXT("MI_Range_Baffle")) && Pitch > 10.f)
			{
				Overheads.Add(C);
			}
			else if (HasMaterial(C, TEXT("MI_Range_Baffle")) && C->GetComponentLocation().X < 0.f)
			{
				Dividers.Add(C);
			}
			else if (HasMaterial(C, TEXT("MI_Range_Steel")) && Pitch > 10.f)
			{
				Deflector = C;
			}
		}
	}
	auto HalfSize = [](const UStaticMeshComponent* C) { return C->GetStaticMesh()->GetBounds().BoxExtent * C->GetComponentScale(); };
	auto OverrideAll = [](UMeshComponent* C, UMaterialInterface* M)
	{
		for (int32 k = 0; M && k < C->GetNumMaterials(); ++k)
		{
			C->SetMaterial(k, M);
		}
	};
	auto MakeISM = [this](UStaticMesh* Mesh, FName Tag, bool bCollide) -> UInstancedStaticMeshComponent*
	{
		UInstancedStaticMeshComponent* I = NewObject<UInstancedStaticMeshComponent>(this);
		I->SetStaticMesh(Mesh);
		I->SetMobility(EComponentMobility::Static);
		// Every prop lies flat on a surface that already casts its own shadow (floor, divider, baffle): none of
		// them needs to cast one, which keeps them off the shadow maps.
		I->SetCastShadow(false);
		// Low-poly fallback meshes instead of Nanite: the props are small, flat and few, and drawing them through Nanite
		// cost ~0.75 ms more GPU in the booth view (ProfileGPU, RTX 4080 laptop, 1080p, 2026-12-09).
		I->bDisallowNanite = true;
		I->SetUsingAbsoluteLocation(true);
		I->SetUsingAbsoluteRotation(true);
		I->SetUsingAbsoluteScale(true);
		I->SetCollisionProfileName(bCollide ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
		if (!Tag.IsNone())
		{
			I->ComponentTags.Add(Tag);
		}
		I->RegisterComponent();
		AddInstanceComponent(I);
		return I;
	};
	FRandomStream R(0x5EED);
	int32 Placed = 0;

	// An anti-fatigue mat (150 x 200 cm) in each booth, its front edge at the shelf.
	if (MatMesh && Shelves.Num())
	{
		const FBox B = MatMesh->GetBoundingBox();
		UInstancedStaticMeshComponent* I = MakeISM(MatMesh, TEXT("LF_Mat_Rubber"), true);
		OverrideAll(I, ScannedOverride(TEXT("MI_Scan_BoothMat")));
        if (GetNetMode() != NM_DedicatedServer)
        {
            if (UMaterialInterface* R9Mat = LFRangeR9::Finish(TEXT("M_R9_Rubber")))
            {
                if (UMaterialInstanceDynamic* R9Rubber = UMaterialInstanceDynamic::Create(R9Mat, this))
                {
                    const UStaticMeshComponent* R9Shelf = Shelves[0];
                    const float R9Front = float(R9Shelf->GetComponentLocation().X - HalfSize(R9Shelf).X) - 5.f;
                    R9Rubber->SetScalarParameterValue(TEXT("RearX"), R9Front - float(B.GetSize().Y));
                    R9Rubber->SetScalarParameterValue(TEXT("HalfWidth"), float(B.GetExtent().X));
                    OverrideAll(I, R9Rubber);
                }
            }
        }
		for (const UStaticMeshComponent* S : Shelves)
		{
			const FVector L = S->GetComponentLocation();
			const float Front = L.X - HalfSize(S).X - 5.f;
			I->AddInstance(FTransform(FRotator(0.f, 90.f, 0.f), FVector(Front - B.GetExtent().Y, L.Y, -B.Min.Z + 0.1f)), true);
			++Placed;
		}
	}
	// Rubber runners along the walkway behind the booths.
	if (Runner && Shelves.Num())
	{
		const FBox B = Runner->GetBoundingBox();
		float MinY = TNumericLimits<float>::Max(), MaxY = -MinY, X = 0.f;
		for (const UStaticMeshComponent* S : Shelves)
		{
			MinY = FMath::Min(MinY, S->GetComponentLocation().Y);
			MaxY = FMath::Max(MaxY, S->GetComponentLocation().Y);
			X = S->GetComponentLocation().X;
		}
		const float Len = B.GetSize().X;
		const float Gap = 15.f;
		const int32 N = FMath::Max(1, FMath::FloorToInt((MaxY - MinY + 150.f + Gap) / (Len + Gap)));
		const float Start = 0.5f * (MinY + MaxY) - 0.5f * (N * Len + (N - 1) * Gap) + 0.5f * Len;
		UInstancedStaticMeshComponent* I = MakeISM(Runner, TEXT("LF_Mat_Rubber"), true);
		if (RibbedRunner)
		{
			// Real ribs and curled corners: worth Nanite and a shadow of their own.
			I->bDisallowNanite = false;
			I->SetCastShadow(true);
			I->MarkRenderStateDirty();
		}
		for (int32 k = 0; k < N; ++k)
		{
			const float Y = Start + k * (Len + Gap);
			I->AddInstance(FTransform(FRotator(0.f, 90.f + R.FRandRange(-1.5f, 1.5f), 0.f), FVector(X - 300.f, Y, -B.Min.Z + 0.1f)), true);
			++Placed;
		}
	}
	// Plywood facing on both sides of each booth divider, one sheet a side.
	if (Plywood && Dividers.Num())
	{
		const FVector P = Plywood->GetBounds().BoxExtent;
		UInstancedStaticMeshComponent* I = MakeISM(Plywood, TEXT("LF_Mat_Wood"), true);
		UMaterialInterface* R9Panel = GetNetMode() == NM_DedicatedServer ? nullptr : LFRangeR9::Finish(TEXT("M_R9_Divider"));
        OverrideAll(I, R9Panel ? R9Panel : ScannedOverride(TEXT("MI_Scan_DividerFace")));
		for (const UStaticMeshComponent* D : Dividers)
		{
			const FQuat Q = D->GetComponentQuat();
			const FVector E = HalfSize(D);
			for (const float Side : { -1.f, 1.f })
			{
				// Roll 90 stands the flat sheet up: its X runs along the divider, its Y up, its thickness across.
				const FQuat SheetQ = Q * FQuat(FRotator(0.f, 0.f, Side * 90.f));
				const FVector Loc = D->GetComponentLocation() + Q.RotateVector(FVector(0.f, Side * (E.Y + P.Z + 0.2f), 0.f));
				I->AddInstance(FTransform(SheetQ, Loc, FVector(E.X / P.X, E.Z / P.Y, 1.f)), true);
				++Placed;
			}
		}
	}
	// Galvanised corrugated sheet on the face of each overhead baffle that looks down at the shooters.
	if (Corrugated && Overheads.Num())
	{
		const FVector C = Corrugated->GetBounds().BoxExtent;
		UInstancedStaticMeshComponent* I = MakeISM(Corrugated, TEXT("LF_Mat_SheetMetal"), true);
		OverrideAll(I, ScannedOverride(TEXT("MI_Scan_BaffleSheet")));
		for (const UStaticMeshComponent* O : Overheads)
		{
			const FQuat Q = O->GetComponentQuat();
			const FVector E = HalfSize(O);
			const float Step = C.Y * 2.f * 0.9f;   // sheets lap by a tenth
			const int32 N = FMath::CeilToInt((2.f * E.Y - 2.f * C.Y) / Step) + 1;
			const float ZScale = 0.35f;
			// The face whose normal points down: local -Z for these (pitched nose-down) boards.
			const float Face = Q.GetUpVector().Z > 0.f ? -1.f : 1.f;
			for (int32 k = 0; k < N; ++k)
			{
				const float Y = -E.Y + C.Y + k * (2.f * E.Y - 2.f * C.Y) / FMath::Max(1, N - 1);
				const FVector Local(0.f, Y, Face * (E.Z + C.Z * ZScale + 0.3f));
				const FQuat SheetQ = Q * FQuat(FRotator(0.f, (k & 1) ? 180.f : 0.f, Face > 0.f ? 0.f : 180.f));
				I->AddInstance(FTransform(SheetQ, O->GetComponentLocation() + Q.RotateVector(Local), FVector(E.X / C.X, 1.f, ZScale)), true);
				++Placed;
			}
		}
	}
	// Spalled concrete chips: a scatter at the foot of the trap, a few along the side walls downrange.
	if (Chip && Deflector)
	{
		UInstancedStaticMeshComponent* I = MakeISM(Chip, NAME_None, false);
		const FVector D = Deflector->GetComponentLocation();
		const float HalfW = HalfSize(Deflector).Y;
		for (int32 k = 0; k < 16; ++k)
		{
			const bool bTrap = k < 11;
			const FVector Loc = bTrap
				? FVector(D.X - R.FRandRange(150.f, 260.f), R.FRandRange(-HalfW + 30.f, HalfW - 30.f), 0.f)
				: FVector(R.FRandRange(1100.f, D.X - 300.f), (k & 1 ? 1.f : -1.f) * (HalfW - R.FRandRange(8.f, 25.f)), 0.f);
			I->AddInstance(FTransform(FRotator(0.f, R.FRandRange(0.f, 360.f), 0.f), Loc, FVector(R.FRandRange(0.6f, 1.3f))), true);
			++Placed;
		}
	}
	// (The oil-stain decals are gone, 2026-12-11, R0-35: they drew hard black blobs that looked like holes. M_RangeFloor has
	// soft brown stains of its own.)
	// Wear from use (2026-12-09, Jack's notes: the range looked clean and new). Fixed seed, so the same every run.
	auto AddDecal = [this, &Placed](UMaterialInterface* M, const FVector& At, const FRotator& Facing, const FVector& Size) -> UDecalComponent*
	{
		UDecalComponent* Dc = NewObject<UDecalComponent>(this);
		Dc->SetDecalMaterial(M);
		Dc->DecalSize = Size;
		Dc->SetUsingAbsoluteLocation(true);
		Dc->SetUsingAbsoluteRotation(true);
		Dc->SetWorldLocationAndRotation(At, Facing);
		Dc->RegisterComponent();
		AddInstanceComponent(Dc);
		++Placed;
		return Dc;
	};
	// Muzzle-blast soot on the booth dividers at firing-line height (replaces the old dark Oil decals at the wall base
	// that projected black blobs onto the floor seam).
	if (UMaterialInterface* DividerSoot = ScannedOverride(TEXT("MI_Decal_MuzzleSoot")))
	{
		for (const UStaticMeshComponent* D : Dividers)
		{
			const FVector L = D->GetComponentLocation();
			const FVector E = HalfSize(D);
			for (const float Side : { -1.f, 1.f })
			{
				const float Sz = R.FRandRange(28.f, 44.f);
				AddDecal(DividerSoot, FVector(L.X + E.X - R.FRandRange(18.f, 36.f), L.Y + Side * (E.Y + 1.f), R.FRandRange(126.f, 142.f)),
					FRotator(0.f, Side > 0.f ? -90.f : 90.f, 0.f), FVector(4.f, Sz, Sz * 0.75f));
			}
		}
	}
	// Powder marks on the shelves where the guns and magazines go down.
	if (UMaterialInterface* Soot = ScannedOverride(TEXT("MI_Decal_MuzzleSoot")))
	{
		for (const UStaticMeshComponent* S : Shelves)
		{
			const FVector Top = S->GetComponentLocation() + FVector(0.f, 0.f, HalfSize(S).Z);
			const float Sz = R.FRandRange(5.f, 9.f);
			AddDecal(Soot, Top + FVector(R.FRandRange(-6.f, 8.f), R.FRandRange(-40.f, 40.f), 0.f),
				FRotator(-90.f, R.FRandRange(0.f, 360.f), 0.f), FVector(1.5f, Sz, Sz * R.FRandRange(0.6f, 1.f)));   // 1.5 cm deep: not through the 4 cm shelf onto its underside
		}
	}
	// Old hits (2026-12-11, R0-36: the spall decal drew neat clusters of pale rings): lead splashes on the deflector, strays in
	// the block walls and the overhead sheets. Same pictures as fresh hits (ULFImpactDebrisSubsystem).
	if (ULFImpactDebrisSubsystem* Marks = World->GetSubsystem<ULFImpactDebrisSubsystem>(); Marks && Deflector)
	{
		FVector N = Deflector->GetUpVector();
		N = N.X > 0.f ? -N : N;   // the face towards the shooters
		const FVector Ext = HalfSize(Deflector), C = Deflector->GetComponentLocation();
		const FVector Ax = Deflector->GetForwardVector(), Ay = Deflector->GetRightVector();
		for (int32 k = 0; k < 70; ++k)
		{
			// Thickest behind each lane's target, thinning out around it.
			const float Lane = -375.f + 150.f * R.RandRange(0, 5);
			const FVector At = C + N * Ext.Z + Ay * FMath::Clamp(Lane + 45.f * (R.FRand() + R.FRand() + R.FRand() - 1.5f) - C.Y, -Ext.Y, Ext.Y)
				+ Ax * FMath::Clamp(0.5f * Ext.X * (R.FRand() + R.FRand() - 1.f), -Ext.X, Ext.X);
			Placed += Marks->AddMark(ELFImpactMark::Steel, At, N, R.FRandRange(5.f, 12.f), R, this) ? 1 : 0;
		}
		for (int32 k = 0; k < 14; ++k)
		{
			const float Side = k & 1 ? 1.f : -1.f;
			Placed += Marks->AddMark(ELFImpactMark::Concrete, FVector(R.FRandRange(500.f, 2500.f), Side * (Ext.Y + 2.f), R.FRandRange(60.f, 240.f)),
				FVector(0.f, -Side, 0.f), R.FRandRange(6.f, 11.f), R, this) ? 1 : 0;
		}
		for (const UStaticMeshComponent* O : Overheads)
		{
			FVector Down = O->GetUpVector();
			Down = Down.Z > 0.f ? -Down : Down;
			const FVector E = HalfSize(O);
			for (int32 k = 0; k < 2; ++k)
			{
				Placed += Marks->AddMark(ELFImpactMark::SheetMetal, O->GetComponentLocation() + Down * (E.Z + 1.5f) + O->GetRightVector() * R.FRandRange(-E.Y, E.Y) * 0.9f
					+ O->GetForwardVector() * R.FRandRange(-E.X, E.X) * 0.7f, Down, R.FRandRange(4.f, 6.f), R, this) ? 1 : 0;
			}
		}
	}
	// Yellow-and-black tape along the firing line, where the texture set has it (repeats every 10 cm along the line).
	if (UMaterialInterface* Tape = ScannedOverride(TEXT("MI_Decal_FiringLineTape")); Tape && Deflector)
	{
		const float HalfW = HalfSize(Deflector).Y;
		UDecalComponent* Dc = AddDecal(Tape, FVector(0.f, 0.f, 0.f), FRotator(-90.f, 0.f, 0.f), FVector(6.f, HalfW, 5.f));
		if (UMaterialInstanceDynamic* MID = Dc->CreateDynamicMaterialInstance())
		{
			MID->SetScalarParameterValue(TEXT("TileU"), 2.f * HalfW / 10.f);
		}
	}
	// Old brass the sweepers missed (2026-12-11, R0-43: more of it, where it really ends up): forward of the shelves, along the
	// dividers' feet, thinning out behind the booths.
	UStaticMesh* Cyl = LoadIfPresent<UStaticMesh>(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* Cube = LoadIfPresent<UStaticMesh>(TEXT("/Engine/BasicShapes/Cube.Cube"));
	// LFRangeR9. Two cosmetic batches, created once. Preserve the existing collision and light actors.
    UMaterialInterface* R9Steel = GetNetMode() == NM_DedicatedServer ? nullptr : LFRangeR9::Finish(TEXT("M_R9_Hardware"));
    if (R9Steel && Cube && Cyl)
    {
        UInstancedStaticMeshComponent* R9Boxes = MakeISM(Cube, NAME_None, false);
        UInstancedStaticMeshComponent* R9Caps = MakeISM(Cyl, NAME_None, false);
        OverrideAll(R9Boxes, R9Steel);
        OverrideAll(R9Caps, R9Steel);
        TArray<FTransform> R9Bars, R9Bolts;
        auto R9Box = [&R9Bars](FVector At9, FVector Span9)
        {
            R9Bars.Emplace(FQuat::Identity, At9, Span9 * 0.01);
        };
        // Powder-coated shoes, washers and cap heads on the two free uprights.
        const double R9Outer = Plywood ? 3.75 + Plywood->GetBounds().BoxExtent.Z + Plywood->GetBoundingBox().Max.Z : 3.55;
        for (const UStaticMeshComponent* R9D : Dividers)
        {
            const FVector R9C = R9D->GetComponentLocation();
            const FVector R9E = HalfSize(R9D);
            const double R9Floor = MatMesh ? MatMesh->GetBoundingBox().GetSize().Z + 0.1 : 0.0;
            for (const double R9Sign : {-1.0, 1.0})
            {
                const double R9X = R9C.X + R9Sign * (R9E.X + 1.0);
                const double R9Z = R9Sign < 0 ? R9Floor : 0.0;
                R9Box(FVector(R9X,R9C.Y,R9Z+0.32),FVector(11.0,2*R9Outer+11.0,0.72));
                R9Box(FVector(R9X,R9C.Y,R9Z+5.3),FVector(3.65,2*R9Outer+0.85,9.4));
                for (const double R9Side : {-1.0,1.0})
                {
                    const double R9Y = R9C.Y + R9Side*(R9Outer+2.85);
                    R9Bolts.Emplace(FQuat::Identity,FVector(R9X,R9Y,R9Z+0.79),FVector(0.024,0.024,0.0025));
                    R9Bolts.Emplace(FQuat::Identity,FVector(R9X,R9Y,R9Z+1.16),FVector(0.014,0.014,0.005));
                }
                for (const double R9H : {17.0,89.0,173.0})
                {
                    R9Bolts.Emplace(FRotator(90,0,0).Quaternion(),FVector(R9X+R9Sign*1.36,R9C.Y,R9H),FVector(0.012,0.012,0.0024));
                }
            }
        }
        // Snap-in center rail and two retaining bands just below each diffuser.
        for (TActorIterator<AActor> R9It(World); R9It; ++R9It)
        {
            if (!R9It->ActorHasTag(TEXT("RangeFixture"))) { continue; }
            const FVector R9P = R9It->GetActorLocation();
            R9Box(R9P + FVector(0,0,-7.08), FVector(126.0,1.35,0.30));
            for (const double R9End : {-1.0,1.0})
            {
                R9Box(R9P + FVector(55.0*R9End,0,-7.27), FVector(1.2,13.0,0.26));
                for (const double R9Edge : {-1.0,1.0})
                {
                    R9Box(R9P + FVector(55.0*R9End,6.42*R9Edge,-6.2), FVector(1.2,0.36,2.15));
                }
            }
        }
        if (R9Bars.Num()) { R9Boxes->AddInstances(R9Bars, false, true); }
        if (R9Bolts.Num()) { R9Caps->AddInstances(R9Bolts, false, true); }
        UE_LOG(LogTemp, Display, TEXT("LIVE FEED: R9 range detail %d bars %d fasteners"), R9Bars.Num(), R9Bolts.Num());
    }
    if (Cyl && Shelves.Num() > 0)
	{
		UInstancedStaticMeshComponent* I = MakeISM(Cyl, NAME_None, false);
		OverrideAll(I, LoadIfPresent<UMaterialInterface>(TEXT("/Game/LiveFeed/Weapon/M_Brass.M_Brass")));
		for (int32 k = 0; k < 170; ++k)
		{
			const FVector Sl = Shelves[R.RandRange(0, Shelves.Num() - 1)]->GetComponentLocation();
			FVector At(0.f, 0.f, 0.5f);
			const float Where = R.FRand();
			if (Where < 0.55f)        // thrown forward and to the right, rolled a little
			{
				At.X = Sl.X + 30.f + 130.f * R.FRand() * R.FRand();
				At.Y = Sl.Y + R.FRandRange(-70.f, 75.f);
			}
			else if (Where < 0.85f)   // against a divider's foot, on the mat
			{
				At = FVector(Sl.X - R.FRandRange(15.f, 120.f), Sl.Y + (R.FRand() < 0.7f ? 68.f : -68.f) + R.FRandRange(-3.f, 2.f), 1.9f);
			}
			else
			{
				At.X = Sl.X - R.FRandRange(150.f, 330.f);
				At.Y = Sl.Y + R.FRandRange(-75.f, 75.f);
			}
			// 9 mm case: ~1 cm across, 1.9 cm long, lying on its side.
			I->AddInstance(FTransform(FRotator(90.f, R.FRandRange(0.f, 360.f), 0.f), At, FVector(0.0098f, 0.0098f, 0.019f)), true);
			++Placed;
		}
	}
	// Scraps of target paper and card: under the targets, and blown along the line.
	if (Cube)
	{
		TArray<FVector> Feet;
		for (TActorIterator<ALFRangeTarget> It(World); It; ++It)
		{
			Feet.Add(It->GetActorLocation());
		}
		for (int32 Kind = 0; Kind < 2 && Feet.Num(); ++Kind)
		{
			UInstancedStaticMeshComponent* I = MakeISM(Cube, NAME_None, false);
			if (UMaterialInterface* Base = LoadIfPresent<UMaterialInterface>(TEXT("/Game/LiveFeed/Weapon/M_Debris.M_Debris")))
			{
				UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
				M->SetVectorParameterValue(TEXT("Color"), Kind ? FLinearColor(0.30f, 0.21f, 0.13f) : FLinearColor(0.52f, 0.505f, 0.46f));
				I->SetMaterial(0, M);
			}
			for (int32 k = 0; k < (Kind ? 22 : 58); ++k)
			{
				const FVector F = Feet[R.RandRange(0, Feet.Num() - 1)];
				const bool bLine = !Kind && k % 4 == 0;
				const float Big = R.FRand() * R.FRand();
				const FVector At(bLine ? R.FRandRange(10.f, 260.f) : F.X + R.FRandRange(-60.f, 110.f), F.Y + R.FRandRange(-60.f, 60.f), 0.15f + 0.25f * Big);
				I->AddInstance(FTransform(FRotator(R.FRandRange(-5.f, 5.f), R.FRandRange(0.f, 360.f), R.FRandRange(-5.f, 5.f)), At,
					FVector(0.008f + 0.045f * Big, 0.005f + 0.03f * Big, Kind ? 0.002f : 0.0004f)), true);
				++Placed;
			}
		}
	}
	return Placed;
}

ALFRangeManager* ALFRangeManager::Find(const UWorld* World)
{
	if (World)
	{
		for (TActorIterator<ALFRangeManager> It(const_cast<UWorld*>(World)); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void ALFRangeManager::BeginPlay()
{
	Super::BeginPlay();
	// Indoors: the sky light capped, and a thin height fog whose volumetric part catches the strips' light.
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		TArray<USkyLightComponent*> Skies;
		It->GetComponents(Skies);
		for (USkyLightComponent* Sky : Skies)
		{
			if (Sky->Intensity > IndoorSkyLightMax)
			{
				Sky->SetIntensity(IndoorSkyLightMax);
			}
		}
	}
	if (RangeFogDensity > 0.f && GetNetMode() != NM_DedicatedServer)
	{
		UExponentialHeightFogComponent* Fog = nullptr;
		for (TActorIterator<AExponentialHeightFog> It(GetWorld()); It && !Fog; ++It)
		{
			Fog = It->GetComponent();
		}
		if (!Fog)
		{
			FActorSpawnParameters P;
			P.ObjectFlags |= RF_Transient;
			if (AExponentialHeightFog* F = GetWorld()->SpawnActor<AExponentialHeightFog>(FVector(0.f, 0.f, 0.f), FRotator::ZeroRotator, P))
			{
				Fog = F->GetComponent();
			}
		}
		if (Fog)
		{
			Fog->SetFogDensity(RangeFogDensity);
			Fog->SetFogHeightFalloff(0.05f);
			Fog->SetFogInscatteringColor(FLinearColor(0.004f, 0.004f, 0.0045f));
			Fog->SetVolumetricFog(true);
			Fog->SetVolumetricFogScatteringDistribution(RangeFogScattering);
			Fog->SetVolumetricFogDistance(3000.f);
		}
	}
	const FVector2D TubeAt(FailingTubeNear);
	float TubeLightDist = 60.f, TubeFixtureDist = 60.f;   // nearest within 60 cm
	AActor* TubeLightActor = nullptr;
	UTextureLightProfile* Profile = FixtureProfile.LoadSynchronous();
	// The dead tube: the light and the strip nearest DeadTubeNear (within 60 cm).
	AActor* DeadLight = nullptr;
	AActor* DeadFixture = nullptr;
	if (bDeadTube)
	{
		float BestL = 60.f, BestF = 60.f;
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			const float D = FVector2D::Distance(FVector2D(It->GetActorLocation()), FVector2D(DeadTubeNear));
			if (It->ActorHasTag(TEXT("RangeLight")) && D < BestL) { BestL = D; DeadLight = *It; }
			if (It->ActorHasTag(TEXT("RangeFixture")) && D < BestF) { BestF = D; DeadFixture = *It; }
		}
	}
	UMaterialInterface* R9Lens = GetNetMode() == NM_DedicatedServer ? nullptr : LFRangeR9::Finish(TEXT("M_R9_Diffuser"));
    FRandomStream FixtureRandom(4417);
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const float D = FVector2D::Distance(FVector2D(It->GetActorLocation()), TubeAt);
		if (It->ActorHasTag(TEXT("RangeLight")) && *It == DeadLight)
		{
			TArray<ULightComponent*> Lights;
			It->GetComponents(Lights);
			for (ULightComponent* L : Lights)
			{
				L->SetVisibility(false);
				DeadLights.Add(L);
			}
			continue;
		}
		if (It->ActorHasTag(TEXT("RangeLight")))
		{
			TArray<ULightComponent*> Lights;
			It->GetComponents(Lights);
			for (ULightComponent* L : Lights)
			{
				if (Profile)
				{
					L->SetIESTexture(Profile);
				}
				// Brighter at the firing line, dimmer downrange, no two fixtures quite alike.
				const float Along = FMath::Clamp(float(It->GetActorLocation().X) / FixtureFalloffCm, 0.f, 1.f);
				const float Scale = FMath::Lerp(FixtureFalloff.X, FixtureFalloff.Y, Along)
					* (1.f + FixtureRandom.FRandRange(-FixtureVariation, FixtureVariation));
				L->SetIntensity(L->Intensity * Scale);
				if (ContactShadowCm > 0.f && It->GetActorLocation().X <= ContactShadowRangeCm)
				{
					L->ContactShadowLength = ContactShadowCm;
					L->ContactShadowLengthInWS = true;
					L->MarkRenderStateDirty();
				}
				if (ULocalLightComponent* Local = Cast<ULocalLightComponent>(L); Local && RangeLightRadiusCm > 0.f)
				{
					Local->SetAttenuationRadius(RangeLightRadiusCm);
				}
				const float Kelvin = FixtureKelvin(It->GetActorLocation());
				if (Kelvin > 0.f)
				{
					L->SetUseTemperature(true);
					L->SetTemperature(Kelvin);
				}
				AddCeilingGlow(*It, L, Kelvin);
				if (URectLightComponent* Rect = Cast<URectLightComponent>(L))
				{
					if (RangeLightSourceCm.X > 0.f)
					{
						Rect->SetSourceWidth(RangeLightSourceCm.X);
						Rect->SetSourceHeight(RangeLightSourceCm.Y);
					}
					if (RangeLightBarnDoorDeg > 0.f)
					{
						Rect->SetBarnDoorAngle(RangeLightBarnDoorDeg);
					}
				}
			}
			if (bFailingTube && D < TubeLightDist)
			{
				TubeLightDist = D;
				TubeLightActor = *It;
			}
		}
		if (!It->ActorHasTag(TEXT("RangeFixture")))
		{
			continue;
		}
		TArray<UStaticMeshComponent*> Meshes;
		It->GetComponents(Meshes);
		for (UStaticMeshComponent* M : Meshes)
		{
			// The rect lights already light the room. As Lumen emitters too, the diffusers went on lighting the ceiling from its
			// cache long after they were switched off (2026-12-11, R0-39: a bright ceiling with no source).
			if (R9Lens) { M->SetMaterial(0, R9Lens); }
            M->SetAffectDynamicIndirectLighting(false);
			if (UMaterialInstanceDynamic* MID = M->CreateAndSetMaterialInstanceDynamic(0))
			{
				if (*It == DeadFixture)
				{
					MID->SetScalarParameterValue(TEXT("Emissive"), 0.f);
					DeadMIDs.Add(MID);
					continue;
				}
				FixtureMIDs.Add(MID);
				if (const float Kelvin = FixtureKelvin(It->GetActorLocation()); Kelvin > 0.f)
				{
					// The tint its light has, held near white: the tubes clip.
					FLinearColor C = FLinearColor::MakeFromColorTemperature(Kelvin);
					C = FMath::Lerp(FLinearColor::White, C / FMath::Max3(C.R, C.G, C.B), 0.6f);
					MID->SetVectorParameterValue(TEXT("Color"), C);
				}
				if (bFailingTube && D < TubeFixtureDist)
				{
					TubeFixtureDist = D;
					TubeMID = MID;
				}
			}
		}
	}
	if (TubeLightActor)
	{
		TArray<ULightComponent*> Lights;
		TubeLightActor->GetComponents(Lights);
		for (ULightComponent* L : Lights)
		{
			TubeLights.Add(L);
			TubeBaseIntensity.Add(L->Intensity);
		}
		for (UPointLightComponent* G : CeilingGlow)
		{
			if (G && FVector2D::Distance(FVector2D(G->GetComponentLocation()), FVector2D(TubeLightActor->GetActorLocation())) < 30.f)
			{
				TubeLights.Add(G);
				TubeBaseIntensity.Add(G->Intensity);
			}
		}
		SetActorTickEnabled(GetNetMode() != NM_DedicatedServer);
	}
	if (ULFGunSmokeSubsystem* Smoke = GetWorld()->GetSubsystem<ULFGunSmokeSubsystem>())
	{
		Smoke->SetAmbient(AirCurrentCmS, bIndoor);
	}
	if (bExitSign && GetNetMode() != NM_DedicatedServer)
	{
		PlaceExitSign();
	}
	SetNight(bStartInNightMode);
	if (bScannedProps)
	{
		UE_LOG(LogTemp, Log, TEXT("LIVE FEED: %d scanned props on the range"), DressRange());
	}
	if (bScannedSurfaces && GetNetMode() != NM_DedicatedServer)
	{
		const int32 N = ApplyScannedSurfaces(GetWorld());
		UE_LOG(LogTemp, Log, TEXT("LIVE FEED: scanned surfaces on %d range slots"), N);
	}

	if (bSpawnTestSuspect && HasAuthority() && !TActorIterator<ALFTestSuspect>(GetWorld()))
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		GetWorld()->SpawnActor<ALFTestSuspect>(SuspectLocation, FRotator(0.f, SuspectYaw, 0.f), Params);
	}
}

float ALFRangeManager::FixtureKelvin(const FVector& At) const
{
	for (const FVector& Odd : OddFixtures)
	{
		if (FVector2D::Distance(FVector2D(Odd), FVector2D(At)) < 60.f)
		{
			return Odd.Z;
		}
	}
	return RangeLightKelvin;
}

void ALFRangeManager::AddCeilingGlow(const AActor* Fixture, const ULightComponent* Light, float Kelvin)
{
	const FVector At = Fixture->GetActorLocation();
	if (CeilingGlowLumens <= 0.f || At.X > CeilingGlowRangeCm || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UPointLightComponent* G = NewObject<UPointLightComponent>(this);
	G->SetMobility(EComponentMobility::Movable);
	G->SetUsingAbsoluteLocation(true);
	G->SetUsingAbsoluteRotation(true);
	G->SetIntensityUnits(ELightUnits::Lumens);
	G->SetIntensity(CeilingGlowLumens);
	G->SetUseTemperature(true);
	G->SetTemperature(Kelvin > 0.f ? Kelvin : 4400.f);
	G->SetAttenuationRadius(190.f);
	G->SetSourceRadius(4.f);
	G->SetSourceLength(105.f);
	G->SetSpecularScale(0.f);
	G->SetAffectGlobalIllumination(false);
	G->SetVolumetricScatteringIntensity(0.f);
	G->SetCastShadows(false);
	// A tube's length runs along its Z: laid down along the strip (the fixtures' long side is X).
	G->SetWorldLocationAndRotation(At - FVector(0.f, 0.f, 8.f), FRotator(90.f, 0.f, 0.f));
	G->RegisterComponent();
	CeilingGlow.Add(G);
}

void ALFRangeManager::SetNight(bool bInNight)
{
	bNight = bInNight;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("RangeLight")))
		{
			TArray<ULightComponent*> Lights;
			It->GetComponents(Lights);
			for (ULightComponent* L : Lights)
			{
				L->SetVisibility(!bNight && !DeadLights.Contains(L));
			}
		}
	}
	for (UPointLightComponent* G : CeilingGlow)
	{
		if (G)
		{
			G->SetVisibility(!bNight);
		}
	}
	for (UMaterialInstanceDynamic* MID : FixtureMIDs)
	{
		MID->SetScalarParameterValue(TEXT("Emissive"), bNight ? 0.f : FixtureEmissive);
	}
}

void ALFRangeManager::PlaceExitSign()
{
	// On the back wall behind the firing line, found by a trace towards -X from ExitSignFrom.
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(LFExitSign), false, this);
	const FVector From = ExitSignFrom;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, From, From - FVector(3000.f, 0.f, 0.f), ECC_Visibility, Q))
	{
		return;
	}
	const FVector N = Hit.ImpactNormal.GetSafeNormal();
	const FRotator Facing = N.Rotation();
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LiveFeed/Weapon/M_Debris.M_Debris"));
	bool bMapSign = false;   // the map's own sign (Scripts/range_set_dressing.py) has the lettering: only its glow is added
	for (TActorIterator<AActor> It(GetWorld()); It && !bMapSign; ++It)
	{
		bMapSign = It->ActorHasTag(TEXT("RangeExitSign"));
	}
	if (Cube && !bMapSign)
	{
		// The sign box: 36 x 14 cm, 4 cm deep; a red glowing face.
		UStaticMeshComponent* Sign = NewObject<UStaticMeshComponent>(this, TEXT("ExitSign"));
		Sign->SetStaticMesh(Cube);
		Sign->SetMobility(EComponentMobility::Movable);
		Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Sign->SetCastShadow(false);
		Sign->SetWorldLocationAndRotation(Hit.ImpactPoint + N * 2.f, Facing);
		Sign->SetWorldScale3D(FVector(0.04f, 0.36f, 0.14f));
		Sign->RegisterComponent();
		if (Mat)
		{
			UMaterialInstanceDynamic* MID = Sign->CreateAndSetMaterialInstanceDynamic(0);
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.25f, 0.02f, 0.02f));
			MID->SetVectorParameterValue(TEXT("Emissive"), FLinearColor(40.f, 1.5f, 0.8f));
		}
	}
	UPointLightComponent* Glow = NewObject<UPointLightComponent>(this, TEXT("ExitSignLight"));
	Glow->SetMobility(EComponentMobility::Movable);
	Glow->SetIntensityUnits(ELightUnits::Lumens);
	Glow->SetIntensity(ExitSignLumens);
	Glow->SetLightColor(FLinearColor(1.f, 0.06f, 0.03f));
	Glow->SetAttenuationRadius(900.f);
	Glow->SetSourceRadius(12.f);
	Glow->SetCastShadows(false);
	Glow->SetWorldLocation(Hit.ImpactPoint + N * 15.f);
	Glow->RegisterComponent();
}

float ALFRangeManager::AdvanceFailingTube(float Dt)
{
	// A tube on its way out: steady for a few seconds, then a burst of 1-5 quick drop-outs (40-140 ms, down to
	// 5-45 %), each followed by a short recovery (30-180 ms), sometimes a slow dim-and-recover.
	TubeTimer -= Dt;
	while (TubeTimer <= 0.f)
	{
		if (bTubeDropped)
		{
			bTubeDropped = false;
			TubeLevel = 1.f;
			TubeTimer += TubeDropsLeft > 0 ? TubeRandom.FRandRange(0.03f, 0.18f)
				: TubeRandom.FRandRange(FailingTubeQuietSeconds.X, FailingTubeQuietSeconds.Y);
		}
		else
		{
			if (TubeDropsLeft <= 0)
			{
				TubeDropsLeft = TubeRandom.RandRange(1, 5);
			}
			--TubeDropsLeft;
			bTubeDropped = true;
			TubeLevel = TubeRandom.FRand() < 0.15f ? TubeRandom.FRandRange(0.55f, 0.75f) : TubeRandom.FRandRange(0.05f, 0.45f);
			TubeTimer += TubeLevel > 0.5f ? TubeRandom.FRandRange(0.25f, 0.6f) : TubeRandom.FRandRange(0.04f, 0.14f);
		}
	}
	return TubeLevel;
}

void ALFRangeManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Level = bNight ? 0.f : AdvanceFailingTube(DeltaSeconds);
	if (bNight)
	{
		return;
	}
	for (int32 i = 0; i < TubeLights.Num(); ++i)
	{
		if (TubeLights[i])
		{
			TubeLights[i]->SetIntensity(TubeBaseIntensity[i] * Level);
		}
	}
	if (TubeMID)
	{
		TubeMID->SetScalarParameterValue(TEXT("Emissive"), FixtureEmissive * Level);
	}
}

void ALFRangeManager::ResetTargets()
{
	for (TActorIterator<ALFRangeTarget> It(GetWorld()); It; ++It)
	{
		It->ClearHoles();
	}
	for (TActorIterator<ALFTestSuspect> It(GetWorld()); It; ++It)
	{
		It->Revive();
	}
}
