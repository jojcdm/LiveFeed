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
	BulletDiameterMm = 9.02f;
	DragCoefficient = 0.29f;   // round-nose FMJ, subsonic: 350 -> ~326 m/s at 50 m
	CoreHardness = 1.f;
	TumbleFactor = 1.f;        // round nose: stays nose-on in tissue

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

	// Flip (retuned 2026-12-07 after player feedback that the recoil felt stiff): an average officer, two-handed and
	// calm, flips ~9 deg (the old 6 deg was a trained shooter with a crush grip), peaking ~40 ms after the shot (real
	// handgun flip is fast and violent; the old peak was 70 ms). The return is underdamped: the muzzle swings ~1.5 deg
	// below the aim point and wobbles before settling (~0.25 s in all). Stressed: ~14 deg. One-handed: ~20 deg, 1.7 s.
	MuzzleRiseDeg = 9.f;
	PeakMs = 40.f;
	PassiveDampingRatio = 0.55f;
	ReturnMs = 80.f;               // peak to first back within 10% of it
	ReturnDampingRatio = 0.5f;
	StressedRiseMultiplier = 14.f / 9.f;
	StressedReturnMs = 300.f;
	OneHandedRiseMultiplier = 20.f / 9.f;
	OneHandedReturnMs = 1700.f;
	OneHandedSwayMultiplier = 2.f;
	RearwardCm = 4.f;              // hands and gun come back toward the chest 3-5 cm, elbows giving
	RecoveryMs = 190.f;            // unused in two-stage mode
	RiseSpread = 0.2f;
	YawBiasDeg = 0.8f;             // the measured ~7 deg recoil angle, to the strong (right) side
	YawSpreadDeg = 0.6f;           // so 0.2-1.4 deg of yaw per shot
	RollBiasDeg = 1.f;             // cant 1-3 deg either way of a slight bias
	RollSpreadDeg = 1.5f;
	CameraKickFraction = 0.f;
	CameraFlinchDeg = 0.45f;       // the chest barely moves in real footage, but it does move
	CameraFlinchRollDeg = 0.2f;
	CameraShakeDeg = 0.15f;
	CameraLinearFraction = 0.f;

	// Sway (mrad RMS; 1 deg = 17.5 mrad). Retuned 2026-12-08 after player feedback that the aimed gun looked dead still:
	// the hold now shakes visibly. Peaks run ~2.5x RMS, so: slow postural drift; breathing (a cycle, below); arm drift
	// across 1-4 Hz peaking 0.3-0.6 deg; 8-10 Hz physiological tremor peaking 0.15-0.25 deg. Everything roughly
	// doubles at full exertion (after a sprint), and the first ~2 s of a fresh hold are 1.8x until it settles.
	auto Band = [](float Hz, float Q, float Pitch, float Yaw, float Exertion, float ExertionHz = 1.f)
	{
		FLFSwayBand B;
		B.FrequencyHz = Hz; B.Q = Q; B.RmsMradPitch = Pitch; B.RmsMradYaw = Yaw;
		B.ExertionMultiplier = Exertion; B.ExertionFrequencyMultiplier = ExertionHz;
		return B;
	};
	SwayBands = {
		Band(0.55f, 0.6f, 1.6f, 2.0f, 1.8f),            // postural drift
		Band(1.8f, 1.2f, 2.2f, 2.6f, 2.0f),             // arm drift, 1-4 Hz
		Band(8.8f, 3.f, 1.5f, 0.f, 2.0f),               // physiological tremor, vertical
		Band(9.4f, 3.f, 0.f, 1.6f, 2.0f) };             // physiological tremor, lateral
	PulseMrad = 0.35f;
	UnsettledSwayMultiplier = 1.8f;
	SettleSeconds = 2.f;
	// Breathing is a regular cycle rather than a noise band (same RMS as the old 0.25 Hz band): 15 breaths/min at rest,
	// up to 39/min and 2.2x deeper right after a sprint. Holding the aim past 20 s tires the arms: sway grows to 1.6x over
	// the next 40 s and is gone again ~2 s after lowering the gun.
	BreathCycleMradPitch = 2.2f;
	BreathCycleMradYaw = 0.4f;
	BreathsPerMinuteRest = 15.f;
	BreathsPerMinuteMax = 39.f;
	BreathExertionMultiplier = 2.2f;
	ArmFatigueStartSeconds = 20.f;
	ArmFatigueRampSeconds = 40.f;
	ArmFatigueMaxMultiplier = 1.6f;
	ArmFatigueRecoverySeconds = 2.f;

	// Flash: short barrel, fast powder, LE duty loads with suppressant. Small, orange-white, 1 frame.
	FlashDurationMs = 1.8f;
	FlashPeakLumens = 5000.f;
	FlashColorTempK = 2300.f;
	FlashSizeCm = 14.f;
	SecondaryFlashChance = 0.1f;   // 0.35 -> 0.1 (S2-60): duty loads vary less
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
