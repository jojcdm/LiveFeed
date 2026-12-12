// LIVE FEED - indoor range control: range lights on/off (night mode), target reset, range ventilation for gun smoke.
//
// One per range map. Lights are found by actor tag: "RangeLight" actors (their light components) and "RangeFixture"
// actors (the glowing strip meshes, emissive scalar "Emissive") switch off in night mode; "NightLight" actors stay on.
// The range lights take the strip fixture's light profile (IES), and one of them is a failing tube that drops out
// now and then, like the one that's always on its way out in a real range.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LFRangeManager.generated.h"

class UMaterialInstanceDynamic;
class ULightComponent;
class UPointLightComponent;
class UTextureLightProfile;

UCLASS()
class LIVEFEED_API ALFRangeManager : public AActor
{
	GENERATED_BODY()

public:
	ALFRangeManager();

	/** Air moving downrange. NIOSH asks indoor ranges for 50-100 ft/min (0.25-0.5 m/s) at the firing line. */
	UPROPERTY(EditAnywhere, Category="Range")
	FVector AirCurrentCmS = FVector(30.f, 0.f, 0.f);

	/** Indoors: gun smoke lives longer and builds up a haze. */
	UPROPERTY(EditAnywhere, Category="Range")
	bool bIndoor = true;

	UPROPERTY(EditAnywhere, Category="Range")
	bool bStartInNightMode = false;

	/** Brightness of the fixtures' diffusers, cd/m2. It was 40, which left them as grey tubes; on a real bodycam they
	 *  clip to white. A 4500 lm strip behind a 1.3 x 0.18 m lens is physically about 4500 / (pi x 0.234) = 6100, but
	 *  at that the auto exposure metered on them and blacked out the room (much more than a real Axon does), so this
	 *  is the lowest value that still clips them white. */
	UPROPERTY(EditAnywhere, Category="Range")
	float FixtureEmissive = 150.f;

	/** Light profile for every range light. 2026-12-10: a measured 4 ft LED strip (BJ Take BLWD-4FT, 4000 K, LTI
	 *  Optics test, from Jack's asset pack; Scripts/import_asset_pack.py) in place of the synthetic batwing of
	 *  Scripts/create_range_ies.py (/Game/LiveFeed/Range/IES_LEDStrip, kept). Empty = the lights' own (plain cosine). */
	UPROPERTY(EditAnywhere, Category="Range|Lights")
	TSoftObjectPtr<UTextureLightProfile> FixtureProfile = TSoftObjectPtr<UTextureLightProfile>(
		FSoftObjectPath(TEXT("/Game/LiveFeed/Lighting/IES/IES_Range_LEDStrip_BLWD.IES_Range_LEDStrip_BLWD")));

	/** Reach of each range light, cm (0 = the map's own, 1400). A fixture adds only a few lux past 9 m against
	 *  ~400 at the firing line, but every shadowed light pays its soft-shadow cost on every pixel it reaches:
	 *  9 m instead of 14 m took the walk down the range from 61 to 74 fps at 1080p on the RTX 4080 laptop (2026-12-09),
	 *  with no visible change (the auto exposure evens out the few lux). */
	UPROPERTY(EditAnywhere, Category="Range|Lights", meta=(ClampMin="0"))
	float RangeLightRadiusCm = 600.f;   // 900 -> 600 (2026-12-09, Jack's list 2): pools of light, the trap in shadow

	/** The overhead strips (2026-12-09, Jack's list 2): colour temperature (K), emitting area (cm, length x width) and
	 *  barn-door angle (deg; smaller = the light is held under the fixture). 0 = keep the level's own value. */
	UPROPERTY(EditAnywhere, Category="Range|Lights", meta=(ClampMin="0", ClampMax="10000"))
	float RangeLightKelvin = 4400.f;

	/** Fixtures whose tubes were replaced at another time: X, Y of the fixture (cm) and its colour temperature (K) as Z. */
	UPROPERTY(EditAnywhere, Category="Range|Lights")
	TArray<FVector> OddFixtures = { FVector(450.f, -300.f, 3300.f), FVector(-150.f, 300.f, 5900.f) };

	/** The strips' wraparound lenses light the ceiling round them: lumens of that glow per fixture (0 = off), up to this far
	 *  downrange (X, cm). Short-range, shadowless. */
	UPROPERTY(EditAnywhere, Category="Range|Lights", meta=(ClampMin="0"))
	float CeilingGlowLumens = 130.f;

	UPROPERTY(EditAnywhere, Category="Range|Lights")
	float CeilingGlowRangeCm = 1400.f;

