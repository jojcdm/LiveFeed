// LIVE FEED - world sounds as the body-worn camera's microphone hears them.
//
// One mono capsule on the chest, so every sound plays non-spatialised (no stereo panning, as on real BWC footage),
// with level by distance from the camera (inverse distance), a speed-of-sound delay, and the mic chain:
//   per voice: a low-pass where something is in the way;
//   submix /Game/LiveFeed/Audio/SM_BodycamMic: the whole recording chain (Source/LiveFeed/Audio/LFMicChain.h), 12 dB of gain
//   included, which is why voices are mixed far down (PackLevel).
// Sounds: Jack's CC0 asset pack (2026-12-10), cut into one-shots by Scripts/prepare_pack_audio.py. A set is every
// /Game/LiveFeed/Audio/<Folder>/<Name>_NN that exists; a missing set is silent.
// Shots, footsteps, handling and the beds: ULFBodycamAudioSubsystem, with clips from Scripts/synth_audio.py.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LFGunSmoke.h"
#include "LFBallistics.h"
#include "LFSoundSubsystem.generated.h"

class USoundBase;

USTRUCT()
struct FLFSoundSet
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundBase>> Clips;

	int32 Last = -1;   // not the same clip twice in a row
};

UCLASS()
class LIVEFEED_API ULFSoundSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** A bullet meeting a surface (enter, exit, ricochet or stop). EnergyJ scales the level a little. */
	void PlayImpact(const FVector& Pos, ELFImpactSurface Surface, ELFBulletEventKind Kind, float EnergyJ, const AActor* HitActor);
	/** A spent case's first landing. The clips hold the whole bounce-and-roll, so one per case. */
	void PlayBrassLanding(const FVector& Pos, float SpeedCmS, bool bSoftFloor);
	/** A round passing close to the camera (for suspects' shots, once they have guns). */
	void PlayNearMiss(const FVector& Pos);
	/** A sound on the officer himself (no distance): Set as "Folder/Name". "Foley/<kind>" is the Game Animation Sample's
	 *  sneaker-on-concrete set, silent where that content is missing. */
	void PlayOnOfficer(const FString& Set, float Volume, float PitchSpread, float DelaySeconds);

	// The pieces, pure for the tests.
	/** Level heard at the chest mic for a source DistCm away, 1 at RefCm or closer, inverse distance beyond, floor 2%. */
	static float MicGain(float DistCm, float RefCm);
	/** Seconds for sound to reach the mic (343 m/s). */
	static float ArrivalDelay(float DistCm) { return FMath::Max(DistCm, 0.f) / 34300.f; }
	/** The sound set for an impact: e.g. "Impacts/Impact_Drywall". Empty when there is no recording for it. */
	static FString SetFor(ELFImpactSurface Surface, ELFBulletEventKind Kind);

	/** Level of the pack's clips (peak -3 dBFS) ahead of the mic's gain. */
	static constexpr float PackLevel = 0.3f;
	static constexpr float MicHighPassHz = 150.f;
	static constexpr float MicLowPassHz = 15500.f;

private:
	/** Play one random clip of Set at Pos, as the mic hears it. */
	void PlayAt(const FString& Set, const FVector& Pos, float Volume, float RefCm, float LowPassHz = MicLowPassHz);
	FLFSoundSet& Clips(const FString& Set);
	bool ListenerLocation(FVector& Out) const;

	UPROPERTY(Transient)
	TMap<FString, FLFSoundSet> Sets;

	/** The last window break: a pane only shatters once; later hits nearby are hits on what's left. */
	FVector LastBreakPos = FVector(FLT_MAX);
	double LastBreakTime = -100.0;
};
