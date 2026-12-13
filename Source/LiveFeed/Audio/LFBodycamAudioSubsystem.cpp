#include "Audio/LFBodycamAudioSubsystem.h"

#include "Audio/LFBodycamMic.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Bodycam/LFBodycamCharacter.h"
#include "Bodycam/LFBodycamRigComponent.h"
#include "Components/AudioComponent.h"
#include "Components/LightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Range/LFRangeManager.h"
#include "Sound/SoundSubmix.h"
#include "Sound/SoundWave.h"
#include "Weapon/LFBallistics.h"
#include "Weapon/LFSoundSubsystem.h"
#include "Weapon/LFWeaponDynamicsComponent.h"

ELFMicSpace ULFBodycamAudioSubsystem::SpaceFor(bool bInRangeMap, bool bRoof, int32 WallHits)
{
	if (bInRangeMap) { return ELFMicSpace::Range; }
	if (!bRoof) { return ELFMicSpace::Lot; }
	return WallHits >= 7 ? ELFMicSpace::Room : ELFMicSpace::Walkway;   // an open door or window may let one ray out
}

ELFStepSurface ULFBodycamAudioSubsystem::SurfaceFor(const FString& Material, bool bRubber, bool bOpenSky)
{
	if (Material.Contains(TEXT("Carpet"))) { return ELFStepSurface::Carpet; }
	if (Material.Contains(TEXT("Stair"))) { return ELFStepSurface::Stairs; }
	if (Material.Contains(TEXT("Asphalt")) || bOpenSky) { return ELFStepSurface::Wet; }
	return bRubber || Material.Contains(TEXT("Mat_")) || Material.Contains(TEXT("BoothMat")) ? ELFStepSurface::Mat : ELFStepSurface::Concrete;
}

const TCHAR* ULFBodycamAudioSubsystem::SpaceName(ELFMicSpace S)
{
	static const TCHAR* Names[] = { TEXT("Range"), TEXT("Room"), TEXT("Walkway"), TEXT("Lot") };
	return Names[int32(S)];
}

const TCHAR* ULFBodycamAudioSubsystem::SurfaceName(ELFStepSurface S)
{
	static const TCHAR* Names[] = { TEXT("Concrete"), TEXT("Mat"), TEXT("Carpet"), TEXT("Wet"), TEXT("Stairs") };
	return Names[int32(S)];
}

float ULFBodycamAudioSubsystem::StepVolume(float Intensity, bool bCrouched, bool bSprinting)
{
	const float Base = bCrouched ? 0.05f : (bSprinting ? 0.28f : 0.13f);
	return Base * FMath::Clamp(0.6f + 0.4f * Intensity, 0.6f, 1.4f);
}

void ULFBodycamAudioSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.IsNetMode(NM_DedicatedServer)) { return; }
	MicSubmix = LoadObject<USoundSubmix>(nullptr, TEXT("/Game/LiveFeed/Audio/SM_BodycamMic.SM_BodycamMic"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (MicSubmix)
	{
		Mic = NewObject<ULFBodycamMicPreset>(this);
		Mic->Init();
	}
	for (TActorIterator<ALFRangeManager> It(&InWorld); It; ++It) { bRangeMap = true; }
	for (TActorIterator<AActor> It(&InWorld); It; ++It)
	{
		const bool bTube = It->ActorHasTag(TEXT("Flicker")) || It->ActorHasTag(TEXT("Fail"));
		const bool bTv = It->ActorHasTag(TEXT("CRT"));
		if (!bTube && !bTv) { continue; }
		if (ULightComponent* L = It->FindComponentByClass<ULightComponent>())
		{
			if (bTv) { Television = L; }
			else { Tubes.Emplace(L, FMath::Max(L->Intensity, 1.f)); }
		}
	}
	// Levels per space (Range, Room, Walkway, Lot), before the mic's gain. The clips are all at -20 dBFS RMS.
	Beds = {
		{ TEXT("RangeVent"),   { 0.11f, 0.f, 0.f, 0.f } },
		{ TEXT("TubeHum"),     { 0.018f, 0.f, 0.006f, 0.f } },
		{ TEXT("RainLot"),     { 0.f, 0.004f, 0.045f, 0.13f } },
		{ TEXT("RainRoof"),    { 0.f, 0.006f, 0.10f, 0.f } },
		{ TEXT("RainMuffled"), { 0.f, 0.07f, 0.f, 0.f } },
		{ TEXT("RoadFar"),     { 0.f, 0.008f, 0.03f, 0.045f } },
		{ TEXT("RoomTone"),    { 0.02f, 0.03f, 0.f, 0.f } },
		{ TEXT("Ballast"),     { 0.f, 1.f, 1.f, 1.f } },   // these three by distance, in TickBeds
		{ TEXT("CRT"),         { 0.f, 1.f, 0.12f, 0.f } },
		{ TEXT("Vending"),     { 0.f, 0.f, 1.f, 1.f } },
	};
	for (int32 i = 0; i < Beds.Num(); ++i)
	{
		FBed& B = Beds[i];
		bool bUsed = false;
		for (int32 s = 0; s < int32(ELFMicSpace::Count); ++s) { bUsed |= B.Level[s] > 0.f && (s == int32(ELFMicSpace::Range)) == bRangeMap; }
		const FString Path = FString::Printf(TEXT("/Game/LiveFeed/Audio/Beds/%s.%s"), B.Name, B.Name);
		USoundWave* W = bUsed ? LoadObject<USoundWave>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
		if (!W) { continue; }
		UAudioComponent* A = UGameplayStatics::CreateSound2D(&InWorld, W, 0.001f, 1.f, 0.f, nullptr, false, false);
		if (A)
		{
			A->Play(FMath::FRandRange(0.f, W->Duration * 0.8f));
			Voices.Add(A);
			B.Voice = A;
		}
	}
}

void ULFBodycamAudioSubsystem::Play(const TCHAR* Set, float Volume, float PitchSpread, float Delay) const
{
	if (ULFSoundSubsystem* Sound = GetWorld()->GetSubsystem<ULFSoundSubsystem>())
	{
		Sound->PlayOnOfficer(Set, Volume * FMath::FRandRange(0.8f, 1.2f), PitchSpread, Delay);
	}
}

void ULFBodycamAudioSubsystem::Bind(ALFBodycamCharacter* Officer)
{
	Bound = Officer;
	bHasChestPhase = false;
	BreathTimer = 0.f;
	bBreathIn = true;
	bHaveState = false;
	if (ULFWeaponDynamicsComponent* W = Officer->GetWeaponDynamics()) { W->OnShot.AddUObject(this, &ULFBodycamAudioSubsystem::OnShot); }
	if (ULFBodycamRigComponent* Rig = Officer->FindComponentByClass<ULFBodycamRigComponent>()) { Rig->OnFootstep.AddUObject(this, &ULFBodycamAudioSubsystem::OnFootstep); }
}

void ULFBodycamAudioSubsystem::TickMic(float Dt)
{
	MicTimer -= Dt;
	if (!Mic || !MicSubmix || MicTimer > 0.f || MicTries >= 20) { return; }
	const int32 Now = FLFBodycamMic::Blocks.load();
	if (MicBlocks >= 0 && Now > MicBlocks)
	{
		UE_LOG(LogTemp, Log, TEXT("CAPTURE sound mic chain running after %d tries"), MicTries);
		MicTries = 20;
		return;
	}
	MicBlocks = Now;
	MicTimer = 0.3f;
	++MicTries;
	UAudioMixerBlueprintLibrary::SetSubmixEffectChainOverride(GetWorld(), MicSubmix, { Mic.Get() }, 0.f);
}

void ULFBodycamAudioSubsystem::Tick(float Dt)
{
	Super::Tick(Dt);
	if (GetWorld() && !GetWorld()->IsNetMode(NM_DedicatedServer)) { TickMic(Dt); }
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	ALFBodycamCharacter* Officer = PC ? Cast<ALFBodycamCharacter>(PC->GetPawn()) : nullptr;
	if (!Officer || GetWorld()->IsNetMode(NM_DedicatedServer)) { return; }
	if (Bound.Get() != Officer) { Bind(Officer); }
	SpaceTimer -= Dt;
	if (SpaceTimer <= 0.f)
	{
		SpaceTimer = 0.2f;
		Space = FindSpace(*Officer);
	}
	TickBeds(*Officer, Dt);
	TickHandling(*Officer, Dt);
	TickBreath(*Officer, Dt);
}

ELFMicSpace ULFBodycamAudioSubsystem::FindSpace(const ALFBodycamCharacter& Officer) const
{
	if (bRangeMap) { return ELFMicSpace::Range; }
	const FVector At = Officer.GetActorLocation() + FVector(0.f, 0.f, 40.f);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(LFMicSpace), false, &Officer);
	FHitResult H;
	const bool bRoof = GetWorld()->LineTraceSingleByChannel(H, At, At + FVector(0.f, 0.f, 450.f), ECC_Visibility, Q);
	int32 Hits = 0;
	for (int32 i = 0; bRoof && i < 8; ++i)
	{
		const FVector Dir = FRotator(0.f, 22.5f + 45.f * i, 0.f).Vector();
		Hits += GetWorld()->LineTraceSingleByChannel(H, At, At + Dir * RoomRayCm, ECC_Visibility, Q) ? 1 : 0;
	}
	return SpaceFor(false, bRoof, Hits);
}

