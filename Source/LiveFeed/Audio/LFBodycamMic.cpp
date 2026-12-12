#include "Audio/LFBodycamMic.h"

std::atomic<int32> FLFBodycamMic::Blocks{ 0 };

void FLFBodycamMic::OnPresetChanged()
{
	GET_EFFECT_SETTINGS(LFBodycamMic);
	FLFMicChainSettings S;
	S.DuckDb = Settings.DuckDb;
	S.SelfNoiseDb = Settings.SelfNoiseDb;
	Chain.Init(Rate > 0.f ? Rate : 48000.f, S);
}

void FLFBodycamMic::OnProcessAudio(const FSoundEffectSubmixInputData& InData, FSoundEffectSubmixOutputData& OutData)
{
	++Blocks;
	const float* In = InData.AudioBuffer->GetData();
	float* Out = OutData.AudioBuffer->GetData();
	const int32 InCh = InData.NumChannels, OutCh = OutData.NumChannels;
	for (int32 f = 0; f < InData.NumFrames; ++f)
	{
		float X = 0.f;
		for (int32 c = 0; c < InCh; ++c) { X += In[f * InCh + c]; }
		const float Y = Chain.Process(X / FMath::Max(InCh, 1));   // one capsule
		for (int32 c = 0; c < OutCh; ++c) { Out[f * OutCh + c] = Y; }
	}
}
