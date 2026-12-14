// LIVE FEED - a test suspect for the range: a mannequin that takes hits and reacts where it was hit. No AI, it does not
// shoot back.
//
// - Health 100. Damage comes from the bullets (LFBallistics point damage), times 4 in the head and 0.6 in the arms and legs.
// - Hit reaction: the part that was hit (the head and neck, one arm, one leg, or the upper body) goes physical for a
//   moment. Physical animation motors pull it back towards the idle pose while the bullet's push swings it, then it
//   blends back to animation. The pelvis stays animated, so the body stays up. What he does about it depends on the place
//   (ELFWoundPlace, Suspect/LFSuspectMind.h): he staggers in real steps (LFSuspectGait), limps, holds the wound, sinks.
// - Blood: every wound drains it (server); he weakens, goes down on a knee and faints. What is seen of it: LFSuspectWounds
//   and LFBlood.
// - A capsule keeps the officer and his lens out of the living man. On the floor only his boots touch him.
// - Death: full ragdoll, pushed by the last bullet; he crumples once and stays down (Suspect/LFSuspectFall.h). ALFRangeManager::ResetTargets (the reset key) stands it up again.
// - Look: a MetaHuman (MH_Officer: body, clothes, face and hair) in the mannequin's pose. The mannequin keeps the
//   animation, physics bodies and hits and is hidden. Without the MetaHuman assets (they are not in git) the
//   mannequin shows.

#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Suspect/LFSuspectFall.h"
#include "Suspect/LFSuspectGait.h"
#include "Suspect/LFSuspectMind.h"
#include "Weapon/LFGunSmoke.h"
#include "Suspect/LFSuspectWounds.h"
#include "Suspect/LF12Impact.h"
#include "LFTestSuspect.generated.h"

class UCapsuleComponent;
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
	FLF12Impact Impact12;

