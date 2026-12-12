// LIVE FEED - what a hit leaves on the suspect: a small dark hole in the cloth, a stain that spreads for some seconds, and
// a small pool on the ground under him when he is down. Drawn by the clothes' own material (M_SuspectCloth, W0..W7 and
// D0..D7), so it is lit like the cloth, moves with it and has no edge of a decal. Cosmetic, on each machine.

#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtrTemplates.h"

class UDecalComponent;
class ULFMetaHumanPoseComponent;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;

class LIVEFEED_API FLFSuspectWounds
{
public:
	static constexpr int32 Slots = 8;

	void Start(const TArray<TObjectPtr<ULFMetaHumanPoseComponent>>& InGarments);
	/** A bullet at Point (world) into the part of the mannequin named Bone. */
	void Add(const USkeletalMeshComponent& Body, FName Bone, const FVector& Point, const FVector& Dir, bool bThrough, float SpreadCm);
	/** FallenFor: seconds on the floor (0 = standing). */
	void Tick(const USkeletalMeshComponent& Body, float Dt, float FallenFor);
	void Clear();

	int32 Num() const { return Wounds.Num(); }
	/** How far a stain has spread after Age seconds, cm. */
	static float Spread(float Age, float Most) { return 0.8f + Most * (1.f - FMath::Exp(-Age / 5.f)); }

private:
	struct FWound
	{
		TArray<FVector> Point, Axis;   // per garment, in its reference pose
		FName Bone;
		float Age = 0.f, Most = 6.f;
	};
	void Place(const FWound& W, int32 Slot, float Radius);

	TArray<TWeakObjectPtr<ULFMetaHumanPoseComponent>> Garments;
	TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Cloth;
	TArray<FWound> Wounds;
	int32 Oldest = 0;
	float Wait = 0.f;
	TWeakObjectPtr<UDecalComponent> Pool;
	float PoolAge = 0.f;
};
