// LIVE FEED - things that break as they do in life when a bullet goes through them (Jack, 2026-12-12: "when i shoot different
// materials i want them to break how they should break in real life").
//
// - Window panes and mirrors are annealed glass. The first round leaves a hole with long radial cracks and broken rings; the
//   pane stays up. The next ones drop the loose pieces out; jagged ones stay stuck in the frame.
// - Lamps, tubes, TV tubes and lit signs: the glass bursts and the light goes out for good.
// The holes, chips and dust are ULFImpactDebrisSubsystem and ULFBallisticsSubsystem; car windows are tempered glass, which
// ALFBodycamCharacter::ShatterTemperedPane drops as crumbs.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "LFBreakables.generated.h"

class UDynamicMeshComponent;
class ULightComponent;
class UMaterialInterface;

/** The crack pattern of one pane, in cm on the pane (no engine objects: tested without a world). */
struct LIVEFEED_API FLFPaneCracks
{
	struct FShard
	{
		TArray<FVector2D> Poly;       // counter-clockwise
		FVector2D Centre = FVector2D::ZeroVector;
		bool bAtFrame = false;        // touches the pane's edge: the frame may hold it
		bool bGone = false;
	};
	FVector2D Half = FVector2D(50.0, 50.0);
	TArray<FShard> Shards;
	TArray<FVector2D> Hits;

	/** Breaks the pane round its first hit: small pieces at the hole, long ones further out. */
	void Build(const FVector2D& InHalf, const FVector2D& Hit, FRandomStream& R);
	/** One more hit: marks the pieces that drop and returns their indices. */
	TArray<int32> Drop(const FVector2D& Hit, FRandomStream& R);
	/** The piece under a point, INDEX_NONE where the pane is already open. */
	int32 Find(const FVector2D& P) const;
};

/** A cracked pane: the pieces still standing (one mesh) and the ones falling. */
UCLASS(NotPlaceable, Transient)
class LIVEFEED_API ALFBrokenPane : public AActor
{
	GENERATED_BODY()

public:
	ALFBrokenPane();
	virtual void Tick(float DeltaSeconds) override;

	/** Frame: X = the pane's outward normal, Y and Z its sides. Glass: the pane's own material. Backing is seen through the gaps. */
	void Init(const FTransform& Frame, const FVector2D& Half, float ThickCm, UMaterialInterface* Glass, const FLinearColor& Backing, float BackCm);
	/** A hit. False: it went through a gap, nothing was touched. */
	bool Hit(const FVector& World, const FVector& Dir);

	TWeakObjectPtr<UPrimitiveComponent> Pane;

private:
	void Rebuild();
	void AppendShard(const FLFPaneCracks::FShard& S, const FTransform& X, struct FLFPaneMesh& Out) const;

	UPROPERTY(Transient)
	TObjectPtr<UDynamicMeshComponent> Standing;
	UPROPERTY(Transient)
	TObjectPtr<UDynamicMeshComponent> FallingMesh;

	struct FFalling { int32 Shard = 0; FVector Pos, Vel, Spin; FQuat Rot = FQuat::Identity; float Wait = 0.f; };
	TArray<FFalling> Falling;
	FLFPaneCracks Cracks;
	TArray<FQuat> Tilt;
	float Thick = 0.4f, Back = 3.f, FloorZ = 0.f;
	FRandomStream R;
};

UCLASS()
class LIVEFEED_API ULFBreakablesSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** A bullet entered here. False: the hit met nothing that is still there (a gap in a broken pane), so no marks or chips. */
	bool Hit(const FHitResult& Probe, const FVector& Dir);
	/** The last entry was into a pane this keeps the pieces of (they show the hole: no painted marks on it). */
	bool bLastWasPane = false;
	/** ... and it went through a gap, so its way out touches nothing either. */
	bool bLastWasGap = false;

private:
	void KillLights(const FHitResult& Probe, const FString& What);

	UPROPERTY(Transient)
	TArray<TObjectPtr<ALFBrokenPane>> Panes;
	/** Shot out. Light managers switch theirs back on (flicker, room switch), so they are put out again every frame. */
	TArray<TWeakObjectPtr<ULightComponent>> Dead;
};
