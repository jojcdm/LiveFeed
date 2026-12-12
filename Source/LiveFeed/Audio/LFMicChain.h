// LIVE FEED - the body-worn camera's recording chain, one mono sample at a time: capsule and wind filter (150 Hz high-pass),
// grille (treble shelf, about -10 dB above 3 kHz), self-noise, a slow level control that lifts quiet scenes, a fast one that a
// shot drives down, the recorder's ceiling, and the codec's 15.5 kHz limit. Figures: BWC_REFERENCE.md section 4.
// A shot: the level control needs ~12 ms to react, so the first milliseconds hit the ceiling and clip; then everything,
// the shot's own tail included, drops by up to DuckDb and comes back over about a second.
// Plain C++ with no engine types, so the same code also runs in an offline tool on the synthesised clips.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

struct FLFMicChainSettings
{
	float PreGainDb = 15.f;        // voices are mixed 12 dB down, so a shot has headroom to overload the capsule; 3 dB for the engine's centre pan
	float HighPassHz = 150.f;
	float ShelfHz = 3000.f;
	float ShelfDb = -10.f;
	float LowPassHz = 15500.f;
	float SelfNoiseDb = -55.f;     // RMS, before the slow level control (which can lift it by SlowMaxDb)
	float Ceiling = 0.765f;        // real Axon clips: loud events stop at 0.76-0.77 of full scale
	float ClipMs = 12.f;           // how long an overload passes before the fast control reacts
	float DuckDb = 16.f;
	float DuckHoldMs = 90.f;
	float DuckReleaseMs = 330.f;   // time constant: ~1 s until it is inaudible
	float SlowTargetDb = -29.f;
	float SlowMaxDb = 6.f;
	float SlowMinDb = -5.f;
};

class FLFMicChain
{
public:
	void Init(double InRate, const FLFMicChainSettings& In)
	{
		S = In;
		Rate = InRate;
		Hp.HighPass(S.HighPassHz, 0.7071, Rate);
		Shelf.HighShelf(S.ShelfHz, S.ShelfDb, Rate);
		NoiseLp.LowPass(7000.0, 0.5, Rate);
		const double Q[4] = { 0.5098, 0.6013, 0.9, 2.5629 };   // 8th-order Butterworth
		for (int i = 0; i < 4; ++i) { Codec[i].LowPass(std::min<double>(S.LowPassHz, Rate * 0.45), Q[i], Rate); }
		Pre = Db(S.PreGainDb);
		Noise = Db(S.SelfNoiseDb) * 1.9;                       // white noise of +/-1 is 0.577 RMS, and the filter takes some
		SlowLevel = std::pow(10.0, (S.SlowTargetDb - 4.0) / 10.0);
		SlowDb = 4.0; Env = 0.0; Over = 0.0; Duck = 0.0; Hold = 0.0; Count = 0; DuckGain = 1.0; SlowGain = Db(SlowDb);
	}

	float Process(float In)
	{
		double X = Shelf.Step(Hp.Step(double(In) * Pre));
		Seed = Seed * 1664525u + 1013904223u;
		X += NoiseLp.Step((double(Seed >> 8) / 8388608.0 - 1.0) * Noise);
		// The slow control follows the scene, not single bangs: loud input counts as no more than -24 dBFS.
		SlowLevel += (std::min(X * X, 0.004) - SlowLevel) / (1.3 * Rate);
		X *= SlowGain;
		// Overload detector: instant up, 60 ms down.
		Env = std::max(std::fabs(X), Env * EnvDecay());
		if ((++Count & 15) == 0) { Control(16.0 / Rate); }
		X *= DuckGain;
		const double C = S.Ceiling, Knee = C * 0.85, A = std::fabs(X);
		if (A > Knee) { X = (X < 0 ? -1.0 : 1.0) * std::min(C, Knee + (C - Knee) * std::tanh((A - Knee) / (C - Knee))); }
		for (FBiquad& B : Codec) { X = B.Step(X); }
		return float(std::max(-0.79, std::min(0.79, X)));      // -2 dBFS, whatever the codec filter rings up to
	}

