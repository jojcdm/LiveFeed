#include "Range/LFRangeManager.h"

#include "Range/LFRangeTarget.h"
#include "Range/LFTestSuspect.h"
#include "Weapon/LFGunSmoke.h"
#include "Components/LightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"

ALFRangeManager::ALFRangeManager()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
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
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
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
			}
		}
	}
	if (ULFGunSmokeSubsystem* Smoke = GetWorld()->GetSubsystem<ULFGunSmokeSubsystem>())
	{
		Smoke->SetAmbient(AirCurrentCmS, bIndoor);
	}
	SetNight(bStartInNightMode);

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
