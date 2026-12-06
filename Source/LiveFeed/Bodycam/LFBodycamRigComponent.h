#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "LFBodycamRigComponent.generated.h"

class UCameraComponent;
class ULFBodycamSettings;
class UMaterialInstanceDynamic;

/** Fired on each footfall: FootSide (-1 left, +1 right) and Intensity (0..~2.6). For footstep audio later. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FLFOnFootstep, float /*FootSide*/, float /*Intensity*/);

USTRUCT()
struct FLFAngularSpring
{
	GENERATED_BODY()

	FVector2D Offset = FVector2D::ZeroVector;
	FVector2D Velocity = FVector2D::ZeroVector;

	void Step(float DeltaTime, float Stiffness, float Damping, float MaxOffset);
};

UCLASS(ClassGroup=(LiveFeed), meta=(BlueprintSpawnableComponent))
class LIVEFEED_API ULFBodycamRigComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	ULFBodycamRigComponent();

	virtual void OnRegister() override;
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UCameraComponent* GetCamera() const { return Camera; }
	void SetCamera(UCameraComponent* InCamera);

	void SetSettings(ULFBodycamSettings* InSettings);
	const ULFBodycamSettings* GetSettings() const;

	void AddLookDelta(float YawDegrees, float PitchDegrees);
	void AddRecoil();
	void AddLandingImpact(float FallSpeed);
	void AddCrouchOffset(float HeightDelta);

	FVector GetAimLocation() const;
	FVector GetAimDirection() const;

	FLFOnFootstep OnFootstep;

protected:
	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(Transient)
	TObjectPtr<ULFBodycamSettings> Settings;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LensMID;

private:
	void ApplyPostProcess();
	void UpdateRig(float DeltaTime);
	void FireFootstep(float Speed2D, float SpeedRatio, bool bCrouched);

	FLFAngularSpring LookSpring;
	FLFAngularSpring RecoilSpring;
	float TurnRoll = 0.f;
	float LastAimYaw = 0.f;
	float LastAimPitch = 0.f;
	bool bHaveLastAimYaw = false;
	float SprintBlend = 0.f;

	// Footsteps
	FLFAngularSpring StepPosSpring;   // X = vertical cm, Y = lateral cm
	FLFAngularSpring StepRotSpring;   // X = pitch deg, Y = roll deg
	FVector2D WeaponStepPos = FVector2D::ZeroVector;   // lagged copy for the rifle
	FVector2D WeaponStepRot = FVector2D::ZeroVector;
	float DistAccum = 0.f;
	float NextStepDist = 72.f;
	float FootSide = 1.f;

	// Body inertia
	FVector LastVelocity = FVector::ZeroVector;
	FVector SmoothedAccel = FVector::ZeroVector;
	float InertiaPitch = 0.f;
	float InertiaRoll = 0.f;
	float CurrentLean = 0.f;
	float CrouchOffsetZ = 0.f;
	float TimeAccum = 0.f;
};
