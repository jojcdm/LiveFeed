// LIVE FEED (gasp branch) - automation tests for the officer on the Game Animation Sample's full-body locomotion.
// They need the sample's content and BP_LFOfficer_GASP (LiveFeed_TryGASP.bat sets both up); without them they pass with a note.
// Run: UnrealEditor-Cmd.exe LiveFeed.uproject -ExecCmds="Automation RunTests LiveFeed; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"
#include "Bodycam/LFBodycamCharacter.h"
#include "Bodycam/LFBodycamSettings.h"
#include "Animation/AnimInstance.h"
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

#endif
