#include "Weapon/LFBallistics.h"

#include "Components/SkinnedMeshComponent.h"
#include "Components/DecalComponent.h"
#include "Materials/MaterialInstance.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Range/LFRangeTarget.h"
#include "Weapon/LFWeaponProfile.h"

namespace LFBallistics
{
	constexpr float RefDiameterMm = 9.02f;
	constexpr float AirDensity = 1.225f;
	constexpr float GravityCmS2 = -980.f;
}

// ------------------------------------------------------------------------------------------------------------------
// Materials. Resistance is J/cm for the 9 mm FMJ reference at 350 m/s; depths below are for that bullet [E: tuned to
// published gel / board / wall tests, see Weapon/README.md].

const FLFBallisticMaterialProps& FLFBallisticMaterialProps::Get(ELFBallisticMaterial M)
{
	static const FLFBallisticMaterialProps Table[] = {
		//  Resist  Skin   MaxSolid Crit  Keep  Scatter Deflect DmgPerJ Tumbles
		{ 4000.f, 0.f,   0.f,   15.f, 0.55f, 3.f,  0.f,  0.05f, false },  // Concrete: ~2 mm crater, glances under ~15 deg
		{   45.f, 1.27f, 0.f,    3.f, 0.40f, 4.f,  1.5f, 0.05f, false },  // Drywall: 1/2" panels, ~15 cm of gypsum to stop
		{   35.f, 0.f,   0.f,    6.f, 0.40f, 4.f,  2.f,  0.05f, false },  // Wood: ~20 cm of pine to stop
		{  200.f, 0.5f,  0.f,    8.f, 0.40f, 5.f,  4.f,  0.05f, false },  // Glass: a pane costs ~20%, turns the bullet a few deg
		{ 2000.f, 0.08f, 0.f,   20.f, 0.60f, 3.f,  3.f,  0.05f, false },  // SheetMetal: 0.8 mm car skin ~33% per skin
		{20000.f, 0.f,   0.f,   35.f, 0.50f, 6.f,  0.f,  0.05f, false },  // Steel plate: stops, glances under ~35 deg
		{   10.5f, 0.f,  35.f,   0.f, 0.f,   0.f,  3.f,  0.15f, true  },  // Flesh: ~65 cm (gel) to stop; one part at a time
		{   25.f, 0.f,   0.f,    0.f, 0.f,   0.f,  6.f,  0.05f, false },  // Rubber berm/baffle: ~27 cm to stop
		{    1.f, 0.05f, 0.f,    0.f, 0.f,   0.f,  0.f,  0.05f, false },  // Paper/cardboard
		{  420.f, 0.8f,  0.f,    8.f, 0.40f, 5.f,  4.f,  0.05f, false },  // Ceramic: a tile or a toilet wall breaks and costs ~a third
		{    4.f, 0.2f,  0.f,    0.f, 0.f,   0.f,  0.5f, 0.05f, false },  // Fabric: two layers of cloth, nothing to speak of
		{   60.f, 0.3f,  0.f,    4.f, 0.40f, 4.f,  2.f,  0.05f, false },  // Plastic: a 3 mm housing
		{ 4000.f, 0.f,   0.f,   15.f, 0.55f, 3.f,  0.f,  0.05f, false },  // Water: a film on asphalt, so as concrete
	};
	static_assert(UE_ARRAY_COUNT(Table) == int32(ELFBallisticMaterial::Count), "one row per material");
	return Table[FMath::Clamp(int32(M), 0, int32(ELFBallisticMaterial::Count) - 1)];
}

// ------------------------------------------------------------------------------------------------------------------
// Ammunition

FLFAmmo FLFAmmo::FromProfile(const ULFWeaponProfile& P)
{
	FLFAmmo A;
	A.MassGrams = P.BulletMassGrams;
	A.DiameterMm = P.BulletDiameterMm;
	A.MuzzleVelocityMps = P.MuzzleVelocityMps;
	A.DragCoefficient = P.DragCoefficient;
	A.CoreHardness = P.CoreHardness;
	A.TumbleFactor = P.TumbleFactor;
	return A;
}

FLFAmmo FLFAmmo::Pistol9mm()
{
	return FromProfile(*GetDefault<ULFPistolProfile>());
}

FLFAmmo FLFAmmo::Rifle556()
{
	return FromProfile(*GetDefault<ULFWeaponProfile>());
}

float FLFAmmo::AreaM2() const
{
	const float R = DiameterMm * 0.0005f;
	return PI * R * R;
}

float FLFAmmo::DragK() const
{
	return 0.5f * LFBallistics::AirDensity * DragCoefficient * AreaM2() / FMath::Max(MassKg(), 1e-5f);
}

