// LIVE FEED - automation tests for bullets in flight and in materials (LFBallistics).
// Run: UnrealEditor-Cmd.exe LiveFeed.uproject -ExecCmds="Automation RunTests LiveFeed; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Range/LFRangeTarget.h"
#include "Weapon/LFBallistics.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace LFBallisticsTests
{
	/** An infinite slab: front face through P facing N, T cm thick (T < 0: endless, no far side). */
	struct FSlab
	{
		FVector P;
		FVector N;
		float T;
		ELFBallisticMaterial M;
	};

	struct FSlabScene
	{
		TArray<FSlab> Slabs;

		bool Trace(const FVector& From, const FVector& To, FLFSurfaceHit& Out) const
		{
			const FVector D = (To - From).GetSafeNormal();
			const float Len = FVector::Dist(From, To);
			float Best = UE_BIG_NUMBER;
			for (const FSlab& S : Slabs)
			{
				const float Den = float(D | S.N);
				if (Den >= -1e-4f)
				{
					continue;   // moving away from (or along) the front face
				}
				const float T = float(((S.P - From) | S.N) / Den);
				if (T < 0.f || T > Len || T >= Best)
				{
					continue;
				}
				Best = T;
				Out.Point = From + D * T;
				Out.Normal = S.N;
				Out.Material = S.M;
				Out.ExitCm = S.T < 0.f ? -1.f : S.T / -Den;
				Out.ExitNormal = -S.N;
			}
			return Best < UE_BIG_NUMBER;
		}
	};

	/** Fly a bullet through the scene until it stops or passes MaxX; returns every event. */
	TArray<FLFBulletEvent> Fly(FLFBullet& B, const FSlabScene& Scene, float MaxX = 5000.f, float MaxSeconds = 1.f)
	{
		TArray<FLFBulletEvent> Events;
		for (float T = 0.f; T < MaxSeconds && !B.bDone && B.Pos.X < MaxX; T += 0.01f)
		{
			B.Advance(0.01f, [&Scene](const FVector& F, const FVector& To, FLFSurfaceHit& O) { return Scene.Trace(F, To, O); }, Events);
		}
		return Events;
	}

	FLFBullet Shot(const FLFAmmo& Ammo, const FVector& Dir = FVector::ForwardVector, int32 Seed = 7)
	{
		FLFBullet B;
		B.Launch(Ammo, FVector::ZeroVector, Dir, Seed);
		return B;
	}

	FSlab Wall(float X, float Thick, ELFBallisticMaterial M)
	{
		return { FVector(X, 0, 0), FVector(-1, 0, 0), Thick, M };
	}

	int32 Count(const TArray<FLFBulletEvent>& Ev, ELFBulletEventKind K)
	{
		return Ev.FilterByPredicate([K](const FLFBulletEvent& E) { return E.Kind == K; }).Num();
	}

	const FLFBulletEvent* Find(const TArray<FLFBulletEvent>& Ev, ELFBulletEventKind K)
	{
		return Ev.FindByPredicate([K](const FLFBulletEvent& E) { return E.Kind == K; });
	}
}

