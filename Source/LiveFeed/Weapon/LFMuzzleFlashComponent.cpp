#include "Weapon/LFMuzzleFlashComponent.h"

#include "Weapon/LFWeaponDynamicsComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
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
	Light->SetSpecularScale(0.2f);   // a light this close made single sparkling pixels on the glove's edge
	Light->SetVolumetricScatteringIntensity(0.1f);   // a hard flash, not a glowing ball of lit fog round the muzzle
	// Nor of lit smoke: translucency is lit from a coarse volume, so a 4000 cd light a few cm from the puffs lit the
	// whole cell round the muzzle into a soft white orb (Saved/Batch_Flash2). The room and the hands still take it.
	Light->bAffectTranslucentLighting = false;
	Light->SetRelativeLocation(FVector(8.f, 0.f, 0.f));   // just past the muzzle so the barrel can't shadow it
	Light->SetAttenuationRadius(2500.f);
	Light->SetVisibility(false);
	Light->RegisterComponent();

	// The jagged flash (M_MuzzleStar on two planes) where it exists, else the older soft orb.
	UMaterialInterface* Star = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LiveFeed/Weapon/M_MuzzleStar.M_MuzzleStar"));
	bStar = Star != nullptr;
	auto MakeFlame = [this, Owner](UMaterialInterface* Mat, const TCHAR* Mesh, TObjectPtr<UMaterialInstanceDynamic>& OutMID)
	{
		UStaticMeshComponent* F = NewObject<UStaticMeshComponent>(Owner, NAME_None, RF_Transient);
		F->SetupAttachment(this);
		F->SetMobility(EComponentMobility::Movable);
		F->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		F->SetCastShadow(false);
		F->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Mesh));
		if (Mat)
		{
			OutMID = UMaterialInstanceDynamic::Create(Mat, this);
			F->SetMaterial(0, OutMID);
		}
		F->SetVisibility(false);
		F->RegisterComponent();
		return F;
	};
	if (bStar)
	{
		Flame = MakeFlame(Star, TEXT("/Engine/BasicShapes/Plane.Plane"), FlameMID);
		FlameSide = MakeFlame(Star, TEXT("/Engine/BasicShapes/Plane.Plane"), FlameSideMID);
		if (FlameSideMID)
		{
			FlameSideMID->SetScalarParameterValue(TEXT("Along"), 1.f);
		}
	}
	else
	{
		Flame = MakeFlame(FlameMaterial.LoadSynchronous(), TEXT("/Engine/BasicShapes/Sphere.Sphere"), FlameMID);
	}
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
	CaptureFrames(Tf, D, S, FramePeriodMs, ReadoutMs, Frames);
	Row = MuzzleRow();
	++ShotsFired;
	ShotsFlamed += RowCaught(Frames[0], Row) || RowCaught(Frames[1], Row) ? 1 : 0;

	// Energy reaching the sensor during one exposure: the scene's steady lights integrate over S, the flash only over D.
	const float Secondary = Shot.bSecondaryFlash ? Shot.SecondaryFlashScale : 1.f;
	PeakLumens = Shot.FlashPeakLumens * Secondary * (D / S);
	DurationMs = D;
	SizeCm = Shot.FlashSizeCm * (Shot.bSecondaryFlash ? 2.2f : 1.f);
	Light->SetTemperature(LightTempK > 0.f ? LightTempK : Shot.FlashColorTempK);
	if (LightCandela > 0.f)
	{
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetUseTemperature(false);
		Light->SetLightColor(LightColor);
		Light->SetAttenuationRadius(LightRadiusCm);
		Light->SetIntensity(LightCandela);
		Light->SetVisibility(true);
	}
	// A new random roll and spike pattern every shot.
	const float Seed = FMath::FRandRange(0.f, 100.f);
	const float RollDeg = FMath::FRandRange(0.f, 360.f);
	if (bStar && Flame)
	{
		// The engine plane is 100 cm square facing +Z: turn it to face along the bore (local X), and the side plane to
		// lie along it.
		const float Sc = FMath::Max(SizeCm, 4.f) * StarScale / 100.f;
		Flame->SetRelativeRotation(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(RollDeg)) * FRotator(90.f, 0.f, 0.f).Quaternion());
		Flame->SetRelativeScale3D(FVector(Sc, Sc, 1.f));
		Flame->SetRelativeLocation(FVector(1.f, 0.f, 0.f));
		if (FlameSide)
		{
			FlameSide->SetRelativeRotation(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(RollDeg + 90.f)));
			FlameSide->SetRelativeScale3D(FVector(Sc * 1.3f, Sc * 0.7f, 1.f));
			FlameSide->SetRelativeLocation(FVector(Sc * 40.f, 0.f, 0.f));
		}
		for (UMaterialInstanceDynamic* M : { FlameMID.Get(), FlameSideMID.Get() })
		{
			if (M)
			{
				M->SetScalarParameterValue(TEXT("Seed"), Seed);
				M->SetScalarParameterValue(TEXT("Brightness"), StarBrightness);
			}
		}
	}
	Age = 0.f;
	FlashFrame = GFrameCounter;
	ShownFrame = -1;
	ShowFrame(0);
	SetComponentTickEnabled(true);
}

