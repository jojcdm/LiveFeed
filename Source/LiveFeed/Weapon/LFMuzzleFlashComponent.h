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

	struct FCapturedFrame
	{
		float Top = 1.f, Bottom = 0.f;   // rows that caught light
		float Coverage = 0.f;            // fraction of rows that caught light
		float Captured = 0.f;            // mean fraction of the flash energy those rows integrated
	};

	/** Which sensor rows of the frame the flash started in (Out[0]) and the next one (Out[1]) caught it. FlashAtMs is
	 *  when the flash went off after frame 0 began reading out. */
	static void CaptureFrames(float FlashAtMs, float DurationMs, float ShutterMs, float FramePeriodMs, float ReadoutMs, FCapturedFrame Out[2]);

	/** Did this frame's band cover the sensor row (0 top .. 1 bottom) the muzzle is on? */
	static bool RowCaught(const FCapturedFrame& F, float Row) { return F.Coverage > 0.f && Row >= F.Top && Row <= F.Bottom; }

	/** How many of the last shots showed the fireball (for tests and tuning). */
	int32 GetShotsFlamed() const { return ShotsFlamed; }
	int32 GetShotsFired() const { return ShotsFired; }

	/** Bodycam capture model. */
	UPROPERTY(EditAnywhere, Category="Bodycam", meta=(ClampMin="10", ClampMax="100"))
	float FramePeriodMs = 33.333f;

	UPROPERTY(EditAnywhere, Category="Bodycam", meta=(ClampMin="1", ClampMax="40"))
	float ReadoutMs = 18.f;

	/** Exposure time per row. At night bodycams run the shutter fully open (~1/30 s); in daylight it is short
	 *  (~1/500 s), so most flashes fall between exposures. The character sets it per shot from the light. */
	UPROPERTY(EditAnywhere, Category="Bodycam", meta=(ClampMin="0.1", ClampMax="33.3"))
	float ShutterMs = 33.f;

	/** Additive flame on the muzzle (sphere stretched along the barrel). */
	UPROPERTY(EditAnywhere, Category="Flash")
	TSoftObjectPtr<class UMaterialInterface> FlameMaterial;

protected:
	virtual void OnRegister() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void ShowFrame(int32 Index);
	/** The muzzle's sensor row (0 top .. 1 bottom) as the owner's camera sees it, or 0.6 without one. */
	float MuzzleRow() const;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> Light;

	/** Shadowless and short-ranged, above the slide: what the gas throws back on gun, gloves and cuffs. */
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> HandLight;

public:
	float HandLightCandela = 14.f;
	/** The flash's light on the surroundings in the first and second frame after a shot, lumens, whatever the shutter
	 *  caught of the fireball itself (0 = only the physical estimate), and its colour (K; 0 = the profile's). */
	float MinLightLumens = 0.f;
	float LightTempK = 0.f;
	/** If LightCandela > 0 (2026-12-09, Jack's list 2): every shot lights the room with a fixed point light instead -
	 *  this many candela, this radius (cm) and colour, for LightSeconds. */
	float LightCandela = 0.f;
	float LightRadiusCm = 500.f;
	FLinearColor LightColor = FLinearColor(1.f, 0.745f, 0.47f);
	float LightSeconds = 0.035f;
	/** With the burning gas (M_MuzzleStar): how long the flame shows, s (one frame). */
	float FlameSeconds = 0.03f;

	/** M_MuzzleStar's Brightness (0 hides the flame) and size scale. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Muzzle Flash")
	float StarBrightness = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Muzzle Flash")
	float StarScale = 1.f;
private:

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Flame;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FlameMID;

	/** Turns the gas' plane to the camera, its long side along the bore as the camera sees it. */
	void FaceCamera(float LenCm, float WideCm, float AheadCm);

	bool bStar = false;
	double FlashTime = -1.0;     // world time of the shot

	FCapturedFrame Frames[2];
	uint64 FlashFrame = 0;       // engine frame of the shot
	float Age = -1.f;            // seconds since the shot; <0 = idle
	int32 ShownFrame = -1;
	float PeakLumens = 0.f;
	float DurationMs = 2.f;
	float SizeCm = 10.f;
	float FlameShare = 1.f;      // this shot's part of StarBrightness
	float BandTop = 0.f, BandBottom = 1.f, BandStrength = 0.f;
	float Row = 0.6f;
	int32 ShotsFlamed = 0;
	int32 ShotsFired = 0;
};
