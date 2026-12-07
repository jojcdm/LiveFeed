#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "LFBodycamCharacter.generated.h"

class ULFBodycamRigComponent;
class ULFBodycamSettings;
class UCameraComponent;
class USkeletalMeshComponent;
class USpotLightComponent;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

UCLASS()
class LIVEFEED_API ALFBodycamCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ALFBodycamCharacter(const FObjectInitializer& Initializer);

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	bool HasAnimatedGrip() const { return bAnimatedGrip; }
	bool IsSprinting() const { return bIsSprinting; }
	float GetLeanAxis() const { return LeanAxis; }
	USceneComponent* GetWeaponMount() const { return WeaponMount; }
	const ULFBodycamSettings* GetBodycamSettings() const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Bodycam")
	TSoftObjectPtr<ULFBodycamSettings> SettingsAsset;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Bodycam")
	TObjectPtr<ULFBodycamRigComponent> BodycamRig;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Bodycam")
	TObjectPtr<UCameraComponent> BodycamCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Weapon")
	TObjectPtr<USceneComponent> WeaponMount;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Weapon")
	TObjectPtr<USkeletalMeshComponent> RifleMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Weapon")
	TObjectPtr<USpotLightComponent> Flashlight;

	/** Wide dim spill around the flashlight hotspot. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Weapon")
	TObjectPtr<USpotLightComponent> FlashlightSpill;

	UPROPERTY(ReplicatedUsing=OnRep_FlashlightOn, BlueprintReadOnly, Category="Weapon")
	bool bFlashlightOn = true;

	UFUNCTION()
	void OnRep_FlashlightOn();

	UFUNCTION(Server, Reliable)
	void ServerSetFlashlight(bool bOn);

	UPROPERTY(Transient)
	TObjectPtr<ULFBodycamSettings> LoadedSettings;

	UPROPERTY(ReplicatedUsing=OnRep_IsSprinting, BlueprintReadOnly, Category="Movement")
	bool bIsSprinting = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category="Movement")
	float LeanAxis = 0.f;

	UFUNCTION()
	void OnRep_IsSprinting();

	UFUNCTION(Server, Reliable)
	void ServerSetSprinting(bool bNewSprinting);

	UFUNCTION(Server, Unreliable)
	void ServerSetLean(float NewLean);

	UFUNCTION(Server, Reliable)
	void ServerFire(FVector_NetQuantize Origin, FVector_NetQuantizeNormal Direction);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastFireFX(FVector_NetQuantize Impact);

private:
	bool bAnimatedGrip = false;
	void BuildInput();
	void UpdateMovementSpeed();
	void SetSprinting(bool bNew);
	void SetLean(float NewLean);
	void FireOnce();
	void ApplyFlashlightSettings();
	void SetFlashlightVisible(bool bOn);

	void Input_Move(const FInputActionValue& Value);
	void Input_Look(const FInputActionValue& Value);
	void Input_JumpStart();
	void Input_JumpStop();
	void Input_SprintStart();
	void Input_SprintStop();
	void Input_Crouch();
	void Input_LeanLeft(const FInputActionValue& Value);
	void Input_LeanRight(const FInputActionValue& Value);
	void Input_FireStart();
	void Input_FireStop();
	void Input_Flashlight();

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> MappingContext;
	UPROPERTY(Transient) TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> JumpAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SprintAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> CrouchAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LeanLeftAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LeanRightAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> FireAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> FlashlightAction;

	FVector2D LastMoveInput = FVector2D::ZeroVector;   // raw key/stick input
	FVector2D SmoothedMove = FVector2D::ZeroVector;    // ramped input actually applied
	bool bWantsSprint = false;
	float LeanLeftHeld = 0.f;
	float LeanRightHeld = 0.f;
	bool bFireHeld = false;
	float NextFireTime = 0.f;
};
