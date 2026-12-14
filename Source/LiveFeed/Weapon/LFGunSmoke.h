// LIVE FEED - gun smoke: muzzle jet, buoyant cloud, ejection-port puff, hot-barrel wisp and indoor haze.
//
// Physics-based estimates (no measured source): propellant smoke leaves the muzzle as a short jet (3-6 m/s) that air
// drag stops within ~0.1 s; the warm cloud then rises slowly (0.1-0.3 m/s), drifts with the air, spreads (size ~ sqrt t)
// and thins out over 2-4 s indoors. Rapid fire leaves a faint haze that drifts and slowly clears.
//
// The puffs are simulated on the CPU (a few hundred at most) and drawn as lit, camera-facing translucent cards in one
// instanced mesh, sorted back to front each frame. Lit (not unlit) so smoke shows in the weapon light and range lights
// and barely in darkness. The material fades softly where a card meets geometry. Spawned in the same frame as the shot.
//
// 2026-12-08 (reference videos): a wide, faint bloom around the muzzle (~0.6 m across by 0.3 s); a thin barrel thread
// after the shot (a strand of nodes rising 10-20 cm/s, laminar then curled by small eddies, drawn as thin cards along
// it; shortened the same day to ~1-2 s after player feedback); indoor haze gathers in a layer under the ceiling (found by an enclosure probe
// unless the level says indoor/outdoor); two-sided foliage shading so smoke also glows when lit from behind.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "LFGunSmoke.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;

/** What a bullet hit, for its impact effect. */
enum class ELFImpactSurface : uint8
{
	Dust,     // concrete, block, wood: a puff of grey dust
	Steel,    // the deflector and steel plates: a spark flash and a little dust
	Rubber,   // baffles and the berm: a small dark puff
	Paper,    // a paper target: a few fibres
	Wood,     // target stands, doors: brown dust and splinters
	Drywall,  // a white cloud of gypsum powder
	Glass,    // a glitter of fine glass, almost no dust
	SheetMetal, // car bodies, thin steel: a small spark and a little paint dust
	Concrete, // a hard grey puff with chips (the same as Dust, a little stronger)
	Flesh,    // a faint mist
	Ceramic,  // white powder and sharp shards
	Fabric,   // a puff of lint
	Plastic,  // a few flakes, hardly any dust
	Water,    // a splash; wet ground gives no dust
	None      // nothing to show
};

