// LIVE FEED - a test suspect for the range: a mannequin that takes hits and reacts where it was hit. No AI, it does not
// shoot back.
//
// - Health 100. Damage comes from the bullets (LFBallistics point damage), times 4 in the head and 0.6 in the arms and legs.
// - Hit reaction: the part that was hit (the head and neck, one arm, one leg, or the upper body) goes physical for a
//   moment. Physical animation motors pull it back towards the idle pose while the bullet's push swings it, then it
//   blends back to animation. The pelvis stays animated, so the body stays up.
// - Death: full ragdoll, pushed by the last bullet. ALFRangeManager::ResetTargets (the reset key) stands it up again.
// - Look: a MetaHuman (MH_Officer: body, clothes, face and hair) in the mannequin's pose. The mannequin keeps the
//   animation, physics bodies and hits and is hidden. Without the MetaHuman assets (they are not in git) the
//   mannequin shows.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "LFTestSuspect.generated.h"

class UPhysicalAnimationComponent;
class USkeletalMeshComponent;
class UAnimationAsset;
class ULFMetaHumanPoseComponent;

UENUM(BlueprintType)
enum class ELFHitRegion : uint8
{
	None,
	Head,
	Torso,
	Arm,
	Leg
};

UCLASS()
class LIVEFEED_API ALFTestSuspect : public APawn
{
	GENERATED_BODY()

public:
	ALFTestSuspect();

	UPROPERTY(EditAnywhere, Category="Suspect", meta=(ClampMin="1", ClampMax="1000"))
	float MaxHealth = 100.f;

	/** The MetaHuman shown in the mannequin's pose. Empty or missing = show the mannequin. */
	UPROPERTY(EditAnywhere, Category="Suspect|Look")
	TSoftObjectPtr<USkeletalMesh> MetaHumanBodyMesh;

	UPROPERTY(EditAnywhere, Category="Suspect|Look")
	TSoftObjectPtr<USkeletalMesh> MetaHumanOutfitMesh;

	UPROPERTY(EditAnywhere, Category="Suspect|Look")
	TSoftObjectPtr<USkeletalMesh> MetaHumanFaceMesh;

	/** The MetaHuman's own blueprint, which draws the suspect: its body, clothes and face follow the posed meshes, and
	 *  its hair is set up as the blueprint has it. Empty = draw the posed body and clothes (no hair). */
	UPROPERTY(EditAnywhere, Category="Suspect|Look")
	TSoftClassPtr<AActor> MetaHumanBlueprint;

	/** The MetaHuman body when it is in use (null otherwise). */
	ULFMetaHumanPoseComponent* GetMetaHumanBody() const { return bMetaHuman ? MetaHumanBody.Get() : nullptr; }
	ULFMetaHumanPoseComponent* GetMetaHumanFace() const { return bMetaHuman ? MetaHumanFace.Get() : nullptr; }

	UPROPERTY(EditAnywhere, Category="Suspect", meta=(ClampMin="0", ClampMax="10"))
	float HeadDamageMultiplier = 4.f;

	UPROPERTY(EditAnywhere, Category="Suspect", meta=(ClampMin="0", ClampMax="10"))
	float LimbDamageMultiplier = 0.6f;

	/** How hard a hit swings the part that was hit, as a velocity change (cm/s) of the body the bullet struck. A real
	 *  bullet's momentum barely moves a person (~3 N*s); this is the visible flinch. Arms and the head take more. */
	UPROPERTY(EditAnywhere, Category="Suspect|Hit reaction", meta=(ClampMin="0", ClampMax="2000"))
	float HitKickCmS = 220.f;

	/** Seconds fully physical, then seconds blending back to animation. */
	UPROPERTY(EditAnywhere, Category="Suspect|Hit reaction", meta=(ClampMin="0", ClampMax="2"))
	float ReactHoldSeconds = 0.08f;

	UPROPERTY(EditAnywhere, Category="Suspect|Hit reaction", meta=(ClampMin="0.05", ClampMax="3"))
	float ReactBlendSeconds = 0.55f;

	/** Physical animation motors that pull the hit part back towards the pose. */
	UPROPERTY(EditAnywhere, Category="Suspect|Hit reaction", meta=(ClampMin="0", ClampMax="10000"))
	float MotorOrientationStrength = 900.f;

	UPROPERTY(EditAnywhere, Category="Suspect|Hit reaction", meta=(ClampMin="0", ClampMax="1000"))
	float MotorAngularVelocityStrength = 60.f;

	/** The killing shot's push on the ragdoll (velocity change of the body hit, cm/s). */
	UPROPERTY(EditAnywhere, Category="Suspect|Death", meta=(ClampMin="0", ClampMax="3000"))
	float DeathKickCmS = 320.f;

	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Back on its feet with full health (server). */
	void Revive();

	float GetHealth() const { return Health; }
	bool IsDead() const { return bDead; }
	bool IsReacting() const { return ReactRoot != NAME_None; }
	FName GetReactionRoot() const { return ReactRoot; }
	ELFHitRegion GetLastHitRegion() const { return LastRegion; }
	USkeletalMeshComponent* GetBody() const { return Body; }
	int32 GetTickCount() const { return NumTicks; }

	/** Which part a bone belongs to, and the bone the reaction goes physical from. */
	ELFHitRegion RegionOf(FName Bone, FName& OutRoot) const;

private:
	/** The first of these bones that has a physics body (the physics asset does not give every bone one). */
	FName FirstBody(std::initializer_list<const TCHAR*> Bones) const;

public:

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastHitReact(FName Bone, FVector_NetQuantize Point, FVector_NetQuantizeNormal Dir);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastDie(FName Bone, FVector_NetQuantize Point, FVector_NetQuantizeNormal Dir);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastRevive();

	UFUNCTION()
	void OnRep_Dead();

private:
	void StartReaction(FName Bone, const FVector& Point, const FVector& Dir);
	void EndReaction();
	void GoRagdoll(FName Bone, const FVector& Point, const FVector& Dir);
	void StandUp();
	void Kick(FName Bone, const FVector& Point, const FVector& Dir, float SpeedCmS);

	UPROPERTY(VisibleAnywhere, Category="Suspect")
	TObjectPtr<USkeletalMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category="Suspect")
	TObjectPtr<UPhysicalAnimationComponent> PhysicalAnimation;

	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> IdleAnim;

	UPROPERTY(VisibleAnywhere, Category="Suspect")
	TObjectPtr<ULFMetaHumanPoseComponent> MetaHumanBody;

	UPROPERTY(VisibleAnywhere, Category="Suspect")
	TObjectPtr<ULFMetaHumanPoseComponent> MetaHumanFace;

	bool bMetaHuman = false;
	void SetupMetaHuman();
	/** The MetaHuman blueprint actor that draws the suspect (follows the hidden posed meshes). */
	TWeakObjectPtr<AActor> MetaHumanLook;

	UPROPERTY(Replicated)
	float Health = 100.f;

	UPROPERTY(ReplicatedUsing=OnRep_Dead)
	bool bDead = false;

	bool bRagdoll = false;
	FName ReactRoot = NAME_None;
	float ReactAge = 0.f;
	int32 NumTicks = 0;
	ELFHitRegion LastRegion = ELFHitRegion::None;
	FTransform HomeTransform;
};
