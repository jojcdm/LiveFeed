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
	Back = BackVel = Rise = RiseVel = Side = SideVel = Roll = RollVel = 0.0;
	bReturnPhase = true;
	SwayPitchMrad = SwayYawMrad = 0.0;
	MoveSwayP[0] = MoveSwayP[1] = MoveSwayY[0] = MoveSwayY[1] = 0.0;
	HeartPhase = Random.FRand();
	TimeSinceBeat = 10.0;
	Exertion = 0.f;
	BreathPhase = Random.FRand();
	AimHoldSeconds = 0.f;
	MoveBlend = 0.f;
	Unsettled = 1.f;
	Bands.Reset();
	Calibrate();
	ResetAmmo();
}

void ULFWeaponDynamicsComponent::ResetAmmo()
{
	const ULFWeaponProfile& P = GetProfile();
	RoundsInMag = P.MagazineCapacity;
	bChambered = false;
	if (P.bChamberPlusOne)
	{
		bChambered = true;     // loaded with a full magazine, then topped off: 17+1
	}
	else if (RoundsInMag > 0)
	{
		--RoundsInMag;
		bChambered = true;
	}
	bSlideLocked = false;
	SlideStartTime = -100.0;
	SpareMags.Init(P.MagazineCapacity, P.SpareMagazines);
}

bool ULFWeaponDynamicsComponent::IsInBattery() const
{
	const ULFWeaponProfile& P = GetProfile();
	return !bSlideLocked && SimTime - SlideStartTime >= P.SlideCycleMs * 0.001 - 1e-6;
}

float ULFWeaponDynamicsComponent::GetSlideOffsetCm() const
{
	const ULFWeaponProfile& P = GetProfile();
	if (P.SlideTravelCm <= 0.f || P.SlideCycleMs <= 0.f)
	{
		return 0.f;
	}
	const double Cycle = P.SlideCycleMs * 0.001;
	const double Rear = Cycle * P.SlideRearwardFraction;
	const double Age = SimTime - SlideStartTime;
	if (Age < 0.0)
	{
		return bSlideLocked ? P.SlideTravelCm : 0.f;
	}
	if (Age < Rear)
	{
		return P.SlideTravelCm * float(FMath::SmoothStep(0.0, 1.0, Age / Rear));
	}
	if (bSlideLocked)
	{
		return P.SlideTravelCm;
	}
	if (Age < Cycle)
	{
		return P.SlideTravelCm * float(1.0 - FMath::SmoothStep(0.0, 1.0, (Age - Rear) / (Cycle - Rear)));
	}
	return 0.f;
}

bool ULFWeaponDynamicsComponent::CanReload() const
{
	int32 Best = 0;
	for (int32 Mag : SpareMags) { Best = FMath::Max(Best, Mag); }
	return Best > RoundsInMag;
}

FString ULFWeaponDynamicsComponent::GetReloadBlockReason() const
{
	if (CanReload())
	{
		return FString();
	}
	if (SpareMags.Num() == 0)
	{
		return TEXT("no spare magazines (pouches empty)");
	}
	return RoundsInMag >= GetProfile().MagazineCapacity ? TEXT("magazine already full")
		: TEXT("spare magazines no fuller than the one in the gun");
}

void ULFWeaponDynamicsComponent::Reload()
{
	if (!CanReload())
	{
		return;
	}
	int32 BestIndex = 0;
	for (int32 i = 1; i < SpareMags.Num(); ++i)
	{
		if (SpareMags[i] > SpareMags[BestIndex]) { BestIndex = i; }
	}
	const int32 NewMag = SpareMags[BestIndex];
	SpareMags.RemoveAt(BestIndex);
	if (RoundsInMag > 0)
	{
		SpareMags.Add(RoundsInMag);   // tactical: the partial magazine goes back in the pouch; an empty one is dropped
	}
	RoundsInMag = NewMag;
	if (bInfiniteMagazines)
	{
		// Range: fresh full magazines back in the pouches (a partial one goes in the range box, not the pouch).
		SpareMags.Init(GetProfile().MagazineCapacity, FMath::Max(GetProfile().SpareMagazines, 1));
	}
	if (!bChambered && RoundsInMag > 0)
	{
		// Slide release (or rack): strips a round into the chamber.
		--RoundsInMag;
		bChambered = true;
	}
	if (bSlideLocked)
	{
		bSlideLocked = false;
		// The slide runs forward from the locked position: show only the forward half of a cycle.
		const ULFWeaponProfile& P = GetProfile();
		SlideStartTime = SimTime - P.SlideCycleMs * 0.001 * P.SlideRearwardFraction;
	}
}