/** Every gun-smoke number, as a data asset (DA_GunSmoke). All values are estimates [E]; tune by eye. */
UCLASS(BlueprintType)
class LIVEFEED_API ULFGunSmokeSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	// --- Muzzle jet ---
	UPROPERTY(EditAnywhere, Category="Muzzle Jet", meta=(ClampMin="0", ClampMax="20"))
	int32 JetPuffs = 8;

	UPROPERTY(EditAnywhere, Category="Muzzle Jet", meta=(Units="cm/s"))
	float JetSpeedMin = 300.f;

	UPROPERTY(EditAnywhere, Category="Muzzle Jet", meta=(Units="cm/s"))
	float JetSpeedMax = 600.f;

	/** Half-angle of the jet cone around the bore. */
	UPROPERTY(EditAnywhere, Category="Muzzle Jet", meta=(ClampMin="0", ClampMax="60"))
	float JetConeDeg = 10.f;

	/** Drag time constant of the jet: speed falls to e^-1 in this time (0.03 s -> ~4% left at 0.1 s). */
	UPROPERTY(EditAnywhere, Category="Muzzle Jet", meta=(Units="s"))
	float JetDragSeconds = 0.03f;

	UPROPERTY(EditAnywhere, Category="Muzzle Jet", meta=(Units="cm"))
	float JetStartSizeCm = 2.5f;

	/** Peak opacity of one puff card (its soft, noisy edge averages far less). Retuned 2026-12-08 after player feedback
	 *  that the plume looked fake and far too thick: ~80% less smoke per shot; it should only read in a strong beam.
	 *  Then (same day, "more fluid, less patterned") split into more, smaller, thinner puffs: 8 x 0.05 at 2.5 cm
	 *  (was 3 x 0.1 at 3 cm), about the same smoke in all (opacity x area within ~10%). */
	UPROPERTY(EditAnywhere, Category="Muzzle Jet", meta=(ClampMin="0", ClampMax="1"))
	float PuffOpacity = 0.05f;

	// --- Muzzle bloom (2026-12-08, reference videos): a soft, wide cloud that blooms ahead of and around the muzzle in
	//     the first 0.1-0.3 s to about 0.5-0.8 m across, then rolls slowly up and drifts. Big, slow, thin puffs: wide
	//     but faint, so it reads as a billow and not as a thick sprite. ---
	UPROPERTY(EditAnywhere, Category="Muzzle Bloom", meta=(ClampMin="0", ClampMax="20"))
	int32 BloomPuffs = 6;

	UPROPERTY(EditAnywhere, Category="Muzzle Bloom", meta=(Units="cm/s"))
	float BloomSpeedMin = 120.f;

	UPROPERTY(EditAnywhere, Category="Muzzle Bloom", meta=(Units="cm/s"))
	float BloomSpeedMax = 280.f;

	/** Half-angle of the bloom around the bore: much wider than the jet. */
	UPROPERTY(EditAnywhere, Category="Muzzle Bloom", meta=(ClampMin="0", ClampMax="89"))
	float BloomConeDeg = 50.f;

	UPROPERTY(EditAnywhere, Category="Muzzle Bloom", meta=(Units="s"))
	float BloomDragSeconds = 0.06f;

	UPROPERTY(EditAnywhere, Category="Muzzle Bloom", meta=(Units="cm"))
	float BloomStartSizeCm = 8.f;

	/** Diameter grows as size0 + this * sqrt(age): ~40 cm per puff at 0.3 s, the cloud of puffs ~0.6 m. */
	UPROPERTY(EditAnywhere, Category="Muzzle Bloom")
	float BloomGrowthCmPerSqrtSecond = 65.f;

	UPROPERTY(EditAnywhere, Category="Muzzle Bloom", meta=(Units="cm"))
	float BloomMaxSizeCm = 70.f;

	UPROPERTY(EditAnywhere, Category="Muzzle Bloom", meta=(ClampMin="0", ClampMax="1"))
	float BloomOpacity = 0.055f;

	// --- Lit puff (2026-12-09, Jack's list 2): one denser puff at the muzzle per shot that the room's light (and the
	//     muzzle light) shows, opacity and life random in the ranges below. The jet and bloom above are unchanged. ---
	UPROPERTY(EditAnywhere, Category="Lit Puff", meta=(ClampMin="0", ClampMax="4"))
	int32 LitPuffs = 1;

	UPROPERTY(EditAnywhere, Category="Lit Puff", meta=(ClampMin="0", ClampMax="1"))
	float LitPuffOpacityMin = 0.06f;   // 0.15-0.25 -> 0.06-0.10 (playtest round 1): in the weapon light's hotspot the puff became a white cloud ~1 m across for 0.75 s

	UPROPERTY(EditAnywhere, Category="Lit Puff", meta=(ClampMin="0", ClampMax="1"))
	float LitPuffOpacityMax = 0.10f;

	UPROPERTY(EditAnywhere, Category="Lit Puff", meta=(Units="s"))
	float LitPuffLifeMin = 1.0f;

	UPROPERTY(EditAnywhere, Category="Lit Puff", meta=(Units="s"))
	float LitPuffLifeMax = 1.5f;

	UPROPERTY(EditAnywhere, Category="Lit Puff", meta=(Units="cm"))
	float LitPuffStartSizeCm = 6.f;

	UPROPERTY(EditAnywhere, Category="Lit Puff")
	float LitPuffGrowthCmPerSqrtSecond = 22.f;

	UPROPERTY(EditAnywhere, Category="Lit Puff", meta=(Units="cm"))
	float LitPuffMaxSizeCm = 35.f;

	/** Plume smoke stays unseen this long after the shot, while the muzzle flash and its light are up. */
	UPROPERTY(EditAnywhere, Category="Lit Puff", meta=(Units="s", ClampMin="0", ClampMax="0.2"))
	float PlumeHiddenSeconds = 0.04f;

	// --- Cloud ---
	/** Rise speed of the warm cloud (0.1-0.3 m/s). */
	UPROPERTY(EditAnywhere, Category="Cloud", meta=(Units="cm/s"))
	float RiseSpeed = 18.f;

	/** How fast a puff takes up the rise speed and the air current once the jet has stopped. */
	UPROPERTY(EditAnywhere, Category="Cloud", meta=(Units="s"))
	float BuoyancySeconds = 0.5f;

	/** Slow swirl of the air: a curl-noise velocity field (divergence free, so puffs near each other move together like
	 *  one stirred cloud and the smoke curls instead of wobbling in step). Typical speed. */
	UPROPERTY(EditAnywhere, Category="Cloud", meta=(Units="cm/s"))
	float TurbulenceSpeed = 6.f;

	/** How fast the swirl pattern itself changes. */
	UPROPERTY(EditAnywhere, Category="Cloud", meta=(Units="Hz"))
	float TurbulenceHz = 0.35f;

	/** Size of the swirls. */
	UPROPERTY(EditAnywhere, Category="Cloud", meta=(Units="cm"))
	float TurbulenceScaleCm = 22.f;

	/** Each puff turns at its own random rate up to this (either way), slowing as it spreads. */
	UPROPERTY(EditAnywhere, Category="Cloud", meta=(Units="deg/s"))
	float SpinDegPerSecond = 35.f;

	/** Random spread of each puff's size and life, +/- this fraction. */
	UPROPERTY(EditAnywhere, Category="Cloud", meta=(ClampMin="0", ClampMax="0.6"))
	float Variation = 0.28f;

	/** Puff diameter grows as size0 + Growth * sqrt(age). */
	UPROPERTY(EditAnywhere, Category="Cloud")
	float GrowthCmPerSqrtSecond = 10.f;

	UPROPERTY(EditAnywhere, Category="Cloud", meta=(Units="cm"))
	float MaxPuffSizeCm = 28.f;

	/** Lifetime indoors (still air), +/-25% per puff. 2026-12-08: 2.3 -> 3.5 s (reference: the cloud lingers indoors),
	 *  then 3.5 -> 2.5 s the same day after player feedback that the smoke lingers too long (the faint haze below still
	 *  carries a string's smoke further). */
	UPROPERTY(EditAnywhere, Category="Cloud", meta=(Units="s"))
	float LifeSecondsIndoor = 2.5f;

	/** Outdoors the smoke is torn up and gone sooner: 2.5 x 0.55 = ~1.4 s (1-1.5 s, player feedback 2026-12-08). */
	UPROPERTY(EditAnywhere, Category="Cloud", meta=(ClampMin="0.1", ClampMax="1"))
	float OutdoorLifeScale = 0.55f;

	UPROPERTY(EditAnywhere, Category="Cloud", meta=(Units="s"))
	float FadeInSeconds = 0.03f;

	// --- Ejection port ---
	UPROPERTY(EditAnywhere, Category="Ejection Port", meta=(ClampMin="0", ClampMax="10"))
	int32 PortPuffs = 2;

	UPROPERTY(EditAnywhere, Category="Ejection Port", meta=(Units="cm/s"))
	float PortSpeed = 90.f;

	UPROPERTY(EditAnywhere, Category="Ejection Port", meta=(ClampMin="0", ClampMax="1"))
	float PortOpacity = 0.04f;

	UPROPERTY(EditAnywhere, Category="Ejection Port", meta=(Units="cm"))
	float PortStartSizeCm = 1.5f;

	// --- Hot-barrel wisp after the last shot ---
	/** The wisp starts once no shot has followed for this long. */
	UPROPERTY(EditAnywhere, Category="Wisp", meta=(Units="s"))
	float WispDelay = 0.1f;

	/** 2026-12-08 (player feedback: the trail lingered): 0.8 -> 0.3 s, life 0.9 -> 0.7 s, so the wisp is gone ~1.2 s
	 *  after the shot. */
	UPROPERTY(EditAnywhere, Category="Wisp", meta=(Units="s"))
	float WispSeconds = 0.3f;

	UPROPERTY(EditAnywhere, Category="Wisp")
	float WispPuffsPerSecond = 14.f;

	UPROPERTY(EditAnywhere, Category="Wisp", meta=(ClampMin="0", ClampMax="1"))
	float WispOpacity = 0.06f;

	UPROPERTY(EditAnywhere, Category="Wisp", meta=(Units="cm"))
	float WispStartSizeCm = 0.8f;

	UPROPERTY(EditAnywhere, Category="Wisp", meta=(Units="s"))
	float WispLifeSeconds = 0.7f;

	/** Slide locked open on an empty magazine: more smoke curls out of the open chamber too. */
	UPROPERTY(EditAnywhere, Category="Wisp")
	float SlideLockWispScale = 1.8f;

	// --- Barrel thread (2026-12-08, reference videos): after a shot a thin laminar ribbon of smoke rises from the muzzle
	//     and the ejection port for 2-4 s, like cigarette smoke: straight for the first few centimetres, then curling
	//     into loops and S-curves. Drawn as a chain of thin stretched cards along the strand. ---
	/** The thread rises this fast (hot gas, 10-20 cm/s). */
	UPROPERTY(EditAnywhere, Category="Thread", meta=(Units="cm/s"))
	float ThreadRiseSpeed = 14.f;

	/** How long the barrel keeps threading after one shot; grows to ThreadSecondsMax after a fast string. 2026-12-08
	 *  (player feedback "the smoke trail lingers for too long"): 2-4 s -> 0.25-0.9 s, and each point of it lives 0.8 s
	 *  (was 2.6), so the trail is gone ~1.2 s after a single shot and within ~1.9 s after a string (it was 4.7-6.7 s). */
	UPROPERTY(EditAnywhere, Category="Thread", meta=(Units="s"))
	float ThreadSecondsMin = 0.25f;

	UPROPERTY(EditAnywhere, Category="Thread", meta=(Units="s"))
	float ThreadSecondsMax = 0.9f;

	/** Barrel heat in shots (each shot adds 1, cooling with this time constant) that gives the longest, densest thread. */
	UPROPERTY(EditAnywhere, Category="Thread")
	float ThreadFullHeatShots = 6.f;

	UPROPERTY(EditAnywhere, Category="Thread", meta=(Units="s"))
	float BarrelCoolSeconds = 8.f;

	/** Each point of the strand lives this long (indoors) before it has thinned away. */
	UPROPERTY(EditAnywhere, Category="Thread", meta=(Units="s"))
	float ThreadLifeSeconds = 0.8f;

	UPROPERTY(EditAnywhere, Category="Thread")
	float ThreadNodesPerSecond = 30.f;

	/** Width at the source, and how fast it widens as it rises (0.5-1.5 cm thin). */
	UPROPERTY(EditAnywhere, Category="Thread", meta=(Units="cm"))
	float ThreadWidthCm = 0.7f;

	UPROPERTY(EditAnywhere, Category="Thread")
	float ThreadWidenCmPerSecond = 0.3f;

	/** Peak opacity of the strand right above the source at full heat. */
	UPROPERTY(EditAnywhere, Category="Thread", meta=(ClampMin="0", ClampMax="1"))
	float ThreadOpacity = 0.45f;

	/** The strand stays laminar (straight up) for about this long, then the small eddies take it. */
	UPROPERTY(EditAnywhere, Category="Thread", meta=(Units="s"))
	float ThreadLaminarSeconds = 0.45f;

	/** The small eddies that curl the strand into loops: their size and typical speed. */
	UPROPERTY(EditAnywhere, Category="Thread", meta=(Units="cm"))
	float ThreadCurlScaleCm = 5.f;

	UPROPERTY(EditAnywhere, Category="Thread", meta=(Units="cm/s"))
	float ThreadCurlSpeed = 7.f;

	// --- Indoor haze ---
	UPROPERTY(EditAnywhere, Category="Haze", meta=(ClampMin="0", ClampMax="5"))
	int32 HazePuffsPerShot = 2;

	/** Haze rises (up to this fast) and gathers in a layer under the ceiling; some stays around the lane. */
	UPROPERTY(EditAnywhere, Category="Haze", meta=(Units="cm/s"))
	float HazeRiseSpeed = 9.f;

	/** The layer under the ceiling: puffs stop rising this far below it. */
	UPROPERTY(EditAnywhere, Category="Haze", meta=(Units="cm"))
	float HazeCeilingGapCm = 45.f;

	UPROPERTY(EditAnywhere, Category="Haze", meta=(Units="cm"))
	float HazeStartSizeCm = 50.f;

	UPROPERTY(EditAnywhere, Category="Haze")
	float HazeGrowthCmPerSqrtSecond = 40.f;

	UPROPERTY(EditAnywhere, Category="Haze", meta=(Units="cm"))
	float HazeMaxSizeCm = 300.f;

	UPROPERTY(EditAnywhere, Category="Haze", meta=(ClampMin="0", ClampMax="1"))
	float HazeOpacity = 0.01f;

	UPROPERTY(EditAnywhere, Category="Haze", meta=(Units="s"))
	float HazeLifeSeconds = 14.f;

	/** Global cap on haze puffs: the oldest goes first. */
	UPROPERTY(EditAnywhere, Category="Haze", meta=(ClampMin="0", ClampMax="200"))
	int32 MaxHazePuffs = 40;

	// --- Bullet impacts (so a miss shows where it went). A 9 mm into concrete or a dirt berm kicks up a puff 20-40 cm
	//     across within a quarter second; smaller than that it is under a few pixels at 15 m in the chest camera. ---
	UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0", ClampMax="30"))
	int32 ImpactPuffs = 22;

	UPROPERTY(EditAnywhere, Category="Impact", meta=(Units="cm/s"))
	float ImpactSpeedMin = 60.f;

	UPROPERTY(EditAnywhere, Category="Impact", meta=(Units="cm/s"))
	float ImpactSpeedMax = 1500.f;

	/** Half-angle of the puff around the surface normal. */
	UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0", ClampMax="89"))
	float ImpactConeDeg = 24.f;

	UPROPERTY(EditAnywhere, Category="Impact", meta=(Units="s"))
	float ImpactDragSeconds = 0.05f;

	UPROPERTY(EditAnywhere, Category="Impact", meta=(Units="cm"))
	float ImpactStartSizeCm = 3.f;

	UPROPERTY(EditAnywhere, Category="Impact")
	float ImpactGrowthCmPerSqrtSecond = 30.f;

	UPROPERTY(EditAnywhere, Category="Impact", meta=(Units="cm"))
	float ImpactMaxSizeCm = 32.f;

	UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0", ClampMax="1"))
	float ImpactOpacity = 0.4f;

	UPROPERTY(EditAnywhere, Category="Impact", meta=(Units="s"))
	float ImpactLifeSeconds = 0.85f;

	/** Dust is heavier than smoke: it sinks slowly instead of rising. */
	UPROPERTY(EditAnywhere, Category="Impact", meta=(Units="cm/s"))
	float ImpactSettleSpeed = 12.f;

	UPROPERTY(EditAnywhere, Category="Impact")
	FLinearColor ImpactDustColor = FLinearColor(0.44f, 0.39f, 0.32f);   // grey-brown: pale, it stood in the beam like a flame

	/** Every impact's dust: thickness and size multipliers, and the steel spark's brightness multiplier, so hits read
	 *  at range distances (7-25 m) through the bodycam. */
	UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0", ClampMax="4"))
	float ImpactVisibilityScale = 1.6f;

	UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0.2", ClampMax="4"))
	float ImpactSizeScale = 1.35f;

	UPROPERTY(EditAnywhere, Category="Impact", meta=(ClampMin="0", ClampMax="10"))
	float ImpactSparkScale = 0.1f;

	/** Steel: a brief orange spark flash. */
	UPROPERTY(EditAnywhere, Category="Impact", meta=(Units="lm"))
	float SparkLumens = 2500.f;

	UPROPERTY(EditAnywhere, Category="Impact", meta=(Units="s"))
	float SparkSeconds = 0.02f;

	// --- Look and budget ---
	UPROPERTY(EditAnywhere, Category="Look")
	FLinearColor SmokeColor = FLinearColor(0.72f, 0.72f, 0.70f);

	/** Overall thickness of the gun smoke (muzzle jet, bloom, port, haze, wisps; not impact dust), and how much of
	 *  SmokeColor it reflects. 2026-12-09, Jack's side-by-side notes: the smoke made a milky-white cloud over the
	 *  sights that darkened the whole picture; the reference's is thin, wispy, darker and never blocks the view.
	 *  0.25 x opacity, 0.5 x brightness. */
	UPROPERTY(EditAnywhere, Category="Look", meta=(ClampMin="0", ClampMax="2"))
	float GunSmokeOpacityScale = 0.25f;

	UPROPERTY(EditAnywhere, Category="Look", meta=(ClampMin="0", ClampMax="2"))
	float GunSmokeAlbedoScale = 0.5f;

	/** Soft-particle fade: cards fade out this close to the surface behind them. */
	UPROPERTY(EditAnywhere, Category="Look", meta=(Units="cm"))
	float SoftFadeCm = 25.f;

	/** Global cap on all puffs: the oldest goes first. */
	UPROPERTY(EditAnywhere, Category="Look", meta=(ClampMin="16", ClampMax="4000"))
	int32 MaxPuffs = 600;
};

