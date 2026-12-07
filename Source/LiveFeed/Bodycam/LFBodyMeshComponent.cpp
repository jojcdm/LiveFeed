#include "Bodycam/LFBodyMeshComponent.h"

#include "Bodycam/LFBodycamCharacter.h"
#include "Bodycam/LFBodycamSettings.h"
#include "Engine/SkeletalMesh.h"
#include "Components/CapsuleComponent.h"
#include "Engine/SkeletalMeshSocket.h"
#include "TwoBoneIK.h"

void ULFBodyMeshComponent::FinalizeBoneTransform()
{
	const ALFBodycamCharacter* Character = Cast<ALFBodycamCharacter>(GetOwner());
	USkeletalMesh* Mesh = GetSkeletalMeshAsset();
	if (bNeedToFlipSpaceBaseBuffers && Character && Character->IsArmed() && Mesh)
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
			BuildArm(ArmL, TEXT("l"));
			BuildArm(ArmR, TEXT("r"));
			ClavicleL = GetBoneIndex(TEXT("clavicle_l"));
			ClavicleR = GetBoneIndex(TEXT("clavicle_r"));
			ClavicleLBones.Reset();
			ClavicleRBones.Reset();
			for (int32 i = 0; i < Skeleton.GetNum(); ++i)
			{
				if (ClavicleL != INDEX_NONE && (i == ClavicleL || Skeleton.BoneIsChildOf(i, ClavicleL))) ClavicleLBones.Add(i);
				if (ClavicleR != INDEX_NONE && (i == ClavicleR || Skeleton.BoneIsChildOf(i, ClavicleR))) ClavicleRBones.Add(i);
			}
			bGripSocketOnHand = false;
			if (const USkeletalMeshSocket* Socket = Mesh->FindSocket(Character->GetBodycamSettings()->RifleGripSocket))
			{
				bGripSocketOnHand = Socket->BoneName == TEXT("hand_r");
				GripSocketLocal = Socket->GetSocketLocalTransform();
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
		if (Character->IsHandgun())
		{
			ApplyHandgunIK(Pose, *Character);
		}
		else if (Pose.IsValidIndex(LeftShoulder) && Pose.IsValidIndex(RightShoulder))
		{
			// Both shoulder joints lie on this axis. Applying the same rotation to
			// both arms preserves their lengths and the support hand's grip.
			// The arms carry the low-ready tilt plus the aim pitch, so the gun follows the view up and down.
			// GetAimRotation is the controller's pitch where there is one and the replicated pitch on other machines.
			const FVector Pivot = Pose[LeftShoulder].GetLocation();
			const FVector Axis = (Pose[RightShoulder].GetLocation() - Pivot).GetSafeNormal();
			if (!Axis.IsNearlyZero())
			{
				const ULFBodycamSettings* S = Character->GetBodycamSettings();
				const float AimPitch = FMath::Clamp(FRotator::NormalizeAxis(Character->GetAimRotation().Pitch),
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

void ULFBodyMeshComponent::BuildArm(FArm& Arm, const TCHAR* Side)
{
	Arm = FArm();
	Arm.Upper = GetBoneIndex(FName(*FString::Printf(TEXT("upperarm_%s"), Side)));
	Arm.Lower = GetBoneIndex(FName(*FString::Printf(TEXT("lowerarm_%s"), Side)));
	Arm.Hand = GetBoneIndex(FName(*FString::Printf(TEXT("hand_%s"), Side)));
	const USkeletalMesh* Mesh = GetSkeletalMeshAsset();
	if (!Mesh || Arm.Upper == INDEX_NONE || Arm.Lower == INDEX_NONE || Arm.Hand == INDEX_NONE)
	{
		Arm.Upper = INDEX_NONE;
		return;
	}
	const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
	for (int32 i = 0; i < Skeleton.GetNum(); ++i)
	{
		if (Skeleton.BoneIsChildOf(i, Arm.Hand)) Arm.HandChildren.Add(i);
		else if (i != Arm.Hand && Skeleton.BoneIsChildOf(i, Arm.Lower))
		{
			Arm.LowerOnly.Add(i);
			if (Skeleton.GetBoneName(i).ToString().Contains(TEXT("twist")))
			{
				Arm.LowerTwist.Add(i);
			}
		}
		else if (i != Arm.Lower && i != Arm.Hand && Skeleton.BoneIsChildOf(i, Arm.Upper)) Arm.UpperOnly.Add(i);
	}
}

namespace LFArm
{
	/** Scale along whichever local axis of the bone points down the segment (the mannequin's arm bones run along X). */
	FVector AlongBoneScale(const FTransform& Bone, const FVector& SegmentDir, float K)
	{
		const FVector Local = Bone.GetRotation().UnrotateVector(SegmentDir).GetAbs();
		FVector Scale(1.f);
		Scale[Local.X >= Local.Y && Local.X >= Local.Z ? 0 : (Local.Y >= Local.Z ? 1 : 2)] = K;
		return Scale;
	}
}

void ULFBodyMeshComponent::SolveArm(TArray<FTransform>& Pose, const FArm& Arm, const FTransform& HandTarget, const FVector& Outward, const ULFBodycamSettings& S) const
{
	// Outward: the elbow pole's sideways pull, cm (direction and size).
	if (Arm.Upper == INDEX_NONE)
	{
		return;
	}
	const FTransform U0 = Pose[Arm.Upper], L0 = Pose[Arm.Lower], H0 = Pose[Arm.Hand];
	// Officer-length arms: lengthen both segments before solving, so the IK uses the real reach.
	const float K = FMath::Clamp(S.ArmLengthScale, 0.8f, 1.3f);
	FTransform U = U0, L = L0, H = H0;
	L.SetLocation(U0.GetLocation() + (L0.GetLocation() - U0.GetLocation()) * K);
	H.SetLocation(L.GetLocation() + (H0.GetLocation() - L0.GetLocation()) * K);
	const FTransform L1 = L, H1 = H;
	// Elbows sit down and a little out, as in a two-handed isosceles hold with a soft bend.
	const FVector Pole = 0.5f * (U0.GetLocation() + HandTarget.GetLocation()) + FVector(0.f, 0.f, -S.ElbowPoleDownCm) + Outward;
	AnimationCore::SolveTwoBoneIK(U, L, H, Pole, HandTarget.GetLocation(), false, 1.0, 1.0);
	H.SetRotation(HandTarget.GetRotation());
	// Rigid deltas of each segment (the stretch is added afterwards, along the bone).
	const FTransform DU = U0.Inverse() * FTransform(U.GetRotation(), U.GetLocation());
	const FTransform DL = L1.Inverse() * FTransform(L.GetRotation(), L.GetLocation());
	const FTransform DH = H1.Inverse() * FTransform(H.GetRotation(), H.GetLocation());
	const FVector UpperDir = (L.GetLocation() - U.GetLocation()).GetSafeNormal();
	const FVector LowerDir = (H.GetLocation() - L.GetLocation()).GetSafeNormal();
	Pose[Arm.Upper] = FTransform(U.GetRotation(), U.GetLocation(), LFArm::AlongBoneScale(U, UpperDir, K));
	Pose[Arm.Lower] = FTransform(L.GetRotation(), L.GetLocation(), LFArm::AlongBoneScale(L, LowerDir, K));
	Pose[Arm.Hand] = FTransform(H.GetRotation(), H.GetLocation());
	// Twist bones ride with their segment and stretch with it; fingers ride with the hand.
	for (int32 i : Arm.UpperOnly)
	{
		FTransform B = Pose[i] * DU;
		B.SetLocation(U.GetLocation() + (B.GetLocation() - U.GetLocation()) * K);
		B.SetScale3D(LFArm::AlongBoneScale(B, UpperDir, K));
		Pose[i] = B;
	}
	for (int32 i : Arm.LowerOnly)
	{
		FTransform B = FTransform(Pose[i].GetRotation(), U0.GetLocation() + (Pose[i].GetLocation() - U0.GetLocation()) * K) * DL;
		B.SetScale3D(LFArm::AlongBoneScale(B, LowerDir, K));
		Pose[i] = B;
	}
	for (int32 i : Arm.HandChildren)
	{
		const FTransform Rel = Pose[i].GetRelativeTransform(H0);
		Pose[i] = Rel * Pose[Arm.Hand];
	}
	// The hand's roll about the forearm is shared out along the forearm twist bones, more of it near the wrist.
	if (Arm.LowerTwist.Num() && S.ForearmTwistShare > 0.f)
	{
		const FQuat Ride = (H1 * DL).GetRotation();
		const FQuat Delta = H.GetRotation() * Ride.Inverse();
		FQuat Swing, Twist;
		Delta.ToSwingTwist(LowerDir, Swing, Twist);
		const float Angle = Twist.GetTwistAngle(LowerDir);
		const float Len = FMath::Max(FVector::Dist(L.GetLocation(), H.GetLocation()), 1.f);
		for (int32 i : Arm.LowerTwist)
		{
			const float Along = FMath::Clamp(FVector::Dist(Pose[i].GetLocation(), L.GetLocation()) / Len, 0.f, 1.f);
			Pose[i].SetRotation(FQuat(LowerDir, Angle * Along * S.ForearmTwistShare) * Pose[i].GetRotation());
		}
	}
}

void ULFBodyMeshComponent::ApplyHandgunIK(TArray<FTransform>& Pose, const ALFBodycamCharacter& Character)
{
	FTransform GripWorld;
	FVector SupportWorld;
	float OnGun = 1.f;
	if (!bGripSocketOnHand || ArmL.Upper == INDEX_NONE || ArmR.Upper == INDEX_NONE
		|| !Character.GetHandgunIK(GripWorld, SupportWorld, OnGun))
	{
		return;
	}
	const FTransform& ToWorld = GetComponentTransform();
	// The gun sits on the HandGrip_R socket: hand = socket^-1 * grip.
	const FTransform GripCS = GripWorld.GetRelativeTransform(ToWorld);
	const FTransform HandR = GripSocketLocal.Inverse() * GripCS;
	// The support hand keeps its animated grip on the gun (relative to the gun hand), or goes to its own target.
	const FTransform SupportOnGun = (Pose[ArmL.Hand].GetRelativeTransform(Pose[ArmR.Hand])) * HandR;
	FTransform HandL = SupportOnGun;
	if (OnGun < 1.f)
	{
		HandL.SetLocation(FMath::Lerp(ToWorld.InverseTransformPosition(SupportWorld), SupportOnGun.GetLocation(), OnGun));
	}
	// Isosceles: the shoulders roll forward as the arms push out.
	const float Protract = Character.GetBodycamSettings()->AimShoulderProtractionCm * Character.GetAimAlpha();
	if (Protract > 0.01f)
	{
		const FVector Fwd = ToWorld.InverseTransformVectorNoScale(Character.GetActorForwardVector()).GetSafeNormal();
		auto Roll = [&Pose, &Fwd, Protract](int32 Clavicle, int32 Upper, const TArray<int32>& Bones)
		{
			if (Clavicle == INDEX_NONE || Upper == INDEX_NONE) return;
			const FVector Pivot = Pose[Clavicle].GetLocation();
			const FVector Tip = Pose[Upper].GetLocation() - Pivot;
			const FQuat Q = FQuat::FindBetweenVectors(Tip, Tip + Fwd * Protract);
			for (int32 i : Bones)
			{
				Pose[i].SetLocation(Pivot + Q.RotateVector(Pose[i].GetLocation() - Pivot));
				Pose[i].SetRotation(Q * Pose[i].GetRotation());
			}
		};
		Roll(ClavicleL, ArmL.Upper, ClavicleLBones);
		Roll(ClavicleR, ArmR.Upper, ClavicleRBones);
	}
	const FVector Across = (Pose[ArmR.Upper].GetLocation() - Pose[ArmL.Upper].GetLocation()).GetSafeNormal2D();
	const ULFBodycamSettings& S = *Character.GetBodycamSettings();
	SolveArm(Pose, ArmR, HandR, Across * S.ElbowPoleOutCm, S);
	// The support elbow has its own outward pull: tucked in, it hangs lower in the chest camera.
	SolveArm(Pose, ArmL, HandL, -Across * S.SupportElbowPoleOutCm, S);
}
