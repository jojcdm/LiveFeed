// LIVE FEED - bodycam tuning asset. Every slider for the camera look and feel lives here.
// Edit DA_Bodycam in the editor while playing (PIE) and changes apply on the next frame.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "LFBodycamSettings.generated.h"

class UMaterialInterface;
class USkeletalMesh;
class UAnimInstance;

UCLASS(BlueprintType)
class LIVEFEED_API ULFBodycamSettings : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// ---------- Mount ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount", meta=(ClampMin="60", ClampMax="140", UIMin="80", UIMax="125"))
	float FieldOfView = 124.f;

	/** Camera position relative to the capsule centre (X forward, Y right, Z up), in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount")
	FVector MountOffset = FVector(22.f, 4.f, 40.f);

	/** How much of the aim pitch the chest follows (1 = camera points exactly where you aim). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount", meta=(ClampMin="0.5", ClampMax="1.0"))
	float PitchFollow = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount", meta=(UIMin="-10", UIMax="10"))
	float MountPitchBias = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="1 Mount", meta=(ClampMin="0.05", ClampMax="5"))
	float LookSensitivity = 0.6f;

	// ---------- Sway (spring driven) ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Sway", meta=(ClampMin="5", ClampMax="600"))
	float LookLagStiffness = 140.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Sway", meta=(ClampMin="0", ClampMax="80"))
	float LookLagDamping = 17.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Sway", meta=(ClampMin="0", ClampMax="1"))
	float LookLagAmount = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Sway", meta=(ClampMin="0", ClampMax="20"))
	float LookLagMaxDegrees = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Sway", meta=(ClampMin="0", ClampMax="0.1"))
	float RollFromTurnRate = 0.012f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Sway", meta=(ClampMin="0", ClampMax="2"))
	float IdleBreathDegrees = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="2 Sway", meta=(ClampMin="0.01", ClampMax="2"))
	float IdleBreathSpeed = 0.28f;

	// ---------- Footstep bob ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Bob", meta=(ClampMin="0.5", ClampMax="4"))
	float StepRate = 1.9f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Bob", meta=(ClampMin="0", ClampMax="8"))
	float BobVerticalCm = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Bob", meta=(ClampMin="0", ClampMax="8"))
	float BobLateralCm = 1.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Bob", meta=(ClampMin="0", ClampMax="6"))
	float BobRollDegrees = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Bob", meta=(ClampMin="0", ClampMax="6"))
	float BobPitchDegrees = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Bob", meta=(ClampMin="1", ClampMax="4"))
	float SprintBobScale = 1.9f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Bob", meta=(ClampMin="1", ClampMax="5"))
	float SprintStepRate = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Bob", meta=(ClampMin="0", ClampMax="20"))
	float SprintRollDegrees = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Bob", meta=(ClampMin="0", ClampMax="12"))
	float SprintPitchDegrees = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3 Bob", meta=(ClampMin="0", ClampMax="5"))
	float LandingKick = 0.9f;

	// ---------- Movement ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Movement", meta=(ClampMin="50", ClampMax="800"))
	float WalkSpeed = 260.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Movement", meta=(ClampMin="50", ClampMax="1200"))
	float SprintSpeed = 520.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Movement", meta=(ClampMin="30", ClampMax="600"))
	float CrouchSpeed = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Movement", meta=(ClampMin="0", ClampMax="80"))
	float LeanDistanceCm = 32.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Movement", meta=(ClampMin="0", ClampMax="40"))
	float LeanRollDegrees = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Movement", meta=(ClampMin="1", ClampMax="30"))
	float LeanSpeed = 7.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="4 Movement", meta=(ClampMin="1", ClampMax="30"))
	float CrouchBlendSpeed = 9.f;

	// ---------- Lens (post-process material) ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="1"))
	float BarrelK1 = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="-0.5", ClampMax="0.5"))
	float BarrelK2 = 0.06f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="3"))
	float ChromaticAberration = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="1.5"))
	float Vignette = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="1"))
	float EdgeSoftness = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="2"))
	float LensFlare = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="5 Lens", meta=(ClampMin="0", ClampMax="4"))
	float Bloom = 1.1f;

	// ---------- Exposure ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="0.1", ClampMax="20"))
	float AdaptDarkSpeed = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="0.1", ClampMax="20"))
	float AdaptBrightSpeed = 1.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="-4", ClampMax="4"))
	float ExposureBias = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="-6", ClampMax="10"))
	float MinEV100 = -2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="6 Exposure", meta=(ClampMin="0", ClampMax="20"))
	float MaxEV100 = 8.5f;

	// ---------- Sensor ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="2"))
	float SensorNoise = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="2"))
	float Sharpen = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="1"))
	float Compression = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="1"))
	float HighlightClip = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="2"))
	float Saturation = 0.88f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0.5", ClampMax="2"))
	float Contrast = 1.06f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="2000", ClampMax="12000"))
	float WhiteBalance = 6100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="1"))
	float MotionBlur = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="7 Sensor", meta=(ClampMin="0", ClampMax="10"))
	float MotionBlurMax = 6.f;

	// ---------- Weapon feel ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0", ClampMax="10"))
	float RecoilKickDegrees = 2.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="0", ClampMax="5"))
	float RecoilRandomYaw = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon", meta=(ClampMin="1", ClampMax="30"))
	float FireRate = 11.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="8 Weapon")
	FTransform RifleOffset = FTransform(FRotator(0.f, -90.f, 0.f), FVector(28.f, 9.f, -14.f));

	// ---------- Assets (filled in by Scripts/create_bodycam_assets.py) ----------
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="9 Assets")
	TSoftObjectPtr<UMaterialInterface> LensMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="9 Assets")
	TSoftObjectPtr<USkeletalMesh> BodyMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="9 Assets")
	TSoftClassPtr<UAnimInstance> BodyAnimClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="9 Assets")
	TSoftObjectPtr<USkeletalMesh> RifleMesh;
};