/** The smoke simulation itself, with no rendering (also used by the tests). Units: cm, s. */
struct LIVEFEED_API FLFSmokeSim
{
	enum class EKind : uint8 { Plume, Haze, Dust };

	struct FPuff
	{
		FVector Pos = FVector::ZeroVector;
		FVector Vel = FVector::ZeroVector;
		float Age = 0.f;
		float Life = 1.f;
		float Size0 = 1.f;
		float Growth = 0.f;
		float MaxSize = 1.f;
		float Opacity = 0.f;
		float DragSeconds = 0.05f;
		float Seed = 0.f;
		float Spin = 0.f;               // deg at birth
		float SpinRate = 0.f;           // deg/s at birth
		EKind Kind = EKind::Plume;
	};

	/** One point of a barrel thread. The strand is the line through its nodes, oldest first. */
	struct FNode
	{
		FVector Pos = FVector::ZeroVector;
		float Age = 0.f;
		float Life = 1.f;
		float Opacity = 0.f;
	};

	struct FStrand
	{
		TArray<FNode> Nodes;
		int32 Source = 0;        // 0 muzzle, 1 ejection port
		bool bOpen = true;       // still being fed from its source
		float SinceNode = 0.f;   // seconds since the last node was added
	};

	void Configure(const ULFGunSmokeSettings& InSettings) { Settings = &InSettings; }
	void SetAmbient(const FVector& InAirCmS, bool bInIndoor) { Air = InAirCmS; bIndoor = bInIndoor; }
	/** Ceiling height above the shooter (world Z, cm); haze gathers under it. Huge = no ceiling. */
	void SetCeiling(float InCeilingZ) { CeilingZ = InCeilingZ; }
	bool IsIndoor() const { return bIndoor; }
	float GetCeiling() const { return CeilingZ; }

