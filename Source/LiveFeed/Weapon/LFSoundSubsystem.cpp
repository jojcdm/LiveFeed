#include "LFSoundSubsystem.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundSubmix.h"
#include "TimerManager.h"

float ULFSoundSubsystem::MicGain(float DistCm, float RefCm)
{
	RefCm = FMath::Max(RefCm, 1.f);
	if (DistCm <= RefCm)
	{
		return 1.f;
	}
	return FMath::Max(RefCm / DistCm, 0.02f);
}

FString ULFSoundSubsystem::SetFor(ELFImpactSurface Surface, ELFBulletEventKind Kind)
{
	if (Kind == ELFBulletEventKind::Ricochet)
	{
		return TEXT("NearMiss/Ricochet");
	}
	switch (Surface)
	{
	case ELFImpactSurface::Dust:
	case ELFImpactSurface::Concrete:   return TEXT("Impacts/Impact_Concrete");
	case ELFImpactSurface::Steel:      return TEXT("Impacts/Impact_SteelClang");
	case ELFImpactSurface::SheetMetal: return TEXT("Impacts/Impact_Metal");
	case ELFImpactSurface::Wood:       return TEXT("Impacts/Impact_WoodDoor");
	case ELFImpactSurface::Drywall:    return TEXT("Impacts/Impact_Drywall");
	case ELFImpactSurface::Ceramic:
	case ELFImpactSurface::Glass:      return TEXT("Impacts/Impact_Glass");
	case ELFImpactSurface::Plastic:    return TEXT("Impacts/Impact_Drywall");
	case ELFImpactSurface::Water:      return TEXT("Impacts/Impact_Concrete");
	default:                           return FString();   // rubber berm, paper, flesh: no recordings yet
	}
}

FLFSoundSet& ULFSoundSubsystem::Clips(const FString& Set)
{
	if (FLFSoundSet* Found = Sets.Find(Set))
	{
		return *Found;
	}
	FLFSoundSet& New = Sets.Add(Set);
	FString Folder, Name;
	if (!Set.Split(TEXT("/"), &Folder, &Name))
	{
		return New;
	}
	const bool bFoley = Folder == TEXT("Foley");
	for (int32 i = 1; i <= 30; ++i)
	{
		const FString Asset = bFoley ? FString::Printf(TEXT("Foley_fs_1p_sneaker_concrete_%s_%02d"), *Name, i) : FString::Printf(TEXT("%s_%02d"), *Name, i);
		const FString Package = bFoley ? TEXT("/Game/Audio/Foley/SoundWaves/Sneaker/Concrete/") + Asset
			: FString::Printf(TEXT("/Game/LiveFeed/Audio/%s/%s"), *Folder, *Asset);
		if (!FPackageName::DoesPackageExist(Package))
		{
			break;
		}
		if (USoundBase* S = LoadObject<USoundBase>(nullptr, *(Package + TEXT(".") + Asset), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			if (bFoley)
			{
				// Through the same mic as everything else (in memory only: the sample's asset is not changed on disk).
				S->SoundSubmixObject = LoadObject<USoundSubmixBase>(nullptr, TEXT("/Game/LiveFeed/Audio/SM_BodycamMic.SM_BodycamMic"));
			}
			New.Clips.Add(S);
		}
	}
	return New;
}

bool ULFSoundSubsystem::ListenerLocation(FVector& Out) const
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (PC && PC->PlayerCameraManager)
	{
		Out = PC->PlayerCameraManager->GetCameraLocation();
		return true;
	}
	return false;
}

void ULFSoundSubsystem::PlayAt(const FString& Set, const FVector& Pos, float Volume, float RefCm, float LowPassHz)
{
	UWorld* World = GetWorld();
	if (!World || World->IsNetMode(NM_DedicatedServer) || Set.IsEmpty())
	{
		return;
	}
	FLFSoundSet& S = Clips(Set);
	if (S.Clips.Num() == 0)
	{
		return;
	}
	int32 Pick = FMath::RandRange(0, S.Clips.Num() - 1);
	if (S.Clips.Num() > 1 && Pick == S.Last)
	{
		Pick = (Pick + 1) % S.Clips.Num();
	}
	S.Last = Pick;
	FVector Ear;
	const float Dist = ListenerLocation(Ear) ? float(FVector::Dist(Ear, Pos)) : 0.f;
	const float Gain = Volume * PackLevel * MicGain(Dist, RefCm);
	if (Gain < 0.002f)
	{
		return;
	}
	// Non-spatialised: one mono capsule. Pitch varies a little, as no two hits are alike.
	UAudioComponent* A = UGameplayStatics::CreateSound2D(World, S.Clips[Pick], Gain, FMath::FRandRange(0.95f, 1.05f), 0.f,
		nullptr, false, true);
	if (!A)
	{
		return;
	}
	if (LowPassHz < MicLowPassHz)
	{
		A->SetLowPassFilterEnabled(true);
		A->SetLowPassFilterFrequency(LowPassHz);
	}
	const float Delay = ArrivalDelay(Dist);
	if (Delay < 0.004f)
	{
		A->Play();
		return;
	}
	// The light of the hit arrives at once; its sound ~3 ms per metre later.
	FTimerHandle T;
	TWeakObjectPtr<UAudioComponent> Weak(A);
	World->GetTimerManager().SetTimer(T, FTimerDelegate::CreateLambda([Weak]()
	{
		if (Weak.IsValid())
		{
			Weak->Play();
		}
	}), Delay, false);
}

