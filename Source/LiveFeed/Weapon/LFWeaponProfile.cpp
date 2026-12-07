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

ULFPistolProfile::ULFPistolProfile()
{
	DisplayName = TEXT("LF-9 duty pistol, 9 mm 124 gr");

	// Ballistics: 124 gr at 350 m/s = 2.81 N*s from the bullet. Gas ~0.35 N*s: 0.667 g of powder at 1.5 x muzzle velocity
	// (SAAMI/Hatcher handgun factor). Total ~3.16 N*s; with 0.945 kg loaded: ~3.35 m/s and ~5.3 J free recoil.
	BulletMassGrams = 8.04f;
	MuzzleVelocityMps = 350.f;
	PowderMassGrams = 0.667f;
	GasVelocityFactor = 1.5f;
	FirearmMassKg = 0.945f;

	// Short-recoil locked breech (estimate): a small push while the bullet is in the barrel, the main hit when the
	// slide bottoms out on the frame (~16-20 ms), a small forward tap as it returns into battery (~45 ms).
	Pulses.Reset();
	auto AddPulse = [this](float StartMs, float DurationMs, float Fraction)
	{
		FLFRecoilPulse& P = Pulses.AddDefaulted_GetRef();
		P.StartMs = StartMs;
		P.DurationMs = DurationMs;
		P.ImpulseFraction = Fraction;
	};
	AddPulse(0.f, 1.f, 0.40f);
	AddPulse(16.f, 4.f, 0.66f);
	AddPulse(44.f, 2.f, -0.06f);

	CyclicRateRPM = 1300.f;        // the slide (46 ms) is the real limit; select-fire versions run 1,100-1,200 rpm
	bSemiAuto = true;
	MagazineCapacity = 17;
	bChamberPlusOne = true;
	SpareMagazines = 2;            // double pouch on the duty belt
	CartridgeMassGrams = 11.5f;
	SlideTravelCm = 3.f;
	SlideCycleMs = 46.f;
	SlideRearwardFraction = 0.4f;
	TacticalReloadSeconds = 2.2f;  // estimate, trained officer
	EmptyReloadSeconds = 2.6f;     // estimate, includes the slide release

	// Flip: 6 deg two-handed calm, peak at 70 ms, back within 10% 120 ms after the peak. Stressed: 12 deg / 400 ms.
	// One-handed: 20 deg / 1.7 s (Mantis averages, spec).
	MuzzleRiseDeg = 6.f;
	PeakMs = 70.f;
	PassiveDampingRatio = 0.55f;
	ReturnMs = 120.f;
	StressedRiseMultiplier = 2.f;
	StressedReturnMs = 400.f;
	OneHandedRiseMultiplier = 20.f / 6.f;
	OneHandedReturnMs = 1700.f;
	OneHandedSwayMultiplier = 2.f;
	RearwardCm = 1.5f;             // estimate
	RecoveryMs = 190.f;            // unused in two-stage mode
	RiseSpread = 0.25f;
	YawBiasDeg = 0.74f;            // 6 deg x tan(7 deg): the measured ~7 deg recoil angle, to the strong (right) side
	YawSpreadDeg = 0.6f;
	CameraKickFraction = 0.025f;   // ~0.15 deg flinch: the real clips show no chest-cam jolt from pistol fire
	CameraLinearFraction = 0.f;

	// Sway (mrad RMS). No stock: postural and breathing ~1.75x the rifle's, side to side a bit larger than vertical.
	// Measured barrel tremor bands: 2.6 Hz vertical, 4.1 Hz lateral, 8.8 Hz vertical, 9.4 Hz lateral.
	auto Band = [](float Hz, float Q, float Pitch, float Yaw, float Exertion, float ExertionHz = 1.f)
	{
		FLFSwayBand B;
		B.FrequencyHz = Hz; B.Q = Q; B.RmsMradPitch = Pitch; B.RmsMradYaw = Yaw;
		B.ExertionMultiplier = Exertion; B.ExertionFrequencyMultiplier = ExertionHz;
		return B;
	};
	SwayBands = {
		Band(0.55f, 0.6f, 2.0f, 2.6f, 1.8f),            // postural drift
		Band(0.25f, 6.f, 1.4f, 0.2f, 3.0f, 2.6f),       // breathing
		Band(2.6f, 2.f, 0.55f, 0.f, 2.2f),              // low tremor, vertical
		Band(4.1f, 2.f, 0.f, 0.75f, 2.2f),              // low tremor, lateral
		Band(8.8f, 3.f, 0.30f, 0.f, 2.2f),              // physiological tremor, vertical
		Band(9.4f, 3.f, 0.f, 0.40f, 2.2f) };            // physiological tremor, lateral
	PulseMrad = 0.35f;
	UnsettledSwayMultiplier = 1.8f;
	SettleSeconds = 2.f;

	// Flash: short barrel, fast powder, LE duty loads with suppressant. Small, orange-white, 1 frame.
	FlashDurationMs = 1.8f;
	FlashPeakLumens = 5000.f;
	FlashColorTempK = 2300.f;
	FlashSizeCm = 14.f;
	SecondaryFlashChance = 0.35f;
	SecondaryFlashScale = 3.f;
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
