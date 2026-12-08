// LIVE FEED - automation tests for reloading: the magazine bookkeeping (spare magazines running out, the range's
// infinite magazines) and the character's reload state machine (ten reloads in a row, each one finishing).
// Run: UnrealEditor-Cmd.exe LiveFeed.uproject -ExecCmds="Automation RunTests LiveFeed; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"
#include "Bodycam/LFBodycamCharacter.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "GameFramework/PlayerController.h"
#include "Range/LFRangeManager.h"
#include "Weapon/LFWeaponDynamicsComponent.h"
#include "Weapon/LFWeaponProfile.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace LFReloadTests
{
	ULFWeaponDynamicsComponent* Make(ULFPistolProfile*& OutProfile)
	{
		OutProfile = NewObject<ULFPistolProfile>();
		OutProfile->CyclicRateRPM = 6000.f;
		ULFWeaponDynamicsComponent* C = NewObject<ULFWeaponDynamicsComponent>();
		C->SetProfile(OutProfile);
		C->SetSeed(3);
		return C;
	}

	/** Fires up to Shots rounds, letting the slide come home between them. Returns the rounds fired. */
	int32 Fire(ULFWeaponDynamicsComponent* C, int32 Shots)
	{
		int32 Fired = 0;
		for (int32 Ms = 0; Ms < 400 * Shots && Fired < Shots; ++Ms)
		{
			C->AdvanceSimulation(0.001f);
			Fired += C->TryFire() ? 1 : 0;
		}
		for (int32 Ms = 0; Ms < 60; ++Ms) { C->AdvanceSimulation(0.001f); }
		return Fired;
	}

	/** A bare game world (no map), ticked by hand. */
	struct FTestWorld
	{
		UWorld* World = nullptr;
		FTestWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("LFReloadTestWorld"));
			FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
			Ctx.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			// No game mode here, so nothing starts play: do it by hand (actors spawned later then begin play at once).
			World->GetWorldSettings()->NotifyBeginPlay();
		}
		/** A bare world runs no actor ticks: the character (and its gun's simulation) are ticked by hand. */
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFReloadSpareMagsRunOut, "LiveFeed.Weapon.Reload.SpareMagazinesRunOut",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFReloadSpareMagsRunOut::RunTest(const FString&)
{
	// Off the range: each empty reload drops the empty magazine, so the belt runs dry after SpareMagazines reloads.
	ULFPistolProfile* P;
	ULFWeaponDynamicsComponent* C = LFReloadTests::Make(P);
	int32 Reloads = 0;
	for (int32 i = 0; i < 10; ++i)
	{
		LFReloadTests::Fire(C, 40);
		if (!C->CanReload()) { break; }
		C->Reload();
		++Reloads;
	}
	TestEqual(TEXT("one empty reload per spare magazine"), Reloads, P->SpareMagazines);
	TestTrue(TEXT("the refusal says the pouches are empty"), C->GetReloadBlockReason().Contains(TEXT("no spare")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFReloadInfinite, "LiveFeed.Weapon.Reload.InfiniteMagazines",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFReloadInfinite::RunTest(const FString&)
{
	// On the range: ten reloads in a row, alternating empty and tactical, all succeed and leave a full gun.
	ULFPistolProfile* P;
	ULFWeaponDynamicsComponent* C = LFReloadTests::Make(P);
	C->SetInfiniteMagazines(true);
	for (int32 i = 0; i < 10; ++i)
	{
		const bool bEmpty = (i % 2) == 0;
		LFReloadTests::Fire(C, bEmpty ? 40 : 3);
		TestTrue(FString::Printf(TEXT("reload %d possible"), i + 1), C->CanReload());
		C->Reload();
		TestEqual(FString::Printf(TEXT("reload %d: full gun"), i + 1), C->GetRoundsLoaded(), P->MagazineCapacity + (bEmpty ? 0 : 1));
		TestEqual(FString::Printf(TEXT("reload %d: pouches refilled"), i + 1), C->GetSpareMagazineCount(), P->SpareMagazines);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFReloadTenInARow, "LiveFeed.Bodycam.ReloadTenInARow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFReloadTenInARow::RunTest(const FString&)
{
	// The character on a range (range manager present: infinite magazines): fire a shot or two, press R, wait the
	// reload out; ten times. Every reload must start, finish (gun back to Ready) and top the gun up.
	LFReloadTests::FTestWorld W;
	W.World->SpawnActor<ALFRangeManager>();
	APlayerController* PC = W.World->SpawnActor<APlayerController>();
	ALFBodycamCharacter* Char = W.World->SpawnActor<ALFBodycamCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("character spawned"), Char) || !TestNotNull(TEXT("controller spawned"), PC))
	{
		return false;
	}
	PC->SetAsLocalPlayerController();   // as the game mode does for the player on this machine
	PC->Possess(Char);
	W.Tick(1.5f, Char);   // drawn and settled
	ULFWeaponDynamicsComponent* C = Char->GetWeaponDynamics();
	TestTrue(TEXT("range: infinite magazines"), C->HasInfiniteMagazines());
	const int32 Full = C->GetProfile().MagazineCapacity + 1;
	for (int32 i = 0; i < 10; ++i)
	{
		C->TryFire();
		W.Tick(0.2f, Char);
		if (i % 3 == 2)
		{
			C->TryFire();
			W.Tick(0.2f, Char);
		}
		const bool bStarted = Char->TryStartReload();
		TestTrue(FString::Printf(TEXT("reload %d started"), i + 1), bStarted);
		W.Tick(3.5f, Char);
		TestFalse(FString::Printf(TEXT("reload %d finished"), i + 1), Char->IsReloading());
		TestEqual(FString::Printf(TEXT("reload %d topped up"), i + 1), C->GetRoundsLoaded(), Full);
	}
	Char->Destroy();
	PC->Destroy();
	return true;
}

#endif
