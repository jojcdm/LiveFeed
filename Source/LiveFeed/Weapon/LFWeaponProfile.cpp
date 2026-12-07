#include "Weapon/LFWeaponProfile.h"

ULFWeaponProfile::ULFWeaponProfile()
{
	// AR-15 direct impingement (estimate from carrier/buffer timing at ~800 rpm): ballistic + gas pulse,
	// buffer bottoming out ~25 ms, carrier slamming forward into battery ~75 ms.
	auto AddPulse = [this](float StartMs, float DurationMs, float Fraction)
	{
		FLFRecoilPulse& P = Pulses.AddDefaulted_GetRef();
		P.StartMs = StartMs;
		P.DurationMs = DurationMs;
		P.ImpulseFraction = Fraction;
	};
	AddPulse(0.f, 3.f, 0.72f);
	AddPulse(24.f, 5.f, 0.36f);
	AddPulse(74.f, 4.f, -0.08f);

	// Rifle, standing unsupported, rested trained officer (mrad RMS).
	// Postural drift 0.1-1.8 Hz, breathing 0.22-0.3 Hz, physiological tremor 8-12 Hz.
	FLFSwayBand Postural;
	Postural.FrequencyHz = 0.55f; Postural.Q = 0.6f;
	Postural.RmsMradPitch = 1.25f; Postural.RmsMradYaw = 1.40f;
	Postural.ExertionMultiplier = 1.8f;

	FLFSwayBand Breathing;
	Breathing.FrequencyHz = 0.25f; Breathing.Q = 6.f;
	Breathing.RmsMradPitch = 0.80f; Breathing.RmsMradYaw = 0.12f;
	Breathing.ExertionMultiplier = 3.0f; Breathing.ExertionFrequencyMultiplier = 2.6f;

	FLFSwayBand Tremor;
	Tremor.FrequencyHz = 10.f; Tremor.Q = 3.f;
	Tremor.RmsMradPitch = 0.25f; Tremor.RmsMradYaw = 0.25f;
	Tremor.ExertionMultiplier = 2.2f;

	SwayBands = { Postural, Breathing, Tremor };
}

float ULFWeaponProfile::ComputeFreeRecoilImpulse() const
{
	const float Bullet = BulletMassGrams * 0.001f * MuzzleVelocityMps;
	const float Gas = PowderMassGrams * 0.001f * MuzzleVelocityMps * GasVelocityFactor;
	return Bullet + Gas;
}

float ULFWeaponProfile::ComputeFreeRecoilVelocity() const
{
	return ComputeFreeRecoilImpulse() / FMath::Max(FirearmMassKg, 0.01f);
}

float ULFWeaponProfile::ComputeFreeRecoilEnergy() const
{
	const float V = ComputeFreeRecoilVelocity();
	return 0.5f * FirearmMassKg * V * V;
}
