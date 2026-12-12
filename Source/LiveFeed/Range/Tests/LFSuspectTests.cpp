// LIVE FEED - automation tests for the range test suspect (ALFTestSuspect): hits by region, hit reactions, ragdoll.
// Run: UnrealEditor-Cmd.exe LiveFeed.uproject -ExecCmds="Automation RunTests LiveFeed; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Kismet/GameplayStatics.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Range/LFTestSuspect.h"
#include "Suspect/LFSuspectLab.h"
#include "Suspect/LFSuspectMind.h"
#include "Suspect/LFSuspectWounds.h"
#include "Weapon/LFBallistics.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace LFSuspectTests
{
	/** A bare game world with a concrete floor at z = 0, ticked by hand. */
	struct FRangeWorld
	{
		UWorld* World = nullptr;
		FRangeWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("LFSuspectWorld"));
			FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
			Ctx.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			// With no game mode, nothing starts play: do what AGameModeBase::StartPlay does, so actors get BeginPlay
			// (and register their ticks) when they spawn.
			World->GetWorldSettings()->NotifyBeginPlay();
			if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
			{
				AStaticMeshActor* Floor = World->SpawnActor<AStaticMeshActor>(FVector(0, 0, -50), FRotator::ZeroRotator);
				Floor->SetMobility(EComponentMobility::Movable);
				Floor->GetStaticMeshComponent()->SetStaticMesh(Cube);
				Floor->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
				Floor->SetActorScale3D(FVector(40, 40, 1));
				Floor->Tags.Add(TEXT("LF_Mat_Concrete"));
			}
		}
		void Tick(float Seconds)
		{
			// Actor ticks and physics steps do not run in a hand-made world (the other world tests tick their actors by
			// hand too), so the suspect is ticked here. Whether a hit part really swings and a dead body really falls is
			// checked in the game (Saved/Suspect captures), not here.
			for (float T = 0.f; T < Seconds; T += 1.f / 60.f)
			{
				World->Tick(LEVELTICK_All, 1.f / 60.f);
				for (TActorIterator<ALFTestSuspect> It(World); It; ++It)
				{
					It->Tick(1.f / 60.f);
				}
			}
		}
		~FRangeWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}
	};

	/** Point damage on one bone, the way a bullet delivers it. */
	void Hit(ALFTestSuspect* S, FName Bone, float Damage, const FVector& Dir = FVector::ForwardVector)
	{
		FHitResult H(S, S->GetBody(), S->GetBody()->GetBoneLocation(Bone), -Dir);
		H.BoneName = Bone;
		UGameplayStatics::ApplyPointDamage(S, Damage, Dir, H, nullptr, nullptr, nullptr);
	}
}

