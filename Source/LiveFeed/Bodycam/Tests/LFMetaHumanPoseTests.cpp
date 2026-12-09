// LIVE FEED - automation test for the MetaHuman body that copies the mannequin's pose (ULFMetaHumanPoseComponent).
// The hands must land exactly where the mannequin's are (the gun sits on the mannequin's HandGrip_R socket), each
// shared bone must turn as the mannequin's does, the limbs stretch to the mannequin's segment lengths, and bones only
// the MetaHuman has follow their parents. Skipped where the MetaHuman assets are not present (they are not in git).
// Run: UnrealEditor-Cmd.exe LiveFeed.uproject -ExecCmds="Automation RunTests LiveFeed; Quit" -unattended -nullrhi

#include "Misc/AutomationTest.h"
#include "Bodycam/LFMetaHumanPoseComponent.h"
#include "Bodycam/LFBodycamSettings.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace LFMetaHumanPoseTest
{
	TArray<FTransform> RefCS(const FReferenceSkeleton& R)
	{
		TArray<FTransform> CS;
		CS.SetNum(R.GetNum());
		for (int32 i = 0; i < R.GetNum(); ++i)
		{
			const int32 P = R.GetParentIndex(i);
			CS[i] = P == INDEX_NONE ? R.GetRefBonePose()[i] : R.GetRefBonePose()[i] * CS[P];
		}
		return CS;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLFMetaHumanPoseTest, "LiveFeed.Bodycam.MetaHumanPose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLFMetaHumanPoseTest::RunTest(const FString&)
{
	using namespace LFMetaHumanPoseTest;
	const ULFBodycamSettings* S = GetDefault<ULFBodycamSettings>();
	USkeletalMesh* Manny = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	USkeletalMesh* MH = S->MetaHumanBodyMesh.LoadSynchronous();
	if (!Manny || !MH)
	{
		AddInfo(TEXT("MetaHuman body not on this machine: the mannequin shows instead; nothing to test."));
		return true;
	}
	USkeletalMeshComponent* Src = NewObject<USkeletalMeshComponent>();
	Src->SetSkeletalMeshAsset(Manny);
	ULFMetaHumanPoseComponent* Copy = NewObject<ULFMetaHumanPoseComponent>();
	Copy->SetSkeletalMeshAsset(MH);
	Copy->PrepareForTest(Src);
	TestTrue(TEXT("the skeletons share the body, arm, hand, finger and leg bones (80+)"), Copy->GetMappedBoneCount() >= 80);

	const FReferenceSkeleton& SR = Manny->GetRefSkeleton();
	const FReferenceSkeleton& R = MH->GetRefSkeleton();
	const TArray<FTransform> SrcRef = RefCS(SR);
	const TArray<FTransform> MHRef = RefCS(R);

	// A source pose: the right arm swung 50 degrees about the shoulder, the forearm 4 cm longer (as the gun hold's
	// stretched arms are), and the whole body moved.
	TArray<FTransform> SrcPose = SrcRef;
	const int32 SU = SR.FindBoneIndex(TEXT("upperarm_r")), SL = SR.FindBoneIndex(TEXT("lowerarm_r"));
	const FVector Pivot = SrcRef[SU].GetLocation();
	const FQuat Swing(FVector(0.3f, 1.f, 0.2f).GetSafeNormal(), FMath::DegreesToRadians(50.f));
	const FVector Push = (SrcRef[SL].GetLocation() - Pivot).GetSafeNormal() * 4.f;
	for (int32 i = 0; i < SR.GetNum(); ++i)
	{
		FTransform& T = SrcPose[i];
		if (i == SU || SR.BoneIsChildOf(i, SU))
		{
			FVector L = T.GetLocation();
			if (i == SL || SR.BoneIsChildOf(i, SL)) L += Push;
			T.SetLocation(Pivot + Swing.RotateVector(L - Pivot));
			T.SetRotation(Swing * T.GetRotation());
		}
		T.AddToTranslation(FVector(5.f, -2.f, -3.f));
	}
	TArray<FTransform> Pose = MHRef;
	Copy->HandThickness = 0.8f;
	Copy->CopyPose(Pose, SrcPose, FTransform::Identity);
	// The hands and fingers are thinned across, not along (the joints above still land on the mannequin's).
	TestTrue(TEXT("hand and finger bones found (30+)"), Copy->GetHandBoneCount() >= 30);
	{
		const FVector Sc = Pose[R.FindBoneIndex(TEXT("middle_02_r"))].GetScale3D();
		TestTrue(FString::Printf(TEXT("finger thinned across its length only (%s)"), *Sc.ToString()),
			FMath::IsNearlyEqual(Sc.GetMin(), 0.8f) && FMath::IsNearlyEqual(Sc.GetMax(), 1.f)
			&& int32(FMath::IsNearlyEqual(Sc.X, 1.f)) + int32(FMath::IsNearlyEqual(Sc.Y, 1.f)) + int32(FMath::IsNearlyEqual(Sc.Z, 1.f)) == 1);
	}

	for (const TCHAR* Name : { TEXT("hand_r"), TEXT("hand_l"), TEXT("lowerarm_r"), TEXT("upperarm_r"), TEXT("index_03_r"), TEXT("spine_05"), TEXT("foot_l"),
		// Every finger's last joint, both hands (the fingers wrap the gun on the mannequin's fingers).
		TEXT("thumb_03_r"), TEXT("middle_03_r"), TEXT("ring_03_r"), TEXT("pinky_03_r"),
		TEXT("thumb_03_l"), TEXT("index_03_l"), TEXT("middle_03_l"), TEXT("ring_03_l"), TEXT("pinky_03_l") })
	{
		const int32 i = R.FindBoneIndex(Name), j = SR.FindBoneIndex(Name);
		if (!TestTrue(FString::Printf(TEXT("%s is in both skeletons"), Name), i != INDEX_NONE && j != INDEX_NONE)) continue;
		TestTrue(FString::Printf(TEXT("%s sits exactly on the mannequin's (%.3f cm off)"), Name, FVector::Dist(Pose[i].GetLocation(), SrcPose[j].GetLocation())),
			FVector::Dist(Pose[i].GetLocation(), SrcPose[j].GetLocation()) < 0.01f);
		// Each bone turns from its reference as the mannequin's turns from its own.
		const FQuat MineDelta = Pose[i].GetRotation() * MHRef[i].GetRotation().Inverse();
		const FQuat SrcDelta = SrcPose[j].GetRotation() * SrcRef[j].GetRotation().Inverse();
		TestTrue(FString::Printf(TEXT("%s turns as the mannequin's does"), Name), FMath::RadiansToDegrees(MineDelta.AngularDistance(SrcDelta)) < 0.1f);
	}
	// The upper arm stretches along its length to reach the mannequin's elbow.
	{
		const int32 U = R.FindBoneIndex(TEXT("upperarm_r")), L = R.FindBoneIndex(TEXT("lowerarm_r"));
		const float Want = FVector::Dist(Pose[L].GetLocation(), Pose[U].GetLocation()) / FVector::Dist(MHRef[L].GetLocation(), MHRef[U].GetLocation());
		const FVector Sc = Pose[U].GetScale3D();
		TestTrue(FString::Printf(TEXT("upper arm stretched along its length (x%.3f, want x%.3f)"), Sc.GetMax() != 1.f ? Sc.GetMax() : Sc.GetMin(), Want),
			FMath::IsNearlyEqual(FMath::Abs(Sc.GetMax() - 1.f) > FMath::Abs(Sc.GetMin() - 1.f) ? Sc.GetMax() : Sc.GetMin(), Want, 1.e-3f));
		TestEqual(TEXT("and only along it"), int32(FMath::IsNearlyEqual(Sc.X, 1.f)) + int32(FMath::IsNearlyEqual(Sc.Y, 1.f)) + int32(FMath::IsNearlyEqual(Sc.Z, 1.f)), 2);
	}
	// A bone only the MetaHuman has follows its parent in its reference pose.
	int32 Checked = 0;
	for (int32 i = 0; i < R.GetNum() && Checked < 20; ++i)
	{
		const int32 P = R.GetParentIndex(i);
		if (P == INDEX_NONE || SR.FindBoneIndex(R.GetBoneName(i)) != INDEX_NONE) continue;
		const FVector Want = (R.GetRefBonePose()[i] * Pose[P]).GetLocation();
		if (!TestTrue(FString::Printf(TEXT("MetaHuman-only bone %s follows its parent"), *R.GetBoneName(i).ToString()), FVector::Dist(Pose[i].GetLocation(), Want) < 0.01f)) break;
		++Checked;
	}
	TestTrue(TEXT("MetaHuman-only bones checked"), Checked > 0);
	return true;
}

#endif
