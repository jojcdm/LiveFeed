#include "Bodycam/LFGameMode.h"

#include "Bodycam/LFBodycamCharacter.h"
#include "Bodycam/LFBodycamHUD.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"

ALFGameMode::ALFGameMode()
{
	DefaultPawnClass = ALFBodycamCharacter::StaticClass();
	PlayerControllerClass = APlayerController::StaticClass();
	HUDClass = ALFBodycamHUD::StaticClass();
}

UClass* ALFGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	// gasp branch: the officer on the Game Animation Sample's full-body locomotion, once Scripts/create_gasp_officer.py has made
	// it (LiveFeed_TryGASP.bat does). -NoGASP on the command line plays the old body for comparison.
	static const TCHAR* Officer = TEXT("/Game/LiveFeed/GASP/BP_LFOfficer_GASP");
	if (!FParse::Param(FCommandLine::Get(), TEXT("NoGASP")) && FPackageName::DoesPackageExist(Officer))
	{
		if (UClass* Class = LoadClass<ALFBodycamCharacter>(nullptr, TEXT("/Game/LiveFeed/GASP/BP_LFOfficer_GASP.BP_LFOfficer_GASP_C")))
		{
			return Class;
		}
	}
	return Super::GetDefaultPawnClassForController_Implementation(InController);
}
