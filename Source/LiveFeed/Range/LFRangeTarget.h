// LIVE FEED - paper target on a stand for the indoor range.
//
// A generic silhouette with scoring zones (material M_RangeTarget), 58 x 88 cm, on two wooden posts. Shots that hit the
// paper leave small dark 9 mm holes that stay until the range is reset, so groups can be read. The server registers
// a hole from the shot's point damage (the normal fire path calls ApplyPointDamage) and replicates the hole list.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFRangeTarget.generated.h"

class UStaticMeshComponent;
class UInstancedStaticMeshComponent;

UCLASS()
class LIVEFEED_API ALFRangeTarget : public AActor
{
	GENERATED_BODY()

public:
	ALFRangeTarget();

	/** Paper size in cm (width, height). The target material is drawn for 58 x 88. */
	static constexpr float PaperWidthCm = 58.f;
	static constexpr float PaperHeightCm = 88.f;
	/** Height of the paper centre above the actor origin (the floor). */
	static constexpr float PaperCentreHeightCm = 140.f;

	/** Distance from the firing line, for the debug readout only. */
	UPROPERTY(EditAnywhere, Category="Range")
	float DistanceM = 7.f;

	/** Visible hole diameter. A 9 mm bullet punches about 9 mm in paper. */
	UPROPERTY(EditAnywhere, Category="Range", meta=(ClampMin="0.2", ClampMax="3"))
	float HoleDiameterCm = 0.9f;

	/** The torn ring of grey paper fibre around each hole (pale on the dark silhouette). It makes a hole readable from
	 *  the firing line at 7-15 m, as on real targets. Visual only: scoring uses the hole's centre. */
	UPROPERTY(EditAnywhere, Category="Range", meta=(ClampMin="0.2", ClampMax="5"))
	float HoleRingDiameterCm = 1.6f;

	UPROPERTY(EditAnywhere, Category="Range", meta=(ClampMin="10", ClampMax="2000"))
	int32 MaxHoles = 500;

	UPROPERTY(EditAnywhere, Category="Range|Look")
	TSoftObjectPtr<class UMaterialInterface> PaperMaterial;

	UPROPERTY(EditAnywhere, Category="Range|Look")
	TSoftObjectPtr<class UMaterialInterface> HoleMaterial;

	UPROPERTY(EditAnywhere, Category="Range|Look")
	TSoftObjectPtr<class UMaterialInterface> HoleRingMaterial;

	UPROPERTY(EditAnywhere, Category="Range|Look")
	TSoftObjectPtr<class UMaterialInterface> WoodMaterial;

	UPROPERTY(EditAnywhere, Category="Range|Look")
	TSoftObjectPtr<class UMaterialInterface> CardboardMaterial;

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PostInitializeComponents() override;
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Registers a bullet hole at a world point. False (and no hole) when the point is off the paper. Server only. */
	bool AddHitWorld(const FVector& WorldPoint);

	/** Removes every hole. Server only (clients follow through replication). */
	void ClearHoles();

	/** Holes in cm from the paper centre: X to the shooter's right, Y up. */
	const TArray<FVector2D>& GetHoles() const { return Holes; }

	/** Paper point (cm from centre) for a world point, and whether it lies on the paper. */
	bool WorldToPaper(const FVector& WorldPoint, FVector2D& OutPaper) const;
	FVector PaperToWorld(const FVector2D& Paper) const;

	/** Largest centre-to-centre distance between any two holes (extreme spread), cm. 0 with fewer than 2 holes. */
	static float ExtremeSpread(const TArray<FVector2D>& Points);

	/** Zone score of a paper point: 5 (inner A / head box), 4, 3, 2 on the body, 0 off the silhouette. */
	static int32 ScoreAt(const FVector2D& Paper);

	double GetLastHitTime() const { return LastHitTime; }

	UStaticMeshComponent* GetPaper() const { return Paper; }

private:
	UFUNCTION()
	void OnRep_Holes();
	void RebuildMarks();
	void ApplyMaterials();

	UPROPERTY(VisibleAnywhere, Category="Range")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category="Range")
	TObjectPtr<UStaticMeshComponent> Paper;

	UPROPERTY(VisibleAnywhere, Category="Range")
	TObjectPtr<UStaticMeshComponent> Backer;

	UPROPERTY(VisibleAnywhere, Category="Range")
	TObjectPtr<UStaticMeshComponent> PostL;

	UPROPERTY(VisibleAnywhere, Category="Range")
	TObjectPtr<UStaticMeshComponent> PostR;

	UPROPERTY(VisibleAnywhere, Category="Range")
	TObjectPtr<UStaticMeshComponent> Base;

	UPROPERTY(VisibleAnywhere, Category="Range")
	TObjectPtr<UInstancedStaticMeshComponent> HoleMarks;

	UPROPERTY(VisibleAnywhere, Category="Range")
	TObjectPtr<UInstancedStaticMeshComponent> HoleRings;

	UPROPERTY(ReplicatedUsing=OnRep_Holes)
	TArray<FVector2D> Holes;

	double LastHitTime = -1.0;
};
