// LIVE FEED - paper target on a stand for the indoor range.
//
// A generic silhouette with scoring zones (material M_RangeTarget), 58 x 88 cm, on two wooden posts. Shots that hit the
// paper leave small dark 9 mm holes that stay until the range is reset, so groups can be read. The server registers
// a hole from the shot's point damage (the normal fire path calls ApplyPointDamage) and replicates the hole list.
//
// 2026-12-09 ("make the targets better"): the paper and the cardboard it is stapled to shake when hit,
// and the stand rocks a little in its base (a hit on a post rocks it harder). Holes on the white paper carry the grey
// bullet-wipe ring; on the printed silhouette the torn fibre shows pale. Holes that land on or next to earlier ones
// tear into one larger ragged hole. The print has paper grain, uneven toner and the creases of a folded target
// (M_RangeTarget). The pieces a hit throws (confetti, cardboard flakes, wood splinters) come from LFImpactDebris.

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

	/** Holes closer than this (centre to centre) tear together: each neighbour makes a hole larger and more ragged. */
	UPROPERTY(EditAnywhere, Category="Range|Holes", meta=(Units="cm", ClampMin="0"))
	float TearRadiusCm = 1.4f;

	UPROPERTY(EditAnywhere, Category="Range|Holes", meta=(ClampMin="1", ClampMax="4"))
	float MaxTearScale = 2.4f;

	/** Grey ring a bullet wipes onto white paper (lubricant and lead on its skin). */
	UPROPERTY(EditAnywhere, Category="Range|Holes")
	FLinearColor BulletWipeColor = FLinearColor(0.30f, 0.29f, 0.28f);

	/** The paper swinging on its staples after a hit: peak angle, frequency, decay (1/s). */
	UPROPERTY(EditAnywhere, Category="Range|Hit", meta=(Units="deg"))
	float FlutterDeg = 0.6f;

	UPROPERTY(EditAnywhere, Category="Range|Hit", meta=(Units="Hz"))
	float FlutterHz = 6.5f;

	UPROPERTY(EditAnywhere, Category="Range|Hit")
	float FlutterDecay = 5.f;

	/** The whole stand rocking in its base: peak angle per paper hit (a post hit is 3x), frequency, decay. */
	UPROPERTY(EditAnywhere, Category="Range|Hit", meta=(Units="deg"))
	float RockDeg = 0.2f;

	UPROPERTY(EditAnywhere, Category="Range|Hit", meta=(Units="Hz"))
	float RockHz = 2.2f;

	UPROPERTY(EditAnywhere, Category="Range|Hit")
	float RockDecay = 2.5f;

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
	virtual void Tick(float DeltaSeconds) override;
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

	/** How hole Index draws: its size factor (1 for a clean hole, larger where it tore into its neighbours) as
	 *  (across, along) and its roll in the paper plane. Neighbours = holes within TearRadius. */
	static void HoleShape(const TArray<FVector2D>& Holes, int32 Index, float TearRadius, float MaxTear, FVector2D& OutScale,
		float& OutRollDeg);

	/** Starts the hit reaction: Flutter (the paper) and Rock (the stand), each 1 for one paper hit. */
	void Kick(float Flutter, float Rock);

	/** Current paper and stand angles (deg), for tests. */
	float GetFlutterAngle() const { return FlutterAngle; }
	float GetRockAngle() const { return RockAngle; }

	double GetLastHitTime() const { return LastHitTime; }

	UStaticMeshComponent* GetPaper() const { return Paper; }

private:
	UFUNCTION()
	void OnRep_Holes();
	void RebuildMarks();
	void ApplyMaterials();
	void BuildStaples();
	void ApplyLayout();
	void ClearDebris();

	UPROPERTY(VisibleAnywhere, Category="Range")
	TObjectPtr<USceneComponent> Root;

	/** Everything that rocks in the base (pivot at the top of the base bar). */
	UPROPERTY(VisibleAnywhere, Category="Range")
	TObjectPtr<USceneComponent> Stand;

	/** The paper, its holes and the cardboard it is stapled to (pivot at the paper's top edge): they shake as one. */
	UPROPERTY(VisibleAnywhere, Category="Range")
	TObjectPtr<USceneComponent> PaperPivot;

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

	UPROPERTY(VisibleAnywhere, Category="Range")
	TObjectPtr<UInstancedStaticMeshComponent> HoleWipes;

	UPROPERTY(VisibleAnywhere, Category="Range")
	TObjectPtr<UInstancedStaticMeshComponent> Staples;

	UPROPERTY(ReplicatedUsing=OnRep_Holes)
	TArray<FVector2D> Holes;

	double LastHitTime = -1.0;
	int32 LastHoleCount = 0;

	float FlutterAmp = 0.f, RockAmp = 0.f;
	float FlutterT = 0.f, RockT = 0.f;
	float FlutterAngle = 0.f, RockAngle = 0.f;
};
