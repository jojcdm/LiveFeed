// LIVE FEED - the recording chain (LFMicChain.h) as a submix effect. ULFBodycamAudioSubsystem puts it on
// /Game/LiveFeed/Audio/SM_BodycamMic, in place of the plain EQ and limiter stored in that asset.
#pragma once

#include "CoreMinimal.h"
#include <atomic>
#include "Sound/SoundEffectSubmix.h"
#include "Audio/LFMicChain.h"
#include "LFBodycamMic.generated.h"

USTRUCT(BlueprintType)
struct LIVEFEED_API FLFBodycamMicSettings
{
	GENERATED_BODY()

	/** How far a shot pulls the level down, dB. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mic")
	float DuckDb = 16.f;

	/** The mic's own hiss, dBFS RMS. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mic")
	float SelfNoiseDb = -55.f;
};

class FLFBodycamMic : public FSoundEffectSubmix
{
public:
	/** Blocks of sound recorded so far, by any instance: shows that the effect is really in the mix. */
	static std::atomic<int32> Blocks;

	virtual void Init(const FSoundEffectSubmixInitData& InInitData) override { Rate = InInitData.SampleRate; OnPresetChanged(); }
	virtual void OnPresetChanged() override;
	virtual void OnProcessAudio(const FSoundEffectSubmixInputData& InData, FSoundEffectSubmixOutputData& OutData) override;

private:
	FLFMicChain Chain;
	float Rate = 48000.f;
};

UCLASS()
class LIVEFEED_API ULFBodycamMicPreset : public USoundEffectSubmixPreset
{
	GENERATED_BODY()

public:
	EFFECT_PRESET_METHODS(LFBodycamMic)

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Mic")
	FLFBodycamMicSettings Settings;
};
