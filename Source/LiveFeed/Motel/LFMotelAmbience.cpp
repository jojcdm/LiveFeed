#include "Motel/LFMotelAmbience.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SpotLightComponent.h"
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

	GatherTraffic();
	if (bRain)
	{
		BuildRain();
	}
}

// ---------- Rain ----------

UInstancedStaticMeshComponent* ALFMotelAmbience::AddRainLayer(const TCHAR* Name, UMaterialInterface* Mat, int32 Count, const FVector& Box, float BoundsScale)
{
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (!Plane || !Mat || Count <= 0)
	{
		return nullptr;
	}
	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this, Name);
	C->SetStaticMesh(Plane);
	C->SetMobility(EComponentMobility::Movable);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(false);
	C->bDisallowNanite = true;
	C->SetBoundsScale(BoundsScale);
	C->SetUsingAbsoluteLocation(true);
	C->bVisibleInRayTracing = false;
	C->bAffectDynamicIndirectLighting = false;
	C->bAffectDistanceFieldLighting = false;
	C->SetupAttachment(RootComponent);
	C->RegisterComponent();
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Mat, this);
	M->SetVectorParameterValue(TEXT("Box"), FLinearColor(Box.X, Box.Y, Box.Z, 0.f));
	C->SetMaterial(0, M);
	// Each instance is a 1 cm square at a random place in the box: the vertex shader makes it a streak or a splash there.
	FRandomStream R(20261209 + RainLayers.Num());
	TArray<FTransform> Xf;
	Xf.Reserve(Count);
	for (int32 i = 0; i < Count; ++i)
	{
		Xf.Add(FTransform(FQuat::Identity, FVector(R.FRandRange(-0.5f, 0.5f) * Box.X, R.FRandRange(-0.5f, 0.5f) * Box.Y, R.FRandRange(-0.5f, 0.5f) * Box.Z),
			FVector(0.01f)));
	}
	C->AddInstances(Xf, false);
	RainLayers.Add(C);
	RainMIDs.Add(M);
	RainBoxes.Add(Box);
	return C;
}

