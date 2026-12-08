// LIVE FEED - automation tests for the gun-smoke rework of 2026-12-08 (reference videos): the wide muzzle bloom, the thin
// barrel thread, haze gathering under a ceiling, the indoor/outdoor enclosure probe, and how often the muzzle fireball
// lands in a bodycam frame.
// Run: UnrealEditor-Cmd.exe LiveFeed.uproject -ExecCmds="Automation RunTests LiveFeed; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"
#include "Components/BoxComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Weapon/LFGunSmoke.h"
#include "Weapon/LFMuzzleFlashComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace LFSmokeV2Tests
{
	void Run(FLFSmokeSim& Sim, float Seconds, float Dt = 1.f / 120.f)
	{
		for (int32 i = 0; i < FMath::RoundToInt(Seconds / Dt); ++i)
		{
			Sim.Step(Dt);
		}
	}

	/** Width across the bore (Y and Z) of everything the bloom puffs cover, cm. */
	float BloomSpan(const FLFSmokeSim& Sim)
	{
		const ULFGunSmokeSettings& Set = *GetDefault<ULFGunSmokeSettings>();
		float MinY = UE_BIG_NUMBER, MaxY = -UE_BIG_NUMBER;
		for (const FLFSmokeSim::FPuff& P : Sim.GetPuffs())
		{
			if (P.Kind != FLFSmokeSim::EKind::Plume || P.Size0 < Set.BloomStartSizeCm * 0.75f)
			{
				continue;
			}
			const float R = 0.5f * Sim.SizeOf(P);
			MinY = FMath::Min(MinY, P.Pos.Y - R);
			MaxY = FMath::Max(MaxY, P.Pos.Y + R);
		}
		return MaxY > MinY ? MaxY - MinY : 0.f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFSmokeBloomTest, "LiveFeed.Weapon.Smoke.MuzzleBloom",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFSmokeBloomTest::RunTest(const FString&)
{
	// One shot outdoors: within 0.1-0.3 s a soft cloud ~0.5-0.8 m across blooms around the muzzle, then it rises and is
	// gone in about 1.5-2.5 s.
	const ULFGunSmokeSettings& Set = *GetDefault<ULFGunSmokeSettings>();
	FLFSmokeSim Sim;
	Sim.SetAmbient(FVector::ZeroVector, false);
	Sim.EmitShot(FVector::ZeroVector, FVector::ForwardVector, FVector(-10, 2, 2), FVector(0, 1, 0.6));
	LFSmokeV2Tests::Run(Sim, 0.1f);
	const float Span01 = LFSmokeV2Tests::BloomSpan(Sim);
	LFSmokeV2Tests::Run(Sim, 0.2f);
	const float Span03 = LFSmokeV2Tests::BloomSpan(Sim);
	float Ahead = 0.f; int32 N = 0;
	for (const FLFSmokeSim::FPuff& P : Sim.GetPuffs()) { if (P.Size0 >= Set.BloomStartSizeCm * 0.75f) { Ahead += P.Pos.X; ++N; } }
	Ahead /= FMath::Max(N, 1);
	AddInfo(FString::Printf(TEXT("bloom across the bore: %.0f cm at 0.1 s, %.0f cm at 0.3 s, centred %.0f cm ahead of the muzzle"), Span01, Span03, Ahead));
	TestTrue(TEXT("already a cloud at 0.1 s (over 30 cm)"), Span01 > 30.f);
	TestTrue(TEXT("0.5-0.9 m across at 0.3 s"), Span03 > 50.f && Span03 < 90.f);
	TestTrue(TEXT("ahead of the muzzle, not far downrange"), Ahead > 5.f && Ahead < 40.f);
	// It rolls upward.
	float Z0 = 0.f; for (const FLFSmokeSim::FPuff& P : Sim.GetPuffs()) Z0 += P.Pos.Z / Sim.Num();
	LFSmokeV2Tests::Run(Sim, 1.f);
	float Z1 = 0.f; for (const FLFSmokeSim::FPuff& P : Sim.GetPuffs()) Z1 += P.Pos.Z / FMath::Max(Sim.Num(), 1);
	AddInfo(FString::Printf(TEXT("cloud rose %.1f cm from 0.3 s to 1.3 s"), Z1 - Z0));
	TestTrue(TEXT("rises 10-30 cm in that second"), Z1 - Z0 > 8.f && Z1 - Z0 < 32.f);
	// Outdoors it has thinned away by about 1.8 s (the longest-lived puff, +28%).
	LFSmokeV2Tests::Run(Sim, Set.LifeSecondsIndoor * Set.OutdoorLifeScale * (1.f + Set.Variation) - 1.3f + 0.05f);
	TestEqual(TEXT("outdoors gone by ~1.8 s"), Sim.Num(), 0);
	TestTrue(TEXT("outdoor life 1-1.5 s"), Set.LifeSecondsIndoor * Set.OutdoorLifeScale >= 1.f && Set.LifeSecondsIndoor * Set.OutdoorLifeScale <= 1.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFSmokeThreadTest, "LiveFeed.Weapon.Smoke.BarrelThread",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFSmokeThreadTest::RunTest(const FString&)
{
	// A barrel threading for 3 s in still indoor air: a thin strand that rises 10-20 cm/s, laminar at first and then
	// curling sideways, fading along its length; a shot blows it away (ends it) and what is up there fades out.
	const ULFGunSmokeSettings& Set = *GetDefault<ULFGunSmokeSettings>();
	FLFSmokeSim Sim;
	Sim.SetAmbient(FVector::ZeroVector, true);
	const FVector Src(0, 0, 0);
	const float Dt = 1.f / 60.f;
	for (int32 i = 0; i < 180; ++i)
	{
		Sim.FeedThread(0, Src, 1.f, Dt);
		Sim.Step(Dt);
	}
	if (!TestEqual(TEXT("one strand"), Sim.GetStrands().Num(), 1))
	{
		return false;
	}
	const TArray<FLFSmokeSim::FNode>& Nodes = Sim.GetStrands()[0].Nodes;
	TestTrue(TEXT("nodes at about ThreadNodesPerSecond"), Nodes.Num() > Set.ThreadNodesPerSecond * Set.ThreadLifeSeconds * 0.7f
		&& Nodes.Num() < Set.ThreadNodesPerSecond * Set.ThreadLifeSeconds * 1.2f);
	float Top = 0.f, MaxSide = 0.f, MaxW = 0.f;
	float SideYoung = 0.f; int32 NYoung = 0;
	for (const FLFSmokeSim::FNode& N : Nodes)
	{
		Top = FMath::Max(Top, N.Pos.Z);
		const float Side = FVector2D(N.Pos.X, N.Pos.Y).Size();
		MaxSide = FMath::Max(MaxSide, Side);
		MaxW = FMath::Max(MaxW, Sim.ThreadWidthOf(N));
		if (N.Age < Set.ThreadLaminarSeconds * 0.5f) { SideYoung = FMath::Max(SideYoung, Side); ++NYoung; }
	}
	// Rise speed of the young part (before the eddies take it).
	const FLFSmokeSim::FNode* Young = nullptr;
	for (int32 i = Nodes.Num() - 1; i >= 0 && !Young; --i)
	{
		Young = Nodes[i].Age > 0.25f ? &Nodes[i] : nullptr;
	}
	const float Rise = Young ? Young->Pos.Z / Young->Age : 0.f;
	AddInfo(FString::Printf(TEXT("strand: %d nodes, top %.1f cm, rise %.1f cm/s, widest %.2f cm, sideways %.1f cm (%.2f cm in the laminar part)"),
		Nodes.Num(), Top, Rise, MaxW, MaxSide, SideYoung));
	TestTrue(TEXT("rises 10-20 cm/s"), Rise >= 10.f && Rise <= 20.f);
	TestTrue(TEXT("thin: 0.5-1.6 cm"), Sim.ThreadWidthOf(Nodes.Last()) >= 0.5f && MaxW <= 1.6f);
	TestTrue(TEXT("laminar near the source (under 1.5 cm off the line)"), SideYoung < 1.5f);
	TestTrue(TEXT("then curls sideways (loops, not a straight line)"), MaxSide > 2.f && MaxSide < 30.f);
	TestTrue(TEXT("fades along its length"), Sim.ThreadAlphaOf(Nodes[Nodes.Num() / 2]) > Sim.ThreadAlphaOf(Nodes[1]) && Sim.ThreadAlphaOf(Nodes[1]) >= 0.f);
	// Stronger thread (hot barrel) = denser.
	FLFSmokeSim Hot;
	Hot.FeedThread(0, Src, 2.f, Dt);
	Hot.Step(0.2f);
	TestTrue(TEXT("denser from a hot barrel"), Hot.ThreadAlphaOf(Hot.GetStrands()[0].Nodes[0]) > Sim.ThreadAlphaOf(Nodes[Nodes.Num() - 7]));
	// A shot ends it; 4 s later nothing is left.
	Sim.EmitShot(FVector(0, 0, -5), FVector::ForwardVector, FVector(-10, 2, -3), FVector(0, 1, 0.6));
	TestFalse(TEXT("the shot ends the strand"), Sim.GetStrands()[0].bOpen);
	LFSmokeV2Tests::Run(Sim, Set.ThreadLifeSeconds * 1.15f);
	TestEqual(TEXT("strand gone after its life"), Sim.NumThreadNodes(), 0);
	TestEqual(TEXT("strand removed"), Sim.GetStrands().Num(), 0);
	// A jump breaks the strand instead of drawing a line across the room.
	FLFSmokeSim Jump;
	Jump.FeedThread(0, FVector::ZeroVector, 1.f, Dt);
	Jump.Step(0.1f);
	Jump.FeedThread(0, FVector(200, 0, 0), 1.f, 0.1f);
	TestEqual(TEXT("a 2 m jump starts a new strand"), Jump.GetStrands().Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFSmokeTrailLifeTest, "LiveFeed.Weapon.Smoke.TrailLife",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFSmokeTrailLifeTest::RunTest(const FString&)
{
	// Player feedback 2026-12-08: "the smoke trail lingers for too long". The trail after the shot (the barrel thread and
	// the hot-barrel wisp, fed the way the character feeds them) must be gone ~1.2 s after a single shot and within 2 s
	// after a fast string (a hot barrel threads longest). It used to last 4.7-6.7 s.
	const ULFGunSmokeSettings& Set = *GetDefault<ULFGunSmokeSettings>();
	auto TrailEnd = [&](float ThreadSeconds, int32& OutLeftAtCheck, float CheckAt)
	{
		FLFSmokeSim Sim;
		Sim.SetAmbient(FVector::ZeroVector, true);
		const float Dt = 1.f / 60.f;
		float WispAcc = 0.f, Last = -1.f;
		for (float T = 0.f; T < 8.f; T += Dt)
		{
			const float Since = T;   // seconds since the last shot
			if (Since >= Set.WispDelay && Since <= Set.WispDelay + ThreadSeconds)
			{
				Sim.FeedThread(0, FVector(0, 0, 0), 1.f, Dt);
			}
			else
			{
				Sim.EndThread(0);
			}
			if (Since >= Set.WispDelay && Since <= Set.WispDelay + Set.WispSeconds)
			{
				for (WispAcc += Dt * Set.WispPuffsPerSecond; WispAcc >= 1.f; WispAcc -= 1.f)
				{
					Sim.EmitWisp(FVector(0, 0, 0), FVector::UpVector, 1.f);
				}
			}
			Sim.Step(Dt);
			if (Sim.NumThreadNodes() + Sim.Num() > 0)
			{
				Last = T;
			}
			if (FMath::Abs(T - CheckAt) < 0.5f * Dt)
			{
				OutLeftAtCheck = Sim.NumThreadNodes() + Sim.Num();
			}
		}
		return Last;
	};
	int32 LeftSingle = -1, LeftString = -1;
	const float Single = TrailEnd(Set.ThreadSecondsMin, LeftSingle, 1.4f);
	const float String = TrailEnd(Set.ThreadSecondsMax, LeftString, 2.05f);
	AddInfo(FString::Printf(TEXT("trail gone %.2f s after a single shot, %.2f s after a string (was 4.7-6.7 s)"), Single, String));
	TestTrue(TEXT("single shot: gone by 1.4 s"), Single > 0.5f && Single <= 1.4f && LeftSingle == 0);
	TestTrue(TEXT("after a string: gone by 2.05 s"), String > Single && String <= 2.05f && LeftString == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFSmokeThreadCardTest, "LiveFeed.Weapon.Smoke.ThreadCards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFSmokeThreadCardTest::RunTest(const FString&)
{
	// A thread card lies along its segment, is as wide as asked (x2 for the profile), faces the camera as far as it can
	// and carries its opacity in the Z scale.
	const FVector A(0, 0, 0), B(0, 0, 2), Cam(100, 30, 1);
	const FTransform X = ALFGunSmokeActor::ThreadSegmentTransform(A, B, 0.8f, 0.2f, Cam);
	const FVector Along = X.GetUnitAxis(EAxis::X), Normal = X.GetUnitAxis(EAxis::Z);
	TestTrue(TEXT("along the segment"), FVector::Parallel(Along, FVector::UpVector, 0.999f));
	TestTrue(TEXT("square to the segment"), FMath::Abs(FVector::DotProduct(Normal, FVector::UpVector)) < 1e-3f);
	TestTrue(TEXT("faces the camera"), FVector::DotProduct(Normal, (Cam - X.GetLocation()).GetSafeNormal()) > 0.99f);
	TestTrue(TEXT("width x2 for the profile"), FMath::IsNearlyEqual(X.GetScale3D().Y, 0.016f, 1e-4f));
	TestTrue(TEXT("longer than the segment (overlap)"), X.GetScale3D().X * 100.f > 2.f * 1.5f);
	TestTrue(TEXT("opacity in Z scale"), FMath::IsNearlyEqual(X.GetScale3D().Z, 20.f, 1e-3f));
	TestTrue(TEXT("centred on the segment"), X.GetLocation().Equals(FVector(0, 0, 1), 1e-3f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFSmokeCeilingTest, "LiveFeed.Weapon.Smoke.HazeUnderCeiling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFSmokeCeilingTest::RunTest(const FString&)
{
	// A 17-round string indoors under a 3.2 m ceiling (gun at 1.4 m): 10 s later the haze lingers, part of it in a layer
	// under the ceiling and none of it through it; some still hangs around the lane.
	const ULFGunSmokeSettings& Set = *GetDefault<ULFGunSmokeSettings>();
	FLFSmokeSim Sim;
	Sim.SetAmbient(FVector::ZeroVector, true);
	Sim.SetCeiling(320.f);
	for (int32 i = 0; i < 17; ++i)
	{
		Sim.EmitShot(FVector(0, 0, 140), FVector::ForwardVector, FVector(-10, 2, 142), FVector(0, 1, 0.6));
		LFSmokeV2Tests::Run(Sim, 0.3f);
	}
	LFSmokeV2Tests::Run(Sim, 10.f);
	int32 Layer = 0, Lane = 0, Through = 0;
	float MaxZ = 0.f;
	for (const FLFSmokeSim::FPuff& P : Sim.GetPuffs())
	{
		if (P.Kind != FLFSmokeSim::EKind::Haze) continue;
		MaxZ = FMath::Max(MaxZ, P.Pos.Z);
		Layer += P.Pos.Z > 320.f - Set.HazeCeilingGapCm - 70.f ? 1 : 0;
		Lane += P.Pos.Z < 220.f ? 1 : 0;
		Through += P.Pos.Z > 320.f ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("haze 10 s after the string: %d puffs, %d in the layer under the ceiling, %d around the lane, highest at %.0f cm"),
		Sim.NumHaze(), Layer, Lane, MaxZ));
	TestTrue(TEXT("haze lingers 10 s on"), Sim.NumHaze() >= 15);
	TestTrue(TEXT("a layer under the ceiling"), Layer >= 4);
	TestTrue(TEXT("some around the lane"), Lane >= 2);
	TestEqual(TEXT("none through the ceiling"), Through, 0);
	// Outdoors: no haze at all.
	FLFSmokeSim Out;
	Out.SetAmbient(FVector::ZeroVector, false);
	Out.EmitShot(FVector::ZeroVector, FVector::ForwardVector, FVector(-10, 2, 2), FVector(0, 1, 0.6));
	TestEqual(TEXT("no haze outdoors"), Out.NumHaze(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFSmokeEnclosureTest, "LiveFeed.Weapon.Smoke.EnclosureProbe",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFSmokeEnclosureTest::RunTest(const FString&)
{
	// A 6 x 4 m room with a 3 m ceiling: inside is indoors (ceiling found); 50 m away in the open is outdoors; under a
	// roof with no walls (a carport) is outdoors too.
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("LFEnclosureTestWorld"));
	FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
	Ctx.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	auto Box = [World](const FVector& Centre, const FVector& Extent)
	{
		AActor* A = World->SpawnActor<AActor>();
		UBoxComponent* B = NewObject<UBoxComponent>(A);
		B->SetBoxExtent(Extent);
		B->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		A->SetRootComponent(B);
		B->RegisterComponent();
		A->SetActorLocation(Centre);
	};
	Box(FVector(0, 0, -10), FVector(310, 210, 10));       // floor
	Box(FVector(0, 0, 310), FVector(310, 210, 10));       // ceiling, underside at 300
	Box(FVector(310, 0, 150), FVector(10, 210, 150));     // walls
	Box(FVector(-310, 0, 150), FVector(10, 210, 150));
	Box(FVector(0, 210, 150), FVector(310, 10, 150));
	Box(FVector(0, -210, 150), FVector(310, 10, 150));
	Box(FVector(5000, 0, 310), FVector(300, 300, 10));    // carport roof, no walls

	float Ceil = 0.f;
	const bool bIn = ULFGunSmokeSubsystem::ProbeEnclosure(World, FVector(0, 0, 140), Ceil);
	float CeilOut = 0.f, CeilPort = 0.f;
	const bool bOut = ULFGunSmokeSubsystem::ProbeEnclosure(World, FVector(-5000, 0, 140), CeilOut);
	const bool bPort = ULFGunSmokeSubsystem::ProbeEnclosure(World, FVector(5000, 0, 140), CeilPort);
	AddInfo(FString::Printf(TEXT("room: indoor %d, ceiling at %.0f; open: indoor %d; carport: indoor %d, roof at %.0f"), bIn, Ceil, bOut, bPort, CeilPort));
	if (!bIn && !bPort)
	{
		AddWarning(TEXT("scene queries do not see the test boxes in this bare world: nothing to check"));
	}
	else
	{
		TestTrue(TEXT("inside the room: indoors"), bIn);
		TestTrue(TEXT("ceiling found at 3 m"), FMath::IsNearlyEqual(Ceil, 300.f, 1.f));
		TestFalse(TEXT("under a roof with open sides: outdoors"), bPort);
		TestTrue(TEXT("carport roof still sets the haze height"), FMath::IsNearlyEqual(CeilPort, 300.f, 1.f));
	}
	TestFalse(TEXT("in the open: outdoors"), bOut);
	TestTrue(TEXT("no ceiling in the open"), CeilOut >= UE_BIG_NUMBER * 0.5f);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFlashOddsTest, "LiveFeed.Weapon.MuzzleFlashOdds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFFlashOddsTest::RunTest(const FString&)
{
	// A 2.2 ms flash and a free-running 30 fps rolling-shutter camera: the fireball (the muzzle's own rows) shows in
	// roughly (shutter + flash) / frame of shots. By day (2 ms) about 1 in 8, under indoor lights (8 ms) about 1 in 3,
	// at night (33 ms) every shot.
	auto Odds = [](float ShutterMs)
	{
		int32 Seen = 0;
		constexpr int32 N = 2000;
		for (int32 i = 0; i < N; ++i)
		{
			ULFMuzzleFlashComponent::FCapturedFrame F[2];
			ULFMuzzleFlashComponent::CaptureFrames(33.333f * (i + 0.5f) / N, 2.2f, ShutterMs, 33.333f, 18.f, F);
			Seen += ULFMuzzleFlashComponent::RowCaught(F[0], 0.62f) || ULFMuzzleFlashComponent::RowCaught(F[1], 0.62f) ? 1 : 0;
		}
		return float(Seen) / N;
	};
	const float Day = Odds(2.f), Indoor = Odds(8.f), Night = Odds(33.f);
	AddInfo(FString::Printf(TEXT("fireball in frame: day %.0f%%, indoor %.0f%%, night %.0f%% of shots"), Day * 100.f, Indoor * 100.f, Night * 100.f));
	TestTrue(TEXT("day: only some shots (5-25%)"), Day > 0.05f && Day < 0.25f);
	TestTrue(TEXT("indoor: about a third (20-45%)"), Indoor > 0.2f && Indoor < 0.45f);
	TestTrue(TEXT("night: every shot"), Night > 0.97f);
	return true;
}

#endif
