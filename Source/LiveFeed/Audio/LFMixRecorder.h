// LIVE FEED - records the main mix of a scripted playtest to a wav, for the realism loop.
//
// Why not UAudioMixerBlueprintLibrary::StartRecordingOutput: the mixer disables a submix while nothing plays, so the
// engine's recorder skips every silent stretch (36 s of wav for a 72 s run). This listener keeps the main submix
// rendering, writes with the rate and channel count it is given, and fills any hole it sees in the audio clock.
//
// Silent by construction: Start() only records on the engine's non-realtime output (AudioMixerModuleName=
// NonRealtimeAudioRenderer, set by Scripts/realism_round.ps1), which never opens a sound device. On any other output it
// turns the game's volume to zero and records nothing.
#pragma once

#include "CoreMinimal.h"
#include "ISubmixBufferListener.h"

class UWorld;

class LIVEFEED_API FLFMixRecorder : public ISubmixBufferListener
{
public:
	/** Starts recording World's main mix; null when the output could reach the speakers. */
	static TSharedPtr<FLFMixRecorder, ESPMode::ThreadSafe> Start(UWorld* World);
	/** Stops and writes a 16-bit wav. GameSeconds: how long the run was, for the log line that compares the two. */
	bool Stop(UWorld* World, const FString& Path, double GameSeconds);

	/** Test signal: a 0.1 s, 1 kHz beep, logged as "CAPTURE beep t=". Shows a wrong rate (pitch) or lost audio (spacing). */
	static void PlayBeep(UWorld* World, double GameSeconds);

	//~ ISubmixBufferListener
	virtual void OnNewSubmixBuffer(const USoundSubmix* OwningSubmix, float* AudioData, int32 NumSamples, int32 InNumChannels,
		const int32 InSampleRate, double AudioClock) override;
	virtual bool IsRenderingAudio() const override { return true; }
	virtual const FString& GetListenerName() const override;

	/** Samples to insert before a buffer that starts at Clock when the audio so far ends at Expected (0 = no hole). */
	static int32 HoleSamples(double Clock, double Expected, int32 Frames, int32 Rate, int32 Channels);
	/** Samples as a 16-bit PCM wav file. */
	static TArray<uint8> MakeWav(const TArray<float>& Samples, int32 Rate, int32 Channels);

private:
	mutable FCriticalSection Lock;
	TArray<float> Samples;
	int32 Rate = 0;
	int32 Channels = 0;
	int32 Buffers = 0;
	int32 Holes = 0;
	double NextClock = -1.0;
};