	UPROPERTY(EditAnywhere, Category="Range|Lights")
	FVector2D RangeLightSourceCm = FVector2D(120.f, 12.f);

	UPROPERTY(EditAnywhere, Category="Range|Lights", meta=(ClampMin="0", ClampMax="90"))
	float RangeLightBarnDoorDeg = 60.f;

	/** The sky light indoors is capped at this (no sky reaches a closed range). */
	UPROPERTY(EditAnywhere, Category="Range|Lights", meta=(ClampMin="0", ClampMax="1"))
	float IndoorSkyLightMax = 0.1f;

	/** Height fog with volumetric fog in the range (the shots' haze catches the strips' light). Density 0 = no fog. */
	UPROPERTY(EditAnywhere, Category="Range|Lights", meta=(ClampMin="0", ClampMax="0.2"))
	float RangeFogDensity = 0.01f;

	UPROPERTY(EditAnywhere, Category="Range|Lights", meta=(ClampMin="-0.9", ClampMax="0.9"))
	float RangeFogScattering = 0.6f;

	/** The failing tube: the range light nearest this point (XY, cm) flickers. Default: right lane, 10.5 m out,
	 *  in view from the booth. */
	UPROPERTY(EditAnywhere, Category="Range|Lights")
	bool bFailingTube = true;

	UPROPERTY(EditAnywhere, Category="Range|Lights", meta=(EditCondition="bFailingTube"))
	FVector FailingTubeNear = FVector(1050.f, 300.f, 0.f);

	/** Seconds between bursts of drop-outs (random in this range). */
	UPROPERTY(EditAnywhere, Category="Range|Lights", meta=(EditCondition="bFailingTube"))
	FVector2D FailingTubeQuietSeconds = FVector2D(2.f, 7.f);

	/** Uneven fixtures (2026-12-09, Jack's notes: the range was lit flat and even): each range light's brightness is
	 *  scaled from FixtureFalloff.X at the firing line (X <= 0) to FixtureFalloff.Y at FixtureFalloffCm downrange, times
	 *  a random +/- FixtureVariation (fixed seed: the same every run). */
	UPROPERTY(EditAnywhere, Category="Range|Lights")
	FVector2D FixtureFalloff = FVector2D(1.15f, 0.55f);

	UPROPERTY(EditAnywhere, Category="Range|Lights", meta=(ClampMin="1"))
	float FixtureFalloffCm = 2500.f;

	UPROPERTY(EditAnywhere, Category="Range|Lights", meta=(ClampMin="0", ClampMax="0.5"))
	float FixtureVariation = 0.12f;

	/** Contact shadows from the range lights, cm of world-space trace (0 = off): a body on the floor, the brass and the
	 *  props sit on the ground instead of floating (2026-12-09, Jack's notes). */
	UPROPERTY(EditAnywhere, Category="Range|Lights", meta=(ClampMin="0", ClampMax="60"))
	float ContactShadowCm = 18.f;

	/** Only the lights up to this far downrange (X, cm) trace contact shadows, where bodies and brass end up. With
	 *  this limit they cost ~1.5 fps walking at 1080p (72 -> 70.7, RTX 4080 laptop, 2026-12-09). */
	UPROPERTY(EditAnywhere, Category="Range|Lights", meta=(ClampMin="0"))
	float ContactShadowRangeCm = 900.f;

	/** A dead tube: the range light (and its strip) nearest this point (XY, cm) stays off. */
	UPROPERTY(EditAnywhere, Category="Range|Lights")
	bool bDeadTube = true;

	UPROPERTY(EditAnywhere, Category="Range|Lights", meta=(EditCondition="bDeadTube"))
	FVector DeadTubeNear = FVector(1800.f, -300.f, 0.f);

	/** A lit red EXIT sign over the back wall, always on: in night mode the room isn't pure black. */
	UPROPERTY(EditAnywhere, Category="Range|Lights")
	bool bExitSign = true;

	/** Where to look for the back wall (a trace from here towards -X), and the sign's light, lumens. */
	UPROPERTY(EditAnywhere, Category="Range|Lights", meta=(EditCondition="bExitSign"))
	FVector ExitSignFrom = FVector(-200.f, 250.f, 230.f);

	UPROPERTY(EditAnywhere, Category="Range|Lights", meta=(EditCondition="bExitSign"))
	float ExitSignLumens = 40.f;

	/** Advances the failing tube by Dt seconds and returns its brightness, 0-1 (1 = steady). Deterministic for a seed. */
	float AdvanceFailingTube(float Dt);
	void SeedFailingTube(int32 Seed) { TubeRandom.Initialize(Seed); TubeTimer = 0.f; TubeDropsLeft = 0; TubeLevel = 1.f; }

