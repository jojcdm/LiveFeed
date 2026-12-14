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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFReloadNewMagazineSeen, "LiveFeed.Bodycam.ReloadNewMagazineSeen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFReloadNewMagazineSeen::RunTest(const FString&)
{
	// The LF-9 reload with a separate magazine: the empty one drops free as its own object, the new one is in the
	// support hand from the pouch to the magwell (in front of the chest, never inside it), goes up the well and seats,
	// and then the gun's own magazine is back and the hand's copy is gone.
	LFReloadTests::FTestWorld W;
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
	if (!Char->IsLF9() || !Char->GetHandMagazine())
	{
		AddWarning(TEXT("LF-9 (or its magazine slot) not available: nothing to check"));
		Char->Destroy();
		PC->Destroy();
		return true;
	}
	ULFWeaponDynamicsComponent* C = Char->GetWeaponDynamics();
	C->TryFire();
	W.Tick(0.3f, Char);
	TestTrue(TEXT("reload started"), Char->TryStartReload());
	const float D = C->IsTacticalReload() ? C->GetProfile().TacticalReloadSeconds : C->GetProfile().EmptyReloadSeconds;
	const ALFBodycamCharacter::FReloadMagState& M = Char->GetReloadMagState();

	bool bSawDrop = false, bSawCarry = false, bSawInsert = false, bHandOnMag = true, bGunMagHiddenWhileOut = true;
	float MinAheadCm = 1e6f, PrevOut = 1e6f, MaxHandErr = 0.f;
	bool bOutNeverRises = true;
	FVector DropStart = FVector::ZeroVector;
	for (int32 Frame = 0; Frame < FMath::CeilToInt(D * 60.f) + 30 && Char->IsReloading(); ++Frame)
	{
		W.Tick(1.f / 60.f, Char);
		const float U = M.Phase;
		if (M.bOldMagDropped && M.DroppedMag.IsValid() && !bSawDrop)
		{
			bSawDrop = true;
			DropStart = M.DroppedMag->GetActorLocation();
		}
		if (M.bHandMagVisible)
		{
			bGunMagHiddenWhileOut &= !M.bGunMagVisible;
			TestTrue(TEXT("hand magazine component shown while held"), Char->GetHandMagazine()->IsVisible());
			FTransform Grip; FVector SupportHand; float OnGun = 1.f;
			if (Char->GetHandgunIK(Grip, SupportHand, OnGun))
			{
				const float Err = float(FVector::Dist(SupportHand, M.HandOnMagWorld));
				MaxHandErr = FMath::Max(MaxHandErr, Err);
				bHandOnMag &= Err < 0.5f;
			}
			if (U >= 0.36f)
			{
				bSawCarry = true;
				MinAheadCm = FMath::Min(MinAheadCm, float(M.HandMagTopInBody.X));
			}
			if (U >= 0.53f)
			{
				bSawInsert = true;
				// (until the seat, where it overtravels 1.5 mm past the catch and settles back)
				bOutNeverRises &= U >= 0.61f || M.HandMagOutCm <= PrevOut + 0.01f;
				PrevOut = M.HandMagOutCm;
			}
		}
	}
	AddInfo(FString::Printf(TEXT("reload %.1f s: new magazine at least %.1f cm in front of the shoulders while carried; hand target off the magazine by at most %.2f cm"),
		D, MinAheadCm, MaxHandErr));
	TestTrue(TEXT("the empty magazine dropped as its own object"), bSawDrop);
	TestTrue(TEXT("the new magazine was carried up from the pouch"), bSawCarry);
	TestTrue(TEXT("the new magazine went up the magwell"), bSawInsert);
	TestTrue(TEXT("the support hand holds the new magazine (target on it)"), bHandOnMag);
	TestTrue(TEXT("no magazine shown in the gun while the new one is out"), bGunMagHiddenWhileOut);
	TestTrue(TEXT("the new magazine only moves inward once lined up"), bOutNeverRises);
	// The pouch sits on the belt surface 12 cm ahead of the shoulder line; from there it only goes further out.
	TestTrue(TEXT("carried in front of the body (never behind the belt surface the pouch is on)"), MinAheadCm >= 11.f);
	TestFalse(TEXT("reload finished"), Char->IsReloading());
	TestTrue(TEXT("seated: the gun's own magazine is back"), M.bGunMagVisible && !M.bHandMagVisible && M.HandMagOutCm == 0.f);
	TestFalse(TEXT("the hand's copy is hidden after the reload"), Char->GetHandMagazine()->IsVisible());
	TestEqual(TEXT("gun topped up"), C->GetRoundsLoaded(), C->GetProfile().MagazineCapacity + 1);
	if (bSawDrop && M.DroppedMag.IsValid())
	{
		const float Fell = float(DropStart.Z - M.DroppedMag->GetActorLocation().Z);
		AddInfo(FString::Printf(TEXT("dropped magazine fell %.0f cm"), Fell));
		if (Fell < 5.f)
		{
			AddWarning(TEXT("the dropped magazine did not fall in this bare test world (no physics tick?)"));
		}
	}
	Char->Destroy();
	PC->Destroy();
	return true;
}

#endif