	/** One shot: the muzzle jet, the wide bloom, the ejection-port puff and (indoors) haze. Ends any barrel threads
	 *  (the blast blows them away). */
	void EmitShot(const FVector& Muzzle, const FVector& BoreDir, const FVector& Port, const FVector& PortDir);

	/** Feeds the barrel thread of one source (0 muzzle, 1 port) for this frame: a new node at Pos every
	 *  1/ThreadNodesPerSecond. Strength 0..~2 scales its density. Call every frame while it threads. */
	void FeedThread(int32 Source, const FVector& Pos, float Strength, float Dt);
	/** Stops feeding a thread (what is up there keeps rising and fades). */
	void EndThread(int32 Source);

	const TArray<FStrand>& GetStrands() const { return Strands; }
	int32 NumThreadNodes() const;
	/** Width (cm) and opacity of a thread node. */
	float ThreadWidthOf(const FNode& N) const;
	float ThreadAlphaOf(const FNode& N) const;

	/** A bullet impact: a puff thrown off the surface along its normal. Strength scales the count and density. */
	void EmitImpact(const FVector& Pos, const FVector& Normal, float Strength, float SizeScale = 1.f, float ConeScale = 1.f, float SpeedScale = 1.f);

	/** One small, slow puff of the hot-barrel wisp. */
	void EmitWisp(const FVector& Pos, const FVector& Dir, float Strength);

