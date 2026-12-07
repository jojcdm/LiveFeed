// LIVE FEED - muzzle flash as a bodycam records it.
//
// A real flash lasts ~1.5-3.5 ms; a bodycam (Axon Body 3/4) records 30 fps with a CMOS rolling shutter (rows read
// top to bottom over ~15-25 ms). So a flash lands in exactly one frame, or is split across two, and only the sensor
// rows that were exposing at that instant see it: a horizontal bright band. This component simulates that capture:
// per shot it picks when the flash fell inside the bodycam frame, works out which rows (per frame) caught it and how
// much of it, and drives (a) a point light + flame mesh for those frames only and (b) a band the lens post-process
// brightens. Nothing is shown for a shot whose flash fell between exposures (short daylight shutter).

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "LFMuzzleFlashComponent.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
struct FLFShotInfo;

UCLASS(ClassGroup=(LiveFeed), meta=(BlueprintSpawnableComponent))
class LIVEFEED_API ULFMuzzleFlashComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	ULFMuzzleFlashComponent();

	void Flash(const FLFShotInfo& Shot);

	/** Rolling-shutter band currently on screen (0..1 from top of the sensor). Strength 0 = no band. */
	void GetBand(float& OutTop, float& OutBottom, float& OutStrength) const;

	/** Bodycam capture model. */
	UPROPERTY(EditAnywhere, Category="Bodycam", meta=(ClampMin="10", ClampMax="100"))
	float FramePeriodMs = 33.333f;

	UPROPERTY(EditAnywhere, Category="Bodycam", meta=(ClampMin="1", ClampMax="40"))
	float ReadoutMs = 18.f;

	/** Exposure time per row. At night bodycams run the shutter fully open (~1/30 s). */
	UPROPERTY(EditAnywhere, Category="Bodycam", meta=(ClampMin="0.1", ClampMax="33.3"))
	float ShutterMs = 33.f;

	/** Additive flame on the muzzle (sphere stretched along the barrel). */
	UPROPERTY(EditAnywhere, Category="Flash")
	TSoftObjectPtr<class UMaterialInterface> FlameMaterial;

protected:
	virtual void OnRegister() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	struct FCapturedFrame
	{
		float Top = 1.f, Bottom = 0.f;   // rows that caught light
		float Coverage = 0.f;            // fraction of rows that caught light
		float Captured = 0.f;            // mean fraction of the flash energy those rows integrated
	};

	void ShowFrame(int32 Index);

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Flame;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FlameMID;

	FCapturedFrame Frames[2];
	float Age = -1.f;            // seconds since the shot; <0 = idle
	int32 ShownFrame = -1;
	float PeakLumens = 0.f;
	float DurationMs = 2.f;
	float SizeCm = 10.f;
	float BandTop = 0.f, BandBottom = 1.f, BandStrength = 0.f;
};
