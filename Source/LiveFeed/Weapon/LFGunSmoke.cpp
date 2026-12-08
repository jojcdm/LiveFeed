#include "Weapon/LFGunSmoke.h"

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
		P.Growth = Set.GrowthCmPerSqrtSecond * Vary();
		P.MaxSize = Set.MaxPuffSizeCm * Vary();
		P.Opacity = Set.PuffOpacity * Random.FRandRange(0.7f, 1.3f);
		P.Life = Set.LifeSecondsIndoor * LifeK * Vary();
	}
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
			P.Pos = Muzzle + Bore * Random.FRandRange(40.f, 120.f) + Random.VRand() * 30.f;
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

void FLFSmokeSim::EmitImpact(const FVector& Pos, const FVector& Normal, float Strength, float SizeScale)
{
	const ULFGunSmokeSettings& Set = S();
	const FVector N = Normal.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	const int32 Count = FMath::Max(1, FMath::RoundToInt(Set.ImpactPuffs * FMath::Clamp(Strength, 0.f, 3.f)));
	for (int32 i = 0; i < Count; ++i)
	{
		FPuff& P = Add(EKind::Dust);
		P.Pos = Pos + N * 1.5f;
		P.Vel = Random.VRandCone(N, FMath::DegreesToRadians(Set.ImpactConeDeg)) * Random.FRandRange(Set.ImpactSpeedMin, Set.ImpactSpeedMax);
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

float FLFSmokeSim::SizeOf(const FPuff& P) const
{
	return FMath::Min(P.MaxSize, P.Size0 + P.Growth * FMath::Sqrt(FMath::Max(P.Age, 0.f)));
}

float FLFSmokeSim::AlphaOf(const FPuff& P) const
{
	const float FadeIn = FMath::Max(S().FadeInSeconds, 0.001f);
	const float In = P.Kind == EKind::Haze ? FMath::SmoothStep(0.f, P.Life * 0.25f, P.Age) : FMath::Min(P.Age / FadeIn + 0.35f, 1.f);
	const float Out = 1.f - FMath::SmoothStep(P.Life * 0.45f, P.Life, P.Age);
	// The same smoke spread over a bigger card is thinner.
	const float Dilute = P.Kind == EKind::Haze ? 1.f : FMath::Sqrt(P.Size0 / FMath::Max(SizeOf(P), P.Size0));
	return P.Opacity * In * Out * Dilute;
}

float FLFSmokeSim::SpinOf(const FPuff& P) const
{
	// The turn slows as the puff spreads and mixes (time constant ~1.2 s).
	constexpr float Tau = 1.2f;
	return P.Spin + P.SpinRate * Tau * (1.f - FMath::Exp(-P.Age / Tau));
}

FVector FLFSmokeSim::Swirl(const FVector& Pos) const
{
	// Curl noise: velocity = curl of a smooth vector potential (three Perlin fields), so it has no sources or sinks
	// and nearby puffs move together. The potential drifts slowly through time (TurbulenceHz).
	const ULFGunSmokeSettings& Set = S();
	if (Set.TurbulenceSpeed <= 0.f)
	{
		return FVector::ZeroVector;
	}
	const float Inv = 1.f / FMath::Max(Set.TurbulenceScaleCm, 1.f);
	const FVector Q = Pos * Inv + FVector(0.f, 0.f, SimTime * Set.TurbulenceHz);
	const FVector O1(31.4f, 7.7f, 2.9f), O2(-12.1f, 45.3f, 19.6f), O3(5.5f, -27.8f, 63.2f);
	auto Psi = [&](const FVector& X) { return FVector(FMath::PerlinNoise3D(X + O1), FMath::PerlinNoise3D(X + O2), FMath::PerlinNoise3D(X + O3)); };
	constexpr float H = 0.05f;
	const FVector Dx = (Psi(Q + FVector(H, 0, 0)) - Psi(Q - FVector(H, 0, 0))) / (2.f * H);
	const FVector Dy = (Psi(Q + FVector(0, H, 0)) - Psi(Q - FVector(0, H, 0))) / (2.f * H);
	const FVector Dz = (Psi(Q + FVector(0, 0, H)) - Psi(Q - FVector(0, 0, H))) / (2.f * H);
	const FVector Curl(Dy.Z - Dz.Y, Dz.X - Dx.Z, Dx.Y - Dy.X);
	// Perlin gradients run ~1-2 per unit: scale to the typical speed asked for.
	return Curl * (Set.TurbulenceSpeed * 0.6f);
}

void FLFSmokeSim::Step(float Dt)
{
	if (Dt <= 0.f)
	{
		return;
	}
	const ULFGunSmokeSettings& Set = S();
	SimTime += Dt;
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
		const float Rise = P.Kind == EKind::Haze ? Set.RiseSpeed * 0.15f : P.Kind == EKind::Dust ? -Set.ImpactSettleSpeed : Set.RiseSpeed;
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
	UpdateCards();
}

void ALFGunSmokeActor::UpdateCards()
{
	const TArray<FLFSmokeSim::FPuff>& Puffs = Sim.GetPuffs();
	Cards->ClearInstances();
	if (Puffs.Num() == 0)
	{
		return;
	}
	FVector Cam = GetActorLocation();
	bool bHaveCam = false;
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (PC->PlayerCameraManager)
		{
			Cam = PC->PlayerCameraManager->GetCameraLocation();
			bHaveCam = true;
		}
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
		const float AlphaScale = FMath::Max(Sim.AlphaOf(P) * 100.f, 0.01f);
		Xf.Add(FTransform(Q, P.Pos, FVector(Scale, Scale, AlphaScale)) * ToLocal);
	}
	Cards->AddInstances(Xf, false, false);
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
	}
	return A;
}

