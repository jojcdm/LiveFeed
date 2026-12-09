// LIVE FEED - automation tests for Jack's list 2 (2026-12-09): the free-aim window's soft edge, and the wall tuck's
// blend from the camera sphere trace.
// Run: UnrealEditor-Cmd.exe LiveFeed.uproject -ExecCmds="Automation RunTests LiveFeed; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"
#include "Weapon/LFFreeAim.h"
#include "Weapon/LFObstruction.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFFreeAimWindow, "LiveFeed.Weapon.FreeAimWindow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLFFreeAimWindow::RunTest(const FString& Parameters)
{
	const FVector2D Limit(10.f, 6.f);
	FVector2D View;
	// Inside the inner window everything goes to the gun.
	FVector2D Lead = LFFreeAim::Take(FVector2D::ZeroVector, FVector2D(3.f, -2.f), Limit, 0.18f, View);
	TestTrue(TEXT("inside: the gun takes it all"), Lead.Equals(FVector2D(3.f, -2.f), 1e-3f) && View.IsNearlyZero(1e-3f));
	// A big sweep: the lead stops at the limit and the rest (plus the soft band's share) turns the view.
	Lead = LFFreeAim::Take(FVector2D::ZeroVector, FVector2D(30.f, 0.f), Limit, 0.18f, View);
	TestTrue(TEXT("never past the limit"), Lead.X <= 10.f + 1e-3f);
	TestTrue(TEXT("input conserved"), FMath::IsNearlyEqual(Lead.X + View.X, 30.f, 1e-2f));
	TestTrue(TEXT("the soft band leaks some to the view before the limit"), Lead.X < 10.f - 0.01f || View.X > 20.f);
	// In the soft band, an outward step is shared, an inward one is all the gun's.
	FVector2D V2;
	const FVector2D Out = LFFreeAim::Take(FVector2D(9.f, 0.f), FVector2D(0.5f, 0.f), Limit, 0.18f, V2);
	TestTrue(TEXT("outward in the band: shared"), V2.X > 0.05f && Out.X > 9.f);
	const FVector2D In = LFFreeAim::Take(FVector2D(9.f, 0.f), FVector2D(-0.5f, 0.f), Limit, 0.18f, V2);
	TestTrue(TEXT("inward: all the gun's"), FMath::IsNearlyEqual(In.X, 8.5f, 1e-3f) && FMath::IsNearlyZero(V2.X, 1e-3f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFWallTuckAlpha, "LiveFeed.Weapon.WallTuckAlpha",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLFWallTuckAlpha::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("at 25 cm: fully tucked"), FLFObstruction::TuckAlpha(25.f, 25.f, 70.f), 1.f);
	TestEqual(TEXT("closer: still fully tucked"), FLFObstruction::TuckAlpha(10.f, 25.f, 70.f), 1.f);
	TestEqual(TEXT("at 70 cm: none"), FLFObstruction::TuckAlpha(70.f, 25.f, 70.f), 0.f);
	TestTrue(TEXT("half way: half"), FMath::IsNearlyEqual(FLFObstruction::TuckAlpha(47.5f, 25.f, 70.f), 0.5f, 1e-4f));
	// Full tuck: the gun drops 8 cm, comes back 18 cm and tips its muzzle up.
	const FTransform Grip(FQuat::Identity, FVector(40.f, 0.f, 0.f));
	const FTransform T = FLFObstruction::ApplyTuck(Grip, 1.f, FQuat::Identity, FVector(-18.f, 0.f, -8.f), 25.f);
	TestTrue(TEXT("moved back and down"), T.GetLocation().X < 40.f - 10.f && T.GetLocation().Z < -4.f);
	TestTrue(TEXT("muzzle tipped up"), T.GetRotation().GetForwardVector().Z > 0.3f);
	const FTransform None = FLFObstruction::ApplyTuck(Grip, 0.f, FQuat::Identity, FVector(-18.f, 0.f, -8.f), 25.f);
	TestTrue(TEXT("alpha 0 leaves the grip"), None.Equals(Grip, 1e-3f));
	return true;
}
