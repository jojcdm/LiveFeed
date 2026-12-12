#include "Audio/LFMixRecorder.h"

#include "AudioDevice.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/ScopeLock.h"
#include "Sound/SoundSubmix.h"
#include "Sound/SoundWaveProcedural.h"

TSharedPtr<FLFMixRecorder, ESPMode::ThreadSafe> FLFMixRecorder::Start(UWorld* World)
{
	FAudioDevice* Device = World ? World->GetAudioDeviceRaw() : nullptr;
	if (!Device)
	{
		UE_LOG(LogTemp, Error, TEXT("CAPTURE audio: no audio device"));
		return nullptr;
	}
	if (!Device->IsNonRealtime())
	{
		Device->SetTransientPrimaryVolume(0.f);
		UE_LOG(LogTemp, Error, TEXT("CAPTURE audio: this output can reach the speakers, so the game is muted and nothing is recorded. ")
			TEXT("Run with -ini:Engine:[Audio]:AudioMixerModuleName=NonRealtimeAudioRenderer"));
		return nullptr;
	}
	TSharedRef<FLFMixRecorder, ESPMode::ThreadSafe> R = MakeShared<FLFMixRecorder, ESPMode::ThreadSafe>();
	Device->RegisterSubmixBufferListener(R, Device->GetMainSubmixObject());
	UE_LOG(LogTemp, Display, TEXT("CAPTURE audio: recording the main mix, non-realtime output"));
	return R;
}

bool FLFMixRecorder::Stop(UWorld* World, const FString& Path, double GameSeconds)
{
	if (FAudioDevice* Device = World ? World->GetAudioDeviceRaw() : nullptr)
	{
		Device->UnregisterSubmixBufferListener(StaticCastSharedRef<FLFMixRecorder>(AsShared()), Device->GetMainSubmixObject());
	}
	FScopeLock L(&Lock);
	const double Seconds = Rate > 0 && Channels > 0 ? double(Samples.Num()) / (double(Rate) * Channels) : 0.0;
	const bool bOk = Seconds > 0.0 && FFileHelper::SaveArrayToFile(MakeWav(Samples, Rate, Channels), *Path);
	UE_LOG(LogTemp, Display, TEXT("CAPTURE audio: %s %.3f s for a %.3f s run, %d Hz, %d channels, %d buffers, %d holes"),
		bOk ? TEXT("wrote") : TEXT("FAILED"), Seconds, GameSeconds, Rate, Channels, Buffers, Holes);
	return bOk;
}

void FLFMixRecorder::OnNewSubmixBuffer(const USoundSubmix* OwningSubmix, float* AudioData, int32 NumSamples, int32 InNumChannels,
	const int32 InSampleRate, double AudioClock)
{
	if (!AudioData || NumSamples <= 0 || InNumChannels <= 0 || InSampleRate <= 0)
	{
		return;
	}
	FScopeLock L(&Lock);
	if (Rate == 0)
	{
		Rate = InSampleRate;
		Channels = InNumChannels;
		Samples.Reserve(Rate * Channels * 90);
	}
	if (InSampleRate != Rate || InNumChannels != Channels)
	{
		return;   // a device swap in mid-run; it would show up as a short wav
	}
	const int32 Frames = NumSamples / Channels;
	if (const int32 Hole = HoleSamples(AudioClock, NextClock, Frames, Rate, Channels))
	{
		Samples.AddZeroed(Hole);
		++Holes;
	}
	NextClock = AudioClock + double(Frames) / Rate;
	Samples.Append(AudioData, NumSamples);
	++Buffers;
}

const FString& FLFMixRecorder::GetListenerName() const
{
	static const FString Name(TEXT("LFMixRecorder"));
	return Name;
}

int32 FLFMixRecorder::HoleSamples(double Clock, double Expected, int32 Frames, int32 Rate, int32 Channels)
{
	const double Gap = Clock - Expected;
	if (Expected < 0.0 || Gap < 0.5 * Frames / Rate || Gap > 600.0)
	{
		return 0;
	}
	return FMath::RoundToInt32(Gap * Rate) * Channels;
}

TArray<uint8> FLFMixRecorder::MakeWav(const TArray<float>& In, int32 Rate, int32 Channels)
{
	TArray<uint8> Out;
	const uint32 Data = uint32(In.Num()) * 2;
	Out.Reserve(44 + Data);
	auto Text = [&Out](const char* S) { Out.Append(reinterpret_cast<const uint8*>(S), 4); };
	auto U32 = [&Out](uint32 V) { for (int32 i = 0; i < 4; ++i) { Out.Add(uint8(V >> (8 * i))); } };
	auto U16 = [&Out](uint16 V) { Out.Add(uint8(V)); Out.Add(uint8(V >> 8)); };
	Text("RIFF"); U32(36 + Data); Text("WAVE");
	Text("fmt "); U32(16); U16(1); U16(uint16(Channels)); U32(uint32(Rate)); U32(uint32(Rate * Channels * 2)); U16(uint16(Channels * 2)); U16(16);
	Text("data"); U32(Data);
	for (const float V : In)
	{
		U16(uint16(int16(FMath::RoundToInt32(FMath::Clamp(V, -1.f, 1.f) * 32767.f))));
	}
	return Out;
}

void FLFMixRecorder::PlayBeep(UWorld* World, double GameSeconds)
{
	constexpr int32 BeepRate = 48000;
	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>();
	Wave->SetSampleRate(BeepRate);
	Wave->NumChannels = 1;
	Wave->Duration = 0.1f;
	TArray<int16> Pcm;
	for (int32 i = 0; i < BeepRate / 10; ++i)
	{
		Pcm.Add(int16(16000.0 * FMath::Sin(2.0 * UE_DOUBLE_PI * 1000.0 * i / BeepRate)));
	}
	Wave->QueueAudio(reinterpret_cast<const uint8*>(Pcm.GetData()), Pcm.Num() * 2);
	UGameplayStatics::PlaySound2D(World, Wave);
	UE_LOG(LogTemp, Display, TEXT("CAPTURE beep t=%.3f"), GameSeconds);
}