float FLFAmmo::AreaRatio() const
{
	return FMath::Square(DiameterMm / LFBallistics::RefDiameterMm);
}

// ------------------------------------------------------------------------------------------------------------------
// One bullet

void FLFBullet::Launch(const FLFAmmo& InAmmo, const FVector& Start, const FVector& Dir, int32 Seed)
{
	Ammo = InAmmo;
	Pos = Start;
	Vel = Dir.GetSafeNormal() * Ammo.MuzzleVelocityMps * 100.f;
	Rng.Initialize(Seed);
}

float FLFBullet::EnergyAfter(float E0, float Cm, float A, float ERef)
{
	if (A <= 0.f)
	{
		return E0;
	}
	return float((double(E0) + ERef) * FMath::Exp(-double(A) * Cm / ERef) - ERef);
}

float FLFBullet::DepthToStop(float E0, float A, float ERef)
{
	return A <= 0.f ? UE_BIG_NUMBER : ERef / A * FMath::Loge(1.f + FMath::Max(E0, 0.f) / ERef);
}

float FLFBullet::CuttingTerm(ELFBallisticMaterial M) const
{
	const FLFBallisticMaterialProps& P = FLFBallisticMaterialProps::Get(M);
	return 0.5f * P.ResistanceJPerCm * Ammo.AreaRatio() * Ammo.CoreHardness * ResistMul * (P.bTumbles ? Ammo.TumbleFactor : 1.f);
}

void FLFBullet::SetEnergy(float E, const FVector& Dir)
{
	const float V = FMath::Sqrt(2.f * FMath::Max(E, 0.f) / Ammo.MassKg());
	Vel = Dir.GetSafeNormal() * V * 100.f;
}

FVector FLFBullet::Scatter(const FVector& Dir, float ConeDeg)
{
	return ConeDeg > 0.f ? Rng.VRandCone(Dir, FMath::DegreesToRadians(ConeDeg)) : Dir;
}

void FLFBullet::Advance(float Dt, FLFTraceFn Trace, TArray<FLFBulletEvent>& OutEvents)
{
	float Left = Dt;
	while (Left > 1e-6f && !bDone)
	{
		const float H = FMath::Min(SubstepSeconds, Left);
		Left -= H;

		// Gravity and quadratic drag (k is per metre; in cm the same law is k/100).
		const float K = Ammo.DragK() * 0.01f * DragMul;
		const float Speed = Vel.Size();
		Vel += (FVector(0.f, 0.f, LFBallistics::GravityCmS2) - Vel * (K * Speed)) * H;

		float Travel = Vel.Size() * H;
		FVector From = Pos;
		for (int32 Guard = 0; Guard < 8 && Travel > 0.01f && !bDone; ++Guard)
		{
			const FVector D = Vel.GetSafeNormal();
			const FVector To = From + D * Travel;
			FLFSurfaceHit S;
			if (!Trace(From, To, S))
			{
				Pos = To;
				DistanceCm += Travel;
				break;
			}
			const float Used = FVector::Dist(From, S.Point);
			DistanceCm += Used;
			const float Before = SpeedMps();
			Resolve(S, OutEvents);
			// The rest of this step, at the new speed and direction.
			Travel = (Travel - Used) * (Before > 0.f ? SpeedMps() / Before : 0.f);
			From = Pos;
		}

		Age += H;
		if (Age >= MaxSeconds || SpeedMps() < MinSpeedMps)
		{
			bDone = true;
		}
	}
}

