#include "Range/LFRangeManager.h"

#include "Range/LFRangeTarget.h"
#include "Range/LFTestSuspect.h"
#include "Weapon/LFGunSmoke.h"
#include "Components/LightComponent.h"
#include "Components/LocalLightComponent.h"
#include "Engine/TextureLightProfile.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"

ALFRangeManager::ALFRangeManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

int32 ALFRangeManager::ApplyScannedSurfaces(UWorld* World)
{
	if (!World)
	{
		return 0;
	}
	// The procedural instance each scan replaces. Steel and Berm keep their words, so the ballistics still read them as
	// steel and rubber; Floor and Wall read as concrete, Ceiling as drywall, as before.
	static const TCHAR* Pairs[][2] = {
		{ TEXT("MI_Range_Concrete"), TEXT("MI_Scan_Floor") }, { TEXT("MI_Range_Wall"), TEXT("MI_Scan_Wall") },
		{ TEXT("MI_Range_Ceiling"), TEXT("MI_Scan_Ceiling") }, { TEXT("MI_Range_Steel"), TEXT("MI_Scan_Steel") },
		{ TEXT("MI_Range_Berm"), TEXT("MI_Scan_Berm") },
	};
	TMap<FName, UMaterialInterface*> Swap;
	for (const auto& P : Pairs)
	{
		const FString Pkg = FString::Printf(TEXT("/Game/LiveFeed/Range/Scanned/%s"), P[1]);
		if (FPackageName::DoesPackageExist(Pkg))
		{
			if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s.%s"), *Pkg, P[1])))
			{
				Swap.Add(FName(P[0]), M);
			}
		}
	}
	int32 Changed = 0;
	if (Swap.Num() == 0)
	{
		return 0;
	}
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (Cast<ALFRangeTarget>(*It))
		{
			continue;   // the targets' own steel staples stay as they are
		}
		TArray<UStaticMeshComponent*> Meshes;
		It->GetComponents(Meshes);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			for (int32 i = 0; i < Mesh->GetNumMaterials(); ++i)
			{
				const UMaterialInterface* Cur = Mesh->GetMaterial(i);
				if (UMaterialInterface* const* To = Cur ? Swap.Find(Cur->GetFName()) : nullptr)
				{
					Mesh->SetMaterial(i, *To);
					++Changed;
				}
			}
		}
	}
	return Changed;
}