	double GetDuckDb() const { return Duck; }
	double GetSlowDb() const { return SlowDb; }

private:
	struct FBiquad
	{
		double B0 = 1, B1 = 0, B2 = 0, A1 = 0, A2 = 0, Z1 = 0, Z2 = 0;
		double Step(double X) { const double Y = B0 * X + Z1; Z1 = B1 * X - A1 * Y + Z2; Z2 = B2 * X - A2 * Y; return Y; }
		void Set(double b0, double b1, double b2, double a0, double a1, double a2)
		{
			B0 = b0 / a0; B1 = b1 / a0; B2 = b2 / a0; A1 = a1 / a0; A2 = a2 / a0; Z1 = Z2 = 0;
		}
		void LowPass(double F, double Q, double R)
		{
			const double W = 6.283185307179586 * F / R, C = std::cos(W), Al = std::sin(W) / (2 * Q);
			Set((1 - C) / 2, 1 - C, (1 - C) / 2, 1 + Al, -2 * C, 1 - Al);
		}
		void HighPass(double F, double Q, double R)
		{
			const double W = 6.283185307179586 * F / R, C = std::cos(W), Al = std::sin(W) / (2 * Q);
			Set((1 + C) / 2, -(1 + C), (1 + C) / 2, 1 + Al, -2 * C, 1 - Al);
		}
		void HighShelf(double F, double GainDb, double R)
		{
			const double A = std::pow(10.0, GainDb / 40.0), W = 6.283185307179586 * F / R, C = std::cos(W);
			const double K = 2 * std::sqrt(A) * std::sin(W) / 2 * std::sqrt(2.0);
			Set(A * ((A + 1) + (A - 1) * C + K), -2 * A * ((A - 1) + (A + 1) * C), A * ((A + 1) + (A - 1) * C - K),
				(A + 1) - (A - 1) * C + K, 2 * ((A - 1) - (A + 1) * C), (A + 1) - (A - 1) * C - K);
		}
	};

	static double Db(double V) { return std::pow(10.0, V / 20.0); }
	double EnvDecay() { if (EnvK == 0.0) { EnvK = std::exp(-1.0 / (0.06 * Rate)); } return EnvK; }

	void Control(double Dt)
	{
		const double OverDb = 20.0 * std::log10(std::max(Env, 1e-9) / S.Ceiling);
		const double Want = std::max(0.0, std::min<double>(S.DuckDb, (OverDb - 1.0) * 1.6));
		Over = OverDb > 1.0 ? Over + Dt : 0.0;
		if (Want > Duck && Over * 1000.0 >= S.ClipMs)
		{
			Duck += (Want - Duck) * (1.0 - std::exp(-Dt / 0.003));
			Hold = S.DuckHoldMs / 1000.0;
		}
		else if (Hold > 0.0) { Hold -= Dt; }
		else { Duck *= std::exp(-Dt * 1000.0 / S.DuckReleaseMs); }
		DuckGain = Db(-Duck);
		const double Aim = std::max<double>(S.SlowMinDb, std::min<double>(S.SlowMaxDb, S.SlowTargetDb - 10.0 * std::log10(SlowLevel + 1e-12)));
		const double Step = (Aim > SlowDb ? 2.5 : 3.0) * Dt;
		SlowDb += std::max(-Step, std::min(Step, Aim - SlowDb));
		SlowGain = Db(SlowDb);
	}

	FLFMicChainSettings S;
	double Rate = 48000.0;
	FBiquad Hp, Shelf, NoiseLp, Codec[4];
	double Pre = 1, Noise = 0, SlowLevel = 0, SlowDb = 0, SlowGain = 1, Env = 0, EnvK = 0, Over = 0, Duck = 0, DuckGain = 1, Hold = 0;
	uint32_t Seed = 20261211u;
	unsigned Count = 0;
};