ALFGunSmokeActor* ULFGunSmokeSubsystem::GetActor()
{
	if (!Actor)
	{
		Actor = SpawnSmokeActor(GetSettings().SmokeColor);
	}
	return Actor;
}

ALFGunSmokeActor* ULFGunSmokeSubsystem::GetDustActor()
{
	if (!DustActor)
	{
		DustActor = SpawnSmokeActor(GetSettings().ImpactDustColor);
	}
	return DustActor;
}

void ULFGunSmokeSubsystem::EmitImpact(const FVector& Pos, const FVector& Normal, ELFImpactSurface Surface)
{
	if (Surface == ELFImpactSurface::None)
	{
		return;
	}
	ALFGunSmokeActor* A = GetDustActor();
	if (!A)
	{
		return;
	}
	switch (Surface)
	{
	case ELFImpactSurface::Steel:
		A->GetSim().EmitImpact(Pos, Normal, 0.6f, 0.7f);
		A->Flash(Pos + Normal.GetSafeNormal() * 5.f, GetSettings().SparkLumens, GetSettings().SparkSeconds);
		break;
	case ELFImpactSurface::Rubber:
		A->GetSim().EmitImpact(Pos, Normal, 0.45f, 0.6f);
		break;
	case ELFImpactSurface::Paper:
		A->GetSim().EmitImpact(Pos, Normal, 0.15f, 0.35f);
		break;
	case ELFImpactSurface::Wood:
		A->GetSim().EmitImpact(Pos, Normal, 0.5f, 0.6f);
		break;
	default:
		A->GetSim().EmitImpact(Pos, Normal, 1.f, 1.f);
		break;
	}
	A->UpdateCards();
}

void ULFGunSmokeSubsystem::EmitShot(const FVector& Muzzle, const FVector& BoreDir, const FVector& Port, const FVector& PortDir)
{
	if (ALFGunSmokeActor* A = GetActor())
	{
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

void ULFGunSmokeSubsystem::SetAmbient(const FVector& AirCmS, bool bInIndoor)
{
	Air = AirCmS;
	bIndoor = bInIndoor;
	for (ALFGunSmokeActor* A : { Actor.Get(), DustActor.Get() })
	{
		if (A)
		{
			A->GetSim().SetAmbient(Air, bIndoor);
		}
	}
}

const FLFSmokeSim* ULFGunSmokeSubsystem::GetSim() const
{
	return Actor ? &Actor->GetSim() : nullptr;
}

const FLFSmokeSim* ULFGunSmokeSubsystem::GetDustSim() const
{
	return DustActor ? &DustActor->GetSim() : nullptr;
}