float ULFWeaponDynamicsComponent::GetBreathsPerMinute() const
{
	const ULFWeaponProfile& P = GetProfile();
	return FMath::Lerp(P.BreathsPerMinuteRest, FMath::Max(P.BreathsPerMinuteMax, P.BreathsPerMinuteRest), Exertion);
}

float ULFWeaponDynamicsComponent::GetArmFatigue() const
{
	const ULFWeaponProfile& P = GetProfile();
	if (P.ArmFatigueStartSeconds <= 0.f)
	{
		return 0.f;
	}
	const float T = FMath::Clamp((AimHoldSeconds - P.ArmFatigueStartSeconds) / FMath::Max(P.ArmFatigueRampSeconds, 1.f), 0.f, 1.f);
	return T * T * (3.f - 2.f * T);   // creeps in, then levels off
}

double ULFWeaponDynamicsComponent::BreathShape(double Phase)
{
	// Inhale over 40% of the cycle (muzzle lifts), exhale over 45%, then a 15% pause at the bottom. Raised-cosine
	// segments, shifted to zero mean and scaled to unit RMS (mean 0.425, RMS about it 0.3717).
	double S = 0.0;
	if (Phase < 0.4)
	{
		S = 0.5 - 0.5 * FMath::Cos(UE_DOUBLE_PI * Phase / 0.4);
	}
	else if (Phase < 0.85)
	{
		S = 0.5 + 0.5 * FMath::Cos(UE_DOUBLE_PI * (Phase - 0.4) / 0.45);
	}
	return (S - 0.425) / 0.37165;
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
	if (P.PeakMs > 0.f)
	{
		// Two-stage: find the passive wrist/elbow stiffness that puts the peak at PeakMs (the peak comes earlier
		// as stiffness rises), then calibrate the gains on that peak. The return spring starts from rest at the peak.
		ZetaPassive = FMath::Clamp(P.PassiveDampingRatio, 0.2f, 1.5f);
		const double Target = P.PeakMs * 0.001;
		double Lo = 1.0, Hi = 400.0, PeakT = 0.0;
		for (int32 It = 0; It < 40; ++It)
		{
			const double Mid = 0.5 * (Lo + Hi);
			SimulatePassivePeak(Mid, ZetaPassive, PeakT);
			(PeakT > Target ? Lo : Hi) = Mid;
		}
		OmegaPassive = 0.5 * (Lo + Hi);
		Peak = SimulatePassivePeak(OmegaPassive, ZetaPassive, PeakT);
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

double ULFWeaponDynamicsComponent::LastPulseEnd() const
{
	// The pushes that drive the gun up. A forward tap (the slide returning to battery) can land after the peak.
	double End = 0.0;
	for (const FLFRecoilPulse& Pulse : GetProfile().Pulses)
	{
		if (Pulse.ImpulseFraction > 0.f)
		{
			End = FMath::Max(End, double(Pulse.StartMs + FMath::Max(Pulse.DurationMs, 0.2f)) * 0.001);
		}
	}
	return End;
}

double ULFWeaponDynamicsComponent::ReturnTau(double Z)
{
	static double CachedZ = -1.0, CachedTau = 3.89;
	if (FMath::Abs(Z - CachedZ) > 1e-6)
	{
		double X = 1.0, V = 0.0, T = 0.0;
		constexpr double H = 0.0005;
		while (X > 0.1 && T < 50.0)
		{
			V += (-2.0 * Z * V - X) * H;
			X += V * H;
			T += H;
		}
		CachedZ = Z;
		CachedTau = T;
	}
	return CachedTau;
}

double ULFWeaponDynamicsComponent::SimulatePassivePeak(double W, double Z, double& OutPeakTime) const
{
	const double PushEnd = LastPulseEnd();
	double X = 0.0, V = 0.0;
	OutPeakTime = 0.0;
	for (double T = 0.0; T < 1.0; T += LFWeaponSim::Dt)
	{
		const double A = PulseForce(T) - 2.0 * Z * W * V - W * W * X;
		V += A * LFWeaponSim::Dt;
		X += V * LFWeaponSim::Dt;
		if (T > PushEnd && V <= 0.0)
		{
			OutPeakTime = T;
			return X;
		}
	}
	OutPeakTime = 1.0;
	return X;
}

double ULFWeaponDynamicsComponent::ReturnOmega() const
{
	// From rest at the peak, back within 10% of it after w*t = ReturnTau(damping) (3.89 when critically damped).
	const ULFWeaponProfile& P = GetProfile();
	double Ms = P.ReturnMs;
	if (P.StressedReturnMs > 0.f)
	{
		Ms = FMath::Lerp(Ms, double(P.StressedReturnMs), double(Exertion));
	}
	if (bOneHanded && P.OneHandedReturnMs > 0.f)
	{
		Ms = FMath::Max(Ms, double(P.OneHandedReturnMs));
	}
	Ms *= FMath::Lerp(1.0, double(P.MovingRecoveryMultiplier), double(MoveBlend));
	return ReturnTau(FMath::Clamp(double(P.ReturnDampingRatio), 0.2, 1.5)) / (FMath::Max(Ms, 10.0) * 0.001);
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
	// Needs a round in the chamber, the slide home, and the cyclic rate (open-bolt / rifle bolt timing).
	if (SimTime + 1e-6 < NextShotTime || !bChambered || !IsInBattery())
	{
		return false;
	}
	const ULFWeaponProfile& P = GetProfile();
	NextShotTime = SimTime + 60.0 / FMath::Max(P.CyclicRateRPM, 1.f);

	// The gun gets lighter with every round fired: same impulse, slightly more flip (v = J / m).
	const float FullLoad = float(P.GetFullLoad());
	const float CurrentMass = FMath::Max(P.FirearmMassKg - P.CartridgeMassGrams * 0.001f * (FullLoad - GetRoundsLoaded()), 0.1f);
	const float MassScale = P.FirearmMassKg / CurrentMass;

	// Fire the chambered round; the slide cycles and strips the next one, or locks back on an empty magazine.
	bChambered = false;
	SlideStartTime = SimTime;
	if (RoundsInMag > 0)
	{
		--RoundsInMag;
		bChambered = true;
	}
	else if (P.SlideCycleMs > 0.f)
	{
		bSlideLocked = true;
	}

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
	const float HoldScale = FMath::Lerp(1.f, P.StressedRiseMultiplier, Exertion) * (bOneHanded ? P.OneHandedRiseMultiplier : 1.f);
	Shot.PitchScale = (1.f + Random.FRandRange(-P.RiseSpread, P.RiseSpread)) * FMath::Lerp(1.f, P.MovingRiseMultiplier, MoveBlend)
		* HoldScale * MassScale;
	Shot.YawDeg = (P.YawBiasDeg + Random.FRandRange(-P.YawSpreadDeg, P.YawSpreadDeg)) * HoldScale * MassScale;
	Shot.RollDeg = (P.RollBiasDeg + Random.FRandRange(-P.RollSpreadDeg, P.RollSpreadDeg)) * HoldScale * MassScale;
	Shot.ShakePhase = Random.FRandRange(0.f, 2.f * PI);
	bReturnPhase = false;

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
	const bool bTwoStage = P.PeakMs > 0.f;
	const double RecoveryScale = FMath::Lerp(1.0, double(P.MovingRecoveryMultiplier), double(MoveBlend));
	double W = Omega / RecoveryScale;
	double Z = Zeta;
	double Keep = W / Omega;   // keeps the peak at the calibrated value when recovery slows
	bool bPushing = false;
	const double PushEnd = bTwoStage ? LastPulseEnd() : 0.0;
	if (bTwoStage)
	{
		for (const FShot& S : Shots) { bPushing |= SimTime - S.StartTime <= PushEnd; }
		// Until the peak the wrist and elbow give passively; after it the shooter's return spring takes over and
		// stays on (an underdamped return swings back up through the aim point without re-entering the passive stage).
		if (!bPushing && !bReturnPhase && RiseVel <= 0.0)
		{
			bReturnPhase = true;
		}
		const bool bRising = bPushing || !bReturnPhase;
		W = bRising ? OmegaPassive : ReturnOmega();
		Z = bRising ? ZetaPassive : FMath::Clamp(double(P.ReturnDampingRatio), 0.2, 1.5);
		Keep = 1.0;
	}
	double FBack = 0.0, FRise = 0.0, FSide = 0.0, FRoll = 0.0;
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
		FRoll += F * (Shots[i].RollDeg / FMath::Max(P.MuzzleRiseDeg, 0.01f));
	}
	if (bTwoStage && bReturnPhase && !bPushing)
	{
		// After the peak the shooter's return spring sets the angle. The slide's forward tap (a negative pulse) still
		// nudges the gun forward, but it no longer speeds the muzzle down: in this soft spring it would halve the return.
		FRise = FSide = FRoll = 0.0;
	}
	auto Integrate = [W, Z](double& X, double& V, double F)
	{
		const double A = F - 2.0 * Z * W * V - W * W * X;
		V += A * Dt;
		X += V * Dt;
	};
	Integrate(Back, BackVel, FBack);
	Integrate(Rise, RiseVel, FRise);
	Integrate(Side, SideVel, FSide);
	Integrate(Roll, RollVel, FRoll);

	// ---- Hold sway ----
	// Settling: a steady aimed hold calms the sway over SettleSeconds; moving or lowering the gun unsettles it.
	if (bAiming && MoveBlend < 0.2f)
	{
		Unsettled *= float(FMath::Exp(-Dt * 3.0 / FMath::Max(P.SettleSeconds, 0.2f)));
	}
	else
	{
		Unsettled = FMath::Min(1.f, Unsettled + float(Dt) / 0.3f);
	}
	// Moving and an unsettled hold disturb the slow parts of the hold (posture, arm drift), not physiological tremor.
	// 2026-12-08 (player feedback "running with the gun aimed glitches"): these used to scale every band, so walking or
	// running with the gun up multiplied the 9 Hz tremor ~8x (moving 2.2 x unsettled 1.8 x exertion 2) into a visible
	// buzz (the gun's yaw jerked 1.5-1.8 deg per frame^2 against 0.5 standing). Now they fade out from 3 Hz to 7 Hz;
	// tremor still grows with exertion (its own ExertionMultiplier), with crouching and one-handed.
	// The extra (moving x unsettled) part is also low-passed at 3 Hz: a 1.8 Hz band-pass of Q 1.2 still has a wide
	// high-frequency skirt, and scaling it ~4x put that skirt back in as frame-to-frame jerk.
	const double MotionScale = FMath::Lerp(1.0, double(P.MovingSwayMultiplier), double(MoveBlend))
		* (1.0 + (P.UnsettledSwayMultiplier - 1.0) * Unsettled);
	const double StanceScale = (bIsCrouched ? P.CrouchSwayMultiplier : 1.0) * (bOneHanded ? P.OneHandedSwayMultiplier : 1.0);
	const double Scale = MotionScale * StanceScale;
	double SwayP = 0.0, SwayY = 0.0, ExtraP = 0.0, ExtraY = 0.0;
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
		const double MotionShare = 1.0 - FMath::SmoothStep(3.0, 7.0, double(Band.FrequencyHz));
		const double BandScale = StanceScale * FMath::Lerp(1.0, double(Band.ExertionMultiplier), double(Exertion)) * Norm;
		const double ExtraScale = (MotionScale - 1.0) * MotionShare;
		// Box-Muller pair: one sample per axis.
		const double U1 = FMath::Max(double(Random.FRand()), 1e-12);
		const double U2 = Random.FRand();
		const double Rad = FMath::Sqrt(-2.0 * FMath::Loge(U1));
		const double BP = Bands[i].Pitch.Step(Rad * FMath::Cos(2.0 * UE_DOUBLE_PI * U2)) * Band.RmsMradPitch * BandScale;
		const double BY = Bands[i].Yaw.Step(Rad * FMath::Sin(2.0 * UE_DOUBLE_PI * U2)) * Band.RmsMradYaw * BandScale;
		SwayP += BP;
		SwayY += BY;
		ExtraP += BP * ExtraScale;
		ExtraY += BY * ExtraScale;
	}
	{
		const double A = 1.0 - FMath::Exp(-2.0 * UE_DOUBLE_PI * 3.0 * Dt);
		MoveSwayP[0] += A * (ExtraP - MoveSwayP[0]); MoveSwayP[1] += A * (MoveSwayP[0] - MoveSwayP[1]);
		MoveSwayY[0] += A * (ExtraY - MoveSwayY[0]); MoveSwayY[1] += A * (MoveSwayY[0] - MoveSwayY[1]);
		SwayP += MoveSwayP[1];
		SwayY += MoveSwayY[1];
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

	// Breathing cycle: faster and deeper with exertion.
	BreathPhase += GetBreathsPerMinute() / 60.0 * Dt;
	BreathPhase -= FMath::FloorToDouble(BreathPhase);
	const double BreathDepth = Scale * FMath::Lerp(1.0, double(P.BreathExertionMultiplier), double(Exertion));
	const double Breath = BreathShape(BreathPhase) * BreathDepth;

	// Arm fatigue: a long aimed hold slowly grows the sway; lowering the gun rests the arms.
	if (bAiming)
	{
		AimHoldSeconds += float(Dt);
	}
	else
	{
		AimHoldSeconds *= float(FMath::Exp(-Dt * 3.0 / FMath::Max(P.ArmFatigueRecoverySeconds, 0.1f)));
	}
	const double Fatigue = 1.0 + (P.ArmFatigueMaxMultiplier - 1.0) * GetArmFatigue();

	SwayPitchMrad = (SwayP + Breath * P.BreathCycleMradPitch) * Fatigue + Beat;
	SwayYawMrad = (SwayY + Breath * P.BreathCycleMradYaw) * Fatigue + Beat * 0.2;

	SimTime += Dt;
}

FRotator ULFWeaponDynamicsComponent::GetAimDeviation() const
{
	return FRotator(Rise * PitchGain + SwayPitchMrad * LFWeaponSim::MradToDeg,
		Side * PitchGain + SwayYawMrad * LFWeaponSim::MradToDeg, 0.0);
}

FRotator ULFWeaponDynamicsComponent::GetSwayDeviation() const
{
	return FRotator(SwayPitchMrad * LFWeaponSim::MradToDeg, SwayYawMrad * LFWeaponSim::MradToDeg, 0.0);
}

FTransform ULFWeaponDynamicsComponent::GetWeaponOffset() const
{
	FRotator R = GetAimDeviation();
	R.Roll = GetCantDeg();
	return FTransform(R, FVector(-Back * LinearGain, 0.0, 0.0));
}

float ULFWeaponDynamicsComponent::GetCantDeg() const
{
	return float(Roll * PitchGain);
}

FRotator ULFWeaponDynamicsComponent::GetCameraKick() const
{
	const ULFWeaponProfile& P = GetProfile();
	if (P.CameraFlinchDeg <= 0.f)
	{
		const float F = P.CameraKickFraction;
		return FRotator(Rise * PitchGain * F, Side * PitchGain * F, 0.0);
	}
	// The body flinches with the gun (scaled so the calm peak flip gives CameraFlinchDeg), rolls a little with its cant,
	// and the chest takes a quick ~30 Hz shake that is gone in about two frames.
	const double Flip = Rise * PitchGain / FMath::Max(P.MuzzleRiseDeg, 0.01f);
	FRotator K(Flip * P.CameraFlinchDeg, Side * PitchGain / FMath::Max(P.MuzzleRiseDeg, 0.01f) * P.CameraFlinchDeg,
		FMath::Sign(Roll) * FMath::Min(FMath::Abs(Flip), 2.0) * P.CameraFlinchRollDeg);
	if (P.CameraFlinchSeconds > 0.f)
	{
		// A short jolt of its own per shot: up, and rolled to a side picked by the shot's shake phase.
		K = FRotator::ZeroRotator;
		for (const FShot& S : Shots)
		{
			const double Age = SimTime - S.StartTime;
			if (Age >= 0.0 && Age < P.CameraFlinchSeconds)
			{
				// No two jolts alike: 25% either way.
				const double B = FMath::Sin(UE_DOUBLE_PI * Age / P.CameraFlinchSeconds) * (1.0 + 0.25 * FMath::Sin(S.ShakePhase * 5.0));
				K.Pitch += B * P.CameraFlinchDeg;
				K.Yaw += 0.35 * B * P.CameraFlinchDeg * FMath::Cos(S.ShakePhase * 3.0);
				K.Roll += B * P.CameraFlinchRollDeg * (FMath::Sin(S.ShakePhase) >= 0.0 ? 1.0 : -1.0);
			}
			if (Age >= 0.0 && Age < 2.0)
			{
				// The chest rocks back and needs a third of a second to come forward again: a fast string adds up (S2-21).
				K.Pitch += 0.3 * P.CameraFlinchDeg * (1.0 - FMath::Exp(-Age / 0.03)) * FMath::Exp(-Age / 0.3);
			}
		}
	}
	for (const FShot& S : Shots)
	{
		const double Age = SimTime - S.StartTime;
		if (Age >= 0.0 && Age < 0.15)
		{
			const double A = P.CameraShakeDeg * FMath::Exp(-Age / 0.025);
			const double Ph = 2.0 * UE_DOUBLE_PI * 30.0 * Age + S.ShakePhase;
			K.Pitch += A * FMath::Sin(Ph);
			K.Yaw += 0.6 * A * FMath::Cos(Ph * 1.3);
			K.Roll += 0.5 * A * FMath::Sin(Ph * 0.8 + 1.0);
		}
	}
	return K;
}

float ULFWeaponDynamicsComponent::GetCameraKickBackCm() const
{
	return float(Back * LinearGain * GetProfile().CameraLinearFraction);
}