void FLFBullet::Resolve(const FLFSurfaceHit& S, TArray<FLFBulletEvent>& OutEvents)
{
	const FLFBallisticMaterialProps& M = FLFBallisticMaterialProps::Get(S.Material);
	const FVector D = Vel.GetSafeNormal();
	FVector N = S.Normal.GetSafeNormal();
	if (N.IsNearlyZero())
	{
		N = -D;
	}
	if ((D | N) > 0.f)
	{
		N = -N;   // keep the normal facing the bullet
	}
	const float SpeedIn = SpeedMps();
	const float E = EnergyJ();
	const float GrazeDeg = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(float(-(D | N)), 0.f, 1.f)));

	FLFBulletEvent Ev;
	Ev.Material = S.Material;
	Ev.Point = S.Point;
	Ev.Normal = N;
	Ev.Dir = D;
	Ev.SpeedInMps = SpeedIn;
	Ev.Hit = S.Hit;

	// Ricochet: certain below half the critical angle, then less and less likely up to it.
	if (Ricochets < MaxRicochets && M.RicochetCriticalDeg > 0.f && GrazeDeg < M.RicochetCriticalDeg)
	{
		const float Half = M.RicochetCriticalDeg * 0.5f;
		const float Chance = GrazeDeg <= Half ? 1.f : 1.f - (GrazeDeg - Half) / Half;
		if (Rng.FRand() < Chance)
		{
			const float Keep = M.RicochetEnergyKeep * (1.f - 0.5f * GrazeDeg / M.RicochetCriticalDeg);
			// Ricochets leave flatter than they arrive (about 0.6 x the incidence), with some scatter.
			const FVector T = (D - (D | N) * N).GetSafeNormal();
			const float OutRad = FMath::DegreesToRadians(GrazeDeg * 0.6f);
			FVector OutDir = Scatter((T * FMath::Cos(OutRad) + N * FMath::Sin(OutRad)).GetSafeNormal(), M.RicochetScatterDeg);
			const float Up = OutDir | N;
			if (Up < 0.01f)
			{
				OutDir = (OutDir + N * (0.01f - Up)).GetSafeNormal();
			}
			SetEnergy(E * Keep, OutDir);
			Pos = S.Point + N * 0.1f;
			++Ricochets;
			DragMul *= 1.5f;   // a flattened, tumbling bullet
			ResistMul *= 1.3f;
			Ev.Kind = ELFBulletEventKind::Ricochet;
			Ev.SpeedOutMps = SpeedMps();
			Ev.EnergyJ = E * (1.f - Keep);
			OutEvents.Add(Ev);
			return;
		}
	}

	// Penetration. Work out how much material lies in the way and where the far side is.
	float Through = -1.f;   // < 0: it cannot come out (thick, or no far side found)
	bool bTwoSkins = false;
	FVector ExitAt = S.Point;
	FVector ExitN = D;
	if (M.SkinCm > 0.f && (S.ExitCm < 0.f || S.ExitCm > 2.f * M.SkinCm))
	{
		if (S.ExitCm < 0.f)
		{
			Through = M.SkinCm;   // a single sheet (a plane, a pane with no back face)
			ExitAt = S.Point + D * M.SkinCm;
		}
		else
		{
			Through = 2.f * M.SkinCm;   // hollow: the near skin, air, the far skin
			bTwoSkins = true;
			ExitAt = S.Point + D * S.ExitCm;
			ExitN = S.ExitNormal.IsNearlyZero() ? D : S.ExitNormal;
		}
	}
	else if (S.ExitCm >= 0.f)
	{
		Through = M.MaxSolidCm > 0.f ? FMath::Min(S.ExitCm, M.MaxSolidCm) : S.ExitCm;
		ExitAt = S.Point + D * S.ExitCm;
		ExitN = S.ExitNormal.IsNearlyZero() ? D : S.ExitNormal;
	}

	const float A = CuttingTerm(S.Material);
	const float ERef = Ammo.RefEnergyJ();
	const float Depth = DepthToStop(E, A, ERef);
	if (Through < 0.f || Depth <= Through)
	{
		FVector StopAt = S.Point + D * Depth;
		if (bTwoSkins && Depth > M.SkinCm)
		{
			StopAt = ExitAt - D * (2.f * M.SkinCm - Depth);   // in the far skin
		}
		Ev.Kind = ELFBulletEventKind::Enter;
		Ev.SpeedOutMps = 0.f;
		Ev.EnergyJ = E;
		OutEvents.Add(Ev);

		FLFBulletEvent Stop = Ev;
		Stop.Kind = ELFBulletEventKind::Stop;
		Stop.Point = StopAt;
		Stop.EnergyJ = 0.f;
		OutEvents.Add(Stop);

		Pos = StopAt;
		Vel = FVector::ZeroVector;
		bDone = true;
		return;
	}

	const float EOut = FMath::Max(EnergyAfter(E, Through, A, ERef), 0.f);
	const FVector OutDir = Scatter(D, M.DeflectDeg);
	SetEnergy(EOut, OutDir);
	Pos = ExitAt + D * 0.1f;

	Ev.Kind = ELFBulletEventKind::Enter;
	Ev.SpeedOutMps = SpeedMps();
	Ev.EnergyJ = E - EOut;
	OutEvents.Add(Ev);

	FLFBulletEvent Exit = Ev;
	Exit.Kind = ELFBulletEventKind::Exit;
	Exit.Point = ExitAt;
	Exit.Normal = ExitN.GetSafeNormal();
	Exit.Dir = OutDir;
	Exit.EnergyJ = 0.f;
	OutEvents.Add(Exit);
}

// ------------------------------------------------------------------------------------------------------------------
// The world