void ULFSoundSubsystem::PlayOnOfficer(const FString& Set, float Volume, float PitchSpread, float DelaySeconds)
{
	UWorld* World = GetWorld();
	if (!World || World->IsNetMode(NM_DedicatedServer))
	{
		return;
	}
	if (DelaySeconds > 0.f)
	{
		FTimerHandle T;
		World->GetTimerManager().SetTimer(T, FTimerDelegate::CreateWeakLambda(this, [this, Set, Volume, PitchSpread]()
		{
			PlayOnOfficer(Set, Volume, PitchSpread, 0.f);
		}), DelaySeconds, false);
		return;
	}
	FLFSoundSet& S = Clips(Set);
	if (S.Clips.Num() == 0)
	{
		return;
	}
	int32 Pick = FMath::RandRange(0, S.Clips.Num() - 1);
	if (S.Clips.Num() > 1 && Pick == S.Last)
	{
		Pick = (Pick + 1) % S.Clips.Num();
	}
	S.Last = Pick;
	UGameplayStatics::PlaySound2D(World, S.Clips[Pick], Volume, FMath::FRandRange(1.f - PitchSpread, 1.f + PitchSpread));
}

void ULFSoundSubsystem::PlayImpact(const FVector& Pos, ELFImpactSurface Surface, ELFBulletEventKind Kind, float EnergyJ, const AActor* HitActor)
{
	// A 9 mm round carries ~500 J; the level follows energy loosely (a spent round barely ticks).
	const float Energy = FMath::Clamp(EnergyJ / 450.f, 0.25f, 1.f);
	float Volume = 0.8f * Energy;
	if (Kind == ELFBulletEventKind::Exit)
	{
		Volume *= 0.6f;   // the far side of what it went through: quieter, and partly hidden behind it
	}
	if (Kind == ELFBulletEventKind::Ricochet)
	{
		// The surface's crack, then the whine of the deformed round going off somewhere else.
		PlayAt(SetFor(Surface, ELFBulletEventKind::Enter), Pos, Volume * 0.6f, 300.f);
		PlayAt(FMath::FRand() < 0.25f ? TEXT("NearMiss/Ricochet_Long") : TEXT("NearMiss/Ricochet"), Pos, 0.7f, 400.f);
		return;
	}
	if (Surface == ELFImpactSurface::Glass && Kind == ELFBulletEventKind::Enter)
	{
		const UWorld* World = GetWorld();
		const double Now = World ? World->GetTimeSeconds() : 0.0;
		const bool bMirror = HitActor && HitActor->ActorHasTag(TEXT("Mirror"));
		const bool bFresh = Now - LastBreakTime > 4.0 || FVector::DistSquared(Pos, LastBreakPos) > FMath::Square(80.f);
		if (bFresh)
		{
			LastBreakTime = Now;
			LastBreakPos = Pos;
			PlayAt(bMirror ? TEXT("GlassBreak/Glass_Mirror") : TEXT("GlassBreak/Glass_Window"), Pos, 0.9f, 300.f);
			PlayAt(TEXT("GlassBreak/Glass_Shards"), Pos, 0.25f, 200.f);
			return;
		}
	}
	PlayAt(SetFor(Surface, Kind), Pos, Volume, 300.f);
	// Hard masonry sometimes lets go of a chunk: a short patter of debris under the crack.
	if ((Surface == ELFImpactSurface::Concrete || Surface == ELFImpactSurface::Dust) && Kind == ELFBulletEventKind::Enter
		&& FMath::FRand() < 0.3f)
	{
		PlayAt(TEXT("Impacts/Impact_ConcreteDebris"), Pos, 0.2f * Energy, 200.f);
	}
}

void ULFSoundSubsystem::PlayBrassLanding(const FVector& Pos, float SpeedCmS, bool bSoftFloor)
{
	// The recordings are brass on concrete; carpet only gives a dull tick, so it is quieter and loses its ring.
	const float Volume = FMath::Clamp(SpeedCmS / 400.f, 0.2f, 1.f) * (bSoftFloor ? 0.12f : 0.4f);
	PlayAt(TEXT("Brass/Brass_Concrete"), Pos, Volume, 150.f, bSoftFloor ? 2500.f : MicLowPassHz);
}

void ULFSoundSubsystem::PlayNearMiss(const FVector& Pos)
{
	PlayAt(FMath::FRand() < 0.5f ? TEXT("NearMiss/NearMiss_Crack") : TEXT("NearMiss/NearMiss_Flyby"), Pos, 0.9f, 200.f);
}
