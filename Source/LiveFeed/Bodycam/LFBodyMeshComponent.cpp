#include "Bodycam/LFBodyMeshComponent.h"

#include "Bodycam/LFBodycamCharacter.h"
#include "Bodycam/LFBodycamSettings.h"
#include "Engine/SkeletalMesh.h"
#include "Components/CapsuleComponent.h"

void ULFBodyMeshComponent::FinalizeBoneTransform()
{
	const ALFBodycamCharacter* Character = Cast<ALFBodycamCharacter>(GetOwner());
	USkeletalMesh* Mesh = GetSkeletalMeshAsset();
	if (bNeedToFlipSpaceBaseBuffers && Character && Character->HasAnimatedGrip() && Mesh)
	{
		if (CachedMesh.Get() != Mesh)
		{
			CachedMesh = Mesh;
			LeftShoulder = GetBoneIndex(TEXT("upperarm_l"));
			RightShoulder = GetBoneIndex(TEXT("upperarm_r"));
			ArmBones.Reset();
			const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
			Legs.Reset();
			UpperBody.Reset();
			const int32 Pelvis = GetBoneIndex(TEXT("pelvis"));
			for (const FString Side : { FString(TEXT("l")), FString(TEXT("r")) })
			{
				FLeg Leg;
				Leg.Thigh = GetBoneIndex(FName(*(TEXT("thigh_") + Side)));
				Leg.Shin = GetBoneIndex(FName(*(TEXT("calf_") + Side)));
				Leg.Foot = GetBoneIndex(FName(*(TEXT("foot_") + Side)));
				if (Leg.Thigh == INDEX_NONE || Leg.Shin == INDEX_NONE || Leg.Foot == INDEX_NONE)
				{
					continue;
				}
				for (int32 i = 0; i < Skeleton.GetNum(); ++i)
				{
					if (i == Leg.Foot || Skeleton.BoneIsChildOf(i, Leg.Foot)) continue;
					if (i == Leg.Shin || Skeleton.BoneIsChildOf(i, Leg.Shin)) Leg.ShinBones.Add(i);
					else if (i == Leg.Thigh || Skeleton.BoneIsChildOf(i, Leg.Thigh)) Leg.ThighBones.Add(i);
				}
				Legs.Add(MoveTemp(Leg));
			}
			if (Legs.Num() == 2 && Pelvis != INDEX_NONE)
			{
				for (int32 i = 0; i < Skeleton.GetNum(); ++i)
				{
					if ((i == Pelvis || Skeleton.BoneIsChildOf(i, Pelvis))
						&& i != Legs[0].Thigh && !Skeleton.BoneIsChildOf(i, Legs[0].Thigh)
						&& i != Legs[1].Thigh && !Skeleton.BoneIsChildOf(i, Legs[1].Thigh))
					{
						UpperBody.Add(i);
					}
				}
			}
			if (LeftShoulder != INDEX_NONE && RightShoulder != INDEX_NONE)
			{
				for (int32 Index = 0; Index < Skeleton.GetNum(); ++Index)
				{
					if (Index == LeftShoulder || Index == RightShoulder ||
						Skeleton.BoneIsChildOf(Index, LeftShoulder) || Skeleton.BoneIsChildOf(Index, RightShoulder))
					{
						ArmBones.Add(Index);
					}
				}
			}
		}
		TArray<FTransform>& Pose = GetEditableComponentSpaceTransforms();
		const float TargetDrop = Character->bIsCrouched ?
			Character->GetClass()->GetDefaultObject<ACharacter>()->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()
			- Character->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : 0.f;
		CrouchDrop = FMath::FInterpTo(CrouchDrop, TargetDrop, GetWorld()->GetDeltaSeconds(), Character->GetBodycamSettings()->CrouchBlendSpeed);
		if (CrouchDrop > 0.01f && UpperBody.Num() && Pose.Num() == Mesh->GetRefSkeleton().GetNum())
		{
			ApplyCrouch(Pose, CrouchDrop);
		}
		if (Pose.IsValidIndex(LeftShoulder) && Pose.IsValidIndex(RightShoulder))
		{
			// Both shoulder joints lie on this axis. Applying the same rotation to
			// both arms preserves their lengths and the support hand's grip.
			// The arms carry the low-ready tilt plus the aim pitch, so the gun follows the view up and down.
			// GetBaseAimRotation is the controller's pitch locally and the replicated pitch on other machines.
			const FVector Pivot = Pose[LeftShoulder].GetLocation();
			const FVector Axis = (Pose[RightShoulder].GetLocation() - Pivot).GetSafeNormal();
			if (!Axis.IsNearlyZero())
			{
				const ULFBodycamSettings* S = Character->GetBodycamSettings();
				const float AimPitch = FMath::Clamp(FRotator::NormalizeAxis(Character->GetBaseAimRotation().Pitch),
					-S->ArmAimPitchLimit, S->ArmAimPitchLimit);
				const FQuat Lower(Axis, FMath::DegreesToRadians(-(S->LowReadyPitch + AimPitch)));
				for (int32 Index : ArmBones)
				{
					FTransform& Bone = Pose[Index];
					Bone.SetLocation(Pivot + Lower.RotateVector(Bone.GetLocation() - Pivot));
					Bone.SetRotation(Lower * Bone.GetRotation());
				}
			}
		}
	}
	Super::FinalizeBoneTransform();
}

