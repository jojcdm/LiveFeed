#include "Weapon/LFMuzzleFlashComponent.h"

#include "Weapon/LFWeaponDynamicsComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ULFMuzzleFlashComponent::ULFMuzzleFlashComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	FlameMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/LiveFeed/Weapon/M_MuzzleFlame.M_MuzzleFlame")));
}

void ULFMuzzleFlashComponent::OnRegister()
{
	Super::OnRegister();
	AActor* Owner = GetOwner();
	if (!Owner || !GetWorld() || !GetWorld()->IsGameWorld() || GetWorld()->GetNetMode() == NM_DedicatedServer || Light)
	{
		return;
	}

	Light = NewObject<UPointLightComponent>(Owner, NAME_None, RF_Transient);
	Light->SetupAttachment(this);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetIntensityUnits(ELightUnits::Lumens);
	Light->bUseInverseSquaredFalloff = true;
	Light->SetUseTemperature(true);
	Light->SetCastShadows(true);      // the flash throws the officer's own shadow, as in real footage
	Light->SetSourceRadius(3.f);
	Light->SetRelativeLocation(FVector(8.f, 0.f, 0.f));   // just past the muzzle so the barrel can't shadow it
	Light->SetAttenuationRadius(2500.f);
	Light->SetVisibility(false);
	Light->RegisterComponent();

	Flame = NewObject<UStaticMeshComponent>(Owner, NAME_None, RF_Transient);
	Flame->SetupAttachment(this);
	Flame->SetMobility(EComponentMobility::Movable);
	Flame->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Flame->SetCastShadow(false);
	Flame->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	if (UMaterialInterface* Mat = FlameMaterial.LoadSynchronous())
	{
		FlameMID = UMaterialInstanceDynamic::Create(Mat, this);
		Flame->SetMaterial(0, FlameMID);
	}
	Flame->SetVisibility(false);
	Flame->RegisterComponent();
}

void ULFMuzzleFlashComponent::Flash(const FLFShotInfo& Shot)
{
	if (!Light)
	{
		return;
	}
	const float D = FMath::Max(Shot.FlashDurationMs, 0.1f);
	const float S = FMath::Clamp(ShutterMs, 0.1f, FramePeriodMs);
	// When, inside the bodycam's frame timeline, the flash went off (the camera is free-running).
	const float Tf = FMath::FRandRange(0.f, FramePeriodMs);

	constexpr int32 Rows = 48;
	for (int32 K = 0; K < 2; ++K)
	{
		FCapturedFrame& F = Frames[K];
		F = FCapturedFrame();
		int32 Hit = 0;
		float Sum = 0.f;
		for (int32 Row = 0; Row < Rows; ++Row)
		{
			const float Y = (Row + 0.5f) / Rows;
			const float ReadAt = K * FramePeriodMs + Y * ReadoutMs;
			const float ExposeFrom = ReadAt - S;
			const float Overlap = FMath::Max(0.f, FMath::Min(ReadAt, Tf + D) - FMath::Max(ExposeFrom, Tf));
			if (Overlap > 0.f)
			{
				++Hit;
				Sum += Overlap / D;
				F.Top = FMath::Min(F.Top, Y - 0.5f / Rows);
				F.Bottom = FMath::Max(F.Bottom, Y + 0.5f / Rows);
			}
		}
		F.Coverage = float(Hit) / Rows;
		F.Captured = Hit > 0 ? Sum / Hit : 0.f;
	}

	// Energy reaching the sensor during one exposure: the scene's steady lights integrate over S, the flash only over D.
	const float Secondary = Shot.bSecondaryFlash ? Shot.SecondaryFlashScale : 1.f;
	PeakLumens = Shot.FlashPeakLumens * Secondary * (D / S);
	DurationMs = D;
	SizeCm = Shot.FlashSizeCm * (Shot.bSecondaryFlash ? 2.2f : 1.f);
	Light->SetTemperature(Shot.FlashColorTempK);
	Age = 0.f;
	ShownFrame = -1;
	ShowFrame(0);
	SetComponentTickEnabled(true);
}

void ULFMuzzleFlashComponent::ShowFrame(int32 Index)
{
	ShownFrame = Index;
	const bool bValid = Index >= 0 && Index < 2 && Frames[Index].Coverage > 0.f;
	const float Level = bValid ? Frames[Index].Coverage * Frames[Index].Captured : 0.f;
	Light->SetIntensity(PeakLumens * Level);
	Light->SetVisibility(Level > 0.f);
	if (Flame && Flame->GetStaticMesh())
	{
		// Engine sphere is 100 cm across: stretch along the bore (local X).
		const float Len = SizeCm / 100.f;
		Flame->SetRelativeScale3D(FVector(Len, Len * 0.45f, Len * 0.45f));
		Flame->SetRelativeLocation(FVector(SizeCm * 0.45f, 0.f, 0.f));
		Flame->SetVisibility(Level > 0.f);
		if (FlameMID)
		{
			FlameMID->SetScalarParameterValue(TEXT("FlashIntensity"), Level);
		}
	}
	BandTop = bValid ? Frames[Index].Top : 0.f;
	BandBottom = bValid ? Frames[Index].Bottom : 1.f;
	BandStrength = bValid ? Frames[Index].Captured : 0.f;
}

void ULFMuzzleFlashComponent::GetBand(float& OutTop, float& OutBottom, float& OutStrength) const
{
	OutTop = BandTop;
	OutBottom = BandBottom;
	OutStrength = BandStrength;
}

void ULFMuzzleFlashComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (Age < 0.f)
	{
		return;
	}
	Age += DeltaTime;
	// Each bodycam frame stays on screen for one frame period, whatever the game's frame rate.
	const int32 Frame = FMath::FloorToInt(Age * 1000.f / FramePeriodMs);
	if (Frame != ShownFrame)
	{
		ShowFrame(Frame < 2 ? Frame : -1);
	}
	if (Frame >= 2)
	{
		Age = -1.f;
		SetComponentTickEnabled(false);
	}
}