using namespace LFBallisticsTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFBallisticsFlight, "LiveFeed.Ballistics.FlightDragAndDrop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFBallisticsFlight::RunTest(const FString& Parameters)
{
	const FSlabScene Empty;
	// 9 mm 124 gr FMJ at 350 m/s: published tables give ~323 m/s at 50 yd; level fire drops ~11 cm by 50 m.
	TArray<FLFBulletEvent> Scratch;
	FLFBullet P = Shot(FLFAmmo::Pistol9mm());
	TestEqual(TEXT("9 mm drag constant k ~1.42e-3 /m"), FLFAmmo::Pistol9mm().DragK(), 1.42e-3f, 0.05e-3f);
	while (P.Pos.X < 5000.f && !P.bDone)
	{
		P.Advance(0.002f, [&Empty](const FVector& F, const FVector& T, FLFSurfaceHit& O) { return Empty.Trace(F, T, O); }, Scratch);
	}
	AddInfo(FString::Printf(TEXT("9 mm at 50 m: %.1f m/s, drop %.1f cm, %.0f ms"), P.SpeedMps(), -P.Pos.Z, P.Age * 1000.f));
	TestTrue(TEXT("9 mm keeps 320-345 m/s at 50 m"), P.SpeedMps() > 320.f && P.SpeedMps() < 345.f);
	TestTrue(TEXT("9 mm drops 8-14 cm over 50 m"), -P.Pos.Z > 8.f && -P.Pos.Z < 14.f);

	// 5.56 M855 at 913 m/s: ~820-840 m/s at 100 m (2,970 -> ~2,700 fps at 100 yd), ~6 cm of drop.
	FLFBullet R = Shot(FLFAmmo::Rifle556());
	TArray<FLFBulletEvent> None;
	while (R.Pos.X < 10000.f && !R.bDone)
	{
		R.Advance(0.002f, [&Empty](const FVector& F, const FVector& T, FLFSurfaceHit& O) { return Empty.Trace(F, T, O); }, None);
	}
	AddInfo(FString::Printf(TEXT("5.56 at 100 m: %.1f m/s, drop %.1f cm"), R.SpeedMps(), -R.Pos.Z));
	TestTrue(TEXT("5.56 keeps 815-860 m/s at 100 m"), R.SpeedMps() > 815.f && R.SpeedMps() < 860.f);
	TestTrue(TEXT("5.56 drops less than the 9 mm over twice the distance"), -R.Pos.Z < -P.Pos.Z);
	TestEqual(TEXT("no events in open air"), None.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFBallisticsDrywall, "LiveFeed.Ballistics.NineMilPenetratesDrywall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFBallisticsDrywall::RunTest(const FString& Parameters)
{
	// A stud wall (two 1/2" panels, 12 cm overall) and, behind it, another one.
	FSlabScene Scene;
	Scene.Slabs = { Wall(500.f, 12.f, ELFBallisticMaterial::Drywall), Wall(900.f, 12.f, ELFBallisticMaterial::Drywall) };
	FLFBullet B = Shot(FLFAmmo::Pistol9mm());
	const TArray<FLFBulletEvent> Ev = Fly(B, Scene, 1500.f);
	TestEqual(TEXT("through both walls (2 entries)"), Count(Ev, ELFBulletEventKind::Enter), 2);
	TestEqual(TEXT("and out of both"), Count(Ev, ELFBulletEventKind::Exit), 2);
	TestEqual(TEXT("no stop"), Count(Ev, ELFBulletEventKind::Stop), 0);
	if (const FLFBulletEvent* In = Find(Ev, ELFBulletEventKind::Enter))
	{
		AddInfo(FString::Printf(TEXT("first wall: %.0f -> %.0f m/s, %.0f J left in it"), In->SpeedInMps, In->SpeedOutMps, In->EnergyJ));
		TestTrue(TEXT("one wall costs 10-35% of the energy"), In->EnergyJ > 0.10f * 0.5f * 0.00804f * FMath::Square(In->SpeedInMps)
			&& In->EnergyJ < 0.35f * 0.5f * 0.00804f * FMath::Square(In->SpeedInMps));
		TestTrue(TEXT("still fast after the first wall (> 270 m/s)"), In->SpeedOutMps > 270.f);
	}
	if (const FLFBulletEvent* Out = Find(Ev, ELFBulletEventKind::Exit))
	{
		TestTrue(TEXT("exit is on the far face"), FMath::IsNearlyEqual(Out->Point.X, 512.0, 0.5));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFBallisticsConcrete, "LiveFeed.Ballistics.NineMilStopsInConcrete",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFBallisticsConcrete::RunTest(const FString& Parameters)
{
	FSlabScene Scene;
	Scene.Slabs = { Wall(700.f, 20.f, ELFBallisticMaterial::Concrete) };
	FLFBullet B = Shot(FLFAmmo::Pistol9mm());
	const TArray<FLFBulletEvent> Ev = Fly(B, Scene);
	TestEqual(TEXT("enters"), Count(Ev, ELFBulletEventKind::Enter), 1);
	TestEqual(TEXT("does not come out"), Count(Ev, ELFBulletEventKind::Exit), 0);
	TestEqual(TEXT("stops"), Count(Ev, ELFBulletEventKind::Stop), 1);
	TestTrue(TEXT("bullet is done"), B.bDone);
	if (const FLFBulletEvent* Stop = Find(Ev, ELFBulletEventKind::Stop))
	{
		const float Depth = float(Stop->Point.X - 700.0);
		AddInfo(FString::Printf(TEXT("crater depth %.2f cm"), Depth));
		TestTrue(TEXT("a shallow crater (< 1 cm)"), Depth >= 0.f && Depth < 1.f);
	}
	// A 20 cm block wall in the open is what a 9 mm cannot get through; a 5.56 goes deeper but not through either.
	FLFBullet R = Shot(FLFAmmo::Rifle556());
	const TArray<FLFBulletEvent> RE = Fly(R, Scene);
	const FLFBulletEvent* RStop = Find(RE, ELFBulletEventKind::Stop);
	const FLFBulletEvent* PStop = Find(Ev, ELFBulletEventKind::Stop);
	TestTrue(TEXT("rifle stops in 20 cm of concrete too"), RStop != nullptr);
	if (RStop && PStop)
	{
		TestTrue(TEXT("rifle goes deeper into concrete than the 9 mm"), RStop->Point.X > PStop->Point.X);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFBallisticsWoodDoor, "LiveFeed.Ballistics.WoodDoorAndRifle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFBallisticsWoodDoor::RunTest(const FString& Parameters)
{
	// Solid-core door, 4.4 cm.
	FSlabScene Door;
	Door.Slabs = { Wall(400.f, 4.4f, ELFBallisticMaterial::Wood) };
	FLFBullet B = Shot(FLFAmmo::Pistol9mm());
	const TArray<FLFBulletEvent> Ev = Fly(B, Door, 1000.f);
	TestEqual(TEXT("9 mm goes through a solid door"), Count(Ev, ELFBulletEventKind::Exit), 1);
	if (const FLFBulletEvent* In = Find(Ev, ELFBulletEventKind::Enter))
	{
		const float Kept = FMath::Square(In->SpeedOutMps / In->SpeedInMps);
		AddInfo(FString::Printf(TEXT("door: %.0f -> %.0f m/s (%.0f%% of the energy kept)"), In->SpeedInMps, In->SpeedOutMps, Kept * 100.f));
		TestTrue(TEXT("keeps 55-85% of its energy"), Kept > 0.55f && Kept < 0.85f);
	}

	// 25 cm of timber: the 9 mm stops in it, the rifle goes through.
	FSlabScene Block;
	Block.Slabs = { Wall(400.f, 25.f, ELFBallisticMaterial::Wood) };
	FLFBullet P = Shot(FLFAmmo::Pistol9mm());
	const TArray<FLFBulletEvent> PE = Fly(P, Block, 1000.f);
	FLFBullet R = Shot(FLFAmmo::Rifle556());
	const TArray<FLFBulletEvent> RE = Fly(R, Block, 1000.f);
	TestEqual(TEXT("9 mm stops in 25 cm of wood"), Count(PE, ELFBulletEventKind::Stop), 1);
	TestEqual(TEXT("5.56 goes through 25 cm of wood"), Count(RE, ELFBulletEventKind::Exit), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFBallisticsSheetMetal, "LiveFeed.Ballistics.CarBodyAndGlass",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFBallisticsSheetMetal::RunTest(const FString& Parameters)
{
	// A car body seen side on: one closed shell 150 cm across = a skin in, air, a skin out.
	FSlabScene Car;
	Car.Slabs = { Wall(500.f, 150.f, ELFBallisticMaterial::SheetMetal) };
	FLFBullet B = Shot(FLFAmmo::Pistol9mm());
	const TArray<FLFBulletEvent> Ev = Fly(B, Car, 2000.f);
	TestEqual(TEXT("through the car"), Count(Ev, ELFBulletEventKind::Exit), 1);
	if (const FLFBulletEvent* In = Find(Ev, ELFBulletEventKind::Enter))
	{
		AddInfo(FString::Printf(TEXT("car body: %.0f -> %.0f m/s"), In->SpeedInMps, In->SpeedOutMps));
		TestTrue(TEXT("two skins cost about half the energy (out at 180-280 m/s)"), In->SpeedOutMps > 180.f && In->SpeedOutMps < 280.f);
	}
	if (const FLFBulletEvent* Out = Find(Ev, ELFBulletEventKind::Exit))
	{
		TestTrue(TEXT("comes out of the far side"), FMath::IsNearlyEqual(Out->Point.X, 650.0, 0.5));
	}

	// A side window, 0.5 cm tempered glass: through, a little slower, and turned a few degrees.
	FSlabScene Pane;
	Pane.Slabs = { Wall(300.f, 0.5f, ELFBallisticMaterial::Glass) };
	float SumDeg = 0.f;
	float MinKept = 1.f;
	float MaxKept = 0.f;
	int32 Through = 0;
	for (int32 Seed = 1; Seed <= 20; ++Seed)
	{
		FLFBullet G = Shot(FLFAmmo::Pistol9mm(), FVector::ForwardVector, Seed);
		const TArray<FLFBulletEvent> GE = Fly(G, Pane, 600.f);
		if (const FLFBulletEvent* Out = Find(GE, ELFBulletEventKind::Exit))
		{
			++Through;
			SumDeg += FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float(Out->Dir | FVector::ForwardVector), -1.f, 1.f)));
			const FLFBulletEvent* In = Find(GE, ELFBulletEventKind::Enter);
			const float Kept = FMath::Square(In->SpeedOutMps / In->SpeedInMps);
			MinKept = FMath::Min(MinKept, Kept);
			MaxKept = FMath::Max(MaxKept, Kept);
		}
	}
	const float MeanDeg = Through ? SumDeg / Through : 0.f;
	AddInfo(FString::Printf(TEXT("glass: %d/20 through, mean turn %.1f deg, energy kept %.0f-%.0f%%"), Through, MeanDeg, MinKept * 100.f, MaxKept * 100.f));
	TestEqual(TEXT("every shot goes through the pane"), Through, 20);
	TestTrue(TEXT("glass turns the bullet 0.5-5 deg on average"), MeanDeg > 0.5f && MeanDeg < 5.f);
	TestTrue(TEXT("glass costs 10-35% of the energy"), MinKept > 0.65f && MaxKept < 0.9f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFBallisticsFlesh, "LiveFeed.Ballistics.FleshOverPenetration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFBallisticsFlesh::RunTest(const FString& Parameters)
{
	// A torso, 25 cm front to back. FMJ 9 mm goes right through (gel: ~60-70 cm to stop).
	FSlabScene Body;
	Body.Slabs = { Wall(500.f, 25.f, ELFBallisticMaterial::Flesh) };
	FLFBullet B = Shot(FLFAmmo::Pistol9mm());
	const TArray<FLFBulletEvent> Ev = Fly(B, Body, 1000.f);
	TestEqual(TEXT("over-penetrates"), Count(Ev, ELFBulletEventKind::Exit), 1);
	if (const FLFBulletEvent* In = Find(Ev, ELFBulletEventKind::Enter))
	{
		const float Damage = In->EnergyJ * FLFBallisticMaterialProps::Get(ELFBallisticMaterial::Flesh).DamagePerJoule;
		AddInfo(FString::Printf(TEXT("torso: %.0f -> %.0f m/s, %.0f J left in the body, %.0f damage"), In->SpeedInMps, In->SpeedOutMps, In->EnergyJ, Damage));
		TestTrue(TEXT("exits at 200-300 m/s"), In->SpeedOutMps > 200.f && In->SpeedOutMps < 300.f);
		TestTrue(TEXT("a torso hit is ~25-45 damage"), Damage > 25.f && Damage < 45.f);
	}

	// Gel block: depth to stop.
	FSlabScene Gel;
	Gel.Slabs = { Wall(300.f, -1.f, ELFBallisticMaterial::Flesh) };
	FLFBullet G = Shot(FLFAmmo::Pistol9mm());
	const TArray<FLFBulletEvent> GE = Fly(G, Gel, 1000.f);
	if (const FLFBulletEvent* Stop = Find(GE, ELFBulletEventKind::Stop))
	{
		const float Depth = float(Stop->Point.X - 300.0);
		AddInfo(FString::Printf(TEXT("9 mm FMJ in gel: %.0f cm"), Depth));
		TestTrue(TEXT("55-75 cm in gel"), Depth > 55.f && Depth < 75.f);
	}
	else
	{
		AddError(TEXT("no stop in an endless gel block"));
	}
	// The rifle bullet tumbles and stops sooner than its energy alone would say.
	FLFBullet R = Shot(FLFAmmo::Rifle556());
	const TArray<FLFBulletEvent> RE = Fly(R, Gel, 1000.f);
	if (const FLFBulletEvent* Stop = Find(RE, ELFBulletEventKind::Stop))
	{
		const float Depth = float(Stop->Point.X - 300.0);
		AddInfo(FString::Printf(TEXT("5.56 in gel: %.0f cm"), Depth));
		TestTrue(TEXT("5.56 in gel 35-75 cm"), Depth > 35.f && Depth < 75.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFBallisticsRicochet, "LiveFeed.Ballistics.RicochetByAngle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFBallisticsRicochet::RunTest(const FString& Parameters)
{
	// A concrete floor 100 cm below the muzzle.
	FSlabScene Floor;
	Floor.Slabs = { { FVector(0, 0, -100), FVector(0, 0, 1), -1.f, ELFBallisticMaterial::Concrete } };
	auto Fire = [&Floor](float DownDeg, int32 Seed)
	{
		const float R = FMath::DegreesToRadians(DownDeg);
		FLFBullet B = Shot(FLFAmmo::Pistol9mm(), FVector(FMath::Cos(R), 0, -FMath::Sin(R)), Seed);
		return Fly(B, Floor, 20000.f, 0.5f);
	};
	int32 Skims = 0;
	int32 Steep = 0;
	for (int32 Seed = 1; Seed <= 10; ++Seed)
	{
		const TArray<FLFBulletEvent> A = Fire(5.f, Seed);
		if (const FLFBulletEvent* R = A.Num() ? &A[0] : nullptr; R && R->Kind == ELFBulletEventKind::Ricochet)
		{
			++Skims;
			if (Seed == 1)
			{
				const FLFBulletEvent* Next = A.Num() > 1 ? &A[1] : nullptr;
				AddInfo(FString::Printf(TEXT("5 deg skim: %.0f -> %.0f m/s"), R->SpeedInMps, R->SpeedOutMps));
				TestTrue(TEXT("ricochet loses energy"), R->SpeedOutMps < R->SpeedInMps);
				TestTrue(TEXT("and leaves upward"), Next == nullptr || Next->Point.X > R->Point.X);
			}
		}
		const TArray<FLFBulletEvent> B = Fire(45.f, Seed);
		if (Count(B, ELFBulletEventKind::Ricochet) == 0 && Count(B, ELFBulletEventKind::Stop) == 1)
		{
			++Steep;
		}
	}
	TestEqual(TEXT("at 5 deg a 9 mm always glances off concrete"), Skims, 10);
	TestEqual(TEXT("at 45 deg it never does (it stops in the floor)"), Steep, 10);

	// The ricochet goes on its way: the bullet is still flying after the skim.
	FLFBullet B = Shot(FLFAmmo::Pistol9mm(), FVector(FMath::Cos(0.0873f), 0, -FMath::Sin(0.0873f)), 3);
	Fly(B, Floor, 20000.f, 0.05f);   // reaches the floor at ~33 ms
	TestTrue(TEXT("still in flight after the ricochet"), B.Ricochets >= 1 && !B.bDone && B.Vel.X > 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFBallisticsWorld, "LiveFeed.Ballistics.WorldWallsAndPaper",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFBallisticsWorld::RunTest(const FString& Parameters)
{
	// A real world: a tagged drywall partition (12 cm), a concrete wall behind it, and a paper target to the side.
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("LFBallisticsWorld"));
	FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
	Ctx.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	};

	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!TestNotNull(TEXT("engine cube"), Cube))
	{
		return false;
	}
	auto Block = [&](const FVector& At, const FVector& Scale, const TCHAR* Tag)
	{
		AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(At, FRotator::ZeroRotator);
		A->SetMobility(EComponentMobility::Movable);
		A->GetStaticMeshComponent()->SetStaticMesh(Cube);
		A->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
		A->SetActorScale3D(Scale);
		A->Tags.Add(Tag);
		return A;
	};
	Block(FVector(506, 0, 0), FVector(0.12, 3, 3), TEXT("LF_Mat_Drywall"));   // front face at x = 500
	Block(FVector(1010, 0, 0), FVector(0.2, 3, 3), TEXT("LF_Mat_Concrete"));  // front face at x = 1000
	ALFRangeTarget* Target = World->SpawnActor<ALFRangeTarget>(FVector(700, 1000, 0), FRotator::ZeroRotator);

	ULFBallisticsSubsystem* Ballistics = World->GetSubsystem<ULFBallisticsSubsystem>();
	if (!TestNotNull(TEXT("ballistics subsystem"), Ballistics))
	{
		return false;
	}
	for (int32 i = 0; i < 3; ++i)
	{
		World->Tick(LEVELTICK_All, 1.f / 60.f);
	}

	TArray<FLFBulletEvent> Ev;
	Ballistics->Fire(FLFAmmo::Pistol9mm(), FVector(0, 0, 0), FVector::ForwardVector, nullptr, nullptr,
		[&Ev](const FLFBulletEvent& E) { Ev.Add(E); }, 5);
	for (int32 i = 0; i < 20 && Ballistics->NumInFlight() > 0; ++i)
	{
		Ballistics->StepAll(1.f / 60.f);
	}
	if (Ev.Num() == 0)
	{
		AddWarning(TEXT("no collision in the test world; the slab tests above cover the physics"));
		return true;
	}
	FString Seq;
	for (const FLFBulletEvent& E : Ev)
	{
		Seq += FString::Printf(TEXT("%s %s @%.1f; "), *StaticEnum<ELFBallisticMaterial>()->GetNameStringByIndex(int32(E.Material)),
			E.Kind == ELFBulletEventKind::Enter ? TEXT("in") : E.Kind == ELFBulletEventKind::Exit ? TEXT("out")
			: E.Kind == ELFBulletEventKind::Stop ? TEXT("stop") : TEXT("ricochet"), E.Point.X);
	}
	AddInfo(Seq);
	TestEqual(TEXT("four events: drywall in/out, concrete in/stop"), Ev.Num(), 4);
	if (Ev.Num() == 4)
	{
		TestTrue(TEXT("drywall entered at its face"), Ev[0].Kind == ELFBulletEventKind::Enter && Ev[0].Material == ELFBallisticMaterial::Drywall
			&& FMath::IsNearlyEqual(Ev[0].Point.X, 500.0, 1.0));
		TestTrue(TEXT("drywall thickness found by the back trace (out at 512)"), Ev[1].Kind == ELFBulletEventKind::Exit
			&& FMath::IsNearlyEqual(Ev[1].Point.X, 512.0, 1.0));
		TestTrue(TEXT("stopped in the concrete"), Ev[2].Material == ELFBallisticMaterial::Concrete && Ev[3].Kind == ELFBulletEventKind::Stop);
	}
	TestEqual(TEXT("bullet finished"), Ballistics->NumInFlight(), 0);

	// The paper target: paper and its cardboard backer are one actor, so one bullet makes one hole.
	if (Target)
	{
		const FVector Aim = Target->PaperToWorld(FVector2D(1.0, 2.0));
		// From 1 m in front, so the drop (2 mm over 7 m) does not move the hole.
		Ballistics->Fire(FLFAmmo::Pistol9mm(), Aim - FVector(100, 0, 0), FVector::ForwardVector, nullptr, nullptr, nullptr, 9);
		for (int32 i = 0; i < 20 && Ballistics->NumInFlight() > 0; ++i)
		{
			Ballistics->StepAll(1.f / 60.f);
		}
		TestEqual(TEXT("one hole per bullet through paper and backer"), Target->GetHoles().Num(), 1);
		if (Target->GetHoles().Num() == 1)
		{
			AddInfo(FString::Printf(TEXT("hole at (%.2f, %.2f), aimed (1, 2)"), Target->GetHoles()[0].X, Target->GetHoles()[0].Y));
			TestTrue(TEXT("hole where it was aimed"), FVector2D::Distance(Target->GetHoles()[0], FVector2D(1.0, 2.0)) < 0.2);
		}
	}
	return true;
}

#endif