void ULFBallisticsSubsystem::Fire(const FLFAmmo& Ammo, const FVector& Start, const FVector& Dir, AActor* Shooter,
	AController* Instigator, FOnEvent OnEvent, int32 Seed)
{
	FLFBullet& B = Bullets.AddDefaulted_GetRef();
	B.Launch(Ammo, Start, Dir, Seed < 0 ? FMath::Rand() : Seed);
	B.Shooter = Shooter;
	B.Instigator = Instigator;
	B.OnEvent = MoveTemp(OnEvent);
}

void ULFBallisticsSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (Bullets.Num() > 0)
	{
		StepAll(FMath::Min(DeltaTime, 0.1f));
	}
}

TStatId ULFBallisticsSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(ULFBallisticsSubsystem, STATGROUP_Tickables);
}

/** Which part of a body was hit: the bone that starts the arm, leg or head, "trunk" for the rest, None for anything without bones. */
static FName LFBodyPart(const FHitResult& Hit)
{
	const USkinnedMeshComponent* Body = Cast<USkinnedMeshComponent>(Hit.GetComponent());
	if (!Body || Hit.BoneName.IsNone())
	{
		return NAME_None;
	}
	for (FName B = Hit.BoneName; B != NAME_None; B = Body->GetParentBone(B))
	{
		const FString S = B.ToString();
		if (S.StartsWith(TEXT("upperarm")) || S.StartsWith(TEXT("thigh")))
		{
			return B;
		}
		if (S == TEXT("head") || S.StartsWith(TEXT("neck")))
		{
			return TEXT("head");
		}
	}
	return TEXT("trunk");
}

void ULFBallisticsSubsystem::StepAll(float Dt)
{
	for (int32 i = 0; i < Bullets.Num();)
	{
		TArray<FLFBulletEvent> Events;
		Bullets[i].Advance(Dt, [this, i](const FVector& From, const FVector& To, FLFSurfaceHit& Out)
		{
			return TraceWorld(Bullets[i], From, To, Out);
		}, Events);

		for (const FLFBulletEvent& E : Events)
		{
			// Damage, then effects. Either may fire new bullets (the array can grow), so look the bullet up each time.
			if (E.Kind == ELFBulletEventKind::Enter || E.Kind == ELFBulletEventKind::Ricochet)
			{
				AActor* Victim = E.Hit.GetActor();
				const FName Part = LFBodyPart(E.Hit);
				if (Victim && !Bullets[i].Damaged.ContainsByPredicate([Victim, Part](const TPair<TWeakObjectPtr<AActor>, FName>& W) { return W.Key.Get() == Victim && W.Value == Part; }))
				{
					Bullets[i].Damaged.Emplace(Victim, Part);
					const float Dmg = FMath::Max(E.EnergyJ * FLFBallisticMaterialProps::Get(E.Material).DamagePerJoule, 0.01f);
					UGameplayStatics::ApplyPointDamage(Victim, Dmg, E.Dir, E.Hit, Bullets[i].Instigator.Get(), Bullets[i].Shooter.Get(), nullptr);
				}
				UPrimitiveComponent* Comp = E.Hit.GetComponent();
				if (Comp && Comp->IsSimulatingPhysics())
				{
					// Momentum the bullet left behind: kg * m/s -> kg * cm/s.
					const float DV = FMath::Max(E.SpeedInMps - E.SpeedOutMps, 0.f);
					Comp->AddImpulseAtLocation(E.Dir * (Bullets[i].Ammo.MassKg() * DV * 100.f), E.Point, E.Hit.BoneName);
				}
			}
			const TFunction<void(const FLFBulletEvent&)> Callback = Bullets[i].OnEvent;
			if (Callback)
			{
				Callback(E);
			}
		}

		if (Bullets[i].bDone)
		{
			Bullets.RemoveAtSwap(i);
		}
		else
		{
			++i;
		}
	}
}

