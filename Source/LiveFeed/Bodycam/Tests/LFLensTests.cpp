// LIVE FEED - automation tests for the bodycam lens: the fixed-focus near-field softness.
// Run: UnrealEditor-Cmd.exe LiveFeed.uproject -ExecCmds="Automation RunTests LiveFeed; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"
#include "Bodycam/LFBodycamRigComponent.h"
#include "Bodycam/LFBodycamSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFNearBlurTest, "LiveFeed.Bodycam.NearFieldBlur",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFNearBlurTest::RunTest(const FString&)
{
	// With the default lens, the gun at NearBlurAtCm gets NearBlurPx of blur, the hands closer in a little more; a metre
	// out is under a pixel and the far field is sharp.
	const ULFBodycamSettings* S = GetDefault<ULFBodycamSettings>();
	auto Blur = [S](float Cm) { return ULFBodycamRigComponent::NearBlurPxAt(Cm, S->NearBlurPx, S->NearBlurAtCm, S->FocusDistanceCm); };
	AddInfo(FString::Printf(TEXT("blur diameter (px at 1280 wide): %.2f at 20 cm, %.2f at %.0f cm, %.2f at 60 cm, %.2f at 1 m, %.2f at 2 m, %.2f at 10 m"),
		Blur(20.f), Blur(S->NearBlurAtCm), S->NearBlurAtCm, Blur(60.f), Blur(100.f), Blur(200.f), Blur(1000.f)));
	TestTrue(TEXT("on by default"), S->NearBlurPx > 0.f);
	TestTrue(TEXT("gun distance: the set blur"), FMath::IsNearlyEqual(Blur(S->NearBlurAtCm), S->NearBlurPx, 1e-3f));
	TestTrue(TEXT("hands closer in: softer"), Blur(20.f) > S->NearBlurPx);
	TestTrue(TEXT("capped at twice the set blur"), Blur(2.f) <= 2.f * S->NearBlurPx + 1e-3f);
	TestTrue(TEXT("a metre out: under 1 px"), Blur(100.f) < 1.f);
	TestEqual(TEXT("past the focus: sharp"), Blur(1000.f), 0.f);
	TestEqual(TEXT("off when no blur is wanted"), ULFBodycamRigComponent::NearBlurPxAt(20.f, 0.f, 35.f, 300.f), 0.f);
	return true;
}

#endif
