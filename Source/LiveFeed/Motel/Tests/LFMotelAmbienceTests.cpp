// LIVE FEED - automation tests for the motel's failing bathroom tube (ALFMotelAmbience::FailingTubeLevel).
// Run: UnrealEditor-Cmd.exe LiveFeed.uproject -ExecCmds="Automation RunTests LiveFeed; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"
#include "Motel/LFMotelAmbience.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFMotelFailingTubeTest, "LiveFeed.Motel.FailingTube",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLFMotelFailingTubeTest::RunTest(const FString& Parameters)
{
	// Two simulated minutes at 60 fps: the tube must spend time dark, blinking and lit, never go outside 0-1, and
	// repeat exactly from the same seed.
	auto Run = [](int32 Seed, TArray<float>& Out)
	{
		FRandomStream R(Seed);
		float Timer = 1.f;
		int32 Phase = 0;
		Out.Reset();
		for (int32 i = 0; i < 60 * 120; ++i)
		{
			Out.Add(ALFMotelAmbience::FailingTubeLevel(R, Timer, Phase, 1.f / 60.f));
		}
	};
	TArray<float> A, B;
	Run(11, A);
	Run(11, B);
	TestTrue(TEXT("same seed, same sequence"), A == B);

	int32 Dark = 0, Lit = 0, Switches = 0;
	bool bInRange = true;
	for (int32 i = 0; i < A.Num(); ++i)
	{
		bInRange &= A[i] >= 0.f && A[i] <= 1.f;
		Dark += A[i] == 0.f;
		Lit += A[i] >= 0.85f;
		Switches += i > 0 && ((A[i] == 0.f) != (A[i - 1] == 0.f));
	}
	TestTrue(TEXT("levels stay in 0-1"), bInRange);
	TestTrue(TEXT("dark for a real share of the time"), Dark > A.Num() / 10);
	TestTrue(TEXT("lit for a real share of the time"), Lit > A.Num() / 10);
	TestTrue(TEXT("it keeps trying to strike (many on/off switches)"), Switches > 40);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFMotelPushDoorHingeTest, "LiveFeed.Motel.PushDoorHinge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLFMotelPushDoorHingeTest::RunTest(const FString& Parameters)
{
	// A door slab's centre 49 cm along +X from its hinge swings about the hinge: it keeps its distance and height,
	// and -90 deg puts it along -Y.
	const FVector Hinge(1606.f, -40.f, 404.f), Centre(1655.f, -40.f, 404.f);
	const FVector Open = ALFMotelAmbience::RotateAboutHinge(Centre, Hinge, -90.f);
	TestEqual(TEXT("distance kept"), float(FVector::Dist(Open, Hinge)), 49.f, 0.01f);
	TestEqual(TEXT("height kept"), float(Open.Z), float(Centre.Z), 0.01f);
	TestTrue(TEXT("-90 deg swings to -Y"), Open.Equals(FVector(1606.f, -89.f, 404.f), 0.01f));
	TestTrue(TEXT("0 deg leaves it closed"), ALFMotelAmbience::RotateAboutHinge(Centre, Hinge, 0.f).Equals(Centre, 0.001f));
	return true;
}

#endif
