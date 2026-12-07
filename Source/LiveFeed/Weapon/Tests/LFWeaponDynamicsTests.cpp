// LIVE FEED - automation tests for the weapon handling model. Run: Session Frontend > Automation > LiveFeed.Weapon,
// or UnrealEditor-Cmd.exe LiveFeed.uproject -ExecCmds="Automation RunTests LiveFeed.Weapon; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"
#include "Weapon/LFWeaponDynamicsComponent.h"
#include "Weapon/LFWeaponProfile.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace LFWeaponTests
{
	ULFWeaponDynamicsComponent* Make(ULFWeaponProfile*& OutProfile, int32 Seed = 7)
	{
		OutProfile = NewObject<ULFWeaponProfile>();
		ULFWeaponDynamicsComponent* C = NewObject<ULFWeaponDynamicsComponent>();
		C->SetProfile(OutProfile);
		C->SetSeed(Seed);
		return C;
	}

	// Recoil only (sway off) so peaks can be measured exactly.
	void DisableSway(ULFWeaponProfile* P)
	{
		P->SwayBands.Reset();
		P->PulseMrad = 0.f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFWeaponImpulseTest, "LiveFeed.Weapon.FreeRecoilImpulse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFWeaponImpulseTest::RunTest(const FString&)
{
	const ULFWeaponProfile* P = GetDefault<ULFWeaponProfile>();
	// M855 from a 16" barrel: 4.02 g at 913.5 m/s + 1.69 g of powder gas at 1.75 x muzzle velocity.
	const double Hand = 0.00402 * 913.5 + 0.00169 * 913.5 * 1.75;
	TestTrue(FString::Printf(TEXT("impulse %.3f vs %.3f N*s"), P->ComputeFreeRecoilImpulse(), Hand),
		FMath::Abs(P->ComputeFreeRecoilImpulse() - Hand) / Hand < 0.01);
	const double E = 0.5 * Hand * Hand / 3.63;
	TestTrue(FString::Printf(TEXT("energy %.2f J vs %.2f J"), P->ComputeFreeRecoilEnergy(), E),
		FMath::Abs(P->ComputeFreeRecoilEnergy() - E) / E < 0.01);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFWeaponSingleShotTest, "LiveFeed.Weapon.SingleShotPeakAndRecovery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFWeaponSingleShotTest::RunTest(const FString&)
{
	ULFWeaponProfile* P;
	ULFWeaponDynamicsComponent* C = LFWeaponTests::Make(P);
	LFWeaponTests::DisableSway(P);
	P->RiseSpread = 0.f;
	P->YawSpreadDeg = 0.f;
	P->YawBiasDeg = 0.f;
	C->SetSeed(1);
	TestTrue(TEXT("fires"), C->TryFire());

	float Peak = 0.f, PeakBack = 0.f, PeakT = 0.f;
	float T = 0.f;
	for (; T < 0.4f; T += 0.001f)
	{
		C->AdvanceSimulation(0.001f);
		const float Rise = C->GetAimDeviation().Pitch;
		if (Rise > Peak) { Peak = Rise; PeakT = T; }
		PeakBack = FMath::Max(PeakBack, float(-C->GetWeaponOffset().GetLocation().X));
	}
	AddInfo(FString::Printf(TEXT("peak rise %.3f deg at %.0f ms, rearward %.2f cm"), Peak, PeakT * 1000.f, PeakBack));
	TestTrue(TEXT("peak rise matches profile"), FMath::IsNearlyEqual(Peak, P->MuzzleRiseDeg, P->MuzzleRiseDeg * 0.03f));
	TestTrue(TEXT("rearward matches profile"), FMath::IsNearlyEqual(PeakBack, P->RearwardCm, P->RearwardCm * 0.03f));

	// Back within 2% of the peak by ~RecoveryMs after the peak (plus the action's pulses), and settled by 600 ms.
	for (; T < 0.6f; T += 0.001f) { C->AdvanceSimulation(0.001f); }
	TestTrue(FString::Printf(TEXT("settled (%.4f deg)"), C->GetAimDeviation().Pitch),
		FMath::Abs(C->GetAimDeviation().Pitch) < 0.02f * P->MuzzleRiseDeg);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFWeaponFrameRateTest, "LiveFeed.Weapon.FrameRateIndependent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFWeaponFrameRateTest::RunTest(const FString&)
{
	ULFWeaponProfile* P1; ULFWeaponProfile* P2;
	ULFWeaponDynamicsComponent* A = LFWeaponTests::Make(P1, 3);
	ULFWeaponDynamicsComponent* B = LFWeaponTests::Make(P2, 3);
	A->TryFire();
	B->TryFire();
	for (int32 i = 0; i < 30; ++i) { A->AdvanceSimulation(1.f / 30.f); }      // 30 fps
	for (int32 i = 0; i < 144; ++i) { B->AdvanceSimulation(1.f / 144.f); }    // 144 fps
	for (int32 i = 0; i < 6; ++i) { B->AdvanceSimulation(0.f); }
	// Same seed, same total time to within one 1 kHz step.
	const FRotator DA = A->GetAimDeviation(), DB = B->GetAimDeviation();
	AddInfo(FString::Printf(TEXT("30 fps %s / 144 fps %s"), *DA.ToString(), *DB.ToString()));
	TestTrue(TEXT("same state"), FMath::Abs(DA.Pitch - DB.Pitch) < 0.01f && FMath::Abs(DA.Yaw - DB.Yaw) < 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFWeaponCyclicTest, "LiveFeed.Weapon.CyclicRateGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFWeaponCyclicTest::RunTest(const FString&)
{
	ULFWeaponProfile* P;
	ULFWeaponDynamicsComponent* C = LFWeaponTests::Make(P);
	P->CyclicRateRPM = 800.f;   // 75 ms per round
	int32 Shots = 0;
	for (int32 Ms = 0; Ms < 1000; ++Ms)
	{
		Shots += C->TryFire() ? 1 : 0;
		C->AdvanceSimulation(0.001f);
	}
	AddInfo(FString::Printf(TEXT("%d rounds in 1 s at 800 rpm"), Shots));
	TestTrue(TEXT("13-14 rounds per second"), Shots >= 13 && Shots <= 14);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFWeaponSwayTest, "LiveFeed.Weapon.SwayRms",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFWeaponSwayTest::RunTest(const FString&)
{
	ULFWeaponProfile* P;
	ULFWeaponDynamicsComponent* C = LFWeaponTests::Make(P, 11);
	P->PulseMrad = 0.f;
	C->SetSeed(11);
	double Expected = 0.0;
	for (const FLFSwayBand& B : P->SwayBands) { Expected += FMath::Square(B.RmsMradPitch); }
	Expected = FMath::Sqrt(Expected) * 0.0572958;   // deg

	for (int32 i = 0; i < 5000; ++i) { C->AdvanceSimulation(0.001f); }   // let filters settle
	double Sum = 0.0;
	const int32 N = 120000;   // 120 s
	for (int32 i = 0; i < N; ++i)
	{
		C->AdvanceSimulation(0.001f);
		Sum += FMath::Square(C->GetAimDeviation().Pitch);
	}
	const double Rms = FMath::Sqrt(Sum / N);
	AddInfo(FString::Printf(TEXT("standing pitch sway RMS %.4f deg (expected %.4f)"), Rms, Expected));
	TestTrue(TEXT("RMS within 25% (slow bands need long windows)"), FMath::Abs(Rms - Expected) / Expected < 0.25);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFWeaponDeterminismTest, "LiveFeed.Weapon.Deterministic",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFWeaponDeterminismTest::RunTest(const FString&)
{
	ULFWeaponProfile* P1; ULFWeaponProfile* P2;
	ULFWeaponDynamicsComponent* A = LFWeaponTests::Make(P1, 42);
	ULFWeaponDynamicsComponent* B = LFWeaponTests::Make(P2, 42);
	for (int32 i = 0; i < 3000; ++i)
	{
		if (i % 250 == 0) { A->TryFire(); B->TryFire(); }
		A->AdvanceSimulation(0.001f);
		B->AdvanceSimulation(0.001f);
	}
	TestTrue(TEXT("identical"), A->GetAimDeviation().Equals(B->GetAimDeviation(), 1e-6f));
	return true;
}

#endif
