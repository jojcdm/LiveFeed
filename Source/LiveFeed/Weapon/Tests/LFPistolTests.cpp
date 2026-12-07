// LIVE FEED - automation tests for the LF-9 duty pistol (9 mm). Spec: Docs/Handgun_Spec.md.
// Run: UnrealEditor-Cmd.exe LiveFeed.uproject -ExecCmds="Automation RunTests LiveFeed.Weapon; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"
#include "Weapon/LFAimSpring.h"
#include "Weapon/LFWeaponDynamicsComponent.h"
#include "Weapon/LFWeaponProfile.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace LFPistolTests
{
	ULFWeaponDynamicsComponent* Make(ULFPistolProfile*& OutProfile, int32 Seed = 5)
	{
		OutProfile = NewObject<ULFPistolProfile>();
		ULFWeaponDynamicsComponent* C = NewObject<ULFWeaponDynamicsComponent>();
		C->SetProfile(OutProfile);
		C->SetSeed(Seed);
		return C;
	}

	// Recoil only, no randomness.
	void Clean(ULFPistolProfile* P)
	{
		P->SwayBands.Reset();
		P->PulseMrad = 0.f;
		P->RiseSpread = 0.f;
		P->YawSpreadDeg = 0.f;
	}

	struct FFlip { float Peak = 0.f, PeakMs = 0.f, ReturnMs = -1.f; };

	// One shot; peak pitch, its time, and the time from the peak until the muzzle is back within 10% of the peak.
	FFlip MeasureFlip(ULFWeaponDynamicsComponent* C, float Seconds)
	{
		FFlip R;
		C->TryFire();
		for (int32 Ms = 1; Ms <= int32(Seconds * 1000.f); ++Ms)
		{
			C->AdvanceSimulation(0.001f);
			const float Rise = C->GetAimDeviation().Pitch;
			if (Rise > R.Peak) { R.Peak = Rise; R.PeakMs = float(Ms); R.ReturnMs = -1.f; }
			else if (R.ReturnMs < 0.f && Rise < 0.1f * R.Peak) { R.ReturnMs = float(Ms) - R.PeakMs; }
		}
		return R;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFPistolImpulseTest, "LiveFeed.Weapon.Pistol.Impulse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFPistolImpulseTest::RunTest(const FString&)
{
	const ULFPistolProfile* P = GetDefault<ULFPistolProfile>();
	// 124 gr (8.04 g) at 350 m/s = 2.81 N*s, plus ~0.35 N*s of powder gas: spec ~3.15 N*s, ~3.3 m/s, ~5.2 J at 0.945 kg.
	const double J = P->ComputeFreeRecoilImpulse();
	AddInfo(FString::Printf(TEXT("impulse %.3f N*s, free recoil %.2f m/s, %.2f J"), J, P->ComputeFreeRecoilVelocity(), P->ComputeFreeRecoilEnergy()));
	TestTrue(TEXT("bullet momentum 2.81 N*s"), FMath::IsNearlyEqual(0.00804 * 350.0, 2.814, 0.005));
	TestTrue(TEXT("impulse 3.15 N*s +/-2%"), FMath::Abs(J - 3.15) / 3.15 < 0.02);
	TestTrue(TEXT("velocity 3.3 m/s +/-3%"), FMath::Abs(P->ComputeFreeRecoilVelocity() - 3.3) / 3.3 < 0.03);
	TestTrue(TEXT("energy 5.2 J +/-4%"), FMath::Abs(P->ComputeFreeRecoilEnergy() - 5.2) / 5.2 < 0.04);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFPistolFlipTest, "LiveFeed.Weapon.Pistol.FlipPeakAndReturn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFPistolFlipTest::RunTest(const FString&)
{
	// Calm, two-handed: ~6 deg peak at 60-80 ms, back within 10% about 0.12 s after the peak.
	{
		ULFPistolProfile* P;
		ULFWeaponDynamicsComponent* C = LFPistolTests::Make(P);
		LFPistolTests::Clean(P);
		C->SetSeed(5);
		const LFPistolTests::FFlip F = LFPistolTests::MeasureFlip(C, 0.6f);
		AddInfo(FString::Printf(TEXT("calm: peak %.2f deg at %.0f ms, back within 10%% %.0f ms after the peak"), F.Peak, F.PeakMs, F.ReturnMs));
		TestTrue(TEXT("calm peak 6 deg +/-3%"), FMath::Abs(F.Peak - 6.f) < 0.18f);
		TestTrue(TEXT("peak at 60-80 ms"), F.PeakMs >= 60.f && F.PeakMs <= 80.f);
		TestTrue(TEXT("calm return 0.12 s +/-15 ms"), F.ReturnMs > 0.f && FMath::Abs(F.ReturnMs - 120.f) <= 15.f);
		TestTrue(TEXT("no overshoot below the aim point"), C->GetAimDeviation().Pitch > -0.05f);
		TestTrue(TEXT("muzzle tilts to the strong side"), C->GetAimDeviation().Yaw >= 0.f);
	}
	// Stressed (full heart rate): ~12 deg, ~0.4 s.
	{
		ULFPistolProfile* P;
		ULFWeaponDynamicsComponent* C = LFPistolTests::Make(P);
		LFPistolTests::Clean(P);
		C->SetSeed(5);
		C->SetExertionForTest(1.f);
		const LFPistolTests::FFlip F = LFPistolTests::MeasureFlip(C, 1.2f);
		AddInfo(FString::Printf(TEXT("stressed: peak %.2f deg at %.0f ms, return %.0f ms"), F.Peak, F.PeakMs, F.ReturnMs));
		TestTrue(TEXT("stressed peak ~12 deg"), FMath::Abs(F.Peak - 12.f) < 0.6f);
		TestTrue(TEXT("stressed return ~0.4 s"), F.ReturnMs > 0.f && FMath::Abs(F.ReturnMs - 400.f) <= 40.f);
	}
	// One-handed: ~20 deg, ~1.7 s.
	{
		ULFPistolProfile* P;
		ULFWeaponDynamicsComponent* C = LFPistolTests::Make(P);
		LFPistolTests::Clean(P);
		C->SetSeed(5);
		C->SetOneHanded(true);
		const LFPistolTests::FFlip F = LFPistolTests::MeasureFlip(C, 3.f);
		AddInfo(FString::Printf(TEXT("one-handed: peak %.2f deg at %.0f ms, return %.0f ms"), F.Peak, F.PeakMs, F.ReturnMs));
		TestTrue(TEXT("one-handed peak ~20 deg"), FMath::Abs(F.Peak - 20.f) < 1.f);
		TestTrue(TEXT("one-handed return ~1.7 s"), F.ReturnMs > 0.f && FMath::Abs(F.ReturnMs - 1700.f) <= 170.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFPistolSlideTest, "LiveFeed.Weapon.Pistol.SlideGatesFire",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFPistolSlideTest::RunTest(const FString&)
{
	ULFPistolProfile* P;
	ULFWeaponDynamicsComponent* C = LFPistolTests::Make(P);
	P->CyclicRateRPM = 6000.f;   // take the cyclic gate out of the way: only the slide may gate
	C->SetSeed(5);
	TestEqual(TEXT("17+1 loaded"), C->GetRoundsLoaded(), 18);
	TestTrue(TEXT("first shot"), C->TryFire());
	float MaxSlide = 0.f;
	for (int32 Ms = 0; Ms < 20; ++Ms) { C->AdvanceSimulation(0.001f); MaxSlide = FMath::Max(MaxSlide, C->GetSlideOffsetCm()); }
	TestFalse(TEXT("no shot at 20 ms: slide out of battery"), C->TryFire());
	for (int32 Ms = 20; Ms < 40; ++Ms) { C->AdvanceSimulation(0.001f); MaxSlide = FMath::Max(MaxSlide, C->GetSlideOffsetCm()); }
	TestFalse(TEXT("no shot at 40 ms"), C->TryFire());
	for (int32 Ms = 40; Ms < 47; ++Ms) { C->AdvanceSimulation(0.001f); }
	AddInfo(FString::Printf(TEXT("slide travel %.2f cm, home at %.2f cm"), MaxSlide, C->GetSlideOffsetCm()));
	TestTrue(TEXT("slide travels ~3 cm"), FMath::IsNearlyEqual(MaxSlide, 3.f, 0.05f));
	TestTrue(TEXT("slide home within 50 ms"), C->GetSlideOffsetCm() < 0.01f && C->IsInBattery());
	TestTrue(TEXT("fires again once in battery"), C->TryFire());

	// Run the gun dry: the slide locks back on the last round.
	int32 Fired = 2;
	for (int32 Ms = 0; Ms < 3000; ++Ms)
	{
		C->AdvanceSimulation(0.001f);
		Fired += C->TryFire() ? 1 : 0;
	}
	TestEqual(TEXT("18 rounds fired"), Fired, 18);
	TestTrue(TEXT("slide locked back on empty"), C->IsSlideLocked() && C->GetSlideOffsetCm() > 2.9f);
	TestFalse(TEXT("dry: no fire"), C->TryFire());

	// Empty reload: new magazine, slide release chambers a round (16+1).
	TestFalse(TEXT("empty reload"), C->IsTacticalReload());
	C->Reload();
	TestEqual(TEXT("16+1 after an empty reload"), C->GetRoundsLoaded(), 17);
	for (int32 Ms = 0; Ms < 50; ++Ms) { C->AdvanceSimulation(0.001f); }
	TestTrue(TEXT("slide released and home"), !C->IsSlideLocked() && C->IsInBattery());

	// Tactical reload keeps the partial magazine.
	for (int32 i = 0; i < 5; ++i) { C->TryFire(); for (int32 Ms = 0; Ms < 50; ++Ms) { C->AdvanceSimulation(0.001f); } }
	TestTrue(TEXT("tactical reload"), C->IsTacticalReload());
	const int32 SparesBefore = C->GetSpareMagazineCount();
	C->Reload();
	TestEqual(TEXT("17+1 after a tactical reload"), C->GetRoundsLoaded(), 18);
	TestEqual(TEXT("partial magazine kept"), C->GetSpareMagazineCount(), SparesBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFPistolConvergenceTest, "LiveFeed.Weapon.Pistol.AimConvergence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFPistolConvergenceTest::RunTest(const FString&)
{
	// Aimed: sights 60 cm in front of the eyes at eye level; the chest camera 30 cm lower looks level at a point 10 m
	// away (screen centre). The barrel starts parallel to the eye line and must converge onto that point, with lag.
	const FVector Sight(60.f, 0.f, 0.f);
	const FVector AimPoint(1000.f, 0.f, -30.f);
	const FVector Target = AimPoint - Sight;
	auto Miss = [&](const FVector& Dir)
	{
		const FVector ToAim = AimPoint - Sight;
		return (ToAim - Dir * FVector::DotProduct(ToAim, Dir)).Size();
	};
	constexpr float Omega = 25.f;
	FLFAimSpring A, B;
	A.Reset(FVector::ForwardVector);
	B.Reset(FVector::ForwardVector);
	for (int32 i = 0; i < 2; ++i) { A.Step(Target, 1.f / 30.f, Omega); }
	const float EarlyMiss = Miss(A.Dir);
	for (int32 i = 2; i < 15; ++i) { A.Step(Target, 1.f / 30.f, Omega); }        // 0.5 s at 30 fps
	for (int32 i = 0; i < 72; ++i) { B.Step(Target, 1.f / 144.f, Omega); }       // 0.5 s at 144 fps
	AddInfo(FString::Printf(TEXT("miss at the aim point: %.1f cm after 67 ms, %.2f cm after 0.5 s (30 fps), %.2f cm (144 fps)"),
		EarlyMiss, Miss(A.Dir), Miss(B.Dir)));
	TestTrue(TEXT("lags at first"), EarlyMiss > 5.f);
	TestTrue(TEXT("converged within 1 cm at 10 m"), Miss(A.Dir) < 1.f);
	TestTrue(TEXT("30 fps = 144 fps"), (A.Dir - B.Dir).Size() < 1e-3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFPistolFrameRateTest, "LiveFeed.Weapon.Pistol.FrameRateIndependent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFPistolFrameRateTest::RunTest(const FString&)
{
	// Same seed, a four-shot string, 30 fps vs 144 fps: identical gun state (sway, stacked flip, slide).
	ULFPistolProfile* P1; ULFPistolProfile* P2;
	ULFWeaponDynamicsComponent* A = LFPistolTests::Make(P1, 9);
	ULFWeaponDynamicsComponent* B = LFPistolTests::Make(P2, 9);
	A->SetAiming(true);
	B->SetAiming(true);
	for (int32 Shot = 0; Shot < 4; ++Shot)
	{
		A->TryFire();
		B->TryFire();
		for (int32 i = 0; i < 9; ++i) { A->AdvanceSimulation(1.f / 30.f); }      // 0.3 s between shots
		for (int32 i = 0; i < 43; ++i) { B->AdvanceSimulation(1.f / 144.f); }
		B->AdvanceSimulation(0.3f - 43.f / 144.f);
	}
	const FRotator DA = A->GetAimDeviation(), DB = B->GetAimDeviation();
	AddInfo(FString::Printf(TEXT("30 fps %s / 144 fps %s, rounds %d / %d"), *DA.ToString(), *DB.ToString(), A->GetRoundsLoaded(), B->GetRoundsLoaded()));
	TestTrue(TEXT("same aim deviation"), FMath::Abs(DA.Pitch - DB.Pitch) < 0.02f && FMath::Abs(DA.Yaw - DB.Yaw) < 0.02f);
	TestEqual(TEXT("same rounds"), A->GetRoundsLoaded(), B->GetRoundsLoaded());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFPistolSettleTest, "LiveFeed.Weapon.Pistol.Settling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFPistolSettleTest::RunTest(const FString&)
{
	ULFPistolProfile* P;
	ULFWeaponDynamicsComponent* C = LFPistolTests::Make(P);
	TestTrue(TEXT("unsettled at the start of a hold"), C->GetUnsettled() > 0.99f);
	C->SetAiming(true);
	for (int32 Ms = 0; Ms < 2000; ++Ms) { C->AdvanceSimulation(0.001f); }
	AddInfo(FString::Printf(TEXT("unsettled %.3f after 2 s of steady aim"), C->GetUnsettled()));
	TestTrue(TEXT("settled within ~2 s"), C->GetUnsettled() < 0.06f);
	return true;
}

#endif
