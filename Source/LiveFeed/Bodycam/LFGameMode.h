#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LFGameMode.generated.h"

UCLASS()
class LIVEFEED_API ALFGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ALFGameMode();

	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
};
