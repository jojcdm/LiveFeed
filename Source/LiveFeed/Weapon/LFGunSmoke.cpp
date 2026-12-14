#include "Weapon/LFGunSmoke.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
// LF13: soften dense overlapping foreground particles.
namespace LF13Mist
{
static TAutoConsoleVariable<float> Amount(TEXT("lf.Smoke13"), 1.f,
    TEXT("Foreground diffusion. 0 uses the original opacity, 1 full."));
static float Weight(UWorld* World)
{
    const float Factor = FMath::Clamp(Amount.GetValueOnGameThread(),0.f,1.f);
    return World ? Factor : 0.f;   // everywhere: a rule by the map's name breaks with the next map
}
static float Apply(float Base, const FLFSmokeSim::FPuff& Puff, float Mix, float Distance)
{
    if (Mix<=0.f || Base<=0.f || Puff.Kind==FLFSmokeSim::EKind::Dust) return Base;
    const float Near = 1.f-FMath::SmoothStep(85.f,260.f,Distance);
    const float Thin = FMath::SmoothStep(.065f,.42f,Puff.Age);
    const float Load = FMath::SmoothStep(.008f,.065f,Base);
    const float Reduction = Puff.Kind==FLFSmokeSim::EKind::Haze ? .22f :
        (.46f+.22f*Thin+.21f*Load) * (.93f+.07f*FMath::Clamp(Puff.Seed,0.f,1.f));
    return Base*(1.f-Mix*Near*Reduction);
}
}

#include "Suspect/LF12Timing.h"

#include "Components/SpotLightComponent.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

// ---------------------------------------------------------------------------------------------------------------
// Simulation

FLFSmokeSim::FPuff& FLFSmokeSim::Add(EKind Kind)
{
	const ULFGunSmokeSettings& Set = S();
	if (Kind == EKind::Haze && NumHaze() >= Set.MaxHazePuffs)
	{
		const int32 Oldest = Puffs.IndexOfByPredicate([](const FPuff& P) { return P.Kind == EKind::Haze; });
		if (Oldest != INDEX_NONE)
		{
			Puffs.RemoveAt(Oldest);
		}
	}
	if (Puffs.Num() >= Set.MaxPuffs)
	{
		Puffs.RemoveAt(0);
	}
	FPuff& P = Puffs.AddDefaulted_GetRef();
	P.Kind = Kind;
	P.Seed = Random.FRand();
	P.Spin = Random.FRandRange(0.f, 360.f);
	P.SpinRate = Random.FRandRange(0.25f, 1.f) * Set.SpinDegPerSecond * (Random.FRand() < 0.5f ? -1.f : 1.f);
	return P;
}

int32 FLFSmokeSim::NumHaze() const
{
	int32 N = 0;
	for (const FPuff& P : Puffs)
	{
		N += P.Kind == EKind::Haze ? 1 : 0;
	}
	return N;
}