bool ULFBallisticsSubsystem::TraceWorld(const FLFBullet& Bullet, const FVector& From, const FVector& To, FLFSurfaceHit& Out) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(LFBullet), true);
	Params.bReturnPhysicalMaterial = true;
	Params.bReturnFaceIndex = true;
	if (AActor* Shooter = Bullet.Shooter.Get())
	{
		Params.AddIgnoredActor(Shooter);
	}
	for (const TWeakObjectPtr<UPrimitiveComponent>& C : Bullet.Ignored)
	{
		if (C.IsValid())
		{
			Params.AddIgnoredComponent(C.Get());
		}
	}

	FHitResult Hit;
	bool bFound = false;
	for (int32 Try = 0; Try < 4; ++Try)
	{
		if (!World->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params))
		{
			return false;
		}
		if (!Hit.bStartPenetrating)
		{
			bFound = true;
			break;
		}
		// Starting inside something (a muzzle in a wall): skip it for this segment.
		UPrimitiveComponent* Inside = Hit.GetComponent();
		if (!Inside)
		{
			return false;
		}
		Params.AddIgnoredComponent(Inside);
	}
	if (!bFound)
	{
		return false;
	}

	Out.Point = Hit.ImpactPoint;
	Out.Normal = Hit.ImpactNormal;
	Out.Material = Classify(Hit);
	Out.Hit = Hit;
	Out.ExitCm = -1.f;

	// The far side: trace the same component back towards the entry from further and further beyond it. The first
	// trace that starts outside the body meets its far face. Hits at the entry itself (back faces) do not count.
	const FVector D = (To - From).GetSafeNormal();
	if (UPrimitiveComponent* Comp = Hit.GetComponent())
	{
		const FCollisionQueryParams ExitParams(SCENE_QUERY_STAT(LFBulletExit), true);
		for (const float Reach : { 2.f, 5.f, 12.f, 30.f, 75.f, 180.f, 400.f })
		{
			FHitResult X;
			if (Comp->LineTraceComponent(X, Out.Point + D * Reach, Out.Point + D * 0.01f, ExitParams) && !X.bStartPenetrating)
			{
				const float Along = float((X.ImpactPoint - Out.Point) | D);
				if (Along > 0.05f)
				{
					Out.ExitCm = Along;
					Out.ExitNormal = X.ImpactNormal;
					break;
				}
			}
		}
	}
	return true;
}

namespace LFBallistics
{
	bool FromName(const FString& Name, ELFBallisticMaterial& Out)
	{
		struct FKey { const TCHAR* Word; ELFBallisticMaterial Mat; };
		// Order matters: "Cardboard" before "Car", "Steel" before "Metal".
		static const FKey Keys[] = {
			{ TEXT("Cardboard"), ELFBallisticMaterial::Paper },   { TEXT("Paper"), ELFBallisticMaterial::Paper },
			{ TEXT("Baffle"), ELFBallisticMaterial::Rubber },     { TEXT("Berm"), ELFBallisticMaterial::Rubber },
			{ TEXT("Rubber"), ELFBallisticMaterial::Rubber },     { TEXT("Tire"), ELFBallisticMaterial::Rubber },
			{ TEXT("Glass"), ELFBallisticMaterial::Glass },       { TEXT("Window"), ELFBallisticMaterial::Glass },
			{ TEXT("Windshield"), ELFBallisticMaterial::Glass },
			{ TEXT("Drywall"), ELFBallisticMaterial::Drywall },   { TEXT("Plaster"), ELFBallisticMaterial::Drywall },
			{ TEXT("Gypsum"), ELFBallisticMaterial::Drywall },    { TEXT("Ceiling"), ELFBallisticMaterial::Drywall },
			{ TEXT("Steel"), ELFBallisticMaterial::Steel },       { TEXT("Iron"), ELFBallisticMaterial::Steel },
			{ TEXT("SheetMetal"), ELFBallisticMaterial::SheetMetal }, { TEXT("CarPaint"), ELFBallisticMaterial::SheetMetal },
			{ TEXT("Vehicle"), ELFBallisticMaterial::SheetMetal }, { TEXT("Metal"), ELFBallisticMaterial::SheetMetal },
			{ TEXT("Wood"), ELFBallisticMaterial::Wood },         { TEXT("Door"), ELFBallisticMaterial::Wood },
			{ TEXT("Bench"), ELFBallisticMaterial::Wood },        { TEXT("Plank"), ELFBallisticMaterial::Wood },
			{ TEXT("Flesh"), ELFBallisticMaterial::Flesh },       { TEXT("Skin"), ELFBallisticMaterial::Flesh },
			{ TEXT("Concrete"), ELFBallisticMaterial::Concrete }, { TEXT("Brick"), ELFBallisticMaterial::Concrete },
		};
		for (const FKey& K : Keys)
		{
			if (Name.Contains(K.Word))
			{
				Out = K.Mat;
				return true;
			}
		}
		return false;
	}

