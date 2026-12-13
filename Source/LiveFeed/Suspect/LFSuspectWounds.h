// LIVE FEED - what a hit leaves on the suspect and goes on doing: a small dark hole in the cloth (a torn star where the
// bullet came out), a stain that soaks outward and runs down for a minute, a jump of the cloth at the hit; then drips, the
// beats of a cut artery, pools under him once he is down and smears where a wound drags over the floor.
// The garments' own material draws the cloth part (M_SuspectCloth: W, O, R, F, Jolt, Dry), so it is lit like the cloth and
// moves with it; the rest is LFBlood. Cosmetic, on each machine.
//
// Round 1's wounds never showed: they were only drawn on cloth within 10 cm of the point where the bullet met the hidden
// mannequin's physics bodies, and those lie deeper than that under the hoodie's belly. Now the side of the garment that faces
// the bullet's way in (or out) takes it, whatever the depth.

#pragma once

#include "CoreMinimal.h"
#include "Suspect/LFSuspectMind.h"
#include "UObject/WeakObjectPtrTemplates.h"

class UDecalComponent;
class ULFMetaHumanPoseComponent;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;

struct FLFWoundHit
{
	FName Bone, ExitBone;
	FVector Point = FVector::ZeroVector, Exit = FVector::ZeroVector, Dir = FVector::ForwardVector;
	bool bExit = false;
	bool bArtery = false;
	ELFWoundPlace Place = ELFWoundPlace::Chest;
};

class LIVEFEED_API FLFSuspectWounds
{
public:
	static constexpr int32 Slots = 10;

	void Start(const TArray<TObjectPtr<ULFMetaHumanPoseComponent>>& InGarments);
	/** One bullet through one part of him: the way in and, if there is one, the way out. */
	void Add(const USkeletalMeshComponent& Body, const FLFWoundHit& Hit);
	/** FallenFor: seconds since he fell (0 = standing). bHeart: it still beats. */
	void Tick(const USkeletalMeshComponent& Body, float Dt, float FallenFor, bool bHeart);
	void Clear();

	int32 Num() const { return Wounds.Num(); }
	int32 NumPools() const { return Pools; }
	/** How far a stain has soaked after Age seconds, cm: most of it in the first seconds, the rest over a minute. */
	static float Spread(float Age, float Most) { return 0.8f + Most * (0.72f * (1.f - FMath::Exp(-Age / 4.f)) + 0.28f * (1.f - FMath::Exp(-Age / 45.f))); }
	/** How far it has run down, cm. */
	static float Run(float Age, float Most) { return Most * (1.f - FMath::Exp(-FMath::Max(Age - 0.6f, 0.f) / 16.f)); }
	/** Where a world point and direction lie in a garment's reference pose, by the bone they move with. */
	static bool ToReference(const USkeletalMeshComponent& Body, const ULFMetaHumanPoseComponent& Garment, FName Bone, const FVector& Point, FVector& OutPoint, FQuat& OutTurn);

private:
	struct FWound
	{
		FName Bone;
		FVector Local, LocalOut;                  // on the mannequin's bone
		TArray<FVector> P, O, R, F;               // per garment, in its reference pose
		float Age = 0.f, FellAge = -1.f;
		float Most = 6.f, RunMost = 10.f, Hole = 0.45f, Flow = 1.f;
		bool bExit = false, bArtery = false, bSkin = false;
		float NextDrip = 1.f, NextBeat = 0.12f;
		int32 Pool = -1;
		FVector PoolAt = FVector::ZeroVector, SmearAt = FVector::ZeroVector;
		bool bSmearing = false;
	};
	void Push(FWound& W);
	void Place(const FWound& W, int32 Slot);
	void Bleed(const USkeletalMeshComponent& Body, FWound& W, float Dt, float FallenFor, bool bHeart);

	TArray<TWeakObjectPtr<ULFMetaHumanPoseComponent>> Garments;
	TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Cloth;
	TArray<TWeakObjectPtr<UDecalComponent>> Skin;
	TArray<FWound> Wounds;
	TArray<FVector> JoltAt;
	float JoltAge = 10.f, JoltCm = 0.f;
	int32 Oldest = 0, Pools = 0;
	float Wait = 0.f;
	FRandomStream Rng{ 977 };
};