void ALFMotelAmbience::BuildRain()
{
	UMaterialInterface* Streak = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LiveFeed/Motel/M_MotelRain.M_MotelRain"));
	// More short, fine drops (E2-13: five times round 1's). Preserve zero-count layers and cap the extra
	// instance work for maps with custom settings.
	const auto DropCount = [](int32 Count, float Scale)
	{
		return FMath::Clamp(FMath::RoundToInt(Count * Scale), 0, 40000);
	};
	auto* NearLayer = AddRainLayer(TEXT("RainNear"), Streak, DropCount(RainStreaksNear, 4.0f), RainBoxNear, 3.f);
	auto* FarLayer = AddRainLayer(TEXT("RainFar"), Streak, DropCount(RainStreaks, 4.6f), RainBox, 3.f);
	for (UMaterialInstanceDynamic* M : RainMIDs)
	{
		M->SetScalarParameterValue(TEXT("WidthCm"), FMath::Max(0.01f, float(RainStreakSize.X) * 0.82f));
		M->SetScalarParameterValue(TEXT("LengthCm"), float(RainStreakSize.Y) * 0.72f);
	}
	if (NearLayer)
	{
		RainMIDs[0]->SetScalarParameterValue(TEXT("FarFade"), 0.5f * RainBoxNear.X);
	}
	if (FarLayer)
	{
		RainMIDs.Last()->SetScalarParameterValue(TEXT("NearFade"), NearLayer ? 0.35f * RainBoxNear.X : 25.f);
		RainMIDs.Last()->SetScalarParameterValue(TEXT("FarFade"), 0.5f * RainBox.X);
	}
	auto* SplashLayer = AddRainLayer(TEXT("RainSplash"), LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LiveFeed/Motel/M_MotelSplash.M_MotelSplash")),
		Splashes, FVector(SplashAreaCm, SplashAreaCm, 1.f), 3.f);
	if (SplashLayer)
	{
		SplashLayer->SetBoundsScale(2.f * SplashAreaCm);   // a flat box otherwise: a bounds scale of 3 would cull it from above
	}

	int32 Shelters = 0;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		// The roofs and cars: footprints and tops.
		if (Shelters < 8 && It->ActorHasTag(TEXT("RainShelter")))
		{
			const FBox B = It->GetComponentsBoundingBox(true);
			for (UMaterialInstanceDynamic* M : RainMIDs)
			{
				M->SetVectorParameterValue(*FString::Printf(TEXT("ShelterLo%d"), Shelters), FLinearColor(B.Min.X, B.Min.Y, B.Max.Z, 0.f));
				M->SetVectorParameterValue(*FString::Printf(TEXT("ShelterHi%d"), Shelters), FLinearColor(B.Max.X, B.Max.Y, 0.f, 0.f));
			}
			++Shelters;
		}
		if (RainLights.Num() < 8 && It->ActorHasTag(TEXT("RainLight")))
		{
			if (ULightComponent* L = It->FindComponentByClass<ULightComponent>())
			{
				// Lumens to candela on the light's axis, by its shape.
				FRainLight E;
				E.Light = L;
				float Down = 0.f;
				if (const USpotLightComponent* S = Cast<USpotLightComponent>(L))
				{
					E.CandelaPerUnit = 1.f / (2.f * PI * (1.f - FMath::Cos(FMath::DegreesToRadians(S->OuterConeAngle))));
					Down = 1.f;
				}
				else if (L->IsA<URectLightComponent>())
				{
					E.CandelaPerUnit = 1.f / PI;
					Down = 1.f;
				}
				else
				{
					E.CandelaPerUnit = 1.f / (4.f * PI);
				}
				const FVector P = L->GetComponentLocation(), D = L->GetForwardVector();
				const FLinearColor C = L->GetLightColor() * (L->bUseTemperature ? FLinearColor::MakeFromColorTemperature(L->Temperature) : FLinearColor::White);
				for (UMaterialInstanceDynamic* M : RainMIDs)
				{
					M->SetVectorParameterValue(*FString::Printf(TEXT("LampDir%d"), RainLights.Num()), FLinearColor(D.X, D.Y, D.Z, Down));
					M->SetVectorParameterValue(*FString::Printf(TEXT("LampColor%d"), RainLights.Num()), C);
					M->SetVectorParameterValue(*FString::Printf(TEXT("LampPos%d"), RainLights.Num()), FLinearColor(P.X, P.Y, P.Z, 0.f));
				}
				RainLights.Add(E);
			}
		}
	}
}

void ALFMotelAmbience::TickRain()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (RainLayers.Num() == 0 || !PC || !PC->PlayerCameraManager)
	{
		return;
	}
	// Each box moves in whole steps of its own size: the shader wraps the drops round the camera, so nothing jumps.
	const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
	for (int32 i = 0; i < RainLayers.Num(); ++i)
	{
		const FVector& B = RainBoxes[i];
		const FVector At(FMath::GridSnap(Cam.X, B.X), FMath::GridSnap(Cam.Y, B.Y), B.Z > 2.f ? FMath::GridSnap(Cam.Z, B.Z) : 0.0);
		if (!At.Equals(RainLayers[i]->GetComponentLocation(), 1.f))
		{
			RainLayers[i]->SetWorldLocation(At);
		}
	}
	for (int32 i = 0; i < RainLights.Num(); ++i)
	{
		FRainLight& E = RainLights[i];
		const ULightComponent* L = E.Light.Get();
		const float Cd = L && L->IsVisible() ? L->Intensity * E.CandelaPerUnit : 0.f;
		if (FMath::Abs(Cd - E.Sent) > 0.5f)
		{
			E.Sent = Cd;
			const FVector P = L ? L->GetComponentLocation() : FVector::ZeroVector;
			for (UMaterialInstanceDynamic* M : RainMIDs)
			{
				M->SetVectorParameterValue(*FString::Printf(TEXT("LampPos%d"), i), FLinearColor(P.X, P.Y, P.Z, Cd));
			}
		}
	}
	// The weapon light: the strongest spotlight the player carries.
	const APawn* Pawn = PC->GetPawn();
	if (Pawn && (!WeaponLight.IsValid() || WeaponLight->GetOwner() != Pawn))
	{
		TArray<USpotLightComponent*> Spots;
		Pawn->GetComponents(Spots);
		WeaponLight = nullptr;
		for (USpotLightComponent* S : Spots)
		{
			if (!WeaponLight.IsValid() || S->Intensity > WeaponLight->Intensity)
			{
				WeaponLight = S;
			}
		}
	}
	FLinearColor Pos(0.f, 0.f, 0.f, 0.f), Dir(1.f, 0.f, 0.f, 1.f);
	if (const USpotLightComponent* S = WeaponLight.Get(); S && S->IsVisible() && S->IntensityUnits == ELightUnits::Candelas)
	{
		const FVector P = S->GetComponentLocation(), D = S->GetForwardVector();
		Pos = FLinearColor(P.X, P.Y, P.Z, S->Intensity);
		Dir = FLinearColor(D.X, D.Y, D.Z, FMath::Cos(FMath::DegreesToRadians(S->OuterConeAngle)));
	}
	for (UMaterialInstanceDynamic* M : RainMIDs)
	{
		M->SetVectorParameterValue(TEXT("BeamPos"), Pos);
		M->SetVectorParameterValue(TEXT("BeamDir"), Dir);
	}
}