	/** Names that say more than the tag on the whole object: a TV is tagged glass, but only its screen is; the room's shell
	 *  holds carpet, tile and drywall in one mesh. */
	bool FromFace(const FString& Name, ELFBallisticMaterial& Out)
	{
		struct FKey { const TCHAR* Word; ELFBallisticMaterial Mat; };
		static const FKey Keys[] = {
			{ TEXT("Porcelain"), ELFBallisticMaterial::Ceramic },   { TEXT("BathTile"), ELFBallisticMaterial::Ceramic },
			{ TEXT("BathFloor"), ELFBallisticMaterial::Ceramic },   { TEXT("ToiletWater"), ELFBallisticMaterial::Water },
			{ TEXT("MirrorGlass"), ELFBallisticMaterial::Glass },   { TEXT("GlassCrt"), ELFBallisticMaterial::Glass },
			{ TEXT("GlassBulb"), ELFBallisticMaterial::Glass },     { TEXT("GlassTube"), ELFBallisticMaterial::Glass },
			{ TEXT("MotelScan_Rail"), ELFBallisticMaterial::Steel },   // posts and railings
			{ TEXT("Wallpaper"), ELFBallisticMaterial::Drywall },   { TEXT("WallInt"), ELFBallisticMaterial::Drywall },
			{ TEXT("MotelTube"), ELFBallisticMaterial::Glass },     { TEXT("Motel_Soda"), ELFBallisticMaterial::SheetMetal },
			{ TEXT("PaperBedspread"), ELFBallisticMaterial::Fabric }, { TEXT("PaperSheet"), ELFBallisticMaterial::Fabric },
			{ TEXT("PaperPillow"), ELFBallisticMaterial::Fabric },  { TEXT("PaperTicking"), ELFBallisticMaterial::Fabric },
			{ TEXT("PaperCurtain"), ELFBallisticMaterial::Fabric }, { TEXT("PaperShowerVinyl"), ELFBallisticMaterial::Fabric },
			{ TEXT("PaperTowel"), ELFBallisticMaterial::Fabric },   { TEXT("PaperCloth"), ELFBallisticMaterial::Fabric },
			{ TEXT("PaperDenim"), ELFBallisticMaterial::Fabric },   { TEXT("PaperCarpet"), ELFBallisticMaterial::Fabric },
			{ TEXT("PaperCanvas"), ELFBallisticMaterial::Fabric },  { TEXT("PaperFoam"), ELFBallisticMaterial::Fabric },
			{ TEXT("PaperLampShade"), ELFBallisticMaterial::Fabric }, { TEXT("PaperShadeTrim"), ELFBallisticMaterial::Fabric },
			{ TEXT("Plastic"), ELFBallisticMaterial::Plastic },     { TEXT("Rubber"), ELFBallisticMaterial::Rubber },
			{ TEXT("tire"), ELFBallisticMaterial::Rubber },         { TEXT("Tyre"), ELFBallisticMaterial::Rubber },
		};
		for (const FKey& K : Keys)
		{
			if (Name.Contains(K.Word))
			{
				Out = K.Mat;
				return true;
			}
		}
		return false;
	}

	bool FromTags(const TArray<FName>& Tags, ELFBallisticMaterial& Out)
	{
		const UEnum* Enum = StaticEnum<ELFBallisticMaterial>();
		for (const FName& Tag : Tags)
		{
			const FString S = Tag.ToString();
			if (!S.StartsWith(TEXT("LF_Mat_")))
			{
				continue;
			}
			const FString Want = S.Mid(7);
			for (int32 i = 0; i < int32(ELFBallisticMaterial::Count); ++i)
			{
				if (Enum->GetNameStringByIndex(i).Equals(Want, ESearchCase::IgnoreCase))
				{
					Out = ELFBallisticMaterial(i);
					return true;
				}
			}
		}
		return false;
	}
}

