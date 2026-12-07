#include "Weapon/LFWeaponDynamicsComponent.h"

#include "Weapon/LFWeaponProfile.h"

namespace LFWeaponSim
{
	constexpr double Dt = 0.001;              // 1 kHz fixed step
	constexpr double SampleRate = 1.0 / Dt;
	constexpr double MradToDeg = 0.0572958;
	constexpr double WalkSpeed = 150.0;       // cm/s at which "moving" sway is fully reached
	constexpr double ShotLifetime = 2.0;      // s after which a shot no longer pushes

	// Heartbeat (ballistocardiographic kick): fast systolic rise, slower decay.
	double BeatShape(double T)
	{
		return (1.0 - FMath::Exp(-T / 0.025)) * FMath::Exp(-T / 0.18);
	}
	const double BeatPeak = []()
	{
		double Peak = 0.0;
		for (double T = 0.0; T < 0.5; T += 0.0005) { Peak = FMath::Max(Peak, BeatShape(T)); }
		return Peak;
	}();
}

ULFWeaponDynamicsComponent::ULFWeaponDynamicsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

const ULFWeaponProfile& ULFWeaponDynamicsComponent::GetProfile() const
{
	return Profile ? *Profile.Get() : *GetDefault<ULFWeaponProfile>();
}

void ULFWeaponDynamicsComponent::SetProfile(ULFWeaponProfile* InProfile)
{
	Profile = InProfile;
	SetSeed(Seed);
}

void ULFWeaponDynamicsComponent::SetSeed(int32 InSeed)
{
	Seed = InSeed;
	Random.Initialize(Seed);
	SimTime = 0.0;
	Remainder = 0.0;
	NextShotTime = 0.0;
	Shots.Reset();
	Back = BackVel = Rise = RiseVel = Side = SideVel = 0.0;
	SwayPitchMrad = SwayYawMrad = 0.0;
	HeartPhase = Random.FRand();
	TimeSinceBeat = 10.0;
	Exertion = 0.f;
	MoveBlend = 0.f;
	Bands.Reset();
	Calibrate();
}

float ULFWeaponDynamicsComponent::GetHeartRate() const
{
	const ULFWeaponProfile& P = GetProfile();
	return FMath::Lerp(P.RestingHeartRate, P.MaxHeartRate, Exertion);
}

double ULFWeaponDynamicsComponent::PulseForce(double Age) const
{
	const ULFWeaponProfile& P = GetProfile();
	const double J = P.ComputeFreeRecoilImpulse();
	double F = 0.0;
	for (const FLFRecoilPulse& Pulse : P.Pulses)
	{
		const double S = Pulse.StartMs * 0.001;
		const double D = FMath::Max(Pulse.DurationMs, 0.2f) * 0.001;
		if (Age >= S && Age <= S + D)
		{
			// Half-sine force whose area equals this pulse's share of the impulse.
			F += Pulse.ImpulseFraction * J * (UE_DOUBLE_PI / (2.0 * D)) * FMath::Sin(UE_DOUBLE_PI * (Age - S) / D);
		}
	}
	return F;
}

void ULFWeaponDynamicsComponent::Calibrate()
{
	const ULFWeaponProfile& P = GetProfile();
	Zeta = P.DampingRatio;
	// Settling time to 2% of a damped oscillator ~ 4 / (zeta * omega).
	Omega = 4.f / (FMath::Max(Zeta, 0.2f) * FMath::Max(P.RecoveryMs, 30.f) * 0.001f);

	// Unit response of one shot (same dynamics on every axis); its peak calibrates the gains.
	double X = 0.0, V = 0.0, Peak = 0.0;
	for (double T = 0.0; T < 1.5; T += LFWeaponSim::Dt)
	{
		const double A = PulseForce(T) - 2.0 * Zeta * Omega * V - Omega * Omega * X;
		V += A * LFWeaponSim::Dt;
		X += V * LFWeaponSim::Dt;
		Peak = FMath::Max(Peak, FMath::Abs(X));
	}
	Peak = FMath::Max(Peak, 1e-9);
	LinearGain = P.RearwardCm / Peak;
	PitchGain = P.MuzzleRiseDeg / Peak;

	Bands.SetNum(P.SwayBands.Num());
	for (int32 i = 0; i < Bands.Num(); ++i)
	{
		DesignBand(i, P.SwayBands[i].FrequencyHz);
	}
}