void FLFSmokeSim::EmitShot(const FVector& Muzzle, const FVector& BoreDir, const FVector& Port, const FVector& PortDir)
{
	const ULFGunSmokeSettings& Set = S();
	const FVector Bore = BoreDir.GetSafeNormal();
	const float LifeK = LifeScale();
	for (int32 i = 0; i < Set.JetPuffs; ++i)
	{
		FPuff& P = Add(EKind::Plume);
		// Spread the puffs a little along the first centimetres of the jet so the plume reads as one cone.
		P.Pos = Muzzle + Bore * Random.FRandRange(0.f, 10.f) + Random.VRand() * 0.6f;
		const FVector Dir = Random.VRandCone(Bore, FMath::DegreesToRadians(Set.JetConeDeg));
		P.Vel = Dir * Random.FRandRange(Set.JetSpeedMin, Set.JetSpeedMax);
		P.DragSeconds = Set.JetDragSeconds;
		P.Size0 = Set.JetStartSizeCm * Random.FRandRange(0.75f, 1.35f);
	// LF12 separates wispy edges from the slower, denser core.
        P.Vel *= .84f + .32f * P.Seed;
        P.DragSeconds *= 1.18f - .36f * P.Seed;
		P.Growth = Set.GrowthCmPerSqrtSecond * Vary();
		P.MaxSize = Set.MaxPuffSizeCm * Vary();
		P.Opacity = Set.PuffOpacity * Random.FRandRange(0.7f, 1.3f);
		P.Life = Set.LifeSecondsIndoor * LifeK * Vary();
	}
	// The bloom: big, slow, faint puffs thrown wide around the muzzle; they spread to a soft cloud ~0.6 m across.
	for (int32 i = 0; i < Set.BloomPuffs; ++i)
	{
		FPuff& P = Add(EKind::Plume);
		P.Pos = Muzzle + Bore * Random.FRandRange(2.f, 8.f) + Random.VRand() * 2.f;
		const FVector Dir = Random.VRandCone(Bore, FMath::DegreesToRadians(Set.BloomConeDeg));
		P.Vel = Dir * Random.FRandRange(Set.BloomSpeedMin, Set.BloomSpeedMax);
		P.DragSeconds = Set.BloomDragSeconds;
		P.Size0 = Set.BloomStartSizeCm * Random.FRandRange(0.8f, 1.2f);
		P.Growth = Set.BloomGrowthCmPerSqrtSecond * Vary();
		P.MaxSize = Set.BloomMaxSizeCm * Vary();
		P.Opacity = Set.BloomOpacity * Random.FRandRange(0.7f, 1.3f) * (.68f + .38f * P.Seed);
		P.Life = Set.LifeSecondsIndoor * LifeK * Vary();
	}
	// The lit puff: one denser, slower puff just past the muzzle.
	for (int32 i = 0; i < Set.LitPuffs; ++i)
	{
		FPuff& P = Add(EKind::Plume);
		P.Pos = Muzzle + Bore * Random.FRandRange(4.f, 10.f);
		P.Vel = Random.VRandCone(Bore, FMath::DegreesToRadians(15.f)) * Random.FRandRange(60.f, 140.f);
		P.DragSeconds = 0.12f;
		P.Size0 = Set.LitPuffStartSizeCm * Random.FRandRange(0.85f, 1.15f);
		P.Growth = Set.LitPuffGrowthCmPerSqrtSecond * Vary();
		P.MaxSize = Set.LitPuffMaxSizeCm * Vary();
		P.Opacity = Random.FRandRange(Set.LitPuffOpacityMin, FMath::Max(Set.LitPuffOpacityMin, Set.LitPuffOpacityMax));
		P.Life = Random.FRandRange(Set.LitPuffLifeMin, FMath::Max(Set.LitPuffLifeMin, Set.LitPuffLifeMax));
	}
	// The blast blows away whatever the barrel was threading.
	EndThread(0);
	EndThread(1);
	const FVector PDir = PortDir.GetSafeNormal();
	for (int32 i = 0; i < Set.PortPuffs; ++i)
	{
		FPuff& P = Add(EKind::Plume);
		P.Pos = Port;
		P.Vel = Random.VRandCone(PDir, FMath::DegreesToRadians(25.f)) * Set.PortSpeed * Random.FRandRange(0.6f, 1.2f);
		P.DragSeconds = 0.08f;
		P.Size0 = Set.PortStartSizeCm * Random.FRandRange(0.8f, 1.25f);
		P.Growth = Set.GrowthCmPerSqrtSecond * 0.6f;
		P.MaxSize = Set.MaxPuffSizeCm * 0.6f;
		P.Opacity = Set.PortOpacity;
		P.Life = Set.LifeSecondsIndoor * LifeK * Random.FRandRange(0.5f, 0.9f);
	}
	if (bIndoor)
	{
		for (int32 i = 0; i < Set.HazePuffsPerShot; ++i)
		{
			FPuff& P = Add(EKind::Haze);
			// Spread along the lane ahead and around the shooter; each haze puff has its own buoyancy (Seed): some climb
			// to the layer under the ceiling, some hang around the lane.
			P.Pos = Muzzle + Bore * Random.FRandRange(20.f, 160.f) + Random.VRand() * 40.f;
			P.Vel = FVector::ZeroVector;
			P.DragSeconds = 1.f;
			P.Size0 = Set.HazeStartSizeCm;
			P.Growth = Set.HazeGrowthCmPerSqrtSecond;
			P.MaxSize = Set.HazeMaxSizeCm;
			P.Opacity = Set.HazeOpacity;
			P.Life = Set.HazeLifeSeconds * Random.FRandRange(0.8f, 1.2f);
		}
	}
}

void FLFSmokeSim::EmitImpact(const FVector& Pos, const FVector& Normal, float Strength, float SizeScale, float ConeScale, float SpeedScale)
{
	const ULFGunSmokeSettings& Set = S();
	const FVector N = Normal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	const int32 Count = FMath::Max(1, FMath::RoundToInt(Set.ImpactPuffs * FMath::Clamp(Strength, 0.f, 3.f)));
	for (int32 i = 0; i < Count; ++i)
	{
		FPuff& P = Add(EKind::Dust);
		P.Pos = Pos + N * 1.5f;
		// A jet: the fast powder goes straight out in a thin spike, the slow rest spreads round the hole (S3-06).
		const float Fast = FMath::Square((i + Random.FRand()) / Count);
		P.Vel = Random.VRandCone(N, FMath::DegreesToRadians(Set.ImpactConeDeg * ConeScale * FMath::Lerp(1.9f, 0.45f, Fast)))
			* FMath::Lerp(Set.ImpactSpeedMin, Set.ImpactSpeedMax, Fast) * SpeedScale;
		P.DragSeconds = Set.ImpactDragSeconds;
		P.Size0 = Set.ImpactStartSizeCm * SizeScale * Random.FRandRange(0.7f, 1.3f);
		P.Growth = Set.ImpactGrowthCmPerSqrtSecond * SizeScale * Random.FRandRange(0.8f, 1.2f);
		P.MaxSize = Set.ImpactMaxSizeCm * SizeScale;
		P.Opacity = Set.ImpactOpacity * FMath::Min(Strength, 1.f);
		P.Life = Set.ImpactLifeSeconds * Random.FRandRange(0.75f, 1.25f);
	}
}

