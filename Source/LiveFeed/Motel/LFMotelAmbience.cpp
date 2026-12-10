#include "Motel/LFMotelAmbience.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInstanceDynamic.h"

ALFMotelAmbience::ALFMotelAmbience()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

void ALFMotelAmbience::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false);
		return;
	}
	Gather();
	GatherDoors();

	if (!bRain || RainStreaks <= 0)
	{
		return;
	}
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LiveFeed/Motel/M_MotelRain.M_MotelRain"));
	if (!Plane || !Mat)
	{
		return;
	}
	Rain = NewObject<UInstancedStaticMeshComponent>(this, TEXT("Rain"));
	Rain->SetStaticMesh(Plane);
	Rain->SetMobility(EComponentMobility::Movable);
	Rain->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rain->SetCastShadow(false);
	Rain->bDisallowNanite = true;
	Rain->SetupAttachment(RootComponent);
	Rain->RegisterComponent();
	RainMID = UMaterialInstanceDynamic::Create(Mat, this);
	RainMID->SetScalarParameterValue(TEXT("BoxHeight"), RainBox.Z);
	Rain->SetMaterial(0, RainMID);
	// The engine's plane is 100 x 100 cm in XY facing +Z; stand it up (pitch 90: its X runs down) and size it.
	FRandomStream R(20261209);
	TArray<FTransform> Xf;
	Xf.Reserve(RainStreaks);
	for (int32 i = 0; i < RainStreaks; ++i)
	{
		const FVector At(R.FRandRange(-0.5f, 0.5f) * RainBox.X, R.FRandRange(-0.5f, 0.5f) * RainBox.Y, 0.f);
		const FRotator Q(90.f, R.FRandRange(0.f, 360.f), 0.f);
		Xf.Add(FTransform(Q, At, FVector(RainStreakSize.Y / 100.f, RainStreakSize.X / 100.f, 1.f)));
	}
	Rain->AddInstances(Xf, false);
	// The roofs: up to four tagged actors' footprints and undersides.
	int32 N = 0;
	for (TActorIterator<AActor> It(GetWorld()); It && N < 4; ++It)
	{
		if (It->ActorHasTag(TEXT("RainShelter")))
		{
			const FBox B = It->GetComponentsBoundingBox(true);
			RainMID->SetVectorParameterValue(*FString::Printf(TEXT("ShelterLo%d"), N), FLinearColor(B.Min.X, B.Min.Y, B.Max.Z, 0.f));
			RainMID->SetVectorParameterValue(*FString::Printf(TEXT("ShelterHi%d"), N), FLinearColor(B.Max.X, B.Max.Y, 0.f, 0.f));
			++N;
		}
	}
}

void ALFMotelAmbience::Gather()
{
	static const TPair<FName, FDriven::EKind> Kinds[] = {
		{ TEXT("Flicker"), FDriven::EKind::Flicker }, { TEXT("Fail"), FDriven::EKind::Fail }, { TEXT("CRT"), FDriven::EKind::CRT } };
	TMap<FName, int32> GroupOf;   // tag + label stem -> one driven group (a light and its tube flicker together)
	int32 Seed = 7;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* A = *It;
		if (A->ActorHasTag(TEXT("Dead")))
		{
			TArray<ULightComponent*> Lights;
			A->GetComponents(Lights);
			for (ULightComponent* L : Lights)
			{
				L->SetVisibility(false);
			}
			TArray<UStaticMeshComponent*> Meshes;
			A->GetComponents(Meshes);
			for (UStaticMeshComponent* M : Meshes)
			{
				if (UMaterialInstanceDynamic* MID = M->CreateAndSetMaterialInstanceDynamic(0))
				{
					MID->SetScalarParameterValue(TEXT("Emissive"), 0.f);
				}
			}
			continue;
		}
		for (const auto& K : Kinds)
		{
			if (!A->ActorHasTag(K.Key))
			{
				continue;
			}
			// A light and its glowing tube share a group tag ("G<n>"); anything else is its own group.
			FString Key = A->GetName();
			for (const FName& T : A->Tags)
			{
				const FString TS = T.ToString();
				if (TS.Len() > 1 && TS[0] == TEXT('G') && TS.RightChop(1).IsNumeric())
				{
					Key = TS;
				}
			}
			const FName GroupKey(*(K.Key.ToString() + TEXT("_") + Key));
			int32* Found = GroupOf.Find(GroupKey);
			if (!Found)
			{
				FDriven D;
				D.Kind = K.Value;
				D.Random.Initialize(Seed += 101);
				D.Timer = D.Random.FRandRange(0.5f, 4.f);
				Found = &GroupOf.Add(GroupKey, Driven.Add(MoveTemp(D)));
			}
			FDriven& D = Driven[*Found];
			TArray<ULightComponent*> Lights;
			A->GetComponents(Lights);
			for (ULightComponent* L : Lights)
			{
				D.Lights.Add(L);
				D.BaseIntensity.Add(L->Intensity);
			}
			TArray<UStaticMeshComponent*> Meshes;
			A->GetComponents(Meshes);
			for (UStaticMeshComponent* M : Meshes)
			{
				if (UMaterialInstanceDynamic* MID = M->CreateAndSetMaterialInstanceDynamic(0))
				{
					float E = 0.f;
					MID->GetScalarParameterValue(FName(TEXT("Emissive")), E);
					D.Glows.Add(MID);
					D.BaseGlow.Add(E);
				}
			}
		}
	}
}