void ULFWeaponDynamicsComponent::DesignBand(int32 Index, float FrequencyHz)
{
	// RBJ band-pass, 0 dB peak gain. Keeps filter memory so retuning (breathing speeding up) is seamless.
	const FLFSwayBand& Band = GetProfile().SwayBands[Index];
	const double W0 = 2.0 * UE_DOUBLE_PI * FMath::Clamp(FrequencyHz, 0.02f, 40.f) / LFWeaponSim::SampleRate;
	const double Alpha = FMath::Sin(W0) / (2.0 * FMath::Max(Band.Q, 0.3f));
	const double A0 = 1.0 + Alpha;
	for (FBiquad* B : { &Bands[Index].Pitch, &Bands[Index].Yaw })
	{
		B->B0 = Alpha / A0;
		B->B1 = 0.0;
		B->B2 = -Alpha / A0;
		B->A1 = -2.0 * FMath::Cos(W0) / A0;
		B->A2 = (1.0 - Alpha) / A0;
	}
	Bands[Index].DesignedHz = FrequencyHz;
}

void ULFWeaponDynamicsComponent::SetHoldState(float Speed2D, bool bCrouched, bool bSprinting)
{
	bIsCrouched = bCrouched;
	bIsSprinting = bSprinting;
	const float Target = FMath::Clamp(Speed2D / float(LFWeaponSim::WalkSpeed), 0.f, 1.f);
	MoveBlend = FMath::FInterpTo(MoveBlend, Target, 1.f / 60.f, 4.f);
}

bool ULFWeaponDynamicsComponent::TryFire()
{
	if (SimTime + 1e-6 < NextShotTime)
	{
		return false;
	}
	const ULFWeaponProfile& P = GetProfile();
	NextShotTime = SimTime + 60.0 / FMath::Max(P.CyclicRateRPM, 1.f);

	FLFShotInfo Info;
	Info.TimeSeconds = SimTime;
	Info.AimDeviation = GetAimDeviation();   // the bullet leaves before this shot's recoil moves the gun
	Info.FlashDurationMs = P.FlashDurationMs;
	Info.FlashPeakLumens = P.FlashPeakLumens;
	Info.FlashColorTempK = P.FlashColorTempK;
	Info.FlashSizeCm = P.FlashSizeCm;
	Info.bSecondaryFlash = Random.FRand() < P.SecondaryFlashChance;
	Info.SecondaryFlashScale = P.SecondaryFlashScale;

	FShot& Shot = Shots.AddDefaulted_GetRef();
	Shot.StartTime = SimTime;
	Shot.PitchScale = (1.f + Random.FRandRange(-P.RiseSpread, P.RiseSpread)) * FMath::Lerp(1.f, P.MovingRiseMultiplier, MoveBlend);
	Shot.YawDeg = P.YawBiasDeg + Random.FRandRange(-P.YawSpreadDeg, P.YawSpreadDeg);

	OnShot.Broadcast(Info);
	return true;
}

void ULFWeaponDynamicsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AdvanceSimulation(DeltaTime);
}

void ULFWeaponDynamicsComponent::AdvanceSimulation(float DeltaTime)
{
	if (!FMath::IsFinite(DeltaTime) || DeltaTime <= 0.f)
	{
		return;
	}
	if (Bands.Num() != GetProfile().SwayBands.Num())
	{
		Calibrate();
	}
	Remainder += FMath::Min(DeltaTime, 0.25f);
	while (Remainder >= LFWeaponSim::Dt - 1e-9)
	{
		Remainder -= LFWeaponSim::Dt;
		StepOnce();
	}
}

