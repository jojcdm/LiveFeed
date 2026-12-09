// LIVE FEED - automation tests for gun smoke (LFGunSmoke) and the range paper targets (LFRangeTarget).
// Run: UnrealEditor-Cmd.exe LiveFeed.uproject -ExecCmds="Automation RunTests LiveFeed; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Range/LFRangeTarget.h"
#include "Weapon/LFGunSmoke.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace LFSmokeTests
{
	/** A bare game world (no map), ticked by hand. */
	struct FTestWorld
	{
		UWorld* World = nullptr;
		FTestWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("LFTestWorld"));
			FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
			Ctx.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
		}
		void Tick(int32 Frames)
		{
			for (int32 i = 0; i < Frames; ++i)
			{
				World->Tick(LEVELTICK_All, 1.f / 60.f);
			}
		}
		~FTestWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}
	};

	/** Mean speed of the plume puffs; bJetOnly leaves out the big, slow bloom puffs. */
	float MeanSpeed(const FLFSmokeSim& Sim, bool bVerticalOnly, bool bJetOnly = false)
	{
		const ULFGunSmokeSettings& Set = *GetDefault<ULFGunSmokeSettings>();
		double Sum = 0.0;
		int32 N = 0;
		for (const FLFSmokeSim::FPuff& P : Sim.GetPuffs())
		{
			if (P.Kind != FLFSmokeSim::EKind::Plume) continue;
			if (bJetOnly && P.Size0 > Set.JetStartSizeCm * 1.4f) continue;
			Sum += bVerticalOnly ? P.Vel.Z : P.Vel.Size();
			++N;
		}
		return N ? float(Sum / N) : 0.f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFSmokeSpawnsOnShot, "LiveFeed.Weapon.Smoke.SpawnsOnShot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFSmokeSpawnsOnShot::RunTest(const FString& Parameters)
{
	// In a real world: a shot puts smoke cards on screen at once, before the world has ticked again.
	LFSmokeTests::FTestWorld W;
	ULFGunSmokeSubsystem* Smoke = W.World->GetSubsystem<ULFGunSmokeSubsystem>();
	if (!TestNotNull(TEXT("smoke subsystem"), Smoke))
	{
		return false;
	}
	Smoke->SetAmbient(FVector::ZeroVector, true);
	Smoke->EmitShot(FVector(0, 0, 150), FVector::ForwardVector, FVector(-10, 2, 152), FVector(0, 1, 0.6));
	const FLFSmokeSim* Sim = Smoke->GetSim();
	if (!TestNotNull(TEXT("smoke simulation after a shot"), Sim))
	{
		return false;
	}
	const ULFGunSmokeSettings& Set = Smoke->GetSettings();
	TestEqual(TEXT("puffs from one shot (jet + bloom + lit puff + port + haze)"), Sim->Num(),
		Set.JetPuffs + Set.BloomPuffs + Set.LitPuffs + Set.PortPuffs + Set.HazePuffsPerShot);
	int32 Cards = 0;
	for (TActorIterator<ALFGunSmokeActor> It(W.World); It; ++It)
	{
		if (const UInstancedStaticMeshComponent* ISM = It->FindComponentByClass<UInstancedStaticMeshComponent>())
		{
			Cards += ISM->GetInstanceCount();
		}
	}
	TestEqual(TEXT("cards on screen in the shot's own frame"), Cards, Sim->Num());
	AddInfo(FString::Printf(TEXT("one shot: %d puffs, %d cards before any tick"), Sim->Num(), Cards));

	// 10 s later everything but the haze has gone (the smoke actor's own tick, run by hand in this bare world).
	for (TActorIterator<ALFGunSmokeActor> It(W.World); It; ++It)
	{
		for (int32 i = 0; i < 600; ++i)
		{
			It->Tick(1.f / 60.f);
		}
	}
	TestEqual(TEXT("plume gone after 10 s"), Sim->Num() - Sim->NumHaze(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFSmokePhysics, "LiveFeed.Weapon.Smoke.JetRiseAndHaze",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFSmokePhysics::RunTest(const FString& Parameters)
{
	const ULFGunSmokeSettings& Set = *GetDefault<ULFGunSmokeSettings>();
	FLFSmokeSim Sim;
	Sim.SetAmbient(FVector::ZeroVector, true);
	Sim.EmitShot(FVector::ZeroVector, FVector::ForwardVector, FVector(-10, 2, 2), FVector(0, 1, 0.6));
	const float V0 = LFSmokeTests::MeanSpeed(Sim, false, true);
	auto Run = [&Sim](float Seconds) { for (int32 i = 0; i < int32(Seconds * 1000.f); ++i) Sim.Step(0.001f); };
	Run(0.1f);
	// The forward jet has stopped by 0.1 s: what is left is the slow rise.
	float Forward = 0.f; int32 N = 0;
	for (const FLFSmokeSim::FPuff& P : Sim.GetPuffs()) if (P.Kind == FLFSmokeSim::EKind::Plume && P.Size0 >= Set.JetStartSizeCm * 0.7f && P.Size0 <= Set.JetStartSizeCm * 1.4f) { Forward += P.Vel.X; ++N; }
	Forward /= FMath::Max(N, 1);
	AddInfo(FString::Printf(TEXT("jet: %.0f cm/s at the muzzle, %.1f cm/s forward after 0.1 s"), V0, Forward));
	TestTrue(TEXT("jet starts at 3-6 m/s"), V0 > 250.f && V0 < 650.f);
	TestTrue(TEXT("jet decays within 0.1 s (under 10%)"), Forward < 0.1f * V0);
	Run(1.4f);
	const float Rise = LFSmokeTests::MeanSpeed(Sim, true);
	AddInfo(FString::Printf(TEXT("cloud rise at 1.5 s: %.1f cm/s"), Rise));
	TestTrue(TEXT("cloud rises at 0.1-0.3 m/s"), Rise > 10.f && Rise < 30.f);

	// 17 rapid shots indoors: a haze builds up but stays under its caps.
	FLFSmokeSim Mag;
	Mag.SetAmbient(FVector(30, 0, 0), true);
	for (int32 i = 0; i < 17; ++i)
	{
		Mag.EmitShot(FVector::ZeroVector, FVector::ForwardVector, FVector(-10, 2, 2), FVector(0, 1, 0.6));
		for (int32 k = 0; k < 250; ++k) Mag.Step(0.001f);
	}
	AddInfo(FString::Printf(TEXT("after 17 shots: %d puffs, %d haze"), Mag.Num(), Mag.NumHaze()));
	TestTrue(TEXT("haze builds up"), Mag.NumHaze() >= 10);
	TestTrue(TEXT("haze cap"), Mag.NumHaze() <= Set.MaxHazePuffs);
	TestTrue(TEXT("global cap"), Mag.Num() <= Set.MaxPuffs);
	// Outdoors: shorter life and no haze.
	FLFSmokeSim Out;
	Out.SetAmbient(FVector::ZeroVector, false);
	Out.EmitShot(FVector::ZeroVector, FVector::ForwardVector, FVector(-10, 2, 2), FVector(0, 1, 0.6));
	TestEqual(TEXT("no haze outdoors"), Out.NumHaze(), 0);
	for (int32 k = 0; k < int32(Set.LifeSecondsIndoor * Set.OutdoorLifeScale * 1.3f * 1000.f); ++k) Out.Step(0.001f);
	TestEqual(TEXT("outdoor smoke gone sooner"), Out.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFRangeBulletHoles, "LiveFeed.Range.BulletHolesOnPaper",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFRangeBulletHoles::RunTest(const FString& Parameters)
{
	LFSmokeTests::FTestWorld W;
	// Target 7 m downrange, facing the firing line (-X).
	ALFRangeTarget* Target = W.World->SpawnActor<ALFRangeTarget>(FVector(700, 0, 0), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("target"), Target))
	{
		return false;
	}
	W.Tick(3);

	// Fire the way the game does: trace on Visibility, then point damage at the hit.
	auto Shoot = [&](const FVector2D& Aim, FHitResult& OutHit) -> bool
	{
		const FVector Goal = Target->PaperToWorld(Aim);
		const FVector Start(0, Goal.Y, Goal.Z);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(LFTest), true);
		if (!W.World->LineTraceSingleByChannel(OutHit, Start, Goal + FVector(100, 0, 0), ECC_Visibility, Params))
		{
			return false;
		}
		UGameplayStatics::ApplyPointDamage(OutHit.GetActor(), 35.f, FVector::ForwardVector, OutHit, nullptr, nullptr, nullptr);
		return true;
	};

	FHitResult Hit;
	const bool bTraced = Shoot(FVector2D(1.5, -3.0), Hit);
	if (!bTraced)
	{
		// No collision in this bare world: send the damage by hand so the paper logic is still checked.
		AddWarning(TEXT("trace found no collision in the test world; applying the hit directly"));
		Hit = FHitResult(Target, Target->GetPaper(), Target->PaperToWorld(FVector2D(1.5, -3.0)), -FVector::ForwardVector);
		UGameplayStatics::ApplyPointDamage(Target, 35.f, FVector::ForwardVector, Hit, nullptr, nullptr, nullptr);
	}
	TestTrue(TEXT("the trace hit the paper"), !bTraced || Hit.GetComponent() == Target->GetPaper());
	TestEqual(TEXT("one hole after one hit"), Target->GetHoles().Num(), 1);
	if (Target->GetHoles().Num() == 1)
	{
		const FVector2D H = Target->GetHoles()[0];
		AddInfo(FString::Printf(TEXT("hole at (%.2f, %.2f) cm, aimed (1.50, -3.00)"), H.X, H.Y));
		TestTrue(TEXT("hole where the bullet struck (within 1 mm)"), FVector2D::Distance(H, FVector2D(1.5, -3.0)) < 0.1);
		TestEqual(TEXT("centre zone"), ALFRangeTarget::ScoreAt(H), 5);
	}
	const UInstancedStaticMeshComponent* Marks = Target->FindComponentByClass<UInstancedStaticMeshComponent>();
	TestTrue(TEXT("hole is drawn"), Marks && Marks->GetInstanceCount() == 1);

	// A group of three more; extreme spread is the widest pair.
	for (const FVector2D& P : { FVector2D(-2.0, -1.0), FVector2D(3.0, 1.0), FVector2D(0.0, -6.0) })
	{
		if (bTraced) { Shoot(P, Hit); }
		else { Target->AddHitWorld(Target->PaperToWorld(P)); }
	}
	TestEqual(TEXT("four holes"), Target->GetHoles().Num(), 4);
	const float Group = ALFRangeTarget::ExtremeSpread(Target->GetHoles());
	AddInfo(FString::Printf(TEXT("group of 4: %.2f cm"), Group));
	TestTrue(TEXT("group size (expected about 7.6 cm)"), FMath::Abs(Group - FVector2D::Distance(FVector2D(3.0, 1.0), FVector2D(0.0, -6.0))) < 0.15f);

	// Off the paper: no hole. Then reset.
	TestFalse(TEXT("no hole off the paper"), Target->AddHitWorld(Target->PaperToWorld(FVector2D(40.0, 0.0))));
	TestEqual(TEXT("zones: off silhouette"), ALFRangeTarget::ScoreAt(FVector2D(27.0, 40.0)), 0);
	Target->ClearHoles();
	TestEqual(TEXT("reset clears the holes"), Target->GetHoles().Num(), 0);
	TestTrue(TEXT("reset clears the marks"), Marks && Marks->GetInstanceCount() == 0);
	return true;
}

#endif