float ALFMotelAmbience::AdvanceFlicker(FDriven& D, float Dt) const
{
	// Steady for a few seconds, then 1-4 quick drop-outs (40-120 ms, down to 0-40 %), 30-150 ms apart.
	D.Timer -= Dt;
	while (D.Timer <= 0.f)
	{
		if (D.bDropped)
		{
			D.bDropped = false;
			D.Level = 1.f;
			D.Timer += D.Phase > 0 ? D.Random.FRandRange(0.03f, 0.15f) : D.Random.FRandRange(FlickerQuietSeconds.X, FlickerQuietSeconds.Y);
		}
		else
		{
			if (D.Phase <= 0)
			{
				D.Phase = D.Random.RandRange(1, 4);
			}
			--D.Phase;
			D.bDropped = true;
			D.Level = D.Random.FRandRange(0.f, 0.4f);
			D.Timer += D.Random.FRandRange(0.04f, 0.12f);
		}
	}
	return D.Level;
}

float ALFMotelAmbience::FailingTubeLevel(FRandomStream& Random, float& Timer, int32& Phase, float Dt)
{
	// A tube whose starter keeps trying: dark (0.4-2.5 s), then 2-6 strike blinks (on 30-80 ms, off 40-120 ms), then it
	// holds lit (0.2-3 s) with a faint 0.85-1 shimmer, then goes out again. Phase: 0 dark, >0 blinks left (odd = on),
	// -1 lit.
	Timer -= Dt;
	while (Timer <= 0.f)
	{
		if (Phase == 0)
		{
			Phase = 2 * Random.RandRange(2, 6);
			Timer += Random.FRandRange(0.03f, 0.08f);
		}
		else if (Phase > 0)
		{
			--Phase;
			if (Phase == 0)
			{
				Phase = -1;
				Timer += Random.FRandRange(0.2f, 3.f);
			}
			else
			{
				Timer += (Phase & 1) ? Random.FRandRange(0.03f, 0.08f) : Random.FRandRange(0.04f, 0.12f);
			}
		}
		else
		{
			Phase = 0;
			Timer += Random.FRandRange(0.4f, 2.5f);
		}
	}
	if (Phase < 0)
	{
		return Random.FRandRange(0.85f, 1.f);
	}
	return Phase > 0 && (Phase & 1) ? 1.f : 0.f;
}

void ALFMotelAmbience::Apply(FDriven& D) const
{
	for (int32 i = 0; i < D.Lights.Num(); ++i)
	{
		if (ULightComponent* L = D.Lights[i].Get())
		{
			L->SetIntensity(D.BaseIntensity[i] * D.Level);
		}
	}
	for (int32 i = 0; i < D.Glows.Num(); ++i)
	{
		if (UMaterialInstanceDynamic* M = D.Glows[i].Get())
		{
			M->SetScalarParameterValue(TEXT("Emissive"), D.BaseGlow[i] * D.Level);
		}
	}
}

void ALFMotelAmbience::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TickDoors(DeltaSeconds);
	for (FDriven& D : Driven)
	{
		const float Before = D.Level;
		switch (D.Kind)
		{
		case FDriven::EKind::Flicker:
			AdvanceFlicker(D, DeltaSeconds);
			break;
		case FDriven::EKind::Fail:
			D.Level = FailingTubeLevel(D.Random, D.Timer, D.Phase, DeltaSeconds);
			break;
		case FDriven::EKind::CRT:
			// The picture's brightness jumps with the static, ~15 times a second.
			D.Timer -= DeltaSeconds;
			if (D.Timer <= 0.f)
			{
				D.Timer = 1.f / 15.f;
				D.Level = D.Random.FRandRange(0.6f, 1.1f);
			}
			break;
		}
		if (D.Level != Before)
		{
			Apply(D);
		}
	}
	// Keep the rain box round the camera: its floor 5 m below, snapped to 1 m so the streaks don't swim with every step.
	if (Rain)
	{
		if (const APlayerController* PC = GetWorld()->GetFirstPlayerController(); PC && PC->PlayerCameraManager)
		{
			const FVector C = PC->PlayerCameraManager->GetCameraLocation();
			const FVector Snap(FMath::GridSnap(C.X, 100.f), FMath::GridSnap(C.Y, 100.f), FMath::GridSnap(C.Z - 500.f, 100.f));
			if (!Snap.Equals(GetActorLocation(), 1.f))
			{
				SetActorLocation(Snap);
			}
		}
	}
}