void ULFBodyMeshComponent::ApplyCrouch(TArray<FTransform>& Pose, float Drop) const
{
	const FVector Offset(0.f, 0.f, -Drop);
	for (int32 Index : UpperBody)
	{
		Pose[Index].AddToTranslation(Offset);
	}
	for (const FLeg& Leg : Legs)
	{
		const FVector OldHip = Pose[Leg.Thigh].GetLocation();
		const FVector OldKnee = Pose[Leg.Shin].GetLocation();
		const FVector Ankle = Pose[Leg.Foot].GetLocation();
		const FVector Hip = OldHip + Offset;
		const FVector Axis = (Ankle - Hip).GetSafeNormal();
		const double A = FVector::Distance(OldHip, OldKnee);
		const double B = FVector::Distance(OldKnee, Ankle);
		const double D = FMath::Max(FVector::Distance(Hip, Ankle), UE_SMALL_NUMBER);
		const double Along = FMath::Clamp((A*A - B*B + D*D) / (2*D), -A, A);
		// Preserve the animated knee plane. Near full extension the original
		// bend is ambiguous, so use the character's forward direction.
		const FVector OldAxis = (Ankle - OldHip).GetSafeNormal();
		FVector Bend = FVector::VectorPlaneProject(OldKnee - OldHip, OldAxis);
		if (Bend.SizeSquared() < 4.0) Bend = GetRelativeRotation().UnrotateVector(FVector::ForwardVector);
		const FVector Knee = Hip + Along*Axis + FVector::VectorPlaneProject(Bend, Axis).GetSafeNormal()
			* FMath::Sqrt(FMath::Max(0.0, A*A - Along*Along));
		auto RotateSegment = [&Pose](const TArray<int32>& Bones, const FVector& From, const FVector& To, const FQuat& Rotation)
		{
			for (int32 Index : Bones)
			{
				FTransform& Bone = Pose[Index];
				Bone.SetLocation(To + Rotation.RotateVector(Bone.GetLocation() - From));
				Bone.SetRotation(Rotation * Bone.GetRotation());
			}
		};
		RotateSegment(Leg.ThighBones, OldHip, Hip, FQuat::FindBetweenVectors(OldKnee - OldHip, Knee - Hip));
		RotateSegment(Leg.ShinBones, OldKnee, Knee, FQuat::FindBetweenVectors(Ankle - OldKnee, Ankle - Knee));
	}
}
