#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "Audio/LFBodycamAudioSubsystem.h"
#include "Audio/LFMicChain.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFMicChainTest, "LiveFeed.Audio.MicChain", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLFMicChainTest::RunTest(const FString& Parameters)
{
	// A steady tone, then a 60 ms burst 30 dB louder: it clips at the ceiling, then the level drops 14-18 dB and comes back.
	FLFMicChain Chain;
	Chain.Init(48000.0, FLFMicChainSettings());
	auto Run = [&Chain, n = 0](float Amp, int32 Ms) mutable
	{
		float Peak = 0.f;
		for (int32 i = 0; i < Ms * 48; ++i, ++n) { Peak = FMath::Max(Peak, FMath::Abs(Chain.Process(Amp * FMath::Sin(2.f * PI * 800.f * float(n % 480) / 48000.f)))); }
		return Peak;
	};
	Run(0.01f, 4000);
	const float Before = Run(0.01f, 50);
	const float Burst = Run(3.f, 10);
	TestTrue(TEXT("The overload passes first"), Chain.GetDuckDb() < 1.0);
	TestTrue(TEXT("It stops at the recorder's ceiling"), Burst > 0.7f && Burst <= 0.791f);
	Run(3.f, 50);
	TestTrue(TEXT("Then the level control lets go by 14-18 dB"), Chain.GetDuckDb() > 14.0 && Chain.GetDuckDb() <= 18.0);
	Run(0.01f, 100);
	TestTrue(TEXT("The scene is ducked"), Run(0.01f, 50) < Before * 0.4f);
	Run(0.01f, 1800);
	TestTrue(TEXT("And back within 2 s"), Chain.GetDuckDb() < 1.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFBodycamAudioTest, "LiveFeed.Audio.OfficerSounds", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLFBodycamAudioTest::RunTest(const FString& Parameters)
{
	using S = ULFBodycamAudioSubsystem;
	TestTrue(TEXT("The range is the range"), S::SpaceFor(true, false, 0) == ELFMicSpace::Range);
	TestTrue(TEXT("No roof: the lot"), S::SpaceFor(false, false, 8) == ELFMicSpace::Lot);
	TestTrue(TEXT("Roof, open side: the walkway"), S::SpaceFor(false, true, 4) == ELFMicSpace::Walkway);
	TestTrue(TEXT("Roof and walls, door open: a room"), S::SpaceFor(false, true, 7) == ELFMicSpace::Room);
	TestTrue(TEXT("Carpet"), S::SurfaceFor(TEXT("MI_Motel4K_Carpet"), false, false) == ELFStepSurface::Carpet);
	TestTrue(TEXT("Wet asphalt, though its fallback is called rubber"), S::SurfaceFor(TEXT("MI_Motel_Rubber"), true, true) == ELFStepSurface::Wet);
	TestTrue(TEXT("Booth mat"), S::SurfaceFor(TEXT("MI_Scan_BoothMat"), true, false) == ELFStepSurface::Mat);
	TestTrue(TEXT("Crouch < walk < sprint"), S::StepVolume(1.f, true, false) < S::StepVolume(1.f, false, false) && S::StepVolume(1.f, false, false) < S::StepVolume(1.f, false, true));
	for (int32 i = 0; i < int32(ELFMicSpace::Count); ++i)
	{
		const FString P = FString::Printf(TEXT("/Game/LiveFeed/Audio/Shots/Shot_%s_01"), S::SpaceName(ELFMicSpace(i)));
		TestTrue(P, FPackageName::DoesPackageExist(P));
	}
	return true;
}

#endif