// ---------- Push doors (playtest round 4: the player went through room 205's door without it ever opening) ----------

FVector ALFMotelAmbience::RotateAboutHinge(const FVector& Point, const FVector& Hinge, float Degrees)
{
	return Hinge + FRotator(0.f, Degrees, 0.f).RotateVector(Point - Hinge);
}

void ALFMotelAmbience::GatherDoors()
{
	Doors.Reset();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (!It->ActorHasTag(TEXT("PushDoor")))
		{
			continue;
		}
		FDoor D;
		AActor* Slab = *It;
		// The slab is a box DoorHalfWidthCm * 2 long along its own X, so the hinge is that far back from its centre.
		D.Middle = Slab->GetActorLocation();
		D.Hinge = D.Middle - Slab->GetActorForwardVector() * DoorHalfWidthCm;
		D.Hinge.Z = D.Middle.Z;
		D.Parts.Add(Slab);
		// Its knob and number plate: PushDoorPart actors within a door's width of the slab.
		for (TActorIterator<AActor> P(GetWorld()); P; ++P)
		{
			if (P->ActorHasTag(TEXT("PushDoorPart")) && FVector::Dist2D(P->GetActorLocation(), D.Middle) < 2.f * DoorHalfWidthCm)
			{
				D.Parts.Add(*P);
			}
		}
		for (const TWeakObjectPtr<AActor>& A : D.Parts)
		{
			A->GetRootComponent()->SetMobility(EComponentMobility::Movable);
			D.Closed.Add(A->GetActorTransform());
		}
		Doors.Add(MoveTemp(D));
	}
}

void ALFMotelAmbience::SetDoorBlocksPawn(FDoor& D, bool bBlock)
{
	for (const TWeakObjectPtr<AActor>& A : D.Parts)
	{
		if (UPrimitiveComponent* P = A.IsValid() ? Cast<UPrimitiveComponent>(A->GetRootComponent()) : nullptr)
		{
			P->SetCollisionResponseToChannel(ECC_Pawn, bBlock ? ECR_Block : ECR_Ignore);
		}
	}
}

void ALFMotelAmbience::TickDoors(float Dt)
{
	if (Doors.Num() == 0)
	{
		return;
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	for (FDoor& D : Doors)
	{
		if (!D.bOpening && Pawn)
		{
			// Pushed: the player is at the door and facing it (walking into it).
			const FVector To = D.Middle - Pawn->GetActorLocation();
			const bool bNear = FVector::Dist2D(Pawn->GetActorLocation(), D.Middle) < DoorPushDistanceCm;
			const bool bFacing = FVector::DotProduct(To.GetSafeNormal2D(), Pawn->GetActorForwardVector().GetSafeNormal2D()) > 0.5f;
			D.bOpening = bNear && bFacing;
			if (D.bOpening)
			{
				// While it swings the door can't shove the player (a teleported slab depenetrates the capsule backwards).
				SetDoorBlocksPawn(D, false);
			}
		}
		if (!D.bOpening || D.Angle >= 1.f)
		{
			continue;
		}
		D.Angle = FMath::Min(D.Angle + Dt / FMath::Max(DoorSwingSeconds, 0.05f), 1.f);
		if (D.Angle >= 1.f)
		{
			SetDoorBlocksPawn(D, true);   // open against the wall: solid again
		}
		// Eased: a shove, then the door coasts and slows.
		const float Deg = DoorOpenDegrees * (1.f - FMath::Square(1.f - D.Angle));
		for (int32 i = 0; i < D.Parts.Num(); ++i)
		{
			if (AActor* A = D.Parts[i].Get())
			{
				const FTransform& C = D.Closed[i];
				A->SetActorLocationAndRotation(RotateAboutHinge(C.GetLocation(), D.Hinge, Deg),
					FRotator(0.f, Deg, 0.f).Quaternion() * C.GetRotation(), false, nullptr, ETeleportType::None);
			}
		}
	}
}
