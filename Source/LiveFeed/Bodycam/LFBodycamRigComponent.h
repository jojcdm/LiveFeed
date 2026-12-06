#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "LFBodycamRigComponent.generated.h"

class UCameraComponent;
class ULFBodycamSettings;
class UMaterialInstanceDynamic;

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

	FLFAngularSpring LookSpring;
	FLFAngularSpring RecoilSpring;
	float TurnRoll = 0.f;
	float LastAimYaw = 0.f;
	float LastAimPitch = 0.f;
	bool bHaveLastAimYaw = false;
	float StepPhase = 0.f;
	float BobWeight = 0.f;
	float SprintBlend = 0.f;
	float CurrentLean = 0.f;
	float CrouchOffsetZ = 0.f;
	float TimeAccum = 0.f;
};
