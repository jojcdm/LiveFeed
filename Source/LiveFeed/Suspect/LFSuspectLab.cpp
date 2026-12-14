#include "Suspect/LFSuspectLab.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/ConstraintInstance.h"
#include "Range/LFTestSuspect.h"

FString ULFSuspectLab::DropTest(FName Bone, float Seconds, int32 Variant, bool bOldWay)
{
	FString Out;
#if WITH_EDITOR
	UWorld::InitializationValues Init;
	Init.ShouldSimulatePhysics(true).CreatePhysicsScene(true);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("LFSuspectLab"), nullptr, true, ERHIFeatureLevel::Num, &Init);
	FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
	Ctx.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	World->GetWorldSettings()->NotifyBeginPlay();
	if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
	{
		AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(FVector(0, 0, -50), FRotator::ZeroRotator);
		Floor->SetMobility(EComponentMobility::Movable);
		Floor->GetStaticMeshComponent()->SetStaticMesh(Cube);
		Floor->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
		Floor->SetActorScale3D(FVector(40, 40, 1));
	}
	// Yaw -90: the mannequin's +Y faces +X. Variant only moves him, which changes the seed.
	const FVector Home(Variant * 13.f, 0.f, 0.f);
	ALFTestSuspect* S = World->SpawnActor<ALFTestSuspect>(Home, FRotator(0.f, -90.f, 0.f));
	USkeletalMeshComponent* Body = S->GetBody();
	auto Step = [&](float Dt)
	{
		const int32 Ticks = S->GetTickCount();
		World->Tick(LEVELTICK_All, Dt);
		++GFrameCounter;
		if (S->GetTickCount() == Ticks)
		{
			S->Tick(Dt);
		}
	};
	for (int32 i = 0; i < 20; ++i)
	{
		Step(1.f / 60.f);
	}
	if (bOldWay)
	{
		Body->SetSimulatePhysics(true);
		Body->SetAllBodiesPhysicsBlendWeight(1.f);
		Body->WakeAllRigidBodies();
		Body->AddImpulseAtLocation(FVector(-1.f, 0.f, 0.f) * 320.f * Body->GetBodyInstance(Bone)->GetBodyMass(), Body->GetBoneLocation(Bone), Bone);
	}
	else
	{
		FHitResult H(S, Body, Body->GetBoneLocation(Bone), FVector::ForwardVector);
		H.BoneName = Bone;
		if (Variant >= 10)   // hit but not killed: he sinks to a knee and goes down from there when he faints
		{
			UGameplayStatics::ApplyPointDamage(S, 20.f + (Variant % 10) * 4.f, -FVector::ForwardVector, H, nullptr, nullptr, nullptr);
			for (int32 i = 0; i < 1800 && !S->IsDead(); ++i)
			{
				Step(1.f / 60.f);
			}
		}
		else
		{
			UGameplayStatics::ApplyPointDamage(S, 1000.f, -FVector::ForwardVector, H, nullptr, nullptr, nullptr);
		}
	}
	static const TCHAR* Parts[] = { TEXT("head"), TEXT("neck_01"), TEXT("spine_03"), TEXT("pelvis"), TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"),
		TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r") };
	if (Seconds <= 0.f)   // only what the physics asset is made of
	{
		for (const FBodyInstance* BI : Body->Bodies)
		{
			Out += FString::Printf(TEXT("body %s %.1f kg box %s\n"), BI->BodySetup.IsValid() ? *BI->BodySetup->BoneName.ToString() : TEXT("?"), BI->GetBodyMass(), *BI->GetBodyBoundsLocal().GetExtent().ToCompactString());
		}
		for (const FConstraintInstance* C : Body->Constraints)
		{
			const FVector P = Body->GetBoneLocation(C->ConstraintBone1), Q = Body->GetBoneLocation(C->ConstraintBone2);
			const FString Child = C->ConstraintBone1.ToString();
			const FVector E = Body->GetBoneLocation(FName(*Child.Replace(TEXT("lowerarm"), TEXT("hand")).Replace(TEXT("calf"), TEXT("foot"))));
			Out += FString::Printf(TEXT("now %s<-%s flex %.0f twist %.0f swing %.0f %.0f\n"), *Child, *C->ConstraintBone2.ToString(),
				FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp((P - Q).GetSafeNormal() | (E - P).GetSafeNormal(), -1.0, 1.0))),
				FMath::RadiansToDegrees(C->GetCurrentTwist()), FMath::RadiansToDegrees(C->GetCurrentSwing1()), FMath::RadiansToDegrees(C->GetCurrentSwing2()));
			Out += FString::Printf(TEXT("joint %s<-%s s1 %d %.0f s2 %d %.0f tw %d %.0f | child x %s y %s\n"), *C->ConstraintBone1.ToString(), *C->ConstraintBone2.ToString(), int32(C->GetAngularSwing1Motion()), C->GetAngularSwing1Limit(),
				int32(C->GetAngularSwing2Motion()), C->GetAngularSwing2Limit(), int32(C->GetAngularTwistMotion()), C->GetAngularTwistLimit(), *C->PriAxis1.ToCompactString(), *C->SecAxis1.ToCompactString());
		}
	}
	float Low = 1.e6f, Rise = 0.f;
	for (int32 i = 0; i <= FMath::RoundToInt(Seconds * 60.f); ++i)
	{
		const FTransform Head = Body->GetBodyInstance(TEXT("head"))->GetUnrealWorldTransform();
		Low = FMath::Min(Low, float(Head.GetLocation().Z));
		Rise = FMath::Max(Rise, float(Head.GetLocation().Z) - Low);
		if (i % 6 == 0)
		{
			Out += FString::Printf(TEXT("%.2f"), i / 60.f);
			for (const TCHAR* P : Parts)
			{
				const FBodyInstance* BI = Body->GetBodyInstance(P);
				const FVector L = BI ? BI->GetUnrealWorldTransform().GetLocation() - Home : FVector::ZeroVector;
				Out += FString::Printf(TEXT(" %s %.1f %.1f %.1f"), P, L.X, L.Y, L.Z);
			}
			Out += TEXT("\n");
		}
		Step(1.f / 60.f);
	}
	// A shot into the dead man, down into the shin: how far does it jump?
	const float EndHead = float(Body->GetBodyInstance(TEXT("head"))->GetUnrealWorldTransform().GetLocation().Z), EndPelvis = float(Body->GetBodyInstance(TEXT("pelvis"))->GetUnrealWorldTransform().GetLocation().Z);
	float Jump = 0.f;
	if (const FBodyInstance* Shin = bOldWay ? nullptr : Body->GetBodyInstance(TEXT("calf_l")))
	{
		const FVector Was = Shin->GetUnrealWorldTransform().GetLocation();
		FHitResult H(S, Body, Was, FVector::UpVector);
		H.BoneName = TEXT("calf_l");
		UGameplayStatics::ApplyPointDamage(S, 30.f, FVector(-0.6f, 0.f, -0.8f), H, nullptr, nullptr, nullptr);
		for (int32 i = 0; i < 24; ++i)
		{
			Step(1.f / 60.f);
			Jump = FMath::Max(Jump, float(FVector::Dist(Was, Shin->GetUnrealWorldTransform().GetLocation())));
		}
	}
	Out = FString::Printf(TEXT("old %d variant %d: head rose %.1f cm, ends %.0f cm up; settled %d at %.1f s; down %.2f s; pelvis %.0f chest %.0f cm; cause %d; shot moves his shin %.1f cm\n"), bOldWay ? 1 : 0, Variant, Rise,
		EndHead, S->GetFall().IsSettled() ? 1 : 0, S->GetFall().GetAge(), S->GetFall().GetDownTime(),
		EndPelvis, Body->GetBodyInstance(TEXT("spine_03")) ? Body->GetBodyInstance(TEXT("spine_03"))->GetUnrealWorldTransform().GetLocation().Z : 0.0, int32(S->GetFall().GetCause()), Jump) + Out;
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
#endif
	return Out;
}

FString ULFSuspectLab::RunTest(const FString& Name)
{
	FString Out;
#if WITH_DEV_AUTOMATION_TESTS
	FAutomationTestFramework& F = FAutomationTestFramework::Get();
	if (!F.ContainsTest(Name))
	{
		return TEXT("no such test");
	}
	F.StartTestByName(Name, 0);
	FAutomationTestExecutionInfo Info;
	F.StopTest(Info);
	for (const FAutomationExecutionEntry& E : Info.GetEntries())
	{
		if (E.Event.Type == EAutomationEventType::Error)
		{
			Out += E.Event.Message + TEXT("\n");
		}
	}
#endif
	return Out;
}