void FLFSmokeSim::EmitWisp(const FVector& Pos, const FVector& Dir, float Strength)
{
	const ULFGunSmokeSettings& Set = S();
	FPuff& P = Add(EKind::Plume);
	P.Pos = Pos + Random.VRand() * 0.3f;
	P.Vel = Dir.GetSafeNormal() * 8.f + FVector(0.f, 0.f, Set.RiseSpeed);
	P.DragSeconds = Set.BuoyancySeconds;
	P.Size0 = Set.WispStartSizeCm * Random.FRandRange(0.8f, 1.2f);
	P.Growth = Set.GrowthCmPerSqrtSecond * 0.45f;
	P.MaxSize = Set.MaxPuffSizeCm * 0.4f;
	P.Opacity = Set.WispOpacity * FMath::Clamp(Strength, 0.f, 3.f);
	P.Life = Set.WispLifeSeconds * LifeScale() * Random.FRandRange(0.8f, 1.2f);
}

void FLFSmokeSim::FeedThread(int32 Source, const FVector& Pos, float Strength, float Dt)
{
	const ULFGunSmokeSettings& Set = S();
	FStrand* Open = Strands.FindByPredicate([Source](const FStrand& St) { return St.Source == Source && St.bOpen; });
	// A jump (holstered, teleported, a very fast swing) breaks the strand: start a new one.
	if (Open && Open->Nodes.Num() > 0 && FVector::DistSquared(Open->Nodes.Last().Pos, Pos) > FMath::Square(15.f))
	{
		Open->bOpen = false;
		Open = nullptr;
	}
	if (!Open)
	{
		Open = &Strands.AddDefaulted_GetRef();
		Open->Source = Source;
		Open->SinceNode = UE_BIG_NUMBER;
	}
	Open->SinceNode += Dt;
	const float Every = 1.f / FMath::Max(Set.ThreadNodesPerSecond, 1.f);
	if (Open->SinceNode < Every && Open->Nodes.Num() > 0)
	{
		return;
	}
	Open->SinceNode = 0.f;
	FNode& N = Open->Nodes.AddDefaulted_GetRef();
	N.Pos = Pos;
	N.Life = Set.ThreadLifeSeconds * (bIndoor ? 1.f : FMath::Max(Set.OutdoorLifeScale, 0.7f)) * Random.FRandRange(0.9f, 1.1f);
	N.Opacity = Set.ThreadOpacity * FMath::Clamp(Strength, 0.f, 2.f);
}

void FLFSmokeSim::EndThread(int32 Source)
{
	for (FStrand& St : Strands)
	{
		if (St.Source == Source)
		{
			St.bOpen = false;
		}
	}
}

int32 FLFSmokeSim::NumThreadNodes() const
{
	int32 N = 0;
	for (const FStrand& St : Strands)
	{
		N += St.Nodes.Num();
	}
	return N;
}

float FLFSmokeSim::ThreadWidthOf(const FNode& N) const
{
	return S().ThreadWidthCm + S().ThreadWidenCmPerSecond * N.Age;
}

float FLFSmokeSim::ThreadAlphaOf(const FNode& N) const
{
	// Fades in over the first few hundredths of a second (so the source doesn't show a hard tip) and thins out along
	// the strand as it rises and widens.
	const float In = FMath::Clamp(N.Age / 0.06f, 0.f, 1.f);
	const float Out = FMath::Pow(FMath::Clamp(1.f - N.Age / FMath::Max(N.Life, 0.01f), 0.f, 1.f), 1.4f);
	const float Dilute = S().ThreadWidthCm / FMath::Max(ThreadWidthOf(N), S().ThreadWidthCm);
	return N.Opacity * In * Out * Dilute * S().GunSmokeOpacityScale;
}

void FLFSmokeSim::StepThreads(float Dt)
{
	const ULFGunSmokeSettings& Set = S();
	for (int32 s = Strands.Num() - 1; s >= 0; --s)
	{
		FStrand& St = Strands[s];
		for (FNode& N : St.Nodes)
		{
			N.Age += Dt;
			// Hot thread gas: no inertia worth keeping, it goes where the air takes it. Laminar first, then the small
			// eddies take over and curl it into loops; the big swirl of the room moves the whole strand.
			const float Turb = FMath::SmoothStep(0.f, FMath::Max(Set.ThreadLaminarSeconds, 0.01f), N.Age);
			const FVector V = Air + FVector(0.f, 0.f, Set.ThreadRiseSpeed * CeilingRoom(N.Pos.Z, 10.f))
				+ Swirl(N.Pos) * (0.4f + 0.6f * Turb)
				+ Curl(N.Pos, Set.ThreadCurlScaleCm, Set.ThreadCurlSpeed, Set.TurbulenceHz * 2.f, 3.7f) * Turb;
			N.Pos += V * Dt;
		}
		// Nodes die oldest first.
		int32 Dead = 0;
		while (Dead < St.Nodes.Num() && St.Nodes[Dead].Age >= St.Nodes[Dead].Life)
		{
			++Dead;
		}
		if (Dead > 0)
		{
			St.Nodes.RemoveAt(0, Dead, EAllowShrinking::No);
		}
		if (!St.bOpen && St.Nodes.Num() == 0)
		{
			Strands.RemoveAt(s);
		}
	}
}