	void Step(float Dt);
	void Reset() { Puffs.Reset(); Strands.Reset(); }

	int32 Num() const { return Puffs.Num(); }
	int32 NumHaze() const;
	const TArray<FPuff>& GetPuffs() const { return Puffs; }

	float SizeOf(const FPuff& P) const;
	float AlphaOf(const FPuff& P) const;
	/** The card's roll about the view, deg. */
	float SpinOf(const FPuff& P) const;

	FRandomStream Random{ 0x5307E };

private:
	FPuff& Add(EKind Kind);
	const ULFGunSmokeSettings& S() const { return Settings ? *Settings : *GetDefault<ULFGunSmokeSettings>(); }
	float LifeScale() const { return bIndoor ? 1.f : S().OutdoorLifeScale; }

	/** The air's swirl at a point (curl of a smooth noise potential), cm/s. */
	FVector Swirl(const FVector& Pos) const;
	/** Curl noise of a given eddy size and typical speed (Seed picks an independent field). */
	FVector Curl(const FVector& Pos, float ScaleCm, float Speed, float Hz, float Seed) const;
	float Vary() { return Random.FRandRange(1.f - S().Variation, 1.f + S().Variation); }
	/** How much of the rise is left this close under the ceiling (1 far below, 0 at the haze layer). */
	float CeilingRoom(float Z, float Gap) const;
	void StepThreads(float Dt);