// ---------- Traffic on the road ----------

void ALFMotelAmbience::GatherTraffic()
{
	int32 Seed = 4100;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("Traffic")))
		{
			FTraffic T;
			T.Car = *It;
			T.Start = It->GetActorTransform();
			T.Random.Initialize(Seed += 37);
			T.Speed = T.Random.FRandRange(TrafficSpeed.X, TrafficSpeed.Y);
			T.Along = T.Random.FRandRange(0.f, 0.6f) * TrafficRunCm;   // some are already passing when the level starts
			Traffic.Add(MoveTemp(T));
		}
	}
}

void ALFMotelAmbience::TickTraffic(float Dt)
{
	for (FTraffic& T : Traffic)
	{
		AActor* Car = T.Car.Get();
		if (!Car)
		{
			continue;
		}
		if (T.Wait > 0.f)
		{
			T.Wait -= Dt;
			continue;   // parked at its start, beyond the haze
		}
		T.Along += T.Speed * Dt;
		if (T.Along > TrafficRunCm)
		{
			T.Along = 0.f;
			T.Wait = T.Random.FRandRange(TrafficGapSeconds.X, TrafficGapSeconds.Y);
			T.Speed = T.Random.FRandRange(TrafficSpeed.X, TrafficSpeed.Y);
		}
		Car->SetActorLocation(T.Start.GetLocation() + T.Start.GetRotation().GetForwardVector() * T.Along, false, nullptr, ETeleportType::None);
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
	// Steady for a few seconds, then 1-4 sags (40-140 ms, down to 5-70 %), 30-150 ms apart. The light follows the arc
	// with the phosphor's and the mains ripple's lag, so a sag passes through one or two levels in between, and the
	// tube flutters for a moment after it recovers.
	D.Timer -= Dt;
	while (D.Timer <= 0.f)
	{
		if (D.bDropped)
		{
			D.bDropped = false;
			D.Target = 1.f;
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
			D.Target = D.Random.FRandRange(0.05f, 0.7f);
			D.Timer += D.Random.FRandRange(0.04f, 0.14f);
		}
	}
	const float Settle = D.bDropped || D.Level > 0.985f ? 1.f : D.Random.FRandRange(0.8f, 1.f);
	const float Next = FMath::Lerp(D.Level, D.Target * Settle, 1.f - FMath::Exp(-Dt / (D.bDropped ? 0.03f : 0.045f)));
	return D.Target >= 1.f && Next > 0.985f ? 1.f : Next;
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
			M->SetScalarParameterValue(TEXT("Level"), D.Level);   // M_MotelTube: where along the tube it still glows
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
			D.Level = AdvanceFlicker(D, DeltaSeconds);
			break;
		case FDriven::EKind::Fail:
			// The strike is sharp, the dying is not: a tube fades over a few frames.
			D.Target = FailingTubeLevel(D.Random, D.Timer, D.Phase, DeltaSeconds);
			D.Level = FMath::Lerp(D.Level, D.Target, 1.f - FMath::Exp(-DeltaSeconds / (D.Target > D.Level ? 0.015f : 0.04f)));
			D.Level = D.Level < 0.004f ? 0.f : D.Level;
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
	TickTraffic(DeltaSeconds);
	TickRain();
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
