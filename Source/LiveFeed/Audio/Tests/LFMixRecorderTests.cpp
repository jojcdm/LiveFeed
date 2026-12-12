#include "Misc/AutomationTest.h"
#include "Audio/LFMixRecorder.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFMixRecorderTest, "LiveFeed.Audio.MixRecorder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLFMixRecorderTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Buffers back to back: no hole"), FLFMixRecorder::HoleSamples(1.0, 1.0, 1024, 48000, 2), 0);
	TestEqual(TEXT("First buffer: no hole"), FLFMixRecorder::HoleSamples(5.0, -1.0, 1024, 48000, 2), 0);
	TestEqual(TEXT("A second the mixer skipped"), FLFMixRecorder::HoleSamples(2.0, 1.0, 1024, 48000, 2), 96000);
	const TArray<uint8> Wav = FLFMixRecorder::MakeWav({ 0.f, 1.f, -2.f, 0.5f }, 48000, 2);
	TestEqual(TEXT("Header and 16-bit samples"), Wav.Num(), 44 + 8);
	TestEqual(TEXT("Clamped, not wrapped"), int32(int16(Wav[48] | (Wav[49] << 8))), -32767);
	return true;
}

#endif