	/** The pouches refill after every reload, so practice never stops for an empty belt. Only maps with a range
	 *  manager (Lvl_Range) have it; everywhere else the spare magazines (the profile's SpareMagazines) run out. */
	UPROPERTY(EditAnywhere, Category="Range")
	bool bInfiniteMagazines = true;

	/** A test suspect (ALFTestSuspect) standing in a lane: takes hits, reacts where it is hit, ragdolls when it dies.
	 *  The reset key stands it up again. Default: lane 4 at 6 m, facing the firing line. */
	UPROPERTY(EditAnywhere, Category="Range|Suspect")
	bool bSpawnTestSuspect = true;

	UPROPERTY(EditAnywhere, Category="Range|Suspect")
	FVector SuspectLocation = FVector(640.f, 75.f, 0.f);   // 6 m -> 7 yd (playtest round 4): on lane 4's 7-yard line, like the paper targets

	/** The mannequin faces its +Y: yaw 90 turns it to face -X (the firing line). */
	UPROPERTY(EditAnywhere, Category="Range|Suspect")
	float SuspectYaw = 90.f;

	/** Scanned surfaces (Megascans / Fab, Scripts/create_scanned_surfaces.py): at BeginPlay the range's procedural
	 *  floor, wall, ceiling, steel and berm materials are swapped for /Game/LiveFeed/Range/Scanned/MI_Scan_* where those
	 *  exist. They are local only (the downloads are not in git), so without them the range keeps the procedural look. */
	UPROPERTY(EditAnywhere, Category="Range")
	bool bScannedSurfaces = true;

	/** Swaps every MI_Range_<Name> slot in the world for MI_Scan_<Name> (Concrete -> Floor) where that instance exists.
	 *  Returns the number of slots changed. The scan instances keep names the ballistics read the same way. */
	static int32 ApplyScannedSurfaces(UWorld* World);

	/** Where the scanned instances come from: /Game/LiveFeed/Range/Scanned, or with -RangeSet=<Name> on the command line
	 *  /Game/Textures4K/Range/<Name> (side-by-side texture trials, Scripts/create_textures4k.py; local only); a slot the set lacks keeps the usual one. */
	static FString ScannedFolder();

	/** An optional surface or decal from ScannedFolder() (MI_Scan_BoothMat, MI_Scan_DividerFace, MI_Scan_BaffleSheet,
	 *  MI_Decal_MuzzleSoot, MI_Decal_BulletSpall, MI_Decal_FiringLineTape), or null. */
	static UMaterialInterface* ScannedOverride(const TCHAR* Name);

	/** Scanned props from the same local downloads, placed from the range's own layout at BeginPlay (all net modes, so
	 *  bullets meet the same things everywhere): a rubber anti-fatigue mat in each booth and a rubber runner behind
	 *  them, plywood facing on the booth dividers, galvanised corrugated sheet on the downrange baffles' shooter side,
	 *  a few oil stains and concrete chips near the firing line and the trap. Each prop carries an LF_Mat_ tag, so the
	 *  ballistics treat them as rubber, wood and sheet metal. Missing downloads are skipped. */
	UPROPERTY(EditAnywhere, Category="Range")
	bool bScannedProps = true;

	/** Places the props (see bScannedProps) and returns how many were placed. */
	int32 DressRange();

	static ALFRangeManager* Find(const UWorld* World);

	void SetNight(bool bInNight);
	void PlaceExitSign();
	void ToggleNight() { SetNight(!bNight); }
	bool IsNight() const { return bNight; }

	/** Clears every target on the map and stands the test suspects up again. Call on the server. */
	void ResetTargets();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	bool bNight = false;

	/** The colour temperature of the fixture at this place (OddFixtures, else RangeLightKelvin). */
	float FixtureKelvin(const FVector& At) const;
	void AddCeilingGlow(const AActor* Fixture, const ULightComponent* Light, float Kelvin);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> CeilingGlow;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> FixtureMIDs;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ULightComponent>> TubeLights;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ULightComponent>> DeadLights;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> DeadMIDs;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TubeMID;

	TArray<float> TubeBaseIntensity;
	FRandomStream TubeRandom{ 1971 };
	float TubeTimer = 0.f;      // time left in the current phase
	int32 TubeDropsLeft = 0;    // drop-outs left in the current burst
	bool bTubeDropped = false;  // in a drop-out (else on)
	float TubeLevel = 1.f;
};
