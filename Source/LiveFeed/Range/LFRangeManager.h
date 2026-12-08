// LIVE FEED - indoor range control: range lights on/off (night mode), target reset, range ventilation for gun smoke.
//
// One per range map. Lights are found by actor tag: "RangeLight" actors (their light components) and "RangeFixture"
// actors (the glowing strip meshes, emissive scalar "Emissive") switch off in night mode; "NightLight" actors stay on.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFRangeManager.generated.h"

class UMaterialInstanceDynamic;

UCLASS()
class LIVEFEED_API ALFRangeManager : public AActor
{
	GENERATED_BODY()

public:
	ALFRangeManager();

	/** Air moving downrange. NIOSH asks indoor ranges for 50-100 ft/min (0.25-0.5 m/s) at the firing line. */
	UPROPERTY(EditAnywhere, Category="Range")
	FVector AirCurrentCmS = FVector(30.f, 0.f, 0.f);

	/** Indoors: gun smoke lives longer and builds up a haze. */
	UPROPERTY(EditAnywhere, Category="Range")
	bool bIndoor = true;

	UPROPERTY(EditAnywhere, Category="Range")
	bool bStartInNightMode = false;

	UPROPERTY(EditAnywhere, Category="Range")
	float FixtureEmissive = 40.f;

	/** The pouches refill after every reload, so practice never stops for an empty belt. Only maps with a range
	 *  manager (Lvl_Range) have it; everywhere else the spare magazines (the profile's SpareMagazines) run out. */
	UPROPERTY(EditAnywhere, Category="Range")
	bool bInfiniteMagazines = true;

	static ALFRangeManager* Find(const UWorld* World);

	void SetNight(bool bInNight);
	void ToggleNight() { SetNight(!bNight); }
	bool IsNight() const { return bNight; }

	/** Clears every target on the map. Call on the server. */
	void ResetTargets();

protected:
	virtual void BeginPlay() override;

private:
	bool bNight = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> FixtureMIDs;
};