void ULFBodycamAudioSubsystem::OnShot(const FLFShotInfo& Shot)
{
	if (Bound.IsValid()) { Space = FindSpace(*Bound); }
	Play(*FString::Printf(TEXT("Shots/Shot_%s"), SpaceName(Space)), 2.6f, 0.03f);
	Play(TEXT("Weapon/TriggerReset"), 0.03f, 0.05f, FMath::FRandRange(0.13f, 0.2f));
	UE_LOG(LogTemp, Display, TEXT("CAPTURE sound shot %s game=%.3f"), SpaceName(Space), GetWorld()->GetTimeSeconds());
}

void ULFBodycamAudioSubsystem::OnFootstep(float FootSide, float Intensity)
{
	const ALFBodycamCharacter* Officer = Bound.Get();
	if (!Officer) { return; }
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(LFStepSound), true, Officer);
	Q.bReturnFaceIndex = true;
	const FVector At = Officer->GetActorLocation();
	FString Name;
	bool bRubber = false;
	if (GetWorld()->LineTraceSingleByChannel(H, At, At - FVector(0.f, 0.f, 160.f), ECC_Visibility, Q) && H.GetComponent())
	{
		int32 Section = 0;
		const UMaterialInterface* M = H.FaceIndex >= 0 ? H.GetComponent()->GetMaterialFromCollisionFaceIndex(H.FaceIndex, Section) : nullptr;
		M = M ? M : H.GetComponent()->GetMaterial(0);
		Name = M ? M->GetName() : FString();
		bRubber = ULFBallisticsSubsystem::Classify(H) == ELFBallisticMaterial::Rubber;
	}
	const ELFStepSurface Surface = SurfaceFor(Name, bRubber, Space == ELFMicSpace::Lot);
	const bool bSprint = Officer->IsSprinting(), bCrouched = Officer->bIsCrouched;
	const float V = StepVolume(Intensity, bCrouched, bSprint);
	Play(*FString::Printf(TEXT("Steps/Step_%s"), SurfaceName(Surface)), V, 0.07f);
	if (Surface != ELFStepSurface::Carpet && Surface != ELFStepSurface::Mat)
	{
		// The sole's real grit, where the Game Animation Sample's recordings are on this machine (they are not in git).
		Play(bSprint ? TEXT("Foley/runBackwds") : TEXT("Foley/walk"), V * 0.9f, 0.06f);
	}
	// The vest, sleeves and belt move with every step; hard when running.
	Play(TEXT("Body/Cloth"), bSprint ? 0.13f : (bCrouched ? 0.03f : 0.05f), 0.12f, FMath::FRandRange(0.02f, 0.12f));
	if (FMath::FRand() < (bSprint ? 0.9f : 0.4f)) { Play(TEXT("Body/Belt"), bSprint ? 0.09f : 0.035f, 0.1f, FMath::FRandRange(0.f, 0.1f)); }
	UE_LOG(LogTemp, Display, TEXT("CAPTURE sound step %s (%s)"), SurfaceName(Surface), *Name);
}