void ULFWeaponDynamicsComponent::StepOnce()
{
	using namespace LFWeaponSim;
	const ULFWeaponProfile& P = GetProfile();

	// ---- Exertion and heart rate ----
	if (bIsSprinting)
	{
		Exertion = FMath::Min(1.f, Exertion + float(Dt) / P.ExertionBuildSeconds);
	}
	else
	{
		Exertion = FMath::Max(0.f, Exertion - float(Dt) / P.ExertionRecoverySeconds);
	}

	// ---- Recoil: superposed shot pulses into damped springs ----
	const double RecoveryScale = FMath::Lerp(1.0, double(P.MovingRecoveryMultiplier), double(MoveBlend));
	const double W = Omega / RecoveryScale;
	const double Keep = W / Omega;   // keeps the peak at the calibrated value when recovery slows
	double FBack = 0.0, FRise = 0.0, FSide = 0.0;
	for (int32 i = Shots.Num() - 1; i >= 0; --i)
	{
		const double Age = SimTime - Shots[i].StartTime;
		if (Age > ShotLifetime)
		{
			Shots.RemoveAtSwap(i);
			continue;
		}
		const double F = PulseForce(Age) * Keep;
		FBack += F;
		FRise += F * Shots[i].PitchScale;
		FSide += F * (Shots[i].YawDeg / FMath::Max(P.MuzzleRiseDeg, 0.01f));
	}
	auto Integrate = [W, this](double& X, double& V, double F)
	{
		const double A = F - 2.0 * Zeta * W * V - W * W * X;
		V += A * Dt;
		X += V * Dt;
	};
	Integrate(Back, BackVel, FBack);
	Integrate(Rise, RiseVel, FRise);
	Integrate(Side, SideVel, FSide);

	// ---- Hold sway ----
	const double Scale = FMath::Lerp(1.0, double(P.MovingSwayMultiplier), double(MoveBlend))
		* (bIsCrouched ? P.CrouchSwayMultiplier : 1.0);
	double SwayP = 0.0, SwayY = 0.0;
	for (int32 i = 0; i < Bands.Num(); ++i)
	{
		const FLFSwayBand& Band = P.SwayBands[i];
		const float Hz = Band.FrequencyHz * FMath::Lerp(1.f, Band.ExertionFrequencyMultiplier, Exertion);
		if (FMath::Abs(Hz - Bands[i].DesignedHz) > 0.01f * Band.FrequencyHz)
		{
			DesignBand(i, Hz);
		}
		// White noise through a 0 dB band-pass has variance pi*f0/(Q*fs): normalise to the band's RMS.
		const double Norm = 1.0 / FMath::Sqrt(UE_DOUBLE_PI * Hz / (FMath::Max(Band.Q, 0.3f) * SampleRate));
		const double BandScale = Scale * FMath::Lerp(1.0, double(Band.ExertionMultiplier), double(Exertion)) * Norm;
		// Box-Muller pair: one sample per axis.
		const double U1 = FMath::Max(double(Random.FRand()), 1e-12);
		const double U2 = Random.FRand();
		const double Rad = FMath::Sqrt(-2.0 * FMath::Loge(U1));
		SwayP += Bands[i].Pitch.Step(Rad * FMath::Cos(2.0 * UE_DOUBLE_PI * U2)) * Band.RmsMradPitch * BandScale;
		SwayY += Bands[i].Yaw.Step(Rad * FMath::Sin(2.0 * UE_DOUBLE_PI * U2)) * Band.RmsMradYaw * BandScale;
	}

	// Heartbeat kick (pitch, a little yaw).
	HeartPhase += GetHeartRate() / 60.0 * Dt;
	TimeSinceBeat += Dt;
	if (HeartPhase >= 1.0)
	{
		HeartPhase -= 1.0;
		TimeSinceBeat = 0.0;
	}
	const double Beat = P.PulseMrad * FMath::Lerp(1.0, 2.2, double(Exertion)) * BeatShape(TimeSinceBeat) / BeatPeak;
	SwayPitchMrad = SwayP + Beat;
	SwayYawMrad = SwayY + Beat * 0.2;

	SimTime += Dt;
}

FRotator ULFWeaponDynamicsComponent::GetAimDeviation() const
{
	return FRotator(Rise * PitchGain + SwayPitchMrad * LFWeaponSim::MradToDeg,
		Side * PitchGain + SwayYawMrad * LFWeaponSim::MradToDeg, 0.0);
}

FTransform ULFWeaponDynamicsComponent::GetWeaponOffset() const
{
	return FTransform(GetAimDeviation(), FVector(-Back * LinearGain, 0.0, 0.0));
}

FRotator ULFWeaponDynamicsComponent::GetCameraKick() const
{
	const float F = GetProfile().CameraKickFraction;
	return FRotator(Rise * PitchGain * F, Side * PitchGain * F, 0.0);
}

float ULFWeaponDynamicsComponent::GetCameraKickBackCm() const
{
	return float(Back * LinearGain * GetProfile().CameraLinearFraction);
}