float FLFSmokeSim::CeilingRoom(float Z, float Gap) const
{
	if (CeilingZ >= UE_BIG_NUMBER * 0.5f)
	{
		return 1.f;
	}
	// Full rise until 60 cm below the layer, none at the layer (and a gentle push back down above it).
	return FMath::Clamp((CeilingZ - Gap - Z) / 60.f, -0.5f, 1.f);
}

float FLFSmokeSim::SizeOf(const FPuff& P) const
{
	return FMath::Min(P.MaxSize, P.Size0 + P.Growth * FMath::Sqrt(FMath::Max(P.Age, 0.f)));
}

float FLFSmokeSim::AlphaOf(const FPuff& P) const
{
	const float FadeIn = FMath::Max(S().FadeInSeconds, 0.001f);
	// Plume smoke is unseen while the muzzle flash and its light are up (the gas is the flash then): a puff lit by a
	// 4000 cd light a few cm away read as a soft white orb round the muzzle (Saved/Batch_Flash2).
	const float Hidden = P.Kind == EKind::Plume ? S().PlumeHiddenSeconds : 0.f;
	const float In = P.Kind == EKind::Haze ? FMath::SmoothStep(0.f, P.Life * 0.25f, P.Age)
		: P.Kind == EKind::Plume ? LF12::Mist(P.Age, Hidden, FadeIn, P.Seed)
        : (P.Age < Hidden ? 0.f : FMath::Min((P.Age - Hidden) / FadeIn + 0.35f, 1.f));
	const float Out = 1.f - FMath::SmoothStep(P.Life * 0.45f, P.Life, P.Age);
	// The same smoke spread over a bigger card is thinner.
	const float Dilute = P.Kind == EKind::Haze ? 1.f : FMath::Sqrt(P.Size0 / FMath::Max(SizeOf(P), P.Size0));
	return P.Opacity * In * Out * Dilute * (P.Kind == EKind::Dust ? 1.f : S().GunSmokeOpacityScale);
}

float FLFSmokeSim::SpinOf(const FPuff& P) const
{
	// The turn slows as the puff spreads and mixes (time constant ~1.2 s).
	constexpr float Tau = 1.2f;
	return P.Spin + P.SpinRate * Tau * (1.f - FMath::Exp(-P.Age / Tau));
}

FVector FLFSmokeSim::Swirl(const FVector& Pos) const
{
	const ULFGunSmokeSettings& Set = S();
	return Curl(Pos, Set.TurbulenceScaleCm, Set.TurbulenceSpeed, Set.TurbulenceHz, 0.f);
}

FVector FLFSmokeSim::Curl(const FVector& Pos, float ScaleCm, float Speed, float Hz, float Seed) const
{
	// Curl noise: velocity = curl of a smooth vector potential (three Perlin fields), so it has no sources or sinks
	// and nearby puffs move together. The potential drifts slowly through time (Hz).
	if (Speed <= 0.f)
	{
		return FVector::ZeroVector;
	}
	const float Inv = 1.f / FMath::Max(ScaleCm, 0.5f);
	const FVector Q = Pos * Inv + FVector(Seed * 17.3f, Seed * -9.1f, SimTime * Hz);
	const FVector O1(31.4f, 7.7f, 2.9f), O2(-12.1f, 45.3f, 19.6f), O3(5.5f, -27.8f, 63.2f);
	auto Psi = [&](const FVector& X) { return FVector(FMath::PerlinNoise3D(X + O1), FMath::PerlinNoise3D(X + O2), FMath::PerlinNoise3D(X + O3)); };
	constexpr float H = 0.05f;
	const FVector Dx = (Psi(Q + FVector(H, 0, 0)) - Psi(Q - FVector(H, 0, 0))) / (2.f * H);
	const FVector Dy = (Psi(Q + FVector(0, H, 0)) - Psi(Q - FVector(0, H, 0))) / (2.f * H);
	const FVector Dz = (Psi(Q + FVector(0, 0, H)) - Psi(Q - FVector(0, 0, H))) / (2.f * H);
	const FVector C(Dy.Z - Dz.Y, Dz.X - Dx.Z, Dx.Y - Dy.X);
	// Perlin gradients run ~1-2 per unit: scale to the typical speed asked for.
	return C * (Speed * 0.6f);
}