	const ULFGunSmokeSettings* Settings = nullptr;
	TArray<FPuff> Puffs;
	TArray<FStrand> Strands;
	float SimTime = 0.f;
	FVector Air = FVector::ZeroVector;
	bool bIndoor = false;
	float CeilingZ = UE_BIG_NUMBER;
};

/** Draws one world's smoke: one instanced card mesh, rebuilt each frame after everything else has moved. */
UCLASS(NotPlaceable, Transient)
class LIVEFEED_API ALFGunSmokeActor : public AActor
{
	GENERATED_BODY()

public:
	ALFGunSmokeActor();

	virtual void Tick(float DeltaSeconds) override;

	void Init(const ULFGunSmokeSettings& InSettings, const FLinearColor& Color);

	/** Brief light at a point (steel sparks). */
	void Flash(const FVector& Pos, float Lumens, float Seconds);
	/** The player's weapon light does not light translucent cards itself (smoke at the muzzle burnt white), so the material works
	 *  it out from the light's place, direction and strength. */
	void PushBeam();
	/** Impact dust: torn texture and the weapon light's full light; gun smoke takes a little of it (S3-06, S3-19). */
	void SetDust(bool bInDust) { bDust = bInDust; }
	/** How brightly the powder answers the weapon light. */
	float DustGain = 0.11f;
	FLFSmokeSim& GetSim() { return Sim; }

