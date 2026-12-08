// LIVE FEED - automation tests for the bodycam exposure meter (player feedback 2026-12-08: "the flashlight lighting is
// sometimes blinding and I can't see the target"). A lit target is a small patch in a dark night frame; a whole-frame
// meter exposes for the dark and the target blows out. The meter is centre-weighted for distant subjects and
// whole-frame when the camera faces a near surface the light fills the frame with.
// Run: UnrealEditor-Cmd.exe LiveFeed.uproject -ExecCmds="Automation RunTests LiveFeed; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"
#include "Bodycam/LFBodycamRigComponent.h"
#include "Bodycam/LFBodycamSettings.h"
#include "Engine/Texture2D.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFExposureMeterTest, "LiveFeed.Bodycam.ExposureMeter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFExposureMeterTest::RunTest(const FString&)
{
	const ULFBodycamSettings* S = GetDefault<ULFBodycamSettings>();
	TestTrue(TEXT("the meter counts the brightest few percent (a lit target is ~0.1-1% of the frame)"),
		S->MeterHighPercent >= 99.5f && S->MeterLowPercent >= 95.f && S->MeterLowPercent < S->MeterHighPercent);
	TestTrue(TEXT("centre weighting is on, and fades in between near and far"),
		S->MeterCentreWeight > 4.f && S->MeterNearCm < S->MeterFarCm);

	ULFBodycamRigComponent* Rig = NewObject<ULFBodycamRigComponent>();
	// Facing a wall 66 cm away (the light fills the frame): whole-frame metering, no mask.
	Rig->SetMeterViewDistanceForTest(66.f);
	TestNull(TEXT("near wall: whole-frame metering"), Rig->GetMeterMask());
	// A target at 3.4 m and beyond: centre-weighted.
	Rig->SetMeterViewDistanceForTest(340.f);
	const UTexture2D* Mid = Rig->GetMeterMask();
	TestNotNull(TEXT("target at 3.4 m: centre-weighted"), Mid);
	Rig->SetMeterViewDistanceForTest(1500.f);
	const UTexture2D* Far = Rig->GetMeterMask();
	TestNotNull(TEXT("target at 15 m: centre-weighted"), Far);
	TestTrue(TEXT("full weight far away is a different (stronger) mask than the blend at 3.4 m"), Mid != Far);
	// Coming back to the same distance reuses the cached mask (no texture per frame).
	Rig->SetMeterViewDistanceForTest(1500.f);
	TestTrue(TEXT("masks are cached"), Rig->GetMeterMask() == Far);
	if (Far)
	{
		TestEqual(TEXT("mask is 16:9"), Far->GetSizeX() * 9, Far->GetSizeY() * 16);
	}
	return true;
}

#endif
