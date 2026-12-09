// LIVE FEED - automation tests for impact debris (LFImpactDebris) and the paper targets' hit reaction and torn holes.
// Run: UnrealEditor-Cmd.exe LiveFeed.uproject -ExecCmds="Automation RunTests LiveFeed; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Range/LFRangeTarget.h"
#include "Weapon/LFImpactDebris.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFDebrisBursts, "LiveFeed.Debris.Bursts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFDebrisBursts::RunTest(const FString& Parameters)
{
	const ELFImpactSurface Solid[] = { ELFImpactSurface::Dust, ELFImpactSurface::Concrete, ELFImpactSurface::Paper,
		ELFImpactSurface::Wood, ELFImpactSurface::Drywall, ELFImpactSurface::Steel, ELFImpactSurface::SheetMetal,
		ELFImpactSurface::Rubber, ELFImpactSurface::Glass };
	for (ELFImpactSurface S : Solid)
	{
		FLFDebrisSim Sim;
		const int32 N = Sim.Emit(FVector(0, 0, 100), -FVector::ForwardVector, FVector::ForwardVector, S, 500.f, 0.f);
		TestTrue(FString::Printf(TEXT("surface %d throws pieces"), int32(S)), N > 0);
	}
	FLFDebrisSim Flesh;
	TestEqual(TEXT("flesh: no debris (the mist only)"),
		Flesh.Emit(FVector(0, 0, 100), -FVector::ForwardVector, FVector::ForwardVector, ELFImpactSurface::Flesh, 500.f, 0.f), 0);

	FLFDebrisSim Pistol, Rifle;
	const int32 NP = Pistol.Emit(FVector(0, 0, 100), -FVector::ForwardVector, FVector::ForwardVector, ELFImpactSurface::Concrete, 490.f, 0.f);
	const int32 NR = Rifle.Emit(FVector(0, 0, 100), -FVector::ForwardVector, FVector::ForwardVector, ELFImpactSurface::Concrete, 1700.f, 0.f);
	AddInfo(FString::Printf(TEXT("concrete: %d pieces from a 9 mm, %d from a 5.56"), NP, NR));
	TestTrue(TEXT("a rifle throws more than a pistol"), NR > NP * 1.5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFDebrisFlight, "LiveFeed.Debris.Flight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFDebrisFlight::RunTest(const FString& Parameters)
{
	// A wall facing the shooter (normal -X), struck 1 m up; the floor at Z = 0.
	FLFDebrisSim Sim;
	Sim.Seed(7);
	const FVector Hit(500, 0, 100), N = -FVector::ForwardVector, Dir = FVector(1, 0, -0.1).GetSafeNormal();
	Sim.Emit(Hit, N, Dir, ELFImpactSurface::Concrete, 500.f, 0.f);
	bool bOut = true;
	for (const FLFDebrisSim::FPiece& P : Sim.GetPieces())
	{
		bOut &= FVector::DotProduct(P.Vel, N) > 0.0;
	}
	TestTrue(TEXT("every piece leaves out of the struck face"), bOut);

	float MaxTravel = 0.f;
	bool bAboveFloor = true, bInFront = true;
	for (int32 i = 0; i < 180; ++i)
	{
		Sim.Step(1.f / 60.f);
		for (const FLFDebrisSim::FPiece& P : Sim.GetPieces())
		{
			bAboveFloor &= P.Pos.Z > -0.5;
			bInFront &= P.Pos.X <= Hit.X + 0.01;
			MaxTravel = FMath::Max(MaxTravel, float(FVector::Dist2D(P.Pos, Hit)));
		}
	}
	AddInfo(FString::Printf(TEXT("after 3 s: %d pieces, %d resting, farthest %.0f cm"), Sim.GetPieces().Num(), Sim.NumResting(), MaxTravel));
	TestTrue(TEXT("nothing falls through the floor"), bAboveFloor);
	TestTrue(TEXT("nothing passes back through the wall"), bInFront);
	TestTrue(TEXT("chips come to rest on the floor"), Sim.NumResting() > 0 && Sim.NumMoving() == 0);
	TestTrue(TEXT("chips land within a few metres (not across the range)"), MaxTravel > 30.f && MaxTravel < 600.f);
	for (int32 i = 0; i < 60 * 10; ++i)
	{
		Sim.Step(1.f / 60.f);
	}
	TestEqual(TEXT("resting chips are gone after their few seconds"), Sim.GetPieces().Num(), 0);

	// Caps under a long string of fire.
	for (int32 i = 0; i < 200; ++i)
	{
		Sim.Emit(Hit + FVector(0, i % 20, 0), N, Dir, ELFImpactSurface::Concrete, 500.f, 0.f);
		Sim.Step(1.f / 10.f);
		TestTrue(TEXT("live cap"), Sim.GetPieces().Num() <= Sim.MaxPieces);
		TestTrue(TEXT("resting cap"), Sim.NumResting() <= Sim.MaxResting);
		if (Sim.GetPieces().Num() > Sim.MaxPieces || Sim.NumResting() > Sim.MaxResting)
		{
			break;
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFDebrisSparks, "LiveFeed.Debris.Sparks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFDebrisSparks::RunTest(const FString& Parameters)
{
	FLFDebrisSim Sim;
	// The steel deflector, struck at a glance: sparks fly along the mirror direction more than straight out.
	const FVector N = FVector(-1, 0, 1).GetSafeNormal(), Dir = FVector(1, 0, -0.2).GetSafeNormal();
	Sim.Emit(FVector(2000, 0, 50), N, Dir, ELFImpactSurface::Steel, 490.f, 0.f);
	FVector Mean = FVector::ZeroVector;
	for (const FLFDebrisSim::FPiece& P : Sim.GetPieces())
	{
		TestTrue(TEXT("all sparks"), P.Look == ELFDebrisLook::Spark);
		Mean += P.Vel.GetSafeNormal();
	}
	const FVector R = Dir - 2.0 * FVector::DotProduct(Dir, N) * N;
	TestTrue(TEXT("sparks lean along the ricochet"), FVector::DotProduct(Mean.GetSafeNormal(), R) > FVector::DotProduct(Mean.GetSafeNormal(), N) - 0.2);
	const FLFDebrisSim::FPiece First = Sim.GetPieces()[0];
	const FTransform X = Sim.PieceTransform(First);
	TestTrue(TEXT("a spark is drawn as a streak along its flight"), X.GetScale3D().X > X.GetScale3D().Y * 5.f);
	Sim.Step(0.1f);
	TestTrue(TEXT("sparks cool"), Sim.GetPieces().Num() == 0 || FLFDebrisSim::Heat(Sim.GetPieces()[0]) < 1.f);
	for (int32 i = 0; i < 90; ++i)
	{
		Sim.Step(1.f / 60.f);
	}
	TestEqual(TEXT("no spark lasts 1.5 s, none rests"), Sim.GetPieces().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFTargetHitReaction, "LiveFeed.Range.TargetHitReaction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFTargetHitReaction::RunTest(const FString& Parameters)
{
	// Torn holes: alone a hole is about its own size; into a neighbour it tears larger.
	TArray<FVector2D> Holes = { FVector2D(0, 0), FVector2D(10, 0) };
	FVector2D S;
	float Roll;
	ALFRangeTarget::HoleShape(Holes, 0, 1.4f, 2.4f, S, Roll);
	TestTrue(TEXT("a lone hole stays about 9 mm"), S.X > 0.85f && S.X < 1.15f && S.Y > 0.85f && S.Y < 1.15f);
	Holes.Add(FVector2D(0.6, 0.3));
	ALFRangeTarget::HoleShape(Holes, 0, 1.4f, 2.4f, S, Roll);
	AddInfo(FString::Printf(TEXT("overlapping hole: %.2f x %.2f"), S.X, S.Y));
	TestTrue(TEXT("overlapping holes tear into a larger hole"), S.X > 1.3f && S.Y > S.X);

	// The swing after a hit, in a bare world.
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("LFTargetWorld"));
	FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
	Ctx.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	ALFRangeTarget* T = World->SpawnActor<ALFRangeTarget>(FVector(700, 0, 0), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("target"), T))
	{
		const FVector Top0 = T->PaperToWorld(FVector2D(0, 0));
		TestTrue(TEXT("a hit lands"), T->AddHitWorld(T->PaperToWorld(FVector2D(1, -2))));
		float Peak = 0.f, PeakRock = 0.f;
		for (int32 i = 0; i < 20; ++i)
		{
			T->Tick(1.f / 60.f);   // the bare test world does not run actor ticks; drive it by hand
			Peak = FMath::Max(Peak, FMath::Abs(T->GetFlutterAngle()));
			PeakRock = FMath::Max(PeakRock, FMath::Abs(T->GetRockAngle()));
		}
		AddInfo(FString::Printf(TEXT("peak flutter %.2f deg, rock %.2f deg"), Peak, PeakRock));
		TestTrue(TEXT("the paper swings"), Peak > 0.2f && Peak < 2.f);
		TestTrue(TEXT("the stand rocks a little"), PeakRock > 0.05f && PeakRock < 1.f);
		for (int32 i = 0; i < 60 * 4 && T->IsActorTickEnabled(); ++i)
		{
			T->Tick(1.f / 60.f);
		}
		TestTrue(TEXT("and settles"), T->GetFlutterAngle() == 0.f && T->GetRockAngle() == 0.f && !T->IsActorTickEnabled());
		TestEqual(TEXT("the hole stays"), T->GetHoles().Num(), 1);
		TestTrue(TEXT("paper back where it hung"), FVector::Dist(T->PaperToWorld(FVector2D(0, 0)), Top0) < 0.01);
	}
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