void FLFSmokeSim::Step(float Dt)
{
	if (Dt <= 0.f)
	{
		return;
	}
	const ULFGunSmokeSettings& Set = S();
	SimTime += Dt;
	StepThreads(Dt);
	for (int32 i = Puffs.Num() - 1; i >= 0; --i)
	{
		FPuff& P = Puffs[i];
		P.Age += Dt;
		if (P.Age >= P.Life)
		{
			Puffs.RemoveAtSwap(i, EAllowShrinking::No);
			continue;
		}
		// Where the air would carry the puff: the air current, the warm rise and the slow swirl of the air there.
		// Under a ceiling the rise stops at the haze layer (the smoke flattens out there and lingers).
		const float Rise = P.Kind == EKind::Haze ? Set.HazeRiseSpeed * FMath::Lerp(0.1f, 1.f, P.Seed) * CeilingRoom(P.Pos.Z, Set.HazeCeilingGapCm)
			: P.Kind == EKind::Dust ? -Set.ImpactSettleSpeed : Set.RiseSpeed * CeilingRoom(P.Pos.Z, Set.HazeCeilingGapCm);
		const FVector Target = Air + FVector(0.f, 0.f, Rise) + Swirl(P.Pos);
		// The jet's own drag first, then the slower take-up of the rise and the air current.
		const float Tau = P.Age < 4.f * P.DragSeconds ? P.DragSeconds : FMath::Max(Set.BuoyancySeconds, P.DragSeconds);
		const float K = 1.f - FMath::Exp(-Dt / FMath::Max(Tau, 0.001f));
		const FVector V0 = P.Vel;
		P.Vel = FMath::Lerp(V0, Target, K);
		P.Pos += 0.5f * (V0 + P.Vel) * Dt;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Rendering

ALFGunSmokeActor::ALFGunSmokeActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;   // after the guns and the camera have moved this frame
	SetReplicates(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	Cards = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Cards"));
	SetRootComponent(Cards);
	Cards->SetStaticMesh(PlaneMesh.Object);
	Cards->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Cards->SetCastShadow(false);
	Cards->SetMobility(EComponentMobility::Movable);
	Cards->bUseAsOccluder = false;
	Cards->SetGenerateOverlapEvents(false);

	ThreadCards = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ThreadCards"));
	ThreadCards->SetupAttachment(Cards);
	ThreadCards->SetStaticMesh(PlaneMesh.Object);
	ThreadCards->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ThreadCards->SetCastShadow(false);
	ThreadCards->SetMobility(EComponentMobility::Movable);
	ThreadCards->bUseAsOccluder = false;
	ThreadCards->SetGenerateOverlapEvents(false);

	FlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FlashLight"));
	FlashLight->SetupAttachment(Cards);
	FlashLight->SetUsingAbsoluteLocation(true);
	FlashLight->SetIntensityUnits(ELightUnits::Lumens);
	FlashLight->SetLightColor(FLinearColor(1.f, 0.55f, 0.18f));
	FlashLight->SetAttenuationRadius(250.f);
	FlashLight->SetCastShadows(false);
	FlashLight->SetVisibility(false);
}

void ALFGunSmokeActor::Flash(const FVector& Pos, float Lumens, float Seconds)
{
	FlashLight->SetWorldLocation(Pos);
	FlashLight->SetIntensity(Lumens);
	FlashLight->SetVisibility(true);
	FlashOffTime = GetWorld()->GetTimeSeconds() + Seconds;
}

void ALFGunSmokeActor::Init(const ULFGunSmokeSettings& InSettings, const FLinearColor& Color)
{
	Sim.Configure(InSettings);
	const TSoftObjectPtr<UMaterialInterface> MatPath(FSoftObjectPath(TEXT("/Game/LiveFeed/Weapon/M_GunSmoke.M_GunSmoke")));
	if (UMaterialInterface* Mat = MatPath.LoadSynchronous())
	{
		MID = UMaterialInstanceDynamic::Create(Mat, this);
		MID->SetVectorParameterValue(TEXT("SmokeColor"), Color);
		MID->SetScalarParameterValue(TEXT("SoftFade"), InSettings.SoftFadeCm);
		Cards->SetMaterial(0, MID);
		// The threads: same smoke, drawn with the ribbon profile (smooth across, soft ends, a little texture).
		ThreadMID = UMaterialInstanceDynamic::Create(Mat, this);
		ThreadMID->SetVectorParameterValue(TEXT("SmokeColor"), Color);
		ThreadMID->SetScalarParameterValue(TEXT("SoftFade"), 3.f);
		ThreadMID->SetScalarParameterValue(TEXT("Thread"), 1.f);
		ThreadCards->SetMaterial(0, ThreadMID);
	}
}

void ALFGunSmokeActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (FlashOffTime >= 0.0 && GetWorld()->GetTimeSeconds() >= FlashOffTime)
	{
		FlashLight->SetVisibility(false);
		FlashOffTime = -1.0;
	}
	Sim.Step(DeltaSeconds);
	if (Sim.Num() > 0 || Sim.NumThreadNodes() > 0)
	{
		PushBeam();
	}
	UpdateCards();
}

void ALFGunSmokeActor::PushBeam()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (Pawn && (!Beams[0].IsValid() || Beams[0]->GetOwner() != Pawn))
	{
		TArray<USpotLightComponent*> Spots;
		Pawn->GetComponents(Spots);
		Spots.Sort([](const USpotLightComponent& A, const USpotLightComponent& B) { return A.Intensity > B.Intensity; });
		for (int32 i = 0; i < 2; ++i)
		{
			Beams[i] = Spots.IsValidIndex(i) ? Spots[i] : nullptr;
		}
	}
	FLinearColor At(0.f, 0.f, 0.f, 0.f), To(1.f, 0.f, 0.f, 1.f), Spill(0.f, 1.f, 0.f, 0.f);
	const USpotLightComponent* Main = Beams[0].Get();
	if (Pawn && Main && Main->IsVisible() && Main->IntensityUnits == ELightUnits::Candelas)
	{
		const FVector P = Main->GetComponentLocation(), D = Main->GetForwardVector();
		At = FLinearColor(P.X, P.Y, P.Z, Main->Intensity);
		To = FLinearColor(D.X, D.Y, D.Z, FMath::Cos(FMath::DegreesToRadians(Main->OuterConeAngle)));
		if (const USpotLightComponent* Wide = Beams[1].Get(); Wide && Wide->IsVisible())
		{
			Spill = FLinearColor(Wide->Intensity, FMath::Cos(FMath::DegreesToRadians(Wide->OuterConeAngle)), 0.f, 0.f);
		}
	}
	for (UMaterialInstanceDynamic* M : { MID.Get(), ThreadMID.Get() })
	{
		if (M)
		{
			M->SetVectorParameterValue(TEXT("BeamPos"), At);
			M->SetVectorParameterValue(TEXT("BeamDir"), To);
			M->SetVectorParameterValue(TEXT("BeamSpill"), Spill);
			M->SetScalarParameterValue(TEXT("BeamGain"), bDust ? DustGain : 0.07f);
			M->SetScalarParameterValue(TEXT("Torn"), bDust && DustGain > 0.1f ? 1.f : 0.f);
		}
	}
}