// All beds together: low enough that a boot or a sleeve stands out of the rain.
static constexpr float BedLevel = 0.65f;

void ULFBodycamAudioSubsystem::TickBeds(const ALFBodycamCharacter& Officer, float Dt)
{
	const FVector At = Officer.GetActorLocation();
	for (int32 s = 0; s < int32(ELFMicSpace::Count); ++s)
	{
		Weight[s] = FMath::FInterpTo(Weight[s], s == int32(Space) ? 1.f : 0.f, Dt, 4.f);
	}
	float Ballast = 0.f;
	for (const auto& T : Tubes)
	{
		const ULightComponent* L = T.Key.Get();
		if (!L) { continue; }
		const float D = float(FVector::Dist(L->GetComponentLocation(), At));
		const float Lit = L->IsVisible() ? L->Intensity / T.Value : 0.f;
		// Loudest while it struggles, a thin buzz while it burns, a tick of silence when it is out.
		const float State = Lit < 0.05f ? 0.15f : (Lit < 0.85f ? 1.f : 0.45f);
		Ballast = FMath::Max(Ballast, State / (1.f + FMath::Square(D / 150.f)));
	}
	const float TvD = Television.IsValid() ? float(FVector::Dist(Television->GetComponentLocation(), At)) : 1.e5f;
	const float VendD = float(FVector::Dist(FVector(1440.f, -170.f, 100.f), At));   // the ice and soda machines in create_motel_map.py
	for (FBed& B : Beds)
	{
		UAudioComponent* A = B.Voice.Get();
		if (!A) { continue; }
		float V = 0.f;
		for (int32 s = 0; s < int32(ELFMicSpace::Count); ++s) { V += Weight[s] * B.Level[s]; }
		if (B.Name == FStringView(TEXT("Ballast"))) { V *= 0.09f * Ballast; }
		else if (B.Name == FStringView(TEXT("CRT"))) { V *= 0.09f / (1.f + FMath::Square(TvD / 250.f)); }
		else if (B.Name == FStringView(TEXT("Vending"))) { V *= 0.10f / (1.f + FMath::Square(VendD / 250.f)); }
		V = FMath::Max(V * BedLevel, 0.0005f);
		if (FMath::Abs(V - B.Now) > 0.02f * FMath::Max(B.Now, 0.f))
		{
			B.Now = V;
			A->SetVolumeMultiplier(V);
		}
	}
	BedLogTimer -= Dt;
	if (BedLogTimer <= 0.f)
	{
		BedLogTimer = 10.f;
		FString Line;
		for (const FBed& B : Beds)
		{
			if (const UAudioComponent* A = B.Voice.Get()) { Line += FString::Printf(TEXT(" %s=%.4f%s"), B.Name, B.Now, A->IsPlaying() ? TEXT("") : TEXT("(stopped)")); }
		}
		UE_LOG(LogTemp, Log, TEXT("CAPTURE sound beds in %s:%s"), SpaceName(Space), *Line);
	}
	SquelchTimer -= Dt;
	if (SquelchTimer <= 0.f)
	{
		SquelchTimer = FMath::FRandRange(25.f, 70.f);
		Play(TEXT("Radio/Squelch"), 0.035f, 0.03f);
	}
}

