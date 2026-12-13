// LIVE FEED - automation tests for the hold's physiology and the gun meeting walls: the breathing cycle and post-sprint
// exertion, arm fatigue on a long aimed hold, and weapon obstruction (the gun pulls back and tips up at a wall).
// Run: UnrealEditor-Cmd.exe LiveFeed.uproject -ExecCmds="Automation RunTests LiveFeed; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"
#include "Bodycam/LFBodycamCharacter.h"
#include "Components/BoxComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Range/LFRangeManager.h"
#include "Weapon/LFObstruction.h"
#include "Weapon/LFWeaponDynamicsComponent.h"
#include "Weapon/LFWeaponProfile.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace LFHoldFatigueTests
{
	ULFWeaponDynamicsComponent* Make(ULFPistolProfile*& OutProfile, int32 Seed = 21)
	{
		OutProfile = NewObject<ULFPistolProfile>();
		ULFWeaponDynamicsComponent* C = NewObject<ULFWeaponDynamicsComponent>();
		C->SetProfile(OutProfile);
		C->SetSeed(Seed);
		return C;
	}

	void Run(ULFWeaponDynamicsComponent* C, float Seconds)
	{
		for (int32 Ms = 0; Ms < int32(Seconds * 1000.f); ++Ms) { C->AdvanceSimulation(0.001f); }
	}

	/** Pitch sway RMS (deg) over the next Seconds. */
	double SwayRms(ULFWeaponDynamicsComponent* C, float Seconds)
	{
		double Sum = 0.0;
		const int32 N = int32(Seconds * 1000.f);
		for (int32 Ms = 0; Ms < N; ++Ms)
		{
			C->AdvanceSimulation(0.001f);
			Sum += FMath::Square(C->GetSwayDeviation().Pitch);
		}
		return FMath::Sqrt(Sum / N);
	}

	/** A bare game world (no map), ticked by hand (see LFReloadTests). */
	struct FTestWorld
	{
		UWorld* World = nullptr;
		FTestWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("LFObstructionTestWorld"));
			FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
			Ctx.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			World->GetWorldSettings()->NotifyBeginPlay();
		}
		void Tick(float Seconds, ALFBodycamCharacter* Char)
		{
			for (int32 i = 0; i < FMath::CeilToInt(Seconds * 60.f); ++i)
			{
				World->Tick(LEVELTICK_All, 1.f / 60.f);
				Char->GetWeaponDynamics()->AdvanceSimulation(1.f / 60.f);
				Char->Tick(1.f / 60.f);
			}
		}
		~FTestWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFBreathingExertionTest, "LiveFeed.Weapon.Pistol.BreathingAndExertion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFBreathingExertionTest::RunTest(const FString&)
{
	// The breathing waveform: zero mean, unit RMS, top of the inhale at 40% of the cycle.
	double Mean = 0.0, Sq = 0.0, PeakAt = 0.0, Peak = -1e9;
	const int32 N = 10000;
	for (int32 i = 0; i < N; ++i)
	{
		const double Ph = (i + 0.5) / N;
		const double V = ULFWeaponDynamicsComponent::BreathShape(Ph);
		Mean += V / N;
		Sq += V * V / N;
		if (V > Peak) { Peak = V; PeakAt = Ph; }
	}
	TestTrue(TEXT("breath shape zero mean"), FMath::Abs(Mean) < 0.01);
	TestTrue(TEXT("breath shape unit RMS"), FMath::Abs(FMath::Sqrt(Sq) - 1.0) < 0.01);
	TestTrue(TEXT("inhale peaks at 40% of the cycle"), FMath::Abs(PeakAt - 0.4) < 0.01);

	// Rest: 12-20 breaths/min. A hard sprint: faster breathing and a bigger hold sway, which fade again at rest.
	ULFPistolProfile* P;
	ULFWeaponDynamicsComponent* C = LFHoldFatigueTests::Make(P);
	const float RestBpm = C->GetBreathsPerMinute();
	C->SetAiming(true);
	LFHoldFatigueTests::Run(C, 3.f);
	const double RestRms = LFHoldFatigueTests::SwayRms(C, 12.f);

	C->SetAiming(false);
	C->SetHoldState(600.f, false, true);
	LFHoldFatigueTests::Run(C, 12.f);
	const float SprintBpm = C->GetBreathsPerMinute();
	C->SetHoldState(0.f, false, false);
	C->SetAiming(true);
	LFHoldFatigueTests::Run(C, 2.5f);
	const float AfterBpm = C->GetBreathsPerMinute();
	const double AfterRms = LFHoldFatigueTests::SwayRms(C, 8.f);
	C->SetAiming(false);
	LFHoldFatigueTests::Run(C, 60.f);
	const float RecoveredBpm = C->GetBreathsPerMinute();

	AddInfo(FString::Printf(TEXT("breaths/min: rest %.1f, end of sprint %.1f, aiming after it %.1f, a minute later %.1f; sway RMS rest %.3f deg, after sprint %.3f deg (x%.2f)"),
		RestBpm, SprintBpm, AfterBpm, RecoveredBpm, RestRms, AfterRms, AfterRms / RestRms));
	TestTrue(TEXT("resting breathing 12-20/min"), RestBpm >= 12.f && RestBpm <= 20.f);
	TestTrue(TEXT("breathing fast after a sprint (> 30/min)"), SprintBpm > 30.f && AfterBpm > 28.f);
	TestTrue(TEXT("sway clearly larger after a sprint"), AfterRms > 1.4 * RestRms);
	TestTrue(TEXT("breathing back near rest after a minute"), RecoveredBpm < 20.f);
	TestTrue(TEXT("exertion recovered"), C->GetExertion() < 0.05f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFArmFatigueTest, "LiveFeed.Weapon.Pistol.ArmFatigue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFArmFatigueTest::RunTest(const FString&)
{
	// Holding the aim past ~20 s slowly grows the sway; lowering the gun rests the arms. The first 20 s stay at the
	// baseline (the reduced hold sway).
	ULFPistolProfile* P;
	ULFWeaponDynamicsComponent* C = LFHoldFatigueTests::Make(P, 33);
	TestEqual(TEXT("pistol: fatigue starts after 20 s"), P->ArmFatigueStartSeconds, 20.f);
	double Expected = FMath::Square(P->BreathCycleMradPitch);
	for (const FLFSwayBand& B : P->SwayBands) { Expected += FMath::Square(B.RmsMradPitch); }
	Expected = FMath::Sqrt(Expected) * 0.0572958;

	C->SetAiming(true);
	LFHoldFatigueTests::Run(C, 4.f);
	const double Fresh = LFHoldFatigueTests::SwayRms(C, 14.f);   // 4-18 s
	LFHoldFatigueTests::Run(C, 1.f);
	const float At19 = C->GetArmFatigue();
	LFHoldFatigueTests::Run(C, 42.f);
	const float At62 = C->GetArmFatigue();
	const double Tired = LFHoldFatigueTests::SwayRms(C, 14.f);   // 62-76 s
	C->SetAiming(false);
	LFHoldFatigueTests::Run(C, 3.f);
	const float Rested = C->GetArmFatigue();
	const float HoldAfterRest = C->GetAimHoldSeconds();
	C->SetAiming(true);
	LFHoldFatigueTests::Run(C, 5.f);
	const float Reaimed = C->GetArmFatigue();

	AddInfo(FString::Printf(TEXT("sway RMS fresh %.3f deg (expected %.3f), after 60 s %.3f deg (x%.2f); fatigue %.2f at 19 s, %.2f at 62 s, %.2f after 3 s lowered (hold %.1f s), %.2f re-aimed"),
		Fresh, Expected, Tired, Tired / Fresh, At19, At62, Rested, HoldAfterRest, Reaimed));
	TestTrue(TEXT("baseline sway unchanged by the breathing cycle (within 30%)"), FMath::Abs(Fresh - Expected) / Expected < 0.3);
	TestEqual(TEXT("no fatigue before 20 s"), At19, 0.f);
	TestTrue(TEXT("full fatigue a minute in"), At62 > 0.95f);
	TestTrue(TEXT("sway grows with fatigue"), Tired > 1.25 * Fresh && Tired < 2.2 * Fresh);
	TestEqual(TEXT("lowering the gun rests the arms"), Rested, 0.f);
	TestTrue(TEXT("hold time reset"), HoldAfterRest < 1.f);
	TestEqual(TEXT("a fresh hold starts without fatigue"), Reaimed, 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFObstructionMathTest, "LiveFeed.Weapon.Obstruction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFObstructionMathTest::RunTest(const FString&)
{
	// Gun at the origin, barrel down +X, slide up: however far a wall intrudes (up to the full retract), the muzzle
	// comes back at least that far, and the barrel tips up and a little in.
	const FQuat Q = FRotationMatrix::MakeFromYZ(FVector::ForwardVector, FVector::UpVector).ToQuat();
	const FTransform Grip(Q, FVector::ZeroVector);
	const FVector Muzzle(0.f, 18.f, 0.f);
	const float MaxRetract = 22.f, Tilt = 60.f, Inward = 15.f, Path = 60.f;
	TestEqual(TEXT("nothing in the way"), FLFObstruction::TargetAlpha(Path, Path, MaxRetract), 0.f);
	TestEqual(TEXT("hit beyond the path"), FLFObstruction::TargetAlpha(Path, Path + 10.f, MaxRetract), 0.f);
	TestTrue(TEXT("half way"), FMath::IsNearlyEqual(FLFObstruction::TargetAlpha(Path, Path - 11.f, MaxRetract), 0.5f, 1e-4f));
	TestEqual(TEXT("fully obstructed"), FLFObstruction::TargetAlpha(Path, 0.f, MaxRetract), 1.f);
	TestTrue(TEXT("no change when clear"), FLFObstruction::Apply(Grip, 0.f, MaxRetract, Tilt, Inward).Equals(Grip));

	const float Reach0 = FLFObstruction::MuzzleReach(Grip, Grip, Muzzle);
	bool bClears = true, bMonotonic = true;
	float PrevReach = Reach0;
	for (int32 In = 1; In <= 22; ++In)
	{
		const float A = FLFObstruction::TargetAlpha(Path, Path - In, MaxRetract);
		const float Reach = FLFObstruction::MuzzleReach(Grip, FLFObstruction::Apply(Grip, A, MaxRetract, Tilt, Inward), Muzzle);
		bClears &= Reach0 - Reach >= In - 0.01f;
		bMonotonic &= Reach <= PrevReach + 1e-3f;
		PrevReach = Reach;
	}
	TestTrue(TEXT("the muzzle comes back at least as far as the wall intrudes"), bClears);
	TestTrue(TEXT("the further the intrusion, the further back"), bMonotonic);
	const FTransform Full = FLFObstruction::Apply(Grip, 1.f, MaxRetract, Tilt, Inward);
	const FVector Bore = Full.GetRotation().GetAxisY();
	const float Up = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float(FVector::DotProduct(Bore, FVector::ForwardVector)), -1.f, 1.f)));
	AddInfo(FString::Printf(TEXT("fully obstructed: back %.1f cm, barrel tipped %.1f deg (up %.2f, in %.2f), muzzle reach %.1f -> %.1f cm"),
		-Full.GetLocation().X, Up, Bore.Z, FVector::DotProduct(Bore, Q.GetAxisX()), Reach0, PrevReach));
	TestTrue(TEXT("tipped by ObstructionTiltDeg"), FMath::Abs(Up - Tilt) < 0.5f);
	TestTrue(TEXT("muzzle up"), Bore.Z > 0.8f);
	TestTrue(TEXT("and a little in"), FVector::DotProduct(Bore, Q.GetAxisX()) > 0.1f);
	TestTrue(TEXT("pulled back MaxRetract"), FMath::IsNearlyEqual(float(-Full.GetLocation().X), MaxRetract, 0.01f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFObstructionWallTest, "LiveFeed.Bodycam.ObstructionAtWall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFObstructionWallTest::RunTest(const FString&)
{
	// The character aims at open space, then a wall is put where the gun would be: the gun pulls back and tips up so
	// the muzzle stays out of the wall; with the wall gone it pushes back out.
	LFHoldFatigueTests::FTestWorld W;
	W.World->SpawnActor<ALFRangeManager>();
	APlayerController* PC = W.World->SpawnActor<APlayerController>();
	ALFBodycamCharacter* Char = W.World->SpawnActor<ALFBodycamCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("character spawned"), Char) || !TestNotNull(TEXT("controller spawned"), PC))
	{
		return false;
	}
	PC->SetAsLocalPlayerController();
	PC->Possess(Char);
	W.Tick(1.5f, Char);
	Char->SetAimHeldForTest(true);
	W.Tick(1.f, Char);
	const float ClearAlpha = Char->GetObstructionAlpha();
	const FVector Free = Char->GetUnobstructedMuzzle();
	TestEqual(TEXT("nothing in the way: gun out"), ClearAlpha, 0.f);

	auto MakeWall = [&W](float FaceX)
	{
		AActor* Wall = W.World->SpawnActor<AActor>();
		UBoxComponent* Box = NewObject<UBoxComponent>(Wall, TEXT("WallBox"));
		Box->SetBoxExtent(FVector(5.f, 150.f, 200.f));
		Box->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Wall->SetRootComponent(Box);
		Box->RegisterComponent();
		Wall->SetActorLocation(FVector(FaceX + 5.f, 0.f, 100.f));
		return Wall;
	};
	// A wall 12 cm short of where the muzzle was, then one 20 cm short. (Close up, the barrel also converges steeply up
	// onto the wall under the lens, which by itself can take the muzzle out of the wall; either way it must stay out.)
	bool bAny = false, bPulled = false;
	for (const float Short : { 12.f, 20.f })
	{
		const float Face = float(Free.X) - Short;
		AActor* Wall = MakeWall(Face);
		FHitResult Probe;
		if (!W.World->LineTraceSingleByObjectType(Probe, FVector(Face - 50.f, Free.Y, Free.Z), FVector(Face + 5.f, Free.Y, Free.Z), FCollisionObjectQueryParams(ECC_WorldStatic)))
		{
			AddWarning(TEXT("scene queries do not see the test wall in this bare world: nothing to check"));
			Wall->Destroy();
			break;
		}
		bAny = true;
		W.Tick(1.f, Char);
		const FVector M = Char->GetPosedMuzzle();
		AddInfo(FString::Printf(TEXT("wall %.0f cm short of the free muzzle: obstruction %.2f, muzzle %.1f cm in front of the wall face (free %.1f cm past it)"),
			Short, Char->GetObstructionAlpha(), Face - M.X, Short));
		// The wall tuck (camera sphere trace) now usually gets there first and keeps the barrel sweep clear.
		bPulled |= Char->GetObstructionAlpha() > 0.3f || Char->GetWallTuckAlpha() > 0.3f;
		TestTrue(FString::Printf(TEXT("wall %.0f cm short: the muzzle stays out of the wall"), Short), M.X <= Face + 0.5f);
		// The barrel itself, not the muzzle's height: the tuck also draws the gun down and back towards the chest.
		const float TipDeg = float(Char->GetPosedBarrel().Rotation().Pitch);
		AddInfo(FString::Printf(TEXT("wall %.0f cm short: barrel %.1f deg up, muzzle %.1f cm over its free height, tuck %.2f"), Short, TipDeg, M.Z - Free.Z, Char->GetWallTuckAlpha()));
		TestTrue(FString::Printf(TEXT("wall %.0f cm short: barrel tipped up"), Short), TipDeg > 10.f);
		Wall->Destroy();
	}
	if (bAny)
	{
		TestTrue(TEXT("the wall pulls the gun back"), bPulled);
		W.Tick(1.f, Char);
		TestTrue(TEXT("wall gone: the gun pushes back out"), Char->GetObstructionAlpha() < 0.02f);
		TestTrue(TEXT("wall gone: the muzzle is back"), FVector::Dist(Char->GetPosedMuzzle(), Char->GetUnobstructedMuzzle()) < 0.5f);
	}
	Char->Destroy();
	PC->Destroy();
	return true;
}

#endif
