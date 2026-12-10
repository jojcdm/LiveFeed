#include "Misc/AutomationTest.h"
#include "Weapon/LFSoundSubsystem.h"
#include "Misc/PackageName.h"

#if WITH_DEV_AUTOMATION_TESTS

// The chest mic: full level up close, inverse distance beyond, a floor so far hits stay faintly audible;
// sound arrives ~3 ms per metre after the hit; each surface maps to its recording (or to silence when there is none).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFSoundMicModel, "LiveFeed.Audio.MicModel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLFSoundMicModel::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("At the reference distance"), ULFSoundSubsystem::MicGain(300.f, 300.f), 1.f);
	TestEqual(TEXT("Closer is not louder than 1"), ULFSoundSubsystem::MicGain(50.f, 300.f), 1.f);
	TestTrue(TEXT("Twice as far is half"), FMath::IsNearlyEqual(ULFSoundSubsystem::MicGain(600.f, 300.f), 0.5f, 1e-4f));
	TestEqual(TEXT("Floor"), ULFSoundSubsystem::MicGain(1e6f, 300.f), 0.02f);
	TestTrue(TEXT("20 m arrives ~58 ms late"), FMath::IsNearlyEqual(ULFSoundSubsystem::ArrivalDelay(2000.f), 0.0583f, 1e-3f));
	TestEqual(TEXT("Drywall"), ULFSoundSubsystem::SetFor(ELFImpactSurface::Drywall, ELFBulletEventKind::Enter), FString(TEXT("Impacts/Impact_Drywall")));
	TestEqual(TEXT("Steel plate"), ULFSoundSubsystem::SetFor(ELFImpactSurface::Steel, ELFBulletEventKind::Enter), FString(TEXT("Impacts/Impact_SteelClang")));
	TestEqual(TEXT("Ricochet"), ULFSoundSubsystem::SetFor(ELFImpactSurface::Concrete, ELFBulletEventKind::Ricochet), FString(TEXT("NearMiss/Ricochet")));
	TestTrue(TEXT("Rubber berm: no recording, silent"), ULFSoundSubsystem::SetFor(ELFImpactSurface::Rubber, ELFBulletEventKind::Enter).IsEmpty());
	TestTrue(TEXT("Mic band"), ULFSoundSubsystem::MicHighPassHz == 150.f && ULFSoundSubsystem::MicLowPassHz == 15500.f);
	return true;
}

// Jack's asset pack (2026-12-10) is in the project: the sounds, the mic submix and the measured light profiles
// (Scripts/prepare_pack_audio.py + Scripts/import_asset_pack.py).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFAssetPackImported, "LiveFeed.Audio.AssetPackImported",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLFAssetPackImported::RunTest(const FString& Parameters)
{
	for (const TCHAR* P : { TEXT("/Game/LiveFeed/Audio/Impacts/Impact_Drywall_01"), TEXT("/Game/LiveFeed/Audio/Impacts/Impact_Concrete_01"),
		TEXT("/Game/LiveFeed/Audio/Brass/Brass_Concrete_01"), TEXT("/Game/LiveFeed/Audio/NearMiss/Ricochet_01"),
		TEXT("/Game/LiveFeed/Audio/GlassBreak/Glass_Window_01"), TEXT("/Game/LiveFeed/Audio/SM_BodycamMic"),
		TEXT("/Game/LiveFeed/Lighting/IES/IES_Range_LEDStrip_BLWD"), TEXT("/Game/LiveFeed/Lighting/IES/IES_Lot_CobraHead_TypeII"),
		TEXT("/Game/LiveFeed/Lighting/IES/IES_Motel_T8_WetLocation") })
	{
		TestTrue(FString::Printf(TEXT("%s exists"), P), FPackageName::DoesPackageExist(P));
	}
	return true;
}

#endif