void ULFBodycamAudioSubsystem::TickHandling(const ALFBodycamCharacter& Officer, float Dt)
{
	const ULFWeaponDynamicsComponent* Gun = Officer.GetWeaponDynamics();
	const uint8 State = uint8(Officer.GetGunState());
	const bool bLocked = Gun && Gun->IsSlideLocked();
	const bool bAimed = Officer.GetAimAlpha() > 0.15f;
	const ALFBodycamCharacter::FReloadMagState& Mag = Officer.GetReloadMagState();
	bool bLight = false;
	for (const UActorComponent* C : Officer.GetComponents())
	{
		if (C && C->GetFName() == TEXT("Flashlight")) { bLight = CastChecked<USceneComponent>(C)->IsVisible(); break; }
	}
	const FRotator View = Officer.GetAimRotation();
	const AActor* Dropped = Mag.DroppedMag.Get();
	const float Fall = Dropped ? float(Dropped->GetVelocity().Z) : 0.f;
	if (bHaveState)
	{
		const bool bSameGun = State == LastGun;
		if (!bSameGun && State == uint8(ELFGunState::Drawing)) { Play(TEXT("Weapon/HolsterOut"), 0.09f, 0.05f, 0.15f); }
		if (!bSameGun && State == uint8(ELFGunState::Holstering)) { Play(TEXT("Weapon/HolsterIn"), 0.09f, 0.05f, 0.4f); }
		if (bLocked && !bLastSlideLocked) { Play(TEXT("Weapon/SlideLock"), 0.12f); }
		if (!bLocked && bLastSlideLocked) { Play(TEXT("Weapon/SlideRelease"), 0.2f); }
		if (bLight != bLastLight && bSameGun && State == uint8(ELFGunState::Ready)) { Play(TEXT("Weapon/LightSwitch"), 0.07f); }
		if (bAimed != bLastAimed)
		{
			Play(TEXT("Body/Cloth"), 0.05f, 0.1f);
			Play(TEXT("Weapon/Grip"), 0.035f, 0.08f, 0.12f);
		}
		// The reload, at the marks UpdateReloadMagazines poses it by.
		auto Passed = [&](float U) { return LastReload < U && Mag.Phase >= U; };
		if (Passed(0.12f)) { Play(TEXT("Weapon/MagRelease"), 0.08f); }
		if (Passed(0.30f)) { Play(TEXT("Body/Belt"), 0.05f); Play(TEXT("Body/Cloth"), 0.05f); }
		if (Passed(0.61f)) { Play(TEXT("Weapon/MagIn"), 0.08f); }
		if (Passed(0.70f)) { Play(TEXT("Weapon/MagSeat"), 0.17f); }
		if (LastMagFall < -120.f && Fall > -40.f && Dropped) { Play(TEXT("Weapon/MagDrop"), 0.07f); }
		// Turning on the spot drags the sleeves over the vest.
		TurnRustle += FMath::Abs(FRotator::NormalizeAxis(View.Yaw - LastView.Yaw));
		if (TurnRustle > 70.f)
		{
			TurnRustle = 0.f;
			Play(TEXT("Body/Cloth"), 0.06f, 0.12f);
			if (FMath::FRand() < 0.3f) { Play(TEXT("Body/Belt"), 0.016f); }
		}
	}
	bHaveState = true;
	LastGun = State;
	bLastSlideLocked = bLocked;
	bLastLight = bLight;
	bLastAimed = bAimed;
	LastReload = Mag.Phase;
	LastMagFall = Fall;
	LastView = View;
}

void ULFBodycamAudioSubsystem::TickBreath(const ALFBodycamCharacter& Officer, float Dt)
{
	BreathTimer -= Dt;
	float Effort = 0.f;
	if (const ULFBodycamRigComponent* ChestRig = Officer.FindComponentByClass<ULFBodycamRigComponent>())
	{
		const bool bRisingNow = ChestRig->IsChestRising();
		if (!bHasChestPhase)
		{
			bHasChestPhase = true;
			bLastRising = bRisingNow;
			return;
		}
		if (bLastRising == bRisingNow) { return; }
		bLastRising = bRisingNow;
		if (BreathTimer > 0.f) { return; }
		BreathTimer = 0.25f;
		bBreathIn = bRisingNow;
		Effort = ChestRig->GetChestEffort();
	}
	else
	{
		bHasChestPhase = false;
		if (BreathTimer > 0.f) { return; }
		BreathTimer = 2.f;
	}
	const float V = 0.004f + 0.055f * FMath::Square(FMath::Clamp((Effort - 0.05f) / 0.6f, 0.f, 1.f));
	Play(bBreathIn ? TEXT("Body/Breath_In") : TEXT("Body/Breath_Out"), V, 0.06f);
	if (!bBreathIn && Effort > 0.3f) { Play(TEXT("Body/Cloth"), 0.012f, 0.1f); }   // the vest rises and falls
	bBreathIn = !bBreathIn;
}
