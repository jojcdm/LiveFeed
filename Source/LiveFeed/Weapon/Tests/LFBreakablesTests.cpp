// LIVE FEED - the crack pattern of a shot pane (LFBreakables).

#include "Misc/AutomationTest.h"
#include "HAL/IConsoleManager.h"
#include "Weapon/LFBreakables.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFPaneCracksTest, "LiveFeed.Breakables.PaneCracks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLFPaneCracksTest::RunTest(const FString& Parameters)
{
	for (int32 Seed = 1; Seed <= 5; ++Seed)
	{
		FRandomStream R(Seed);
		FLFPaneCracks C;
		const FVector2D Half(60.0, 45.0), First(12.0, -8.0);
		C.Build(Half, First, R);
		TestTrue(TEXT("a pane breaks into dozens of pieces, not thousands"), C.Shards.Num() >= 12 && C.Shards.Num() <= 400);

		// The pieces fill the pane exactly: no holes in the standing glass and nothing outside the frame.
		double Area = 0.0;
		for (const FLFPaneCracks::FShard& S : C.Shards)
		{
			for (int32 i = 0; i < S.Poly.Num(); ++i)
			{
				const FVector2D& A = S.Poly[i];
				const FVector2D& B = S.Poly[(i + 1) % S.Poly.Num()];
				Area += 0.5 * FVector2D::CrossProduct(A, B);
				TestTrue(TEXT("inside the frame"), FMath::Abs(A.X) <= Half.X + 0.01 && FMath::Abs(A.Y) <= Half.Y + 0.01);
			}
		}
		TestTrue(FString::Printf(TEXT("area %.0f of %.0f"), Area, 4.0 * Half.X * Half.Y), FMath::IsNearlyEqual(Area, 4.0 * Half.X * Half.Y, 40.0));

		// Build is the first round, Drop every later one.
		TestEqual(TEXT("the bullet hole is open"), C.Find(First), int32(INDEX_NONE));
		int32 AfterOne = 0, AfterThree = 0;
		for (const FLFPaneCracks::FShard& S : C.Shards) { AfterOne += S.bGone ? 1 : 0; }
		C.Drop(FVector2D(-10.0, 10.0), R);
		C.Drop(FVector2D(5.0, 15.0), R);
		for (const FLFPaneCracks::FShard& S : C.Shards) { AfterThree += S.bGone ? 1 : 0; }
		TestTrue(TEXT("the first round leaves the pane standing"), AfterOne < C.Shards.Num() / 2);
		TestTrue(TEXT("more rounds drop more of it"), AfterThree > AfterOne);
	}
	return true;
}

// Runs the named tests in the process it is called in and logs the failures: Scripts/run_tests.py, through lf_tool.
static FAutoConsoleCommand GLFRunTests(TEXT("lf.RunTests"), TEXT("lf.RunTests <test class> ...: runs these automation tests here and now and logs the result."),
	FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Names)
	{
		FAutomationTestFramework& F = FAutomationTestFramework::Get();
		int32 Ran = 0, Failed = 0;
		for (const FString& Name : Names)
		{
			if (!F.ContainsTest(Name))
			{
				UE_LOG(LogTemp, Display, TEXT("LIVE FEED: no test %s"), *Name);
				++Failed;
				continue;
			}
			F.StartTestByName(Name, 0);
			const double End = FPlatformTime::Seconds() + 60.0;
			while (!F.ExecuteLatentCommands() && FPlatformTime::Seconds() < End)
			{
				FPlatformProcess::Sleep(0.005f);
			}
			FAutomationTestExecutionInfo Info;
			const bool bOk = F.StopTest(Info);
			++Ran;
			Failed += bOk ? 0 : 1;
			if (!bOk)
			{
				UE_LOG(LogTemp, Display, TEXT("LIVE FEED: test FAILED %s"), *Name);
				for (const FAutomationExecutionEntry& E : Info.GetEntries())
				{
					if (E.Event.Type != EAutomationEventType::Warning)
					{
						UE_LOG(LogTemp, Display, TEXT("LIVE FEED:    %s"), *E.Event.Message);
					}
				}
			}
		}
		UE_LOG(LogTemp, Display, TEXT("LIVE FEED: tests: %d ran, %d failed"), Ran, Failed);
	}));

#endif
