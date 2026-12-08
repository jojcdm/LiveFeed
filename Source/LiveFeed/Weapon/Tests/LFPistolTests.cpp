// LIVE FEED - automation tests for the LF-9 duty pistol (9 mm). Spec: Docs/Handgun_Spec.md.
// Run: UnrealEditor-Cmd.exe LiveFeed.uproject -ExecCmds="Automation RunTests LiveFeed.Weapon; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"
#include "Bodycam/LFBodycamSettings.h"
#include "Weapon/LFAimSpring.h"
#include "Weapon/LFAimLag.h"
#include "Weapon/LFHoldMotion.h"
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
		P->BreathCycleMradPitch = P->BreathCycleMradYaw = 0.f;
		P->PulseMrad = 0.f;
		P->RiseSpread = 0.f;
		P->YawSpreadDeg = 0.f;
		P->RollSpreadDeg = 0.f;
	}

	struct FFlip
	{
		float Peak = 0.f, PeakMs = 0.f, ReturnMs = -1.f;
		float Undershoot = 0.f;      // lowest pitch after the peak (negative = below the aim point)
		int32 Crossings = 0;         // times the muzzle crosses the aim point by more than 0.1 deg after the peak
		float BackCm = 0.f, CantDeg = 0.f, FlinchDeg = 0.f, FlinchRollDeg = 0.f;
	};

	// One shot; peak pitch, its time, the time from the peak until the muzzle is back within 10% of the peak, and the
	// rest of the kick (rearward, cant, camera flinch).
	FFlip MeasureFlip(ULFWeaponDynamicsComponent* C, float Seconds)
	{
		FFlip R;
		C->TryFire();
		int32 Side = 1;
		for (int32 Ms = 1; Ms <= int32(Seconds * 1000.f); ++Ms)
		{
			C->AdvanceSimulation(0.001f);
			const float Rise = C->GetAimDeviation().Pitch;
			if (Rise > R.Peak) { R.Peak = Rise; R.PeakMs = float(Ms); R.ReturnMs = -1.f; }
			else if (R.ReturnMs < 0.f && Rise < 0.1f * R.Peak) { R.ReturnMs = float(Ms) - R.PeakMs; }
			if (R.ReturnMs >= 0.f)
			{
				R.Undershoot = FMath::Min(R.Undershoot, Rise);
				if (Side > 0 && Rise < -0.1f) { Side = -1; ++R.Crossings; }
				else if (Side < 0 && Rise > 0.1f) { Side = 1; ++R.Crossings; }
			}
			R.BackCm = FMath::Max(R.BackCm, float(C->GetWeaponOffset().GetLocation().Size()));
			R.CantDeg = FMath::Max(R.CantDeg, FMath::Abs(C->GetCantDeg()));
			R.FlinchDeg = FMath::Max(R.FlinchDeg, C->GetCameraKick().Pitch);
			R.FlinchRollDeg = FMath::Max(R.FlinchRollDeg, FMath::Abs(C->GetCameraKick().Roll));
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
	// Calm, two-handed: ~9 deg peak at 35-45 ms; an underdamped return (damping 0.5) is back within 10% about 80 ms
	// after the peak, dips 1-2 deg below the aim point and wobbles once or twice before it settles (~0.25 s).
	{
		ULFPistolProfile* P;
		ULFWeaponDynamicsComponent* C = LFPistolTests::Make(P);
		LFPistolTests::Clean(P);
		C->SetSeed(5);
		const LFPistolTests::FFlip F = LFPistolTests::MeasureFlip(C, 0.6f);
		AddInfo(FString::Printf(TEXT("calm: peak %.2f deg at %.0f ms, back within 10%% %.0f ms after the peak, dips to %.2f deg, %d crossings, back %.1f cm, cant %.2f deg, camera flinch %.2f / roll %.2f deg"),
			F.Peak, F.PeakMs, F.ReturnMs, F.Undershoot, F.Crossings, F.BackCm, F.CantDeg, F.FlinchDeg, F.FlinchRollDeg));
		TestTrue(TEXT("calm peak 9 deg +/-3%"), FMath::Abs(F.Peak - 9.f) < 0.27f);
		TestTrue(TEXT("peak at 35-45 ms"), F.PeakMs >= 35.f && F.PeakMs <= 45.f);
		TestTrue(TEXT("calm return 80 ms +/-15 ms"), F.ReturnMs > 0.f && FMath::Abs(F.ReturnMs - 80.f) <= 15.f);
		TestTrue(TEXT("overshoots 1-2 deg below the aim point"), F.Undershoot <= -1.f && F.Undershoot >= -2.f);
		TestTrue(TEXT("wobbles once or twice"), F.Crossings >= 1 && F.Crossings <= 3);
		TestTrue(TEXT("settled by 0.6 s"), FMath::Abs(C->GetAimDeviation().Pitch) < 0.1f);
		TestTrue(TEXT("muzzle tilts to the strong side"), C->GetAimDeviation().Yaw >= 0.f);
		TestTrue(TEXT("kicks back 3-5 cm"), F.BackCm >= 3.f && F.BackCm <= 5.f);
		TestTrue(TEXT("cants 0.5-3 deg"), F.CantDeg >= 0.5f && F.CantDeg <= 3.f);
		TestTrue(TEXT("camera flinch 0.3-0.6 deg"), F.FlinchDeg >= 0.3f && F.FlinchDeg <= 0.6f);
		TestTrue(TEXT("camera roll flinch ~0.2 deg"), F.FlinchRollDeg >= 0.1f && F.FlinchRollDeg <= 0.4f);
	}
	// Stressed (full heart rate): ~14 deg, ~0.3 s.
	{
		ULFPistolProfile* P;
		ULFWeaponDynamicsComponent* C = LFPistolTests::Make(P);
		LFPistolTests::Clean(P);
		C->SetSeed(5);
		C->SetExertionForTest(1.f);
		const LFPistolTests::FFlip F = LFPistolTests::MeasureFlip(C, 1.2f);
		AddInfo(FString::Printf(TEXT("stressed: peak %.2f deg at %.0f ms, return %.0f ms"), F.Peak, F.PeakMs, F.ReturnMs));
		TestTrue(TEXT("stressed peak ~14 deg"), FMath::Abs(F.Peak - 14.f) < 0.7f);
		TestTrue(TEXT("stressed return ~0.3 s"), F.ReturnMs > 0.f && FMath::Abs(F.ReturnMs - 300.f) <= 30.f);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFPistolRecoilKnobsTest, "LiveFeed.Weapon.Pistol.BodycamRecoilKnobs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFPistolRecoilKnobsTest::RunTest(const FString&)
{
	// DA_Bodycam's "12 Handgun Recoil" values reach the gun: a bigger FlipPeakDeg gives a bigger flip, at FlipPeakMs.
	ULFBodycamSettings* S = NewObject<ULFBodycamSettings>();
	S->FlipPeakDeg = 12.f;
	S->FlipPeakMs = 45.f;
	S->FlipStressedDeg = 18.f;
	ULFPistolProfile* P = NewObject<ULFPistolProfile>();
	const float OneHandedBefore = P->MuzzleRiseDeg * P->OneHandedRiseMultiplier;
	S->ApplyHandgunRecoil(*P);
	LFPistolTests::Clean(P);
	ULFWeaponDynamicsComponent* C = NewObject<ULFWeaponDynamicsComponent>();
	C->SetProfile(P);
	C->SetSeed(5);
	const LFPistolTests::FFlip F = LFPistolTests::MeasureFlip(C, 0.6f);
	AddInfo(FString::Printf(TEXT("knobs: peak %.2f deg at %.0f ms"), F.Peak, F.PeakMs));
	TestTrue(TEXT("peak follows FlipPeakDeg"), FMath::Abs(F.Peak - 12.f) < 0.4f);
	TestTrue(TEXT("peak time follows FlipPeakMs"), FMath::Abs(F.PeakMs - 45.f) <= 5.f);
	TestTrue(TEXT("stressed flip follows FlipStressedDeg"), FMath::IsNearlyEqual(P->MuzzleRiseDeg * P->StressedRiseMultiplier, 18.f, 0.01f));
	TestTrue(TEXT("one-handed flip unchanged"), FMath::IsNearlyEqual(P->MuzzleRiseDeg * P->OneHandedRiseMultiplier, OneHandedBefore, 0.01f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFPistolAimLagTest, "LiveFeed.Weapon.Pistol.AimLag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFPistolAimLagTest::RunTest(const FString&)
{
	// A 90 deg/s turn for 0.5 s with the default spring: the gun trails, inside the clamp; after the stop it swings
	// back (slight overshoot) and settles within 0.4 s. Same result at 30 and 144 fps.
	const ULFBodycamSettings* S = GetDefault<ULFBodycamSettings>();
	auto Run = [S](float Fps, float& OutMaxLag, float& OutLagAtStop, float& OutOvershoot, float& OutSettle)
	{
		FLFAimLag G;
		G.Reset(FVector2D::ZeroVector);
		const float Dt = 1.f / Fps;
		float Yaw = 0.f, T = 0.f;
		OutMaxLag = OutOvershoot = 0.f;
		OutSettle = -1.f;
		for (; T < 0.5f - 1e-4f; T += Dt)
		{
			Yaw += 90.f * Dt;
			const FVector2D L = G.Step(FVector2D(Yaw, 0.f), FVector2D::ZeroVector, Dt, S->AimLagFreqHz, S->AimLagDamping, S->AimLagMaxDeg);
			OutMaxLag = FMath::Max(OutMaxLag, float(L.Size()));
		}
		OutLagAtStop = float(G.Lag.X);
		float LastOut = 0.f;
		for (float U = 0.f; U < 1.f; U += Dt)
		{
			const FVector2D L = G.Step(FVector2D(Yaw, 0.f), FVector2D::ZeroVector, Dt, S->AimLagFreqHz, S->AimLagDamping, S->AimLagMaxDeg);
			OutOvershoot = FMath::Max(OutOvershoot, float(L.X));
			if (L.Size() > 0.1f) { LastOut = U + Dt; }
		}
		OutSettle = LastOut;
	};
	float Max30, Stop30, Over30, Settle30, Max144, Stop144, Over144, Settle144;
	Run(30.f, Max30, Stop30, Over30, Settle30);
	Run(144.f, Max144, Stop144, Over144, Settle144);
	AddInfo(FString::Printf(TEXT("90 deg/s: max lag %.2f deg, at stop %.2f deg, overshoot %.2f deg, within 0.1 deg after %.3f s (144 fps: %.2f / %.3f s)"),
		Max30, Stop30, Over30, Settle30, Max144, Settle144));
	TestTrue(TEXT("trails the turn (gun behind, to the left)"), Stop30 < -1.5f && Stop30 > -4.f);
	TestTrue(TEXT("inside the clamp"), Max30 <= S->AimLagMaxDeg + 1e-3f && Max144 <= S->AimLagMaxDeg + 1e-3f);
	TestTrue(TEXT("slight overshoot when the turn stops"), Over30 > 0.02f && Over30 < 1.f);
	TestTrue(TEXT("settled within 0.4 s of stopping"), Settle30 <= 0.4f && Settle144 <= 0.4f);
	TestTrue(TEXT("frame-rate independent"), FMath::Abs(Stop30 - Stop144) < 0.15f);

	// A hard 400 deg/s flick hits the clamp and stays there.
	FLFAimLag G;
	G.Reset(FVector2D::ZeroVector);
	float Yaw = 0.f, MaxFlick = 0.f;
	for (int32 i = 0; i < 30; ++i)
	{
		Yaw += 400.f / 60.f;
		MaxFlick = FMath::Max(MaxFlick, float(G.Step(FVector2D(Yaw, 0.f), FVector2D::ZeroVector, 1.f / 60.f, S->AimLagFreqHz, S->AimLagDamping, S->AimLagMaxDeg).Size()));
	}
	TestTrue(TEXT("flick clamped"), MaxFlick <= S->AimLagMaxDeg + 1e-3f && MaxFlick > S->AimLagMaxDeg - 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFPistolHoldParityTest, "LiveFeed.Weapon.Pistol.HoldParity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFPistolHoldParityTest::RunTest(const FString&)
{
	// The same hold (sway on, settled, then one shot) placed in the chest-camera aim and in sight view: the barrel must
	// sway and flip the same in both (within 5%), and in sight view the sights must visibly wander with the sway.
	const ULFBodycamSettings* S = GetDefault<ULFBodycamSettings>();
	ULFPistolProfile* P;
	ULFWeaponDynamicsComponent* C = LFPistolTests::Make(P, 11);
	C->SetAiming(true);
	for (int32 Ms = 0; Ms < 3000; ++Ms) { C->AdvanceSimulation(0.001f); }

	// Eye at the origin looking down +X. Chest aim: sights 47 cm out, held low; sight view: 58 cm out on the eye line.
	auto GunAt = [](const FVector& Sight, const FVector& SightFromGrip)
	{
		const FQuat Q = FRotationMatrix::MakeFromYZ(FVector::ForwardVector, FVector::UpVector).ToQuat();
		return FTransform(Q, Sight - Q.RotateVector(SightFromGrip));
	};
	const FVector Notch(0.f, 1.f, 4.4f), Front(0.f, 17.5f, 4.4f);
	const FTransform Modes[2] = { GunAt(FVector(47.f, 0.f, -14.f), Notch), GunAt(FVector(58.f, 3.2f, 0.f), Notch) };
	double SwaySq[2] = { 0.0, 0.0 }, FlipPeak[2] = { 0.0, 0.0 }, SightSq = 0.0;
	int32 N = 0;
	auto Angle = [](const FVector& A, const FVector& B) { return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(A.GetSafeNormal(), B.GetSafeNormal()), -1.0, 1.0))); };
	for (int32 Ms = 0; Ms < 4000; ++Ms)
	{
		if (Ms == 3000) { C->TryFire(); }
		C->AdvanceSimulation(0.001f);
		const FRotator Dev = C->GetAimDeviation(), Sway = C->GetSwayDeviation();
		const FRotator Kick(Dev.Pitch - Sway.Pitch, Dev.Yaw - Sway.Yaw, 0.f);
		for (int32 m = 0; m < 2; ++m)
		{
			const FTransform G = FLFHoldMotion::Apply(Modes[m], Kick, C->GetCantDeg(), Sway, S->SwayPivotBackCm, -C->GetWeaponOffset().GetLocation().X);
			const double Barrel = Angle(G.GetRotation().GetAxisY(), Modes[m].GetRotation().GetAxisY());
			if (Ms < 3000) { SwaySq[m] += Barrel * Barrel; }
			else { FlipPeak[m] = FMath::Max(FlipPeak[m], Barrel); }
			if (m == 1 && Ms < 3000)
			{
				// How far the front sight moves across the view, seen from the eye.
				const double Seen = Angle(G.TransformPosition(Front), Modes[m].TransformPosition(Front));
				SightSq += Seen * Seen;
			}
		}
		N += Ms < 3000 ? 1 : 0;
	}
	const double Sway0 = FMath::Sqrt(SwaySq[0] / N), Sway1 = FMath::Sqrt(SwaySq[1] / N), Seen = FMath::Sqrt(SightSq / N);
	AddInfo(FString::Printf(TEXT("barrel sway RMS chest %.3f deg, sight %.3f deg; flip peak chest %.2f deg, sight %.2f deg; front sight wander seen from the eye %.3f deg"),
		Sway0, Sway1, FlipPeak[0], FlipPeak[1], Seen));
	TestTrue(TEXT("hold sway is visible (0.1-0.6 deg RMS)"), Sway0 > 0.1 && Sway0 < 0.6);
	TestTrue(TEXT("sway equal in both modes (5%)"), FMath::Abs(Sway0 - Sway1) <= 0.05 * Sway0);
	TestTrue(TEXT("flip equal in both modes (5%)"), FlipPeak[0] > 3.0 && FMath::Abs(FlipPeak[0] - FlipPeak[1]) <= 0.05 * FlipPeak[0]);
	TestTrue(TEXT("sight view: the sights wander with the sway (at least half the barrel's)"), Seen >= 0.5 * Sway1);
	return true;
}

#endif