void ULFMuzzleFlashComponent::CaptureFrames(float Tf, float D, float S, float Period, float Readout, FCapturedFrame Out[2])
{
	constexpr int32 Rows = 48;
	for (int32 K = 0; K < 2; ++K)
	{
		FCapturedFrame& F = Out[K];
		F = FCapturedFrame();
		int32 Hit = 0;
		float Sum = 0.f;
		for (int32 R = 0; R < Rows; ++R)
		{
			const float Y = (R + 0.5f) / Rows;
			const float ReadAt = K * Period + Y * Readout;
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
}

float ULFMuzzleFlashComponent::MuzzleRow() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	FVector2D Screen;
	int32 W = 0, H = 0;
	if (PC && PC->IsLocalController() && PC->ProjectWorldLocationToScreen(GetComponentLocation(), Screen, true))
	{
		PC->GetViewportSize(W, H);
		if (H > 0)
		{
			return FMath::Clamp(float(Screen.Y) / H, 0.f, 1.f);
		}
	}
	return 0.6f;
}

void ULFMuzzleFlashComponent::ShowFrame(int32 Index)
{
	ShownFrame = Index;
	const bool bValid = Index >= 0 && Index < 2 && Frames[Index].Coverage > 0.f;
	const float Level = bValid ? Frames[Index].Coverage * Frames[Index].Captured : 0.f;
	// The light on the room: every shot lights the hands and the walls for a frame, then a dimmer one.
	const float Floor = Index == 0 ? MinLightLumens : (Index == 1 ? MinLightLumens * 0.3f : 0.f);
	const float Lumens = FMath::Max(PeakLumens * Level, Floor);
	if (LightCandela <= 0.f)
	{
		Light->SetIntensity(Lumens);
		Light->SetVisibility(Lumens > 0.f);
	}
	// The fireball itself only shows when the band covers the muzzle's own rows, so with a short daylight shutter most
	// shots show no fireball at all.
	// With the fixed light every shot lights the room, so its first frame always shows the flame that lights it.
	const bool bFlame = (bValid && RowCaught(Frames[Index], Row)) || (Index == 0 && LightCandela > 0.f);
	if (bStar)
	{
		const bool bShow = bFlame && (Level > 0.f || LightCandela > 0.f) && Age <= FlameSeconds && StarBrightness > 0.f;
		for (UStaticMeshComponent* F : { Flame.Get(), FlameSide.Get() })
		{
			if (F)
			{
				F->SetVisibility(bShow);
			}
		}
		for (UMaterialInstanceDynamic* M : { FlameMID.Get(), FlameSideMID.Get() })
		{
			if (M)
			{
				M->SetScalarParameterValue(TEXT("FlashIntensity"), FMath::Max(Level, 0.35f));
			}
		}
	}
	else if (Flame && Flame->GetStaticMesh())
	{
		// Engine sphere is 100 cm across: stretch along the bore (local X).
		const float Len = SizeCm / 100.f;
		Flame->SetRelativeScale3D(FVector(Len, Len * 0.45f, Len * 0.45f));
		Flame->SetRelativeLocation(FVector(SizeCm * 0.45f, 0.f, 0.f));
		Flame->SetVisibility(bFlame && Level > 0.f);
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
	if (GFrameCounter == FlashFrame)
	{
		// The shot's own frame hasn't been drawn yet. Counting it hid the flame before it was ever on screen at 30 fps.
		return;
	}
	Age += DeltaTime;
	// The fixed light and the jagged flame have their own (short) lifetimes, to the nearest frame.
	const float Shown = Age + 0.5f * DeltaTime;
	if (LightCandela > 0.f && Shown > LightSeconds)
	{
		Light->SetVisibility(false);
	}
	if (bStar && Shown > FlameSeconds)
	{
		for (UStaticMeshComponent* F : { Flame.Get(), FlameSide.Get() })
		{
			if (F)
			{
				F->SetVisibility(false);
			}
		}
	}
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