public:
	ALFTestSuspect();

	UPROPERTY(EditAnywhere, Category="Suspect", meta=(ClampMin="1", ClampMax="1000"))
	float MaxHealth = 100.f;

	/** Which man and outfit: 0 = officer MetaHuman in a charcoal hoodie, 1 = a second man in faded olive and black,
	 *  2 = the first in grey and navy. -1 = by his place among the level's suspects, so no two are alike. */
	UPROPERTY(EditAnywhere, Category="Suspect|Look", meta=(ClampMin="-1", ClampMax="2"))
	int32 Outfit = -1;

	/** The clothes and the hands and ankles that go with them (Scripts/suspect_wardrobe.py, create_suspect_assets.py),
	 *  each shown in the mannequin's pose. Missing = the MetaHuman's own body and underwear, as before. */
	UPROPERTY(EditAnywhere, Category="Suspect|Look")
	TSoftObjectPtr<USkeletalMesh> DressedBodyMesh;

	UPROPERTY(EditAnywhere, Category="Suspect|Look")
	TSoftObjectPtr<USkeletalMesh> TopMesh;

	UPROPERTY(EditAnywhere, Category="Suspect|Look")
	TSoftObjectPtr<USkeletalMesh> LegsMesh;

	UPROPERTY(EditAnywhere, Category="Suspect|Look")
	TSoftObjectPtr<USkeletalMesh> FeetMesh;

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
	float DeathKickCmS = 140.f;   // 320 -> 140 (realism R0-04): a 9 mm does not throw a man

	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Back on its feet with full health (server). */
	void Revive();

	float GetHealth() const { return Health; }
	bool IsDead() const { return bDead; }
	bool IsReacting() const { return Reactions.Num() > 0; }
	FName GetReactionRoot() const { return Reactions.Num() > 0 ? Reactions.Last().Root : NAME_None; }
	ELFHitRegion GetLastHitRegion() const { return LastRegion; }
	USkeletalMeshComponent* GetBody() const { return Body; }
	int32 GetTickCount() const { return NumTicks; }
	const FLFSuspectFall& GetFall() const { return Fall; }
	const FLFSuspectWounds& GetWounds() const { return Wounds; }
	const FLFSuspectMind& GetMind() const { return Mind; }
	const FLFSuspectGait& GetGait() const { return Gait; }
	/** 1 = all his blood; at 0.2 he passes out. */
	float GetBlood() const { return Blood; }
	UCapsuleComponent* GetBlocker() const { return Blocker; }
	/** Where a hit on this bone is, as far as his reaction goes. */
	ELFWoundPlace PlaceOf(FName Bone, const FVector& Point) const;
	/** A shot went past or went off: From = the shooter, To = where it struck. */
	void HearShot(const FVector& From, const FVector& To);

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
	void MulticastHitReact(FName Bone, FVector_NetQuantize Point, FVector_NetQuantizeNormal Dir, uint8 InPlace);

	/** The mark a bullet leaves, alive or dead. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastWound(FName Bone, FVector_NetQuantize Point, FVector_NetQuantizeNormal Dir, uint8 InPlace, bool bArtery);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastDie(FName Bone, FVector_NetQuantize Point, FVector_NetQuantizeNormal Dir, uint8 InCause);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastRevive();

	UFUNCTION()
	void OnRep_Dead();

private:
	void StartReaction(FName Bone, const FVector& Point, const FVector& Dir);
	void EndReaction(FName Root);
	void EndReactions();
	void TickReactions(float Dt);
	/** Where his shoulders, legs and wounds are now, for the mind. */
	void FeelBody();
	/** The nearest wall or post a lame man could get to, away from the officer. */
	void FindSupport();
	void TurnAbout(float Dt);
	void GoRagdoll(FName Bone, const FVector& Point, const FVector& Dir, ELFFallCause Cause);
	void Die(FName Bone, const FVector& Point, const FVector& Dir, ELFFallCause Cause);
	void Walk(float Dt);
	void Bump(float Dt);
	void OnImpact(const FVector& Pos, const FVector& Normal, ELFImpactSurface Surface, float EnergyJ);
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
	int32 PickOutfit() const;
	ULFMetaHumanPoseComponent* Wear(FName Name, USkeletalMesh* Mesh, const TCHAR* Material);
	void AddHair(const TCHAR* Groom, const TCHAR* Binding);
	/** Hoodie, trousers, shoes. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<ULFMetaHumanPoseComponent>> Garments;
	/** The MetaHuman blueprint actor that draws the suspect (follows the hidden posed meshes). */
	TWeakObjectPtr<AActor> MetaHumanLook;

	UPROPERTY(Replicated)
	float Health = 100.f;

	UPROPERTY(ReplicatedUsing=OnRep_Dead)
	bool bDead = false;

	UPROPERTY(VisibleAnywhere, Category="Suspect")
	TObjectPtr<UCapsuleComponent> Blocker;

	UPROPERTY(Replicated)
	float Blood = 1.f;
	/** Where the server has him stand. */
	UPROPERTY(Replicated)
	FVector_NetQuantize10 Spot = FVector::ZeroVector;
	float BleedPerSecond = 0.f;
	FLFSuspectGait Gait;
	FDelegateHandle ImpactHandle;
	float FloorGap = 0.f, LastBump = -10.f, LastScare = -10.f;
	/** The last bullet's way through him, so that one bullet through two parts of the trunk leaves one wound. */
	double LastWoundTime = -10.0;
	FVector LastWoundAt = FVector::ZeroVector, LastWoundDir = FVector::ForwardVector;

	bool bRagdoll = false;
	FLFSuspectFall Fall;
	FLFSuspectMind Mind;
	FLFSuspectWounds Wounds;
	FLFSuspectSenses Senses;
	float NextLook = 0.f;
	/** What he can see of the nearest officer: where he is, whether his weapon light is in his face, whether the gun is on him. */
	void Sense();
	void StartMind();
	void PoseFace(const FReferenceSkeleton& Skeleton, TArray<FTransform>& Pose) const;
	bool bFallLogged = false;
	/** The parts that are loose after a hit, each easing back into the pose on its own: a second hit never snaps the first. */
	struct FReaction { FName Root; float Age = 0.f; };
	TArray<FReaction, TInlineAllocator<4>> Reactions;
	struct FHeldWound { FName Bone; FVector Local, LocalOut; };
	TArray<FHeldWound, TInlineAllocator<4>> HeldWounds;   // the same four as the mind's
	bool bSupport = false;
	FVector SupportPoint = FVector::ZeroVector, SupportNormal = FVector::ZeroVector;
	int32 NumTicks = 0;
	ELFHitRegion LastRegion = ELFHitRegion::None;
	FTransform HomeTransform;
};
