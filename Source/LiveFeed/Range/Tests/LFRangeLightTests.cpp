// LIVE FEED - automation tests for the range's failing tube (ALFRangeManager::AdvanceFailingTube).
// Run: UnrealEditor-Cmd.exe LiveFeed.uproject -ExecCmds="Automation RunTests LiveFeed; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Range/LFRangeManager.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFRangeFailingTubeTest, "LiveFeed.Range.FailingTube",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FLFRangeFailingTubeTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("LFRangeLightWorld"));
	ALFRangeManager* M = World->SpawnActor<ALFRangeManager>();
	TestNotNull(TEXT("manager spawned"), M);
	if (M)
	{
		auto Run = [M](int32 Seed, TArray<float>& Out)
		{
			M->SeedFailingTube(Seed);
			Out.Reset();
			for (int32 i = 0; i < 60 * 120; ++i)   // two minutes at 60 fps
			{
				Out.Add(M->AdvanceFailingTube(1.f / 60.f));
			}
		};
		TArray<float> A, B;
		Run(7, A);
		Run(7, B);
		TestTrue(TEXT("same seed, same flicker"), A == B);

		int32 Dark = 0, Bursts = 0;
		float Min = 1.f;
		bool bWasOn = true;
		for (float L : A)
		{
			TestTrue(TEXT("level within 0..1"), L >= 0.f && L <= 1.f);
			Min = FMath::Min(Min, L);
			Dark += L < 1.f;
			if (bWasOn && L < 1.f)
			{
				++Bursts;
			}
			bWasOn = L >= 1.f;
		}
		const float DarkFraction = float(Dark) / A.Num();
		AddInfo(FString::Printf(TEXT("drop-outs %d, dark %.1f %%, min %.2f"), Bursts, 100.f * DarkFraction, Min));
		TestTrue(TEXT("it flickers (several drop-outs in two minutes)"), Bursts >= 10);
		TestTrue(TEXT("the drop-outs go properly dark"), Min < 0.5f);
		TestTrue(TEXT("mostly steady (dark well under a tenth of the time)"), DarkFraction < 0.1f);
	}
	World->DestroyWorld(false);
	return true;
}

#endif
