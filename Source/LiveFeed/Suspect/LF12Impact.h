#pragma once

#include "CoreMinimal.h"
#include "LF12Timing.h"

class UInstancedStaticMeshComponent;
class UDecalComponent;
class UAudioComponent;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;
struct FLFSuspectPose;

// Owned by one test character. All render components have the actor as outer.
struct FLF12Impact
{
    void Prepare(USkeletalMeshComponent& Body);
    void Burst(USkeletalMeshComponent& Body, FName Joint, FVector Point, FVector Axis, bool Down);
    void Update(USkeletalMeshComponent& Body, float Seconds, bool Down);
    void Reset();
    float Stain(float Base) const;
    void Animate(FLFSuspectPose& Pose) const;
    float Lid(float Base) const { return FMath::Max(Base, LF12::CloseEyes(Age)); }
private:
    struct FDrop
    {
        FVector P, V;
        float Size, Life;
        bool Mark;
        FTransform Last = FTransform::Identity;
        bool Drawn = false;
    };
    TArray<TWeakObjectPtr<UAudioComponent>> Foley;
    TArray<FDrop> Flying;
    TArray<FTransform> Current, Previous, Remains;
    TArray<TWeakObjectPtr<UDecalComponent>> Marks;
    TWeakObjectPtr<UInstancedStaticMeshComponent> Batch;
    TWeakObjectPtr<UDecalComponent> Reservoir;
    TWeakObjectPtr<UMaterialInstanceDynamic> Fluid;
    FName LastJoint = NAME_None;
    int32 Sequence = 0, StillSamples = 0;
    float Age = 5.f, Side = 0.f, Strength = 0.f, DownAge = 0.f, PoolClock = 0.f, Retry = 0.f;
    FVector Anchor = FVector::ZeroVector;
    bool Tracking = false, Enabled = false;
    void Render();
};