	/** Rebuilds the cards now (also called after an emit so the smoke shows in the shot's own frame). */
	void UpdateCards();

	/** Card transform for one thread segment from A to B (width W cm, opacity Alpha), facing the camera at Cam as far
	 *  as a card lying along the segment can. Public for the tests. */
	static FTransform ThreadSegmentTransform(const FVector& A, const FVector& B, float W, float Alpha, const FVector& Cam);

private:
	void UpdateThreadCards(const FVector& Cam);
	bool bDust = false;
	TWeakObjectPtr<class USpotLightComponent> Beams[2];

	UPROPERTY(VisibleAnywhere, Category="Smoke")
	TObjectPtr<UInstancedStaticMeshComponent> Cards;

	/** Barrel threads: thin cards along each strand (same material, thread profile). */
	UPROPERTY(VisibleAnywhere, Category="Smoke")
	TObjectPtr<UInstancedStaticMeshComponent> ThreadCards;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ThreadMID;

	UPROPERTY(VisibleAnywhere, Category="Smoke")
	TObjectPtr<UPointLightComponent> FlashLight;

	double FlashOffTime = -1.0;

	FLFSmokeSim Sim;
	TArray<int32> Order;
};

/** Per-world access to the gun smoke. Spawns the smoke actor on first use; nothing on a dedicated server. */
UCLASS()
class LIVEFEED_API ULFGunSmokeSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	void EmitShot(const FVector& Muzzle, const FVector& BoreDir, const FVector& Port, const FVector& PortDir);
	void EmitWisp(const FVector& Pos, const FVector& Dir, float Strength);
	void FeedThread(int32 Source, const FVector& Pos, float Strength, float Dt);
	void EndThreads();
	void EmitImpact(const FVector& Pos, const FVector& Normal, ELFImpactSurface Surface);
	/** The level's own setting (the range manager): indoor or not, and the air current. Overrides the enclosure probe. */
	void SetAmbient(const FVector& AirCmS, bool bIndoor);

	/** Is this spot enclosed? Traces up for a roof and around for walls (world-static geometry): a roof and walls on
	 *  most sides = indoor. OutCeilingZ = the roof's height, or UE_BIG_NUMBER with none. */
	static bool ProbeEnclosure(const UWorld* World, const FVector& At, float& OutCeilingZ);

	/** Indoor here (the level's setting if it gave one, else the last enclosure probe). */
	bool IsIndoor() const { return bIndoor; }

	const ULFGunSmokeSettings& GetSettings();

	/** The live simulation, or null when nothing has been emitted yet (or on a dedicated server). */
	const FLFSmokeSim* GetSim() const;
	/** Impact dust (its own cards, in the dust colour). */
	const FLFSmokeSim* GetDustSim() const;

private:
	ALFGunSmokeActor* GetActor();
	ALFGunSmokeActor* GetDustActor();
	/** Pale powder (drywall gypsum, glass): its own cards in a near-white colour. */
	ALFGunSmokeActor* GetPowderActor();
	ALFGunSmokeActor* SpawnSmokeActor(const FLinearColor& Color);
	/** Re-probes the enclosure around a shot (at most once a second unless the shooter moved 3 m). */
	void RefreshEnclosure(const FVector& At);
	void PushAmbient();

	bool bLevelAmbient = false;
	float CeilingZ = UE_BIG_NUMBER;
	double LastProbeTime = -1.0;
	FVector LastProbeAt = FVector::ZeroVector;

	UPROPERTY(Transient)
	TObjectPtr<ALFGunSmokeActor> Actor;

	UPROPERTY(Transient)
	TObjectPtr<ALFGunSmokeActor> DustActor;

	UPROPERTY(Transient)
	TObjectPtr<ALFGunSmokeActor> PowderActor;

	UPROPERTY(Transient)
	TObjectPtr<const ULFGunSmokeSettings> Settings;

	FVector Air = FVector::ZeroVector;
	bool bIndoor = false;
};