void ALFGunSmokeActor::UpdateCards()
{
    const float LF13Weight = LF13Mist::Weight(GetWorld());
    if (LF13Weight>0.f && Sim.GetPuffs().Num()>0)
    {
        static bool bLF13Logged = false;
        if (!bLF13Logged)
        {
            bLF13Logged = true;
            UE_LOG(LogTemp,Log,TEXT("LIVE FEED: CAPTURE R13 diffusion %.2f"),LF13Weight);
        }
    }

	const TArray<FLFSmokeSim::FPuff>& Puffs = Sim.GetPuffs();
	FVector Cam = GetActorLocation() + FVector(0.f, 0.f, 1000.f);
	bool bHaveCam = false;
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (PC->PlayerCameraManager)
		{
			Cam = PC->PlayerCameraManager->GetCameraLocation();
			bHaveCam = true;
		}
	}
	UpdateThreadCards(Cam);
	Cards->ClearInstances();
	if (Puffs.Num() == 0)
	{
		return;
	}
	// Back to front, so the translucent cards blend in the right order.
	Order.SetNum(Puffs.Num());
	for (int32 i = 0; i < Order.Num(); ++i)
	{
		Order[i] = i;
	}
	if (bHaveCam)
	{
		Order.Sort([&Puffs, &Cam](int32 A, int32 B)
		{
			return FVector::DistSquared(Puffs[A].Pos, Cam) > FVector::DistSquared(Puffs[B].Pos, Cam);
		});
	}
	TArray<FTransform> Xf;
	Xf.Reserve(Order.Num());
	const FTransform ToLocal = GetActorTransform().Inverse();
	for (int32 Index : Order)
	{
		const FLFSmokeSim::FPuff& P = Puffs[Index];
		// The engine plane is 100 x 100 cm facing +Z: turn +Z to the camera, then spin the card.
		const FVector ToCam = bHaveCam ? (Cam - P.Pos).GetSafeNormal() : FVector::UpVector;
		const FQuat Face = FRotationMatrix::MakeFromZ(ToCam).ToQuat();
		const FQuat Q = FQuat(ToCam, FMath::DegreesToRadians(Sim.SpinOf(P))) * Face;
		const float Scale = Sim.SizeOf(P) / 100.f;
		// The card's opacity rides in its (otherwise unused) Z scale: M_GunSmoke reads |Z axis| / 100.
		const float AlphaScale = FMath::Max(LF13Mist::Apply(Sim.AlphaOf(P), P, LF13Weight, (LF13Weight>0.f && bHaveCam) ? float(FVector::Dist(Cam,P.Pos)) : 1000.f) * 100.f, 0.01f);
		Xf.Add(FTransform(Q, P.Pos, FVector(Scale, Scale, AlphaScale)) * ToLocal);
	}
	Cards->AddInstances(Xf, false, false);
}

FTransform ALFGunSmokeActor::ThreadSegmentTransform(const FVector& A, const FVector& B, float W, float Alpha, const FVector& Cam)
{
	// The engine plane is 100 x 100 cm in local XY facing +Z. Local X runs along the segment, Z faces the camera as far
	// as it can while staying square to the segment, Y is across. The card is a little longer than the segment so
	// neighbouring cards overlap and their soft ends blend into one line; twice the width, as the profile falls off.
	const FVector Mid = 0.5f * (A + B);
	FVector X = B - A;
	const float Len = X.Size();
	X = Len > UE_KINDA_SMALL_NUMBER ? X / Len : FVector::UpVector;
	FVector Z = Cam - Mid;
	Z -= X * FVector::DotProduct(Z, X);
	if (!Z.Normalize())
	{
		Z = FMath::Abs(X.Z) < 0.9f ? FVector::CrossProduct(X, FVector::UpVector).GetSafeNormal() : FVector::ForwardVector;
	}
	const FVector Y = FVector::CrossProduct(Z, X);
	const FMatrix M(X, Y, Z, FVector::ZeroVector);
	const float Long = (Len * 1.7f + W) / 100.f;
	return FTransform(M.ToQuat(), Mid, FVector(Long, 2.f * W / 100.f, FMath::Max(Alpha * 100.f, 0.01f)));
}

