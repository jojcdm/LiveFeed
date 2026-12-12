// LIVE FEED - the Bluebird Motor Inn's weather and failing lights (Lvl_Motel_Slice, Scripts/create_motel_map.py).
//
// Drives the actors the level tags:
//   Flicker  a light (and its tube's glow) that drops out in short bursts every few seconds, like a tired ballast.
//   Fail     a tube that won't strike: blinks on and off, holds for a moment, dies again (the room's bathroom).
//   Dead     off for good.
//   CRT      a television's glow, jittering with the static.
//   PushDoor a room door the player pushes open by walking into it (the door slab; its knob and plate carry
//            PushDoorPart). It swings inward about its hinge, which the slab's centre is DoorHalfWidthCm from.
// Glowing meshes are tagged like their lights; their M_MotelGlow "Emissive" follows the light's level.
//   Traffic  a vehicle on the road past the lot: drives TrafficRunCm along its own X, then stays away for a while.
//            Everything attached to it (wheels, lamps, headlight beam) goes with it.
// Glowing tubes (M_MotelTube) also get "Level": 0-1, how well the arc is struck, for the glow along the tube.
// Rain (2026-12-11): two shells of camera-facing streaks (M_MotelRain), a dense near one and a wide far one, and
// splashes on the ground (M_MotelSplash). All of it moves in the vertex shader. The drops are lit in the material by up
// to eight lights tagged RainLight and by the weapon light, strongest when the light is behind them, as in footage.
// Both hide under the roofs and cars (actors tagged RainShelter, up to eight).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFMotelAmbience.generated.h"

class ULightComponent;
class UMaterialInstanceDynamic;
class UInstancedStaticMeshComponent;
class USpotLightComponent;

UCLASS()
class LIVEFEED_API ALFMotelAmbience : public AActor
{
	GENERATED_BODY()

public:
	ALFMotelAmbience();

	UPROPERTY(EditAnywhere, Category="Motel|Rain")
	bool bRain = true;

	/** Streaks in the near and the far box round the camera. */
	UPROPERTY(EditAnywhere, Category="Motel|Rain", meta=(ClampMin="0", ClampMax="20000"))
	int32 RainStreaksNear = 2200;

	UPROPERTY(EditAnywhere, Category="Motel|Rain", meta=(ClampMin="0", ClampMax="20000"))
	int32 RainStreaks = 6500;

	/** The two boxes' sizes (X, Y, height), cm. */
	UPROPERTY(EditAnywhere, Category="Motel|Rain")
	FVector RainBoxNear = FVector(900.f, 900.f, 700.f);

	UPROPERTY(EditAnywhere, Category="Motel|Rain")
	FVector RainBox = FVector(3600.f, 3600.f, 1500.f);

	/** One streak: width and length, cm (a 2 mm drop at ~8 m/s over a 1/40 s night exposure is ~20 cm). */
	UPROPERTY(EditAnywhere, Category="Motel|Rain")
	FVector2D RainStreakSize = FVector2D(0.22f, 20.f);

	/** Splashes alive round the camera, and the square they are spread over, cm. */
	UPROPERTY(EditAnywhere, Category="Motel|Rain", meta=(ClampMin="0", ClampMax="5000"))
	int32 Splashes = 1100;

	UPROPERTY(EditAnywhere, Category="Motel|Rain")
	float SplashAreaCm = 1400.f;

	/** Seconds between drop-out bursts of a flickering light (random in this range). */
	UPROPERTY(EditAnywhere, Category="Motel|Lights")
	FVector2D FlickerQuietSeconds = FVector2D(2.f, 9.f);

	/** Push doors: how close (cm, from the player to the hinge line's middle) and how far the door swings, degrees
	 *  (negative = inward for the level's doors), and how long the swing takes. */
	UPROPERTY(EditAnywhere, Category="Motel|Doors")
	float DoorPushDistanceCm = 150.f;

	UPROPERTY(EditAnywhere, Category="Motel|Doors")
	float DoorOpenDegrees = -80.f;

	UPROPERTY(EditAnywhere, Category="Motel|Doors")
	float DoorSwingSeconds = 0.5f;

	UPROPERTY(EditAnywhere, Category="Motel|Doors")
	float DoorHalfWidthCm = 49.f;

	/** Traffic: how far a vehicle drives, its speed range (cm/s) and the seconds between passes. */
	UPROPERTY(EditAnywhere, Category="Motel|Traffic")
	float TrafficRunCm = 36000.f;

	UPROPERTY(EditAnywhere, Category="Motel|Traffic")
	FVector2D TrafficSpeed = FVector2D(1150.f, 1700.f);

	UPROPERTY(EditAnywhere, Category="Motel|Traffic")
	FVector2D TrafficGapSeconds = FVector2D(4.f, 22.f);

	/** A point rotated about a hinge by Degrees of yaw: exposed for tests. */
	static FVector RotateAboutHinge(const FVector& Point, const FVector& Hinge, float Degrees);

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
		float Target = 1.f;  // where the arc is heading; Level follows it over a frame or two
		float Level = 1.f;
		enum class EKind : uint8 { Flicker, Fail, CRT } Kind = EKind::Flicker;
	};
	TArray<FDriven> Driven;

	struct FDoor
	{
		TArray<TWeakObjectPtr<AActor>> Parts;   // the slab first
		TArray<FTransform> Closed;
		FVector Hinge = FVector::ZeroVector;
		FVector Middle = FVector::ZeroVector;    // the closed slab's centre
		float Angle = 0.f;                       // 0..1 of DoorOpenDegrees
		bool bOpening = false;
	};
	TArray<FDoor> Doors;
	void GatherDoors();
	void TickDoors(float Dt);
	static void SetDoorBlocksPawn(FDoor& D, bool bBlock);

	void Gather();
	void Apply(FDriven& D) const;
	float AdvanceFlicker(FDriven& D, float Dt) const;

	struct FTraffic
	{
		TWeakObjectPtr<AActor> Car;
		FTransform Start;
		float Along = 0.f;
		float Speed = 0.f;
		float Wait = 0.f;
		FRandomStream Random;
	};
	TArray<FTraffic> Traffic;
	void GatherTraffic();
	void TickTraffic(float Dt);

	void BuildRain();
	void TickRain();
	UInstancedStaticMeshComponent* AddRainLayer(const TCHAR* Name, UMaterialInterface* Mat, int32 Count, const FVector& Box, float BoundsScale);

	/** The rain's instance layers (near streaks, far streaks, splashes), their boxes and materials. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> RainLayers;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> RainMIDs;

	TArray<FVector> RainBoxes;

	struct FRainLight
	{
		TWeakObjectPtr<ULightComponent> Light;
		float CandelaPerUnit = 0.f;
		float Sent = -1.f;
	};
	TArray<FRainLight> RainLights;
	TWeakObjectPtr<USpotLightComponent> WeaponLight;
};