ELFBallisticMaterial ULFBallisticsSubsystem::Classify(const FHitResult& Hit)
{
	ELFBallisticMaterial M = ELFBallisticMaterial::Concrete;
	const UPrimitiveComponent* Comp = Hit.GetComponent();
	const AActor* Actor = Hit.GetActor();
	const UMaterialInterface* Mat = nullptr;
	if (Comp && Hit.FaceIndex >= 0)
	{
		int32 Section = 0;
		Mat = Comp->GetMaterialFromCollisionFaceIndex(Hit.FaceIndex, Section);
		for (const UMaterialInterface* It = Mat; It; )
		{
			if (LFBallistics::FromFace(It->GetName(), M))
			{
				return M;
			}
			const UMaterialInstance* MI = Cast<UMaterialInstance>(It);
			It = MI ? MI->Parent.Get() : nullptr;
		}
	}
	if ((Comp && LFBallistics::FromTags(Comp->ComponentTags, M)) || (Actor && LFBallistics::FromTags(Actor->Tags, M)))
	{
		return M;
	}
	if (Comp)
	{
		if (!Mat)
		{
			Mat = Comp->GetMaterial(0);
		}
	}
	const FString MatName = Mat ? Mat->GetName() : FString();

	if (Cast<ALFRangeTarget>(Actor))
	{
		return MatName.Contains(TEXT("Wood")) ? ELFBallisticMaterial::Wood : ELFBallisticMaterial::Paper;
	}
	if (Cast<APawn>(Actor))
	{
		return ELFBallisticMaterial::Flesh;
	}
	if (const UPhysicalMaterial* Phys = Hit.PhysMaterial.Get())
	{
		if (LFBallistics::FromName(Phys->GetName(), M))
		{
			return M;
		}
	}
	// An instance's own name may say nothing (City Sample cars: MI_vehCar_vehicle02_6) while its parent says what it
	// is (M_veh_glass, M_Veh_CarPaint, M_veh_tire). Look from the base material down to the instance; the first name
	// that classifies wins.
	TArray<const UMaterialInterface*, TInlineAllocator<6>> Chain;
	for (const UMaterialInterface* It = Mat; It && Chain.Num() < 6; )
	{
		Chain.Insert(It, 0);
		const UMaterialInstance* MI = Cast<UMaterialInstance>(It);
		It = MI ? MI->Parent.Get() : nullptr;
	}
	for (const UMaterialInterface* It : Chain)
	{
		if (LFBallistics::FromName(It->GetName(), M))
		{
			return M;
		}
	}
	return ELFBallisticMaterial::Concrete;
}

// ------------------------------------------------------------------------------------------------------------------
// Bullet marks