void ALFGunSmokeActor::UpdateThreadCards(const FVector& Cam)
{
	ThreadCards->ClearInstances();
	const TArray<FLFSmokeSim::FStrand>& Strands = Sim.GetStrands();
	if (Strands.Num() == 0)
	{
		return;
	}
	const FTransform ToLocal = ThreadCards->GetComponentTransform().Inverse();
	TArray<FTransform> Xf;
	Xf.Reserve(Sim.NumThreadNodes());
	for (const FLFSmokeSim::FStrand& St : Strands)
	{
		for (int32 i = 0; i + 1 < St.Nodes.Num(); ++i)
		{
			const FLFSmokeSim::FNode& N0 = St.Nodes[i];
			const FLFSmokeSim::FNode& N1 = St.Nodes[i + 1];
			// The cards overlap by ~70%, so each carries a bit over half the strand's opacity there.
			const float Alpha = 0.6f * 0.5f * (Sim.ThreadAlphaOf(N0) + Sim.ThreadAlphaOf(N1));
			if (Alpha < 0.002f)
			{
				continue;
			}
			const float W = 0.5f * (Sim.ThreadWidthOf(N0) + Sim.ThreadWidthOf(N1));
			Xf.Add(ThreadSegmentTransform(N0.Pos, N1.Pos, W, Alpha, Cam) * ToLocal);
		}
	}
	ThreadCards->AddInstances(Xf, false, false);
}

// ---------------------------------------------------------------------------------------------------------------
// Subsystem

bool ULFGunSmokeSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

const ULFGunSmokeSettings& ULFGunSmokeSubsystem::GetSettings()
{
	if (!Settings)
	{
		const TSoftObjectPtr<ULFGunSmokeSettings> Asset(FSoftObjectPath(TEXT("/Game/LiveFeed/Weapon/DA_GunSmoke.DA_GunSmoke")));
		Settings = Asset.LoadSynchronous();
		if (!Settings)
		{
			Settings = GetDefault<ULFGunSmokeSettings>();
		}
	}
	return *Settings;
}

ALFGunSmokeActor* ULFGunSmokeSubsystem::SpawnSmokeActor(const FLinearColor& Color)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	ALFGunSmokeActor* A = World->SpawnActor<ALFGunSmokeActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (A)
	{
		A->Init(GetSettings(), Color);
		A->GetSim().SetAmbient(Air, bIndoor);
		A->GetSim().SetCeiling(CeilingZ);
	}
	return A;
}

bool ULFGunSmokeSubsystem::ProbeEnclosure(const UWorld* World, const FVector& At, float& OutCeilingZ)
{
	OutCeilingZ = UE_BIG_NUMBER;
	if (!World)
	{
		return false;
	}
	// Buildings are world-static geometry; people, props and the smoke itself are not.
	const FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(LFSmokeEnclosure), false);
	FHitResult Hit;
	const bool bRoof = World->LineTraceSingleByObjectType(Hit, At, At + FVector(0.f, 0.f, 1500.f), Objects, Params);
	if (bRoof)
	{
		OutCeilingZ = Hit.ImpactPoint.Z;
	}
	int32 Walls = 0;
	constexpr int32 Dirs = 8;
	for (int32 i = 0; i < Dirs; ++i)
	{
		const float A = 2.f * PI * i / Dirs;
		const FVector D(FMath::Cos(A), FMath::Sin(A), 0.f);
		Walls += World->LineTraceSingleByObjectType(Hit, At, At + D * 3000.f, Objects, Params) ? 1 : 0;
	}
	// A roof and walls on most sides: indoors (a carport or an underpass with open sides stays outdoors).
	return bRoof && Walls >= 5;
}

void ULFGunSmokeSubsystem::RefreshEnclosure(const FVector& At)
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (LastProbeTime >= 0.0 && Now - LastProbeTime < 1.0 && FVector::DistSquared(At, LastProbeAt) < FMath::Square(300.f))
	{
		return;
	}
	LastProbeTime = Now;
	LastProbeAt = At;
	float Ceiling = UE_BIG_NUMBER;
	const bool bEnclosed = ProbeEnclosure(World, At, Ceiling);
	CeilingZ = Ceiling;
	if (!bLevelAmbient)
	{
		bIndoor = bEnclosed;
	}
	PushAmbient();
}

void ULFGunSmokeSubsystem::PushAmbient()
{
	for (ALFGunSmokeActor* A : { Actor.Get(), DustActor.Get(), PowderActor.Get() })
	{
		if (A)
		{
			A->GetSim().SetAmbient(Air, bIndoor);
			A->GetSim().SetCeiling(CeilingZ);
		}
	}
}

ALFGunSmokeActor* ULFGunSmokeSubsystem::GetActor()
{
	if (!Actor)
	{
		Actor = SpawnSmokeActor(GetSettings().SmokeColor * GetSettings().GunSmokeAlbedoScale);
	}
	return Actor;
}

ALFGunSmokeActor* ULFGunSmokeSubsystem::GetDustActor()
{
	if (!DustActor)
	{
		DustActor = SpawnSmokeActor(GetSettings().ImpactDustColor);
		if (DustActor)
		{
			DustActor->SetDust(true);
			DustActor->DustGain = 0.075f;   // it rises towards the lamp: still below the lit ground behind it
		}
	}
	return DustActor;
}

