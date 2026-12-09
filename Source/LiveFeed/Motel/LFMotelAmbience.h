// LIVE FEED - the Bluebird Motor Inn's weather and failing lights (Lvl_Motel_Slice, Scripts/create_motel_map.py).
//
// Drives the actors the level tags:
//   Flicker  a light (and its tube's glow) that drops out in short bursts every few seconds, like a tired ballast.
//   Fail     a tube that won't strike: blinks on and off, holds for a moment, dies again (the room's bathroom).
//   Dead     off for good.
//   CRT      a television's glow, jittering with the static.
// Glowing meshes are tagged like their lights; their M_MotelGlow "Emissive" follows the light's level.
// Rain: thin streaks (M_MotelRain) in a box that follows the camera. They fall in the vertex shader, so there is no
// per-frame work but moving the box; the material hides them under the roofs (actors tagged RainShelter, up to four).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFMotelAmbience.generated.h"

class ULightComponent;
class UMaterialInstanceDynamic;
class UInstancedStaticMeshComponent;

UCLASS()
class LIVEFEED_API ALFMotelAmbience : public AActor
{
	GENERATED_BODY()

public:
	ALFMotelAmbience();

	UPROPERTY(EditAnywhere, Category="Motel|Rain")
	bool bRain = true;

	/** Streaks in the box round the camera; the box's size (X, Y, height), cm. */
	UPROPERTY(EditAnywhere, Category="Motel|Rain", meta=(ClampMin="0", ClampMax="20000"))
	int32 RainStreaks = 2500;

	UPROPERTY(EditAnywhere, Category="Motel|Rain")
	FVector RainBox = FVector(2400.f, 2400.f, 1200.f);

	/** One streak: width and length, cm (a drop at ~9 m/s smeared over a 1/30 s night exposure is ~30 cm). */
	UPROPERTY(EditAnywhere, Category="Motel|Rain")
	FVector2D RainStreakSize = FVector2D(0.35f, 32.f);

	/** Seconds between drop-out bursts of a flickering light (random in this range). */
	UPROPERTY(EditAnywhere, Category="Motel|Lights")
	FVector2D FlickerQuietSeconds = FVector2D(2.f, 9.f);

	/** Brightness of one step of the failing tube's light, 0-1, as a function of time: exposed for tests. */
	static float FailingTubeLevel(FRandomStream& Random, float& Timer, int32& Phase, float Dt);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	struct FDriven
	{
		TArray<TWeakObjectPtr<ULightComponent>> Lights;
		TArray<float> BaseIntensity;
		TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Glows;
		TArray<float> BaseGlow;
		FRandomStream Random;
		float Timer = 0.f;
		int32 Phase = 0;     // Flicker: drop-outs left in the burst; Fail: the strike state
		bool bDropped = false;
		float Level = 1.f;
		enum class EKind : uint8 { Flicker, Fail, CRT } Kind = EKind::Flicker;
	};
	TArray<FDriven> Driven;

	void Gather();
	void Apply(FDriven& D) const;
	float AdvanceFlicker(FDriven& D, float Dt) const;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Rain;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RainMID;
};