ALFRangeManager* ALFRangeManager::Find(const UWorld* World)
{
	if (World)
	{
		for (TActorIterator<ALFRangeManager> It(const_cast<UWorld*>(World)); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void ALFRangeManager::BeginPlay()
{
	Super::BeginPlay();
	const FVector2D TubeAt(FailingTubeNear);
	float TubeLightDist = 60.f, TubeFixtureDist = 60.f;   // nearest within 60 cm
	AActor* TubeLightActor = nullptr;
	UTextureLightProfile* Profile = FixtureProfile.LoadSynchronous();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const float D = FVector2D::Distance(FVector2D(It->GetActorLocation()), TubeAt);
		if (It->ActorHasTag(TEXT("RangeLight")))
		{
			TArray<ULightComponent*> Lights;
			It->GetComponents(Lights);
			for (ULightComponent* L : Lights)
			{
				if (Profile)
				{
					L->SetIESTexture(Profile);
				}
				if (ULocalLightComponent* Local = Cast<ULocalLightComponent>(L); Local && RangeLightRadiusCm > 0.f)
				{
					Local->SetAttenuationRadius(RangeLightRadiusCm);
				}
			}
			if (bFailingTube && D < TubeLightDist)
			{
				TubeLightDist = D;
				TubeLightActor = *It;
			}
		}
		if (!It->ActorHasTag(TEXT("RangeFixture")))
		{
			continue;
		}
		TArray<UStaticMeshComponent*> Meshes;
		It->GetComponents(Meshes);
		for (UStaticMeshComponent* M : Meshes)
		{
			if (UMaterialInstanceDynamic* MID = M->CreateAndSetMaterialInstanceDynamic(0))
			{
				FixtureMIDs.Add(MID);
				if (bFailingTube && D < TubeFixtureDist)
				{
					TubeFixtureDist = D;
					TubeMID = MID;
				}
			}
		}
	}
	if (TubeLightActor)
	{
		TArray<ULightComponent*> Lights;
		TubeLightActor->GetComponents(Lights);
		for (ULightComponent* L : Lights)
		{
			TubeLights.Add(L);
			TubeBaseIntensity.Add(L->Intensity);
		}
		SetActorTickEnabled(GetNetMode() != NM_DedicatedServer);
	}
	if (ULFGunSmokeSubsystem* Smoke = GetWorld()->GetSubsystem<ULFGunSmokeSubsystem>())
	{
		Smoke->SetAmbient(AirCurrentCmS, bIndoor);
	}
	SetNight(bStartInNightMode);
	if (bScannedSurfaces && GetNetMode() != NM_DedicatedServer)
	{
		const int32 N = ApplyScannedSurfaces(GetWorld());
		UE_LOG(LogTemp, Log, TEXT("LIVE FEED: scanned surfaces on %d range slots"), N);
	}

	if (bSpawnTestSuspect && HasAuthority() && !TActorIterator<ALFTestSuspect>(GetWorld()))
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		GetWorld()->SpawnActor<ALFTestSuspect>(SuspectLocation, FRotator(0.f, SuspectYaw, 0.f), Params);
	}
}

void ALFRangeManager::SetNight(bool bInNight)
{
	bNight = bInNight;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("RangeLight")))
		{
			TArray<ULightComponent*> Lights;
			It->GetComponents(Lights);
			for (ULightComponent* L : Lights)
			{
				L->SetVisibility(!bNight);
			}
		}
	}
	for (UMaterialInstanceDynamic* MID : FixtureMIDs)
	{
		MID->SetScalarParameterValue(TEXT("Emissive"), bNight ? 0.f : FixtureEmissive);
	}
}

float ALFRangeManager::AdvanceFailingTube(float Dt)
{
	// A tube on its way out: steady for a few seconds, then a burst of 1-5 quick drop-outs (40-140 ms, down to
	// 5-45 %), each followed by a short recovery (30-180 ms), sometimes a slow dim-and-recover.
	TubeTimer -= Dt;
	while (TubeTimer <= 0.f)
	{
		if (bTubeDropped)
		{
			bTubeDropped = false;
			TubeLevel = 1.f;
			TubeTimer += TubeDropsLeft > 0 ? TubeRandom.FRandRange(0.03f, 0.18f)
				: TubeRandom.FRandRange(FailingTubeQuietSeconds.X, FailingTubeQuietSeconds.Y);
		}
		else
		{
			if (TubeDropsLeft <= 0)
			{
				TubeDropsLeft = TubeRandom.RandRange(1, 5);
			}
			--TubeDropsLeft;
			bTubeDropped = true;
			TubeLevel = TubeRandom.FRand() < 0.15f ? TubeRandom.FRandRange(0.55f, 0.75f) : TubeRandom.FRandRange(0.05f, 0.45f);
			TubeTimer += TubeLevel > 0.5f ? TubeRandom.FRandRange(0.25f, 0.6f) : TubeRandom.FRandRange(0.04f, 0.14f);
		}
	}
	return TubeLevel;
}

void ALFRangeManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Level = bNight ? 0.f : AdvanceFailingTube(DeltaSeconds);
	if (bNight)
	{
		return;
	}
	for (int32 i = 0; i < TubeLights.Num(); ++i)
	{
		if (TubeLights[i])
		{
			TubeLights[i]->SetIntensity(TubeBaseIntensity[i] * Level);
		}
	}
	if (TubeMID)
	{
		TubeMID->SetScalarParameterValue(TEXT("Emissive"), FixtureEmissive * Level);
	}
}

void ALFRangeManager::ResetTargets()
{
	for (TActorIterator<ALFRangeTarget> It(GetWorld()); It; ++It)
	{
		It->ClearHoles();
	}
	for (TActorIterator<ALFTestSuspect> It(GetWorld()); It; ++It)
	{
		It->Revive();
	}
}
