// LIVE FEED - automation tests for moving with the gun aimed (player feedback 2026-12-08: "running with gun ADSing
// causes glitching"). Sprint with aim held is an aimed jog: no state flicker, the gun stays up, the speed is capped.
// And the hold sway while moving must not buzz: moving disturbs the slow drift, not the 9 Hz tremor.
// Run: UnrealEditor-Cmd.exe LiveFeed.uproject -ExecCmds="Automation RunTests LiveFeed; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"
#include "Bodycam/LFBodycamCharacter.h"
#include "Bodycam/LFBodycamSettings.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Weapon/LFWeaponDynamicsComponent.h"
#include "Weapon/LFWeaponProfile.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace LFRunAimTests
{
	/** A bare game world (no map). Actor ticks don't run in it: the character is ticked by hand, and its movement
	 *  component not at all (so it stays in walking mode and the speed rule is read from MaxWalkSpeed). */
	struct FTestWorld
	{
		UWorld* World = nullptr;
		FTestWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("LFRunAimTestWorld"));
			FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
			Ctx.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			World->GetWorldSettings()->NotifyBeginPlay();
		}
		void Frame(ALFBodycamCharacter* Char)
		{
			World->Tick(LEVELTICK_All, 1.f / 60.f);
			Char->GetWeaponDynamics()->AdvanceSimulation(1.f / 60.f);
			Char->Tick(1.f / 60.f);
		}
		~FTestWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}
	};

	/** Robust "worst" frame-to-frame jerk: the 99th percentile of |second difference|, deg per frame^2. */
	float Jerk99(const TArray<float>& X)
	{
		TArray<float> D;
		for (int32 i = 2; i < X.Num(); ++i)
		{
			D.Add(FMath::Abs(X[i] - 2.f * X[i - 1] + X[i - 2]));
		}
		D.Sort();
		return D.Num() ? D[FMath::Min(D.Num() - 1, int32(0.99f * D.Num()))] : 0.f;
	}

	float Rms(const TArray<float>& X)
	{
		double Mean = 0.0, Sq = 0.0;
		for (float V : X) { Mean += V; }
		Mean /= FMath::Max(X.Num(), 1);
		for (float V : X) { Sq += FMath::Square(V - Mean); }
		return float(FMath::Sqrt(Sq / FMath::Max(X.Num(), 1)));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFSprintWhileAimingTest, "LiveFeed.Bodycam.SprintWhileAiming",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFSprintWhileAimingTest::RunTest(const FString&)
{
	LFRunAimTests::FTestWorld W;
	APlayerController* PC = W.World->SpawnActor<APlayerController>();
	ALFBodycamCharacter* Char = W.World->SpawnActor<ALFBodycamCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("character spawned"), Char) || !TestNotNull(TEXT("controller spawned"), PC))
	{
		return false;
	}
	PC->SetAsLocalPlayerController();
	PC->Possess(Char);
	UCharacterMovementComponent* Move = Char->GetCharacterMovement();
	Move->SetMovementMode(MOVE_Walking);
	for (int32 i = 0; i < 90; ++i) { W.Frame(Char); }   // drawn and settled
	const ULFBodycamSettings* S = GetDefault<ULFBodycamSettings>();

	// 5 s of sprint + forward with the gun aimed.
	Char->SetAimHeldForTest(true);
	Char->SetMoveIntentForTest(FVector2D(0.f, 1.f), true);
	int32 SprintToggles = 0, SpeedChanges = 0;
	bool bPrevSprint = false;
	float PrevSpeed = -1.f, MinAimAfterRaise = 1.f;
	for (int32 i = 0; i < 300; ++i)
	{
		W.Frame(Char);
		if (i > 0 && Char->IsSprinting() != bPrevSprint) { ++SprintToggles; }
		if (i > 0 && !FMath::IsNearlyEqual(Move->MaxWalkSpeed, PrevSpeed)) { ++SpeedChanges; }
		bPrevSprint = Char->IsSprinting();
		PrevSpeed = Move->MaxWalkSpeed;
		if (i >= 30) { MinAimAfterRaise = FMath::Min(MinAimAfterRaise, Char->GetAimAlpha()); }
	}
	AddInfo(FString::Printf(TEXT("5 s sprint with aim held: sprinting %d, %d sprint toggles, %d speed changes, max speed %.0f cm/s, aim >= %.3f"),
		Char->IsSprinting() ? 1 : 0, SprintToggles, SpeedChanges, Move->MaxWalkSpeed, MinAimAfterRaise));
	TestTrue(TEXT("sprinting (an aimed jog) the whole time"), Char->IsSprinting());
	TestEqual(TEXT("no sprint state flicker"), SprintToggles, 0);
	TestEqual(TEXT("no speed flicker"), SpeedChanges, 0);
	TestTrue(TEXT("speed capped at the aimed jog"), FMath::IsNearlyEqual(Move->MaxWalkSpeed, FMath::Min(S->AimedJogSpeed, S->SprintSpeed)));
	TestTrue(TEXT("the gun stays fully up"), MinAimAfterRaise > 0.99f);

	// Let go of aim while still sprinting: full sprint, and the gun comes down in one smooth move (no back and forth).
	const float JogSpeed = Move->MaxWalkSpeed;
	Char->SetAimHeldForTest(false);
	const float RunSpeed = Move->MaxWalkSpeed;
	AddInfo(FString::Printf(TEXT("aim released: %.0f cm/s"), RunSpeed));
	TestTrue(TEXT("aim released: full sprint speed (well above the aimed jog)"), RunSpeed > JogSpeed + 100.f);
	int32 Reversals = 0;
	float PrevAim = Char->GetAimAlpha(), PrevDelta = 0.f;
	for (int32 i = 0; i < 60; ++i)
	{
		W.Frame(Char);
		const float Delta = Char->GetAimAlpha() - PrevAim;
		if (FMath::Abs(Delta) > 1e-4f && FMath::Abs(PrevDelta) > 1e-4f && FMath::Sign(Delta) != FMath::Sign(PrevDelta)) { ++Reversals; }
		if (FMath::Abs(Delta) > 1e-4f) { PrevDelta = Delta; }
		PrevAim = Char->GetAimAlpha();
	}
	TestTrue(TEXT("gun lowered"), Char->GetAimAlpha() < 0.01f);
	// Aim again mid-sprint: back to the jog, the gun comes up in one move.
	Char->SetAimHeldForTest(true);
	TestTrue(TEXT("aim again: back to the aimed jog"), FMath::IsNearlyEqual(Move->MaxWalkSpeed, JogSpeed));
	PrevAim = Char->GetAimAlpha();
	PrevDelta = 0.f;
	for (int32 i = 0; i < 60; ++i)
	{
		W.Frame(Char);
		const float Delta = Char->GetAimAlpha() - PrevAim;
		if (FMath::Abs(Delta) > 1e-4f && FMath::Abs(PrevDelta) > 1e-4f && FMath::Sign(Delta) != FMath::Sign(PrevDelta)) { ++Reversals; }
		if (FMath::Abs(Delta) > 1e-4f) { PrevDelta = Delta; }
		PrevAim = Char->GetAimAlpha();
	}
	TestTrue(TEXT("gun back up"), Char->GetAimAlpha() > 0.99f);
	TestEqual(TEXT("the aim blend never reverses mid-move"), Reversals, 0);
	Char->Destroy();
	PC->Destroy();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFMovingSwayNoBuzzTest, "LiveFeed.Weapon.MovingSwayNoBuzz",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFMovingSwayNoBuzzTest::RunTest(const FString&)
{
	// The pistol aimed, 60 fps: standing still (settled) against 5 s of an aimed jog. Moving must sway more (the slow
	// drift), but the frame-to-frame jerk (what reads as glitching) must stay near the standing hold's. Before the fix
	// the moving multipliers scaled the 9 Hz tremor ~8x as well.
	auto Run = [](float Speed, bool bSprint, float Seconds, TArray<float>& OutP, TArray<float>& OutY)
	{
		ULFPistolProfile* P = NewObject<ULFPistolProfile>();
		ULFWeaponDynamicsComponent* C = NewObject<ULFWeaponDynamicsComponent>();
		C->SetProfile(P);
		C->SetSeed(11);
		C->SetAiming(true);
		const int32 Settle = Speed > 0.f ? 30 : 300;   // standing: past the 2 s settling of a fresh hold
		for (int32 i = 0; i < Settle + int32(Seconds * 60.f); ++i)
		{
			C->SetHoldState(Speed, false, bSprint);
			C->AdvanceSimulation(1.f / 60.f);
			if (i >= Settle)
			{
				OutP.Add(C->GetSwayDeviation().Pitch);
				OutY.Add(C->GetSwayDeviation().Yaw);
			}
		}
	};
	TArray<float> SP, SY, MP, MY;
	Run(0.f, false, 5.f, SP, SY);
	Run(GetDefault<ULFBodycamSettings>()->AimedJogSpeed, true, 5.f, MP, MY);
	const float JerkStand = FMath::Max(LFRunAimTests::Jerk99(SP), LFRunAimTests::Jerk99(SY));
	const float JerkMove = FMath::Max(LFRunAimTests::Jerk99(MP), LFRunAimTests::Jerk99(MY));
	const float RmsStand = FMath::Max(LFRunAimTests::Rms(SP), LFRunAimTests::Rms(SY));
	const float RmsMove = FMath::Max(LFRunAimTests::Rms(MP), LFRunAimTests::Rms(MY));
	AddInfo(FString::Printf(TEXT("sway jerk (p99) standing %.3f, aimed jog %.3f deg/frame^2 (x%.2f); sway RMS standing %.2f, jog %.2f deg (x%.2f)"),
		JerkStand, JerkMove, JerkMove / FMath::Max(JerkStand, 1e-4f), RmsStand, RmsMove, RmsMove / FMath::Max(RmsStand, 1e-4f)));
	TestTrue(TEXT("moving sways more than standing (slow drift)"), RmsMove > 1.3f * RmsStand);
	TestTrue(TEXT("no buzz: frame-to-frame jerk at most 2.5x the standing hold's (exertion alone may double the tremor)"), JerkMove < 2.5f * JerkStand);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFAimGunCentredTest, "LiveFeed.Bodycam.AimGunCentred",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFAimGunCentredTest::RunTest(const FString&)
{
	// Jack 2026-12-08: in the chest-camera aim the gun was "a little too left". The rear sight sits straight in front of
	// the lens (centred in the frame), moved sideways by AimGunLateralCm.
	LFRunAimTests::FTestWorld W;
	APlayerController* PC = W.World->SpawnActor<APlayerController>();
	ALFBodycamCharacter* Char = W.World->SpawnActor<ALFBodycamCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("character spawned"), Char) || !TestNotNull(TEXT("controller spawned"), PC))
	{
		return false;
	}
	PC->SetAsLocalPlayerController();
	PC->Possess(Char);
	const UCameraComponent* Cam = nullptr;
	TInlineComponentArray<UCameraComponent*> Cams(Char);
	for (const UCameraComponent* C : Cams)
	{
		if (C->IsActive()) Cam = C;
	}
	if (!TestNotNull(TEXT("bodycam camera"), Cam) || !TestTrue(TEXT("pistol"), Char->IsHandgun()))
	{
		return false;
	}
	ULFBodycamSettings* S = const_cast<ULFBodycamSettings*>(Char->GetBodycamSettings());
	const float Saved = S->AimGunLateralCm;
	const float SavedDrop = S->AimSightBelowLensCm;
	auto SightFromLens = [&](float Setting, float Below)
	{
		S->AimGunLateralCm = Setting;
		S->AimSightBelowLensCm = Below;
		Char->SetAimHeldForTest(true);
		for (int32 i = 0; i < 150; ++i) W.Frame(Char);
		FTransform Grip;
		FVector Support;
		float OnGun = 0.f;
		Char->GetHandgunIK(Grip, Support, OnGun);
		const FVector Sight = Grip.TransformPosition(Char->GetPistolSightFromGrip());
		AddInfo(FString::Printf(TEXT("sight from lens: fwd %.2f right %.2f up %.2f"), FVector::DotProduct(Sight - Cam->GetComponentLocation(), Cam->GetForwardVector()),
			FVector::DotProduct(Sight - Cam->GetComponentLocation(), Cam->GetRightVector()), FVector::DotProduct(Sight - Cam->GetComponentLocation(), Cam->GetUpVector())));
		// Square to the aim (the camera itself tilts a little up while aiming).
		const FRotationMatrix AimM(Char->GetAimRotation());
		return FVector2D(FVector::DotProduct(Sight - Cam->GetComponentLocation(), AimM.GetUnitAxis(EAxis::Y)),
			FVector::DotProduct(Sight - Cam->GetComponentLocation(), AimM.GetUnitAxis(EAxis::Z)));
	};
	const FVector2D Centre = SightFromLens(0.f, SavedDrop);
	const FVector2D Right5 = SightFromLens(5.f, SavedDrop);
	const FVector2D Lower = SightFromLens(0.f, SavedDrop + 5.f);
	S->AimGunLateralCm = Saved;
	S->AimSightBelowLensCm = SavedDrop;
	TestTrue(FString::Printf(TEXT("rear sight in front of the lens (%.2f cm off centre)"), Centre.X), FMath::Abs(Centre.X) < 1.f);
	TestTrue(FString::Printf(TEXT("AimGunLateralCm 5 moves it 5 cm right (%.2f cm)"), Right5.X), FMath::IsNearlyEqual(Right5.X, 5.f, 1.f));
	// Its height is set from the lens (the hold's own small offsets leave it within a few cm of the number).
	TestTrue(FString::Printf(TEXT("rear sight near AimSightBelowLensCm (%.1f) under the lens (%.2f cm)"), SavedDrop, -Centre.Y),
		FMath::IsNearlyEqual(-Centre.Y, SavedDrop, 3.f));
	TestTrue(FString::Printf(TEXT("AimSightBelowLensCm +5 takes it 5 cm lower (%.2f cm)"), Centre.Y - Lower.Y), FMath::IsNearlyEqual(Centre.Y - Lower.Y, 5.f, 1.f));
	return true;
}

#endif
