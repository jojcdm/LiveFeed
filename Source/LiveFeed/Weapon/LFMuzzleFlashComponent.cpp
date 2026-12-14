#include "Weapon/LFMuzzleFlashComponent.h"
#include "Suspect/LF12Timing.h"

#include "Weapon/LFWeaponDynamicsComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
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
	Light->SetSourceRadius(0.3f);   // a wide source's shadow rays are noise that needs frames to settle; a flash has one, and the glove glittered
	Light->bAllowMegaLights = false;
	Light->SetIndirectLightingIntensity(0.2f);   // Lumen kept the room glowing orange for ~8 frames after a 1-frame flash (S2-16)
	Light->SetSpecularScale(0.2f);   // a light this close made single sparkling pixels on the glove's edge
	Light->SetVolumetricScatteringIntensity(0.1f);   // a hard flash, not a glowing ball of lit fog round the muzzle
	// Nor of lit smoke: translucency is lit from a coarse volume, so a 4000 cd light a few cm from the puffs lit the
	// whole cell round the muzzle into a soft white orb (Saved/Batch_Flash2). The room and the hands still take it.
	Light->bAffectTranslucentLighting = false;
	Light->SetRelativeLocation(FVector(8.f, 0.f, 0.f));   // just past the muzzle so the barrel can't shadow it
	Light->SetAttenuationRadius(2500.f);
	Light->SetVisibility(false);
	Light->RegisterComponent();

	HandLight = NewObject<UPointLightComponent>(Owner, NAME_None, RF_Transient);
	HandLight->SetupAttachment(this);
	HandLight->SetMobility(EComponentMobility::Movable);
	HandLight->SetIntensityUnits(ELightUnits::Candelas);
	HandLight->bUseInverseSquaredFalloff = true;
	HandLight->SetUseTemperature(false);
	HandLight->SetCastShadows(false);
	HandLight->SetSourceRadius(0.3f);
	HandLight->bAllowMegaLights = false;
	HandLight->SetSpecularScale(0.05f);
	HandLight->SetVolumetricScatteringIntensity(0.f);
	HandLight->bAffectTranslucentLighting = false;
	HandLight->SetIndirectLightingIntensity(0.f);
	HandLight->SetRelativeLocation(FVector(2.f, 0.f, 9.f));
	HandLight->SetAttenuationRadius(140.f);
	HandLight->SetVisibility(false);
	HandLight->RegisterComponent();

	// The burning gas (M_MuzzleStar, on a plane that faces the camera) where it exists, else the older soft orb.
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
	}
	else
	{
		Flame = MakeFlame(FlameMaterial.LoadSynchronous(), TEXT("/Engine/BasicShapes/Sphere.Sphere"), FlameMID);
	}
}