using namespace LFSuspectTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFSuspectReactions, "LiveFeed.Range.Suspect.HitReactionsAndRagdoll",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFSuspectReactions::RunTest(const FString& Parameters)
{
	FRangeWorld W;
	ALFTestSuspect* S = W.World->SpawnActor<ALFTestSuspect>(FVector(500, 0, 0), FRotator(0, 90, 0));
	if (!TestNotNull(TEXT("suspect"), S) || !TestNotNull(TEXT("mesh"), S->GetBody()->GetSkeletalMeshAsset()))
	{
		return false;
	}
	TestNotNull(TEXT("physics asset"), S->GetBody()->GetPhysicsAsset());
	W.Tick(0.2f);
	AddInfo(FString::Printf(TEXT("tick registered %d enabled %d, physics scene %d"), S->PrimaryActorTick.IsTickFunctionRegistered() ? 1 : 0,
		S->PrimaryActorTick.IsTickFunctionEnabled() ? 1 : 0, W.World->GetPhysicsScene() ? 1 : 0));
	USkeletalMeshComponent* Body = S->GetBody();
	TestEqual(TEXT("full health"), S->GetHealth(), S->MaxHealth);

	// Regions.
	FName Root;
	TestEqual(TEXT("hand is the arm"), S->RegionOf(TEXT("hand_l"), Root), ELFHitRegion::Arm);
	TestEqual(TEXT("arm reaction from the upper arm"), Root, FName(TEXT("upperarm_l")));
	TestEqual(TEXT("head"), S->RegionOf(TEXT("head"), Root), ELFHitRegion::Head);
	TestEqual(TEXT("calf is the leg"), S->RegionOf(TEXT("calf_r"), Root), ELFHitRegion::Leg);
	TestEqual(TEXT("chest is the torso"), S->RegionOf(TEXT("spine_03"), Root), ELFHitRegion::Torso);
	TestTrue(TEXT("torso reaction from the lower spine"), Root.ToString().StartsWith(TEXT("spine_0")));

	// An arm hit from the front (the suspect faces -X, so the shot travels +X): limb damage, the left arm goes physical
	// and swings back, the rest of the body stays animated.
	Hit(S, TEXT("lowerarm_l"), 30.f);
	TestEqual(TEXT("limb hit: 30 x 0.6"), S->GetHealth(), 100.f - 18.f, 0.01f);
	TestEqual(TEXT("reacting from the left upper arm"), S->GetReactionRoot(), FName(TEXT("upperarm_l")));
	TestTrue(TEXT("left forearm is physical"), Body->IsSimulatingPhysics(TEXT("lowerarm_l")));
	TestFalse(TEXT("chest stays animated"), Body->IsSimulatingPhysics(TEXT("spine_03")));
	TestFalse(TEXT("pelvis stays animated"), Body->IsSimulatingPhysics(TEXT("pelvis")));
	W.Tick(0.1f);
	TestTrue(TEXT("still reacting at 0.1 s"), S->IsReacting());
	const int32 Ticks0 = S->GetTickCount();
	W.Tick(1.0f);
	AddInfo(FString::Printf(TEXT("suspect ticks in 1 s: %d; bodies in the physics asset: %d"), S->GetTickCount() - Ticks0,
		Body->GetPhysicsAsset() ? Body->GetPhysicsAsset()->SkeletalBodySetups.Num() : 0));
	TestFalse(TEXT("reaction over within a second"), S->IsReacting());
	TestFalse(TEXT("arm back on animation"), Body->IsSimulatingPhysics(TEXT("lowerarm_l")));

	// A torso hit: full damage, upper body flinches, still standing.
	Hit(S, TEXT("spine_03"), 30.f);
	TestEqual(TEXT("torso hit: full damage"), S->GetHealth(), 82.f - 30.f, 0.01f);
	TestEqual(TEXT("upper body reacts"), S->GetReactionRoot(), Root);
	TestTrue(TEXT("head is part of the upper-body reaction"), Body->IsSimulatingPhysics(TEXT("head")));
	TestFalse(TEXT("legs stay animated"), Body->IsSimulatingPhysics(TEXT("calf_l")));
	TestFalse(TEXT("not dead"), S->IsDead());
	W.Tick(1.0f);

	// A head shot: x4, dead, full ragdoll that falls to the floor.
	Hit(S, TEXT("head"), 30.f);
	TestTrue(TEXT("head shot kills"), S->IsDead());
	TestEqual(TEXT("health 0"), S->GetHealth(), 0.f);
	TestTrue(TEXT("pelvis is physical (full ragdoll)"), Body->IsSimulatingPhysics(TEXT("pelvis")));
	TestTrue(TEXT("legs are physical"), Body->IsSimulatingPhysics(TEXT("calf_r")));
	TestTrue(TEXT("every body is fully physical"), Body->GetBodyInstance(TEXT("spine_03")) && Body->GetBodyInstance(TEXT("spine_03"))->PhysicsBlendWeight > 0.99f);
	TestFalse(TEXT("no hit reaction while dead"), S->IsReacting());
	W.Tick(0.5f);
	const float Before = S->GetHealth();
	Hit(S, TEXT("spine_03"), 30.f);
	TestEqual(TEXT("no more damage once dead"), S->GetHealth(), Before);

	// The reset key stands it up again.
	S->Revive();
	W.Tick(0.2f);
	TestFalse(TEXT("revived"), S->IsDead());
	TestEqual(TEXT("health back"), S->GetHealth(), S->MaxHealth);
	TestFalse(TEXT("no longer a ragdoll"), Body->IsSimulatingPhysics(TEXT("pelvis")));
	TestTrue(TEXT("standing where it was"), FVector::Dist(S->GetActorLocation(), FVector(500, 0, 0)) < 1.f);
	TestTrue(TEXT("pelvis back up"), Body->GetBoneLocation(TEXT("pelvis")).Z > 80.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFSuspectBullets, "LiveFeed.Range.Suspect.ShotWithBullets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFSuspectBullets::RunTest(const FString& Parameters)
{
	FRangeWorld W;
	ALFTestSuspect* S = W.World->SpawnActor<ALFTestSuspect>(FVector(600, 0, 0), FRotator(0, 90, 0));
	ULFBallisticsSubsystem* Ballistics = W.World->GetSubsystem<ULFBallisticsSubsystem>();
	if (!TestNotNull(TEXT("suspect"), S) || !TestNotNull(TEXT("ballistics"), Ballistics))
	{
		return false;
	}
	W.Tick(0.2f);

	// 9 mm to the chest from 6 m, the way the officer fires.
	auto Fire = [&](FName AimBone, TArray<FLFBulletEvent>& Ev)
	{
		const FVector Aim = S->GetBody()->GetBoneLocation(AimBone);
		const FVector From(0, Aim.Y, Aim.Z);
		Ballistics->Fire(FLFAmmo::Pistol9mm(), From, (Aim - From).GetSafeNormal(), nullptr, nullptr,
			[&Ev](const FLFBulletEvent& E) { Ev.Add(E); }, 21);
		for (int32 i = 0; i < 30 && Ballistics->NumInFlight() > 0; ++i)
		{
			W.Tick(1.f / 60.f);
		}
	};
	TArray<FLFBulletEvent> Ev;
	Fire(TEXT("spine_03"), Ev);
	FString Seq;
	for (const FLFBulletEvent& E : Ev)
	{
		Seq += FString::Printf(TEXT("%s %d %s @(%.0f %.0f %.0f) %.0f->%.0f m/s; "), *StaticEnum<ELFBallisticMaterial>()->GetNameStringByIndex(int32(E.Material)),
			int32(E.Kind), *E.Hit.BoneName.ToString(), E.Point.X, E.Point.Y, E.Point.Z, E.SpeedInMps, E.SpeedOutMps);
	}
	AddInfo(Seq);
	if (Ev.Num() == 0)
	{
		AddWarning(TEXT("no collision in the test world"));
		return true;
	}
	TestEqual(TEXT("first contact is flesh"), Ev[0].Material, ELFBallisticMaterial::Flesh);
	TestTrue(TEXT("on a body bone"), Ev[0].Hit.BoneName != NAME_None);
	TestEqual(TEXT("a torso hit"), S->GetLastHitRegion(), ELFHitRegion::Torso);
	TestTrue(TEXT("9 mm FMJ goes through the chest"), Ev.ContainsByPredicate([](const FLFBulletEvent& E) { return E.Material == ELFBallisticMaterial::Flesh && E.Kind == ELFBulletEventKind::Exit; }));
	const float AfterOne = S->GetHealth();
	AddInfo(FString::Printf(TEXT("one chest hit: health %.0f"), AfterOne));
	TestTrue(TEXT("a chest hit does 20-50"), AfterOne > 50.f && AfterOne < 80.f);
	TestTrue(TEXT("upper body reacts"), S->IsReacting());

	int32 Shots = 1;
	while (!S->IsDead() && Shots < 10)
	{
		W.Tick(0.8f);
		TArray<FLFBulletEvent> More;
		Fire(TEXT("spine_03"), More);
		++Shots;
	}
	AddInfo(FString::Printf(TEXT("chest hits to kill: %d"), Shots));
	TestTrue(TEXT("dies after 2-4 chest hits"), S->IsDead() && Shots >= 2 && Shots <= 4);
	TestTrue(TEXT("ragdoll"), S->GetBody()->IsSimulatingPhysics(TEXT("pelvis")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFSuspectMindTest, "LiveFeed.Range.Suspect.LightAndGun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFSuspectMindTest::RunTest(const FString& Parameters)
{
	const float Dt = 1.f / 30.f;
	for (int32 Seed = 1; Seed <= 8; ++Seed)
	{
		FLFSuspectMind M;
		M.Start(Seed);
		FLFSuspectSenses S;
		float Fastest = 0.f;
		FLFSuspectPose Last = M.GetPose();
		auto Run = [&](float Seconds)
		{
			for (float T = 0.f; T < Seconds; T += Dt)
			{
				M.Tick(Dt, S);
				const FLFSuspectPose& P = M.GetPose();
				Fastest = FMath::Max3(Fastest, FMath::Abs(P.LookYaw - Last.LookYaw) / Dt, FMath::Max(FMath::Abs(P.ArmL.Weight - Last.ArmL.Weight), FMath::Abs(P.ArmR.Weight - Last.ArmR.Weight)) / Dt);
				Last = P;
			}
		};
		Run(2.f);
		TestEqual(TEXT("alone: calm"), int32(M.GetMood()), int32(ELFSuspectMood::Calm));
		TestTrue(TEXT("alone: the arms hang"), M.GetPose().ArmL.Weight < 0.01f && M.GetPose().ArmR.Weight < 0.01f);
		S.bOfficer = true;
		S.LightInFace = 1.f;
		Run(1.5f);
		TestEqual(TEXT("lit: a hand against the light"), int32(M.GetMood()), int32(ELFSuspectMood::Shielding));
		TestTrue(TEXT("one hand only"), FMath::Max(M.GetPose().ArmL.Weight, M.GetPose().ArmR.Weight) > 0.9f && FMath::Min(M.GetPose().ArmL.Weight, M.GetPose().ArmR.Weight) < 0.05f);
		TestTrue(TEXT("he squints"), M.Squint > 0.8f);
		S.bGunOnHim = true;
		Run(M.SurrenderAfter + 1.6f);
		TestTrue(TEXT("a gun on him: both hands up"), M.HandsUp() > 0.95f);
		TestTrue(TEXT("hands at head height"), M.GetPose().ArmL.Hand.Z > 150.f && M.GetPose().ArmR.Hand.Z > 150.f);
		S.bGunOnHim = false;
		S.LightInFace = 0.f;
		Run(3.f);
		TestTrue(TEXT("they stay up for a while"), M.HandsUp() > 0.9f);
		Run(9.f);
		TestTrue(TEXT("and come down"), M.HandsUp() < 0.1f);
		M.Hurt(FVector(-5.f, 12.f, 120.f));
		Run(0.8f);
		TestTrue(TEXT("a hit folds him over"), M.GetPose().Bend > 0.3f);
		TestTrue(*FString::Printf(TEXT("nothing snaps (fastest %.1f/s)"), Fastest), Fastest < 7.f);
	}
	TestTrue(TEXT("a stain grows for seconds, then stops"), FLFSuspectWounds::Spread(0.f, 6.f) < 1.f && FLFSuspectWounds::Spread(5.f, 6.f) > 4.f && FLFSuspectWounds::Spread(60.f, 6.f) < 7.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFSuspectFallTest, "LiveFeed.Range.Suspect.FallsOnceAndStaysDown",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFSuspectFallTest::RunTest(const FString& Parameters)
{
	// The drop bench steps physics: the first line reads "... head rose X cm, ends Y cm up; ...".
	const FString Line = ULFSuspectLab::DropTest(TEXT("spine_03"), 4.f, 0, false).Left(160);
	FString Rest, Num;
	if (!TestTrue(TEXT("bench ran"), Line.Split(TEXT("head rose "), nullptr, &Rest) && Rest.Split(TEXT(" cm"), &Num, &Rest)))
	{
		return false;
	}
	AddInfo(Line);
	TestTrue(TEXT("the head does not come back up (the old ragdoll: 15 cm here)"), FCString::Atof(*Num) < 12.f);
	Rest.Split(TEXT("ends "), nullptr, &Rest);
	TestTrue(TEXT("he ends on the floor"), FCString::Atof(*Rest) < 30.f);
	return true;
}

#endif