void ULFBallisticsSubsystem::SpawnImpactDecal(const FVector& Pos, const FVector& Normal, const FVector& Dir,
	ELFBallisticMaterial Mat, ELFBulletEventKind Kind, bool bTyre)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || Kind == ELFBulletEventKind::Stop || (bTyre && Kind == ELFBulletEventKind::Exit))
	{
		return;
	}
	if (!bDecalLoaded)
	{
		bDecalLoaded = true;
		static const TCHAR* Path = TEXT("/Game/LiveFeed/Weapon/M_ImpactDecal");
		if (FPackageName::DoesPackageExist(Path))
		{
			DecalMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LiveFeed/Weapon/M_ImpactDecal.M_ImpactDecal"));
		}
	}
	if (!DecalMaterial)
	{
		return;
	}

	// The look of a mark: size (cm), hole and rim radius (fraction of the half size), colours, rim strength, ragged
	// edge, glass cracks, metallic rim.
	struct FLook
	{
		float SizeCm; float Hole; float Rim; FLinearColor HoleColor; FLinearColor RimColor; float RimOpacity; float Jag;
		float Cracks; float Metal;
	};
	const bool bExit = Kind == ELFBulletEventKind::Exit;
	FLook L;
	switch (Mat)
	{
	case ELFBallisticMaterial::Concrete:
		L = { 3.2f, 0.2f, 0.75f, FLinearColor(0.07f, 0.07f, 0.065f), FLinearColor(0.62f, 0.60f, 0.56f), 0.8f, 0.5f, 0.f, 0.f };
		break;
	case ELFBallisticMaterial::Drywall:
		L = { bExit ? 4.5f : 2.2f, 0.38f, 0.8f, FLinearColor(0.02f, 0.02f, 0.02f), FLinearColor(0.90f, 0.90f, 0.88f), 0.9f, bExit ? 0.6f : 0.35f, 0.f, 0.f };
		break;
	case ELFBallisticMaterial::Wood:
		L = { bExit ? 2.6f : 1.9f, 0.42f, 0.75f, FLinearColor(0.02f, 0.013f, 0.01f), FLinearColor(0.62f, 0.47f, 0.30f), 0.85f, bExit ? 0.7f : 0.4f, 0.f, 0.f };
		break;
	case ELFBallisticMaterial::Glass:
		L = { bExit ? 12.f : 24.f, 0.022f, 0.06f, FLinearColor(0.02f, 0.02f, 0.02f), FLinearColor(0.90f, 0.92f, 0.95f), 0.85f, 0.3f, 1.f, 0.f };
		break;
	case ELFBallisticMaterial::SheetMetal:
		L = { bExit ? 2.8f : 2.3f, 0.42f, 0.66f, FLinearColor(0.02f, 0.02f, 0.02f), FLinearColor(0.75f, 0.75f, 0.76f), 0.9f, bExit ? 0.5f : 0.1f, 0.f, 0.f };   // not metallic: the mirror-like hole threw the weapon light back and read as paint
		break;
	case ELFBallisticMaterial::Steel:
		L = { 2.4f, 0.f, 0.7f, FLinearColor(0.2f, 0.2f, 0.2f), FLinearColor(0.70f, 0.70f, 0.72f), 0.9f, 0.6f, 0.f, 1.f };
		break;
	case ELFBallisticMaterial::Rubber:
		L = { 0.5f, 0.4f, 0.6f, FLinearColor(0.01f, 0.01f, 0.01f), FLinearColor(0.05f, 0.05f, 0.05f), 0.5f, 0.3f, 0.f, 0.f };
		break;
	case ELFBallisticMaterial::Ceramic:
		L = { 7.f, 0.16f, 0.42f, FLinearColor(0.03f, 0.03f, 0.03f), FLinearColor(0.80f, 0.78f, 0.74f), 0.95f, 0.8f, 0.6f, 0.f };
		break;
	case ELFBallisticMaterial::Fabric:
		L = { 1.6f, 0.42f, 0.62f, FLinearColor(0.012f, 0.012f, 0.012f), FLinearColor(0.10f, 0.09f, 0.085f), 0.5f, 0.6f, 0.f, 0.f };
		break;
	case ELFBallisticMaterial::Plastic:
		L = { bExit ? 2.6f : 2.f, 0.42f, 0.6f, FLinearColor(0.01f, 0.01f, 0.01f), FLinearColor(0.55f, 0.55f, 0.53f), 0.6f, 0.45f, 0.f, 0.f };
		break;
	case ELFBallisticMaterial::Paper:
		L = { 1.5f, 0.55f, 0.75f, FLinearColor(0.015f, 0.015f, 0.015f), FLinearColor(0.16f, 0.16f, 0.15f), 0.6f, 0.35f, 0.f, 0.f };
		break;
	case ELFBallisticMaterial::Water:
		return;   // the puddle closes over it
	default:
		return;   // people are handled by the hit reaction
	}
	float Depth = 0.7f;
	if (bTyre)
	{
		// The rubber closes over the hole: a small black pucker, no edge. The tyre that bullets meet is a ring of boxes, so the
		// mark reaches from its face to the curved sidewall that is seen.
		// The trace of Cracks picks the branch whose rim has its own colour: the plain one's grey wipe is paler than a tyre.
		L = { 2.4f, 0.3f, 0.55f, FLinearColor(0.001f, 0.001f, 0.001f), FLinearColor(0.004f, 0.004f, 0.004f), 0.9f, 0.6f, 0.001f, 0.f };
		Depth = 6.f;
	}
	float Stretch = 1.f;
	if (Kind == ELFBulletEventKind::Ricochet)
	{
		L.Hole = 0.f;           // a scuff, not a hole
		L.RimOpacity *= 0.8f;
		Stretch = 3.f;
	}

	const FVector N = Normal.GetSafeNormal();
	const FVector Along = (Dir - (Dir | N) * N).GetSafeNormal();
	const FRotator Rot = Along.IsNearlyZero() ? (-N).Rotation() : FRotationMatrix::MakeFromXY(-N, Along).Rotator();
	const FVector Extent(Depth, L.SizeCm * 0.5f * Stretch, L.SizeCm * 0.5f);   // decal size is a half size; X = depth
	UDecalComponent* Decal = UGameplayStatics::SpawnDecalAtLocation(World, DecalMaterial, Extent, Pos + N * 0.3, Rot, 0.f);
	if (!Decal)
	{
		return;
	}
	Decal->SetFadeScreenSize(0.0005f);
	Decal->SetSortOrder(2);   // over the chipped paint round it
	if (UMaterialInstanceDynamic* MID = Decal->CreateDynamicMaterialInstance())
	{
		MID->SetScalarParameterValue(TEXT("Hole"), L.Hole);
		MID->SetScalarParameterValue(TEXT("Rim"), L.Rim);
		MID->SetVectorParameterValue(TEXT("HoleColor"), L.HoleColor);
		MID->SetVectorParameterValue(TEXT("RimColor"), L.RimColor);
		MID->SetScalarParameterValue(TEXT("RimOpacity"), L.RimOpacity);
		MID->SetScalarParameterValue(TEXT("Jag"), L.Jag);
		MID->SetScalarParameterValue(TEXT("Cracks"), L.Cracks);
		MID->SetScalarParameterValue(TEXT("Metal"), L.Metal);
		MID->SetScalarParameterValue(TEXT("Seed"), FMath::FRand() * 100.f);
	}
	Decals.Add(Decal);
	while (Decals.Num() > MaxDecals)
	{
		if (UDecalComponent* Old = Decals[0].Get())
		{
			Old->DestroyComponent();
		}
		Decals.RemoveAt(0);
	}
}