void ULFMuzzleFlashComponent::Flash(const FLFShotInfo& Shot)
{
    const float LF12Energy = LF12::Variation(static_cast<unsigned>(ShotsFired));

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
	SizeCm = Shot.FlashSizeCm * (Shot.bSecondaryFlash ? 1.4f : 1.f);
	Light->SetTemperature(LightTempK > 0.f ? LightTempK : Shot.FlashColorTempK);
	if (LightCandela > 0.f)
	{
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetUseTemperature(false);
		Light->SetLightColor(FLinearColor(LightColor.R * LF12Energy,
            LightColor.G * LF12Energy * (.92f + .08f * LF12Energy),
            LightColor.B * LF12Energy * LF12Energy, LightColor.A));
		Light->SetAttenuationRadius(LightRadiusCm);
		Light->SetIntensity(LightCandela);
		Light->SetVisibility(true);
	}
	// Duty powder with flash suppressant: how much gas still burns in front of the muzzle differs from round to round, and
	// against indoor lights or daylight most of it drowns (the shutter time tells which of the three this is).
	const float Burn = FMath::Clamp(FMath::FRandRange(0.f, 1.f) + (Shot.bSecondaryFlash ? 0.35f : 0.f), 0.f, 1.f);
	const float Dark = FMath::GetMappedRangeValueClamped(FVector2f(2.f, 33.f), FVector2f(0.f, 1.f), ShutterMs);
	FlameShare = FMath::Lerp(FMath::Lerp(0.14f, 0.55f, Burn), FMath::Lerp(0.3f, 0.8f, Burn), Dark);
	if (LightCandela > 0.f)
	{
		// The light on the room is this same gas: a weak flame lights weakly (S3-17).
		Light->SetIntensity(LightCandela * FMath::Lerp(0.3f, 1.2f, Burn));
		HandLight->SetLightColor(LightColor);
		HandLight->SetIntensity(HandLightCandela * FMath::Lerp(0.3f, 1.2f, Burn));
		HandLight->SetVisibility(HandLightCandela > 0.f);
	}
	if (bStar && Flame)
	{
		const float Size = FMath::Max(SizeCm, 4.f) * StarScale * FMath::Lerp(0.36f, 0.62f, Burn) * FMath::Lerp(0.8f, 1.7f, Dark);
		FaceCamera(Size * FMath::FRandRange(1.0f, 1.25f), Size * FMath::FRandRange(0.85f, 1.15f), 1.f);
		if (FlameMID)
		{
			FlameMID->SetScalarParameterValue(TEXT("Seed"), FMath::FRandRange(0.f, 100.f));
			FlameMID->SetScalarParameterValue(TEXT("Brightness"), StarBrightness * FlameShare);
			FlameMID->SetScalarParameterValue(TEXT("Burn"), Burn);
		}
	}
	FlashTime = GetWorld()->GetTimeSeconds();
	Age = 0.f;
	FlashFrame = GFrameCounter;
	ShownFrame = -1;
	ShowFrame(0);
	SetComponentTickEnabled(true);
}

void ULFMuzzleFlashComponent::FaceCamera(float LenCm, float WideCm, float AheadCm)
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (Pawn && Cast<APlayerController>(Pawn->GetController()))
	{
		PC = Cast<APlayerController>(Pawn->GetController());
	}
	const FVector Bore = GetForwardVector();
	const FVector Cam = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : GetComponentLocation() - Bore * 60.f;
	const FVector View = (GetComponentLocation() - Cam).GetSafeNormal(UE_SMALL_NUMBER, Bore);
	// Seen from behind the gas is a ball, from the side a tongue as long as it is.
	const float Side = FMath::Sqrt(FMath::Max(0.f, 1.f - float(FMath::Square(Bore | View))));
	const float Len = FMath::Lerp(WideCm, LenCm, Side);
	const FVector Along = (Bore - View * (Bore | View)).GetSafeNormal(0.01, FVector::UpVector);
	Flame->SetWorldLocation(GetComponentLocation() + Bore * (AheadCm + 0.42f * LenCm));
	Flame->SetWorldRotation(FRotationMatrix::MakeFromZX(-View, Along).ToQuat());
	Flame->SetWorldScale3D(FVector(Len / 50.f, WideCm / 50.f, 1.f));   // the gas fills about half of the 100 cm plane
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
		if (Flame)
		{
			Flame->SetVisibility(bShow);
		}
		if (FlameMID)
		{
			FlameMID->SetScalarParameterValue(TEXT("FlashIntensity"), 1.f);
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
	// The band brightens the whole picture, so it may only show together with the flash's own light. It used to come back for
	// the sensor's second frame, long after the light was out: the second blink two to three frames after a shot (S2-15).
	const bool bLit = FlashTime >= 0.0 && GetWorld() && GetWorld()->GetTimeSeconds() - FlashTime < 0.025;
	OutTop = BandTop;
	OutBottom = BandBottom;
	OutStrength = bLit ? BandStrength : 0.f;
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
		HandLight->SetVisibility(false);
	}
	if (bStar && Flame && Shown > FlameSeconds)
	{
		Flame->SetVisibility(false);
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