ALFGunSmokeActor* ULFGunSmokeSubsystem::GetPowderActor()
{
	if (!PowderActor)
	{
		PowderActor = SpawnSmokeActor(FLinearColor(0.86f, 0.85f, 0.82f));
		if (PowderActor)
		{
			PowderActor->SetDust(true);
		}
	}
	return PowderActor;
}

void ULFGunSmokeSubsystem::EmitImpact(const FVector& Pos, const FVector& Normal, ELFImpactSurface Surface)
{
	if (Surface == ELFImpactSurface::None)
	{
		return;
	}
	const bool bPowder = Surface == ELFImpactSurface::Drywall || Surface == ELFImpactSurface::Glass
		|| Surface == ELFImpactSurface::Ceramic || Surface == ELFImpactSurface::Fabric;
	ALFGunSmokeActor* A = bPowder ? GetPowderActor() : GetDustActor();
	if (!A)
	{
		return;
	}
	// Readability at range distances (2026-12-09, Jack's notes: no dust or sparks were visible on his capture):
	// ImpactVisibilityScale thickens and ImpactSizeScale widens every puff.
	const float VisK = GetSettings().ImpactVisibilityScale, SizeK = GetSettings().ImpactSizeScale;
	auto Emit = [&](float Strength, float Size, float Cone = 1.f, float Speed = 1.f) { A->GetSim().EmitImpact(Pos, Normal, Strength * VisK, Size * SizeK, Cone, Speed); };
	switch (Surface)
	{
	case ELFImpactSurface::Drywall:
		Emit(1.2f, 1.15f);   // gypsum: a big soft white cloud
		break;
	case ELFImpactSurface::Glass:
		Emit(0.12f, 0.3f);
		break;
	case ELFImpactSurface::SheetMetal:
		Emit(0.25f, 0.4f);
		A->Flash(Pos + Normal.GetSafeNormal() * 4.f, GetSettings().SparkLumens * GetSettings().ImpactSparkScale * 0.5f, GetSettings().SparkSeconds * 0.7f);
		break;
	case ELFImpactSurface::Concrete:
		Emit(1.1f, 1.45f, 1.7f, 0.65f);
		break;
	case ELFImpactSurface::Flesh:
		Emit(0.08f * (1.f - .95f * LF13Mist::Weight(GetWorld())), 0.3f);
		break;
	case ELFImpactSurface::Steel:
		Emit(0.1f, 0.35f);   // a puff lit by the sparks read as a lamp (S3-07)
		A->Flash(Pos + Normal.GetSafeNormal() * 5.f, GetSettings().SparkLumens * GetSettings().ImpactSparkScale, GetSettings().SparkSeconds);
		break;
	case ELFImpactSurface::Rubber:
		Emit(0.4f, 0.6f, 0.8f, 1.2f);
		break;
	case ELFImpactSurface::Paper:
		Emit(0.15f, 0.35f);
		break;
	case ELFImpactSurface::Ceramic:
		Emit(0.8f, 0.7f);
		break;
	case ELFImpactSurface::Fabric:
		Emit(0.3f, 0.45f);
		break;
	case ELFImpactSurface::Plastic:
		Emit(0.1f, 0.3f);
		break;
	case ELFImpactSurface::Water:
		Emit(0.08f, 0.6f, 1.8f, 0.4f);   // wet ground holds its dust: drops and grains fly (LFImpactDebris), hardly any mist
		break;
	case ELFImpactSurface::Wood:
		Emit(0.5f, 0.6f);
		break;
	default:
		Emit(1.f, 1.f);
		break;
	}
	A->PushBeam();
	A->UpdateCards();
}

void ULFGunSmokeSubsystem::EmitShot(const FVector& Muzzle, const FVector& BoreDir, const FVector& Port, const FVector& PortDir)
{
	if (ALFGunSmokeActor* A = GetActor())
	{
		RefreshEnclosure(Muzzle);
		A->GetSim().EmitShot(Muzzle, BoreDir, Port, PortDir);
		A->UpdateCards();   // on screen in the shot's own frame
	}
}

void ULFGunSmokeSubsystem::EmitWisp(const FVector& Pos, const FVector& Dir, float Strength)
{
	if (ALFGunSmokeActor* A = GetActor())
	{
		A->GetSim().EmitWisp(Pos, Dir, Strength);
	}
}

void ULFGunSmokeSubsystem::FeedThread(int32 Source, const FVector& Pos, float Strength, float Dt)
{
	if (ALFGunSmokeActor* A = GetActor())
	{
		A->GetSim().FeedThread(Source, Pos, Strength, Dt);
	}
}

void ULFGunSmokeSubsystem::EndThreads()
{
	if (Actor)
	{
		Actor->GetSim().EndThread(0);
		Actor->GetSim().EndThread(1);
	}
}

void ULFGunSmokeSubsystem::SetAmbient(const FVector& AirCmS, bool bInIndoor)
{
	Air = AirCmS;
	bIndoor = bInIndoor;
	bLevelAmbient = true;
	PushAmbient();
}

const FLFSmokeSim* ULFGunSmokeSubsystem::GetSim() const
{
	return Actor ? &Actor->GetSim() : nullptr;
}

const FLFSmokeSim* ULFGunSmokeSubsystem::GetDustSim() const
{
	return DustActor ? &DustActor->GetSim() : nullptr;
}
