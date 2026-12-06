#include "Bodycam/LFGameMode.h"

#include "Bodycam/LFBodycamCharacter.h"
#include "Bodycam/LFBodycamHUD.h"
#include "GameFramework/PlayerController.h"

ALFGameMode::ALFGameMode()
{
	DefaultPawnClass = ALFBodycamCharacter::StaticClass();
	PlayerControllerClass = APlayerController::StaticClass();
	HUDClass = ALFBodycamHUD::StaticClass();
}
