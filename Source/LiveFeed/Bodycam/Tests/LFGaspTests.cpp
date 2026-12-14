// LIVE FEED (gasp branch) - automation tests for the officer on the Game Animation Sample's full-body locomotion.
// They need the sample's content and BP_LFOfficer_GASP (LiveFeed_TryGASP.bat sets both up); without them they pass with a note.
// Run: UnrealEditor-Cmd.exe LiveFeed.uproject -ExecCmds="Automation RunTests LiveFeed; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"
#include "Bodycam/LFBodycamCharacter.h"
#include "Bodycam/LFBodycamRigComponent.h"
#include "Bodycam/LFBodycamSettings.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/CollisionProfile.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/PackageName.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace LFGaspTests
{
	const TCHAR* OfficerPackage = TEXT("/Game/LiveFeed/GASP/BP_LFOfficer_GASP");
	const TCHAR* OfficerClass = TEXT("/Game/LiveFeed/GASP/BP_LFOfficer_GASP.BP_LFOfficer_GASP_C");

	struct FTestWorld
	{
		UWorld* World = nullptr;
		FTestWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("LFGaspTestWorld"));
			FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
			Ctx.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			World->GetWorldSettings()->NotifyBeginPlay();
		}
		/** As in LFHoldFatigueTests: a bare world does not tick the character itself, so it is ticked by hand. */
		void Tick(float Seconds, ALFBodycamCharacter* Char)
		{
			for (int32 i = 0; i < FMath::CeilToInt(Seconds * 60.f); ++i)
			{
				World->Tick(LEVELTICK_All, 1.f / 60.f);
				Char->Tick(1.f / 60.f);
			}
		}
		~FTestWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}
	};

	/** A bool field of the Blueprint's CharacterInputState, by authored name (-1 if missing). */
	int32 Wish(const ALFBodycamCharacter* Char, const TCHAR* Name)
	{
		const FStructProperty* State = FindFProperty<FStructProperty>(Char->GetClass(), TEXT("CharacterInputState"));
		if (!State)
		{
			return -1;
		}
		const void* Value = State->ContainerPtrToValuePtr<void>(Char);
		for (TFieldIterator<FBoolProperty> It(State->Struct); It; ++It)
		{
			if (It->GetAuthoredName() == Name)
			{
				return It->GetPropertyValue_InContainer(Value) ? 1 : 0;
			}
		}
		return -1;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFGaspOfficerTest, "LiveFeed.Bodycam.GASP.OfficerOnSampleLocomotion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFGaspOfficerTest::RunTest(const FString&)
{
	// The officer Blueprint keeps the sample's mesh and anim graph, carries LiveFeed's pistol and bodycam on top, walks unless
	// sprinting (always facing the aim), and runs at LiveFeed's officer speeds rather than the sample's.
	if (!FPackageName::DoesPackageExist(LFGaspTests::OfficerPackage))
	{
		AddInfo(TEXT("BP_LFOfficer_GASP not present (main branch, or GASP content stashed): skipped."));
		return true;
	}
	UClass* Class = LoadClass<ALFBodycamCharacter>(nullptr, LFGaspTests::OfficerClass);
	if (!TestNotNull(TEXT("officer class loads"), Class))
	{
		return false;
	}
	LFGaspTests::FTestWorld W;
	{
		AActor* Floor = W.World->SpawnActor<AActor>();
		UBoxComponent* Box = NewObject<UBoxComponent>(Floor, TEXT("FloorBox"));
		Box->SetBoxExtent(FVector(5000.f, 5000.f, 10.f));
		Box->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Floor->SetRootComponent(Box);
		Box->RegisterComponent();
		Floor->SetActorLocation(FVector(0.f, 0.f, -10.f));
	}
	APlayerController* PC = W.World->SpawnActor<APlayerController>();
	ALFBodycamCharacter* Char = W.World->SpawnActor<ALFBodycamCharacter>(Class, FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("officer spawned"), Char) || !TestNotNull(TEXT("controller spawned"), PC))
	{
		return false;
	}
	PC->SetAsLocalPlayerController();
	PC->Possess(Char);
	W.Tick(1.f, Char);

	TestTrue(TEXT("external locomotion on"), Char->HasExternalLocomotion());
	const UAnimInstance* Anim = Char->GetMesh()->GetAnimInstance();
	TestTrue(TEXT("the sample's anim graph drives the body"), Anim && Anim->GetClass()->GetName().Contains(TEXT("SandboxCharacter")));
	TestTrue(TEXT("pistol set up on the sample's mesh (grip socket copied)"), Char->IsHandgun());
	TestTrue(TEXT("body faces the aim"), Char->bUseControllerRotationYaw);
	TestEqual(TEXT("wish: walk"), LFGaspTests::Wish(Char, TEXT("WantsToWalk")), 1);
	TestEqual(TEXT("wish: no sprint"), LFGaspTests::Wish(Char, TEXT("WantsToSprint")), 0);
	TestEqual(TEXT("wish: strafe"), LFGaspTests::Wish(Char, TEXT("WantsToStrafe")), 1);

	const ULFBodycamSettings* S = Char->GetBodycamSettings();
	const FStructProperty* Walk = FindFProperty<FStructProperty>(Char->GetClass(), TEXT("WalkSpeeds"));
	TestTrue(TEXT("walk speeds are LiveFeed's"), Walk && Walk->ContainerPtrToValuePtr<FVector>(Char)->Equals(S->ExternalWalkSpeeds));
	TestTrue(TEXT("no analog speed floor above our walk"), Char->GetCharacterMovement()->MinAnalogWalkSpeed <= S->ExternalWalkSpeeds.X);

	TInlineComponentArray<UActorComponent*> Components(Char);
	TArray<FString> Active;
	for (const UActorComponent* Comp : Components)
	{
		if (Comp->IsActive() && (Comp->IsA<UCameraComponent>() || Comp->GetClass()->GetName().Contains(TEXT("GameplayCamera"))))
		{
			Active.Add(Comp->GetName());
		}
	}
	TestEqual(FString::Printf(TEXT("only the bodycam camera is active (%s)"), *FString::Join(Active, TEXT(", "))), Active.Num(), 1);

	Char->SetMoveForTest(FVector2D(0.f, 1.f), true);
	W.Tick(0.5f, Char);
	TestTrue(TEXT("sprinting"), Char->IsSprinting());
	TestEqual(TEXT("wish: sprint"), LFGaspTests::Wish(Char, TEXT("WantsToSprint")), 1);
	TestEqual(TEXT("wish: no walk while sprinting"), LFGaspTests::Wish(Char, TEXT("WantsToWalk")), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFGaspAimedJogTest, "LiveFeed.Bodycam.GASP.AimedJog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFGaspAimedJogTest::RunTest(const FString&)
{
	// Sprint with the pistol aimed is an aimed jog on the sample's run gait at LiveFeed's jog speeds. LiveFeed's layers on
	// the sample's run cycle keep the chest square to the gun and upright, raise the dropped hips (the chest camera with
	// them) with the feet left where they were, and hold the support hand fixed on the gun. The layers are checked on the
	// sample's own forward run loop, against the same frames with them switched off.
	if (!FPackageName::DoesPackageExist(LFGaspTests::OfficerPackage))
	{
		AddInfo(TEXT("BP_LFOfficer_GASP not present (main branch, or GASP content stashed): skipped."));
		return true;
	}
	UClass* Class = LoadClass<ALFBodycamCharacter>(nullptr, LFGaspTests::OfficerClass);
	UAnimSequence* RunLoop = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/UEFN_Mannequin/Animations/Run/M_Neutral_Run_Loop_F.M_Neutral_Run_Loop_F"));
	if (!TestNotNull(TEXT("officer class loads"), Class) || !TestNotNull(TEXT("the sample's forward run loop loads"), RunLoop))
	{
		return false;
	}
	LFGaspTests::FTestWorld W;
	{
		// Sprint needs ground under the feet.
		AActor* Floor = W.World->SpawnActor<AActor>();
		UBoxComponent* Box = NewObject<UBoxComponent>(Floor, TEXT("FloorBox"));
		Box->SetBoxExtent(FVector(20000.f, 20000.f, 10.f));
		Box->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Floor->SetRootComponent(Box);
		Box->RegisterComponent();
		Floor->SetActorLocation(FVector(0.f, 0.f, -10.f));
	}
	APlayerController* PC = W.World->SpawnActor<APlayerController>();
	ALFBodycamCharacter* Char = W.World->SpawnActor<ALFBodycamCharacter>(Class, FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("officer spawned"), Char) || !TestNotNull(TEXT("controller spawned"), PC))
	{
		return false;
	}
	PC->SetAsLocalPlayerController();
	PC->Possess(Char);
	Char->SetAimHeldForTest(true);
	Char->SetMoveForTest(FVector2D(0.f, 1.f), true);
	UCharacterMovementComponent* Move = Char->GetCharacterMovement();
	for (int32 i = 0; i < 90; ++i)
	{
		// Nor the movement: step it by hand, so the character gets going (sprint needs speed).
		W.Tick(1.f / 60.f, Char);
		Move->TickComponent(1.f / 60.f, LEVELTICK_All, &Move->PrimaryComponentTick);
	}
	TestEqual(TEXT("wish: no sprint while aimed"), LFGaspTests::Wish(Char, TEXT("WantsToSprint")), 0);
	TestEqual(TEXT("wish: run gait (no walk)"), LFGaspTests::Wish(Char, TEXT("WantsToWalk")), 0);
	ULFBodycamSettings* S = const_cast<ULFBodycamSettings*>(Char->GetBodycamSettings());
	const FStructProperty* Run = FindFProperty<FStructProperty>(Char->GetClass(), TEXT("RunSpeeds"));
	TestTrue(TEXT("run speeds are the aimed jog's"), Run && Run->ContainerPtrToValuePtr<FVector>(Char)->Equals(S->ExternalAimedJogSpeeds));
	if (!TestTrue(FString::Printf(TEXT("pistol aimed (aim %.2f)"), Char->GetAimAlpha()), Char->GetAimAlpha() > 0.99f))
	{
		return false;
	}

	// The bare world runs no anim graph: play the clip on the body and evaluate it (and LiveFeed's layers) frame by frame.
	USkeletalMeshComponent* Body = Char->GetMesh();
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Body->bEnableUpdateRateOptimizations = false;
	// The standing hips: the calibration idle's (what the lift brings the hips back towards).
	float StandPelvisZ = 0.f;
	if (UAnimSequence* Idle = S->ExternalCalibrationPose.LoadSynchronous())
	{
		Body->PlayAnimation(Idle, false);
		Body->SetPosition(0.f, false);
		Body->TickAnimation(0.f, false);
		Body->RefreshBoneTransforms(nullptr);
		StandPelvisZ = Body->GetBoneTransform(Body->GetBoneIndex(TEXT("pelvis")), FTransform::Identity).GetLocation().Z;
	}
	Body->PlayAnimation(RunLoop, true);
	// Nor does a bare world tick the bodycam: its lens stayed at the actor's middle, and the gun, which is placed from the
	// lens, was held at the waist with both arms at their limit. On the chest, as in the game, then posed from there.
	UActorComponent* Rig = Char->FindComponentByClass<ULFBodycamRigComponent>();
	if (!TestNotNull(TEXT("bodycam rig"), Rig))
	{
		return false;
	}
	// One frame in the game's order: the gun is posed, then the body with its arms, then the lens.
	auto GameFrame = [&]()
	{
		W.Tick(1.f / 60.f, Char);
		Body->TickAnimation(0.f, false);
		Body->RefreshBoneTransforms(nullptr);
		Rig->TickComponent(1.f / 60.f, LEVELTICK_All, &Rig->PrimaryComponentTick);
	};
	for (int32 i = 0; i < 60; ++i)
	{
		GameFrame();
	}
	struct FFrame { FTransform Pelvis, Chest, FootL, FootR, HandL, HandR; };
	auto Sample = [&]()
	{
		TArray<FFrame> Frames;
		const int32 N = 24;
		for (int32 k = 0; k < N; ++k)
		{
			Body->SetPosition(RunLoop->GetPlayLength() * k / N, false);
			// The hip lift eases in (~0.1 s): settle it on this frame.
			for (int32 i = 0; i < 40; ++i)
			{
				GameFrame();
			}
			auto CS = [Body](const TCHAR* Bone) { return Body->GetBoneTransform(Body->GetBoneIndex(Bone), FTransform::Identity); };
			Frames.Add({ CS(TEXT("pelvis")), CS(TEXT("spine_05")), CS(TEXT("foot_l")), CS(TEXT("foot_r")), CS(TEXT("hand_l")), CS(TEXT("hand_r")) });
		}
		return Frames;
	};
	const float Saved[3] = { S->ExternalTorsoUprightAimed, S->ExternalTorsoFaceAimAimed, S->ExternalHipLift };
	S->ExternalTorsoUprightAimed = 0.f;
	S->ExternalTorsoFaceAimAimed = 0.f;
	S->ExternalHipLift = 0.f;
	const TArray<FFrame> Off = Sample();
	S->ExternalTorsoUprightAimed = Saved[0];
	S->ExternalTorsoFaceAimAimed = Saved[1];
	S->ExternalHipLift = Saved[2];
	const TArray<FFrame> On = Sample();

	// How far the chest turns (about the vertical) and tilts over the cycle: the largest difference between two frames.
	auto Spread = [](const TArray<FFrame>& F, bool bYaw)
	{
		float Max = 0.f;
		for (const FFrame& A : F)
		{
			for (const FFrame& B : F)
			{
				const FQuat D = (A.Chest.GetRotation() * B.Chest.GetRotation().Inverse()).GetNormalized();
				FQuat Swing, Twist;
				D.ToSwingTwist(FVector::UpVector, Swing, Twist);
				Max = FMath::Max(Max, FMath::RadiansToDegrees(bYaw ? FMath::Abs(Twist.GetTwistAngle(FVector::UpVector)) : Swing.GetAngle()));
			}
		}
		return Max;
	};
	const float YawOff = Spread(Off, true), YawOn = Spread(On, true), TiltOff = Spread(Off, false), TiltOn = Spread(On, false);
	float FeetMoved = 0.f, Rise = 0.f, Drop = 0.f, SupportSlip = 0.f, SupportTurn = 0.f;
	const FTransform Grip0 = On[0].HandL.GetRelativeTransform(On[0].HandR);
	for (int32 k = 0; k < On.Num(); ++k)
	{
		FeetMoved = FMath::Max(FeetMoved, float(FMath::Max(FVector::Dist(On[k].FootL.GetLocation(), Off[k].FootL.GetLocation()),
			FVector::Dist(On[k].FootR.GetLocation(), Off[k].FootR.GetLocation()))));
		Rise += (On[k].Pelvis.GetLocation().Z - Off[k].Pelvis.GetLocation().Z) / On.Num();
		Drop += FMath::Max(0.f, StandPelvisZ - float(Off[k].Pelvis.GetLocation().Z)) / On.Num();
		const FTransform Grip = On[k].HandL.GetRelativeTransform(On[k].HandR);
		SupportSlip = FMath::Max(SupportSlip, float(FVector::Dist(Grip.GetLocation(), Grip0.GetLocation())));
		SupportTurn = FMath::Max(SupportTurn, FMath::RadiansToDegrees(float(Grip.GetRotation().AngularDistance(Grip0.GetRotation()))));
	}
	AddInfo(FString::Printf(TEXT("run loop: chest turn spread %.1f -> %.1f deg, tilt spread %.1f -> %.1f deg, hips %.1f cm below standing, raised %.1f cm, feet moved %.2f cm, support hand slip %.2f cm / %.2f deg"),
		YawOff, YawOn, TiltOff, TiltOn, Drop, Rise, FeetMoved, SupportSlip, SupportTurn));
	TestTrue(TEXT("the chest's turn with the stride is taken out (square to the gun)"), YawOn < 0.25f * YawOff + 1.f);
	TestTrue(TEXT("the chest's rock and lean are mostly taken out"), TiltOn < 0.5f * TiltOff + 1.f);
	// Raised by ExternalHipLift of the drop, less where a leg is near straight (the lift stops at the legs' reach).
	TestTrue(TEXT("the hips (and the chest camera) are raised"), Drop > 0.5f && Rise > 0.5f * S->ExternalHipLift * Drop && Rise <= S->ExternalHipLift * Drop + 0.5f);
	TestTrue(TEXT("the feet stay where the clip puts them"), FeetMoved < 0.5f);
	TestTrue(TEXT("the support hand holds one grip on the gun"), SupportSlip < 0.5f && SupportTurn < 2.f);
	// The same at the clip's own speed, one game frame after another: nothing gets time to settle.
	float LiveSlip = 0.f, LiveTurn = 0.f;
	for (int32 k = 0; k < 120; ++k)
	{
		Body->SetPosition(FMath::Fmod(k / 60.f, RunLoop->GetPlayLength()), false);
		GameFrame();
		const FTransform Grip = Body->GetBoneTransform(Body->GetBoneIndex(TEXT("hand_l")), FTransform::Identity)
			.GetRelativeTransform(Body->GetBoneTransform(Body->GetBoneIndex(TEXT("hand_r")), FTransform::Identity));
		LiveSlip = FMath::Max(LiveSlip, float(FVector::Dist(Grip.GetLocation(), Grip0.GetLocation())));
		LiveTurn = FMath::Max(LiveTurn, FMath::RadiansToDegrees(float(Grip.GetRotation().AngularDistance(Grip0.GetRotation()))));
	}
	AddInfo(FString::Printf(TEXT("run loop: at full speed, support hand slip %.2f cm / %.2f deg"), LiveSlip, LiveTurn));
	TestTrue(TEXT("the support hand holds its grip at full speed"), LiveSlip < 0.5f && LiveTurn < 2.f);
	return true;
}

#endif
