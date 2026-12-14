#include "Bodycam/LFBodyMeshComponent.h"

#include "Bodycam/LFBodycamCharacter.h"
#include "Bodycam/LFBodycamSettings.h"
#include "Engine/SkeletalMesh.h"
#include "Components/CapsuleComponent.h"
#include "Engine/SkeletalMeshSocket.h"
#include "TwoBoneIK.h"
#include "Camera/CameraComponent.h"
#include "Animation/AnimSequence.h"

void ULFBodyMeshComponent::FinalizeBoneTransform()
{
	const ALFBodycamCharacter* Character = Cast<ALFBodycamCharacter>(GetOwner());
	USkeletalMesh* Mesh = GetSkeletalMeshAsset();
	if (bNeedToFlipSpaceBaseBuffers && Character && (Character->IsArmed() || Character->HasExternalLocomotion()) && Mesh)
	{
		// Rebuilt when the weapon comes in too: with full-body locomotion this runs from the first frame, before BeginPlay
		// sets up the pistol (and the grip socket it needs).
		if (CachedMesh.Get() != Mesh || bCachedArmed != Character->IsArmed())
		{
			CachedMesh = Mesh;
			bCachedArmed = Character->IsArmed();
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
			BuildFinger(IndexR, TEXT("index"), TEXT("r"));
			BuildFinger(MiddleR, TEXT("middle"), TEXT("r"));
			BuildFinger(ThumbR, TEXT("thumb"), TEXT("r"));
			BuildFinger(ThumbL, TEXT("thumb"), TEXT("l"));
			BuildFinger(RingR, TEXT("ring"), TEXT("r"));
			BuildFinger(PinkyR, TEXT("pinky"), TEXT("r"));
			BuildFinger(IndexL, TEXT("index"), TEXT("l"));
			BuildFinger(MiddleL, TEXT("middle"), TEXT("l"));
			BuildFinger(RingL, TEXT("ring"), TEXT("l"));
			BuildFinger(PinkyL, TEXT("pinky"), TEXT("l"));
			ClavicleL = GetBoneIndex(TEXT("clavicle_l"));
			ClavicleR = GetBoneIndex(TEXT("clavicle_r"));
			ClavicleLBones.Reset();
			ClavicleRBones.Reset();
			for (int32 i = 0; i < Skeleton.GetNum(); ++i)
			{
				if (ClavicleL != INDEX_NONE && (i == ClavicleL || Skeleton.BoneIsChildOf(i, ClavicleL))) ClavicleLBones.Add(i);
				if (ClavicleR != INDEX_NONE && (i == ClavicleR || Skeleton.BoneIsChildOf(i, ClavicleR))) ClavicleRBones.Add(i);
			}
			SpineChain.Reset();
			SpineSubtrees.Reset();
			for (const TCHAR* Name : { TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03"), TEXT("spine_04"), TEXT("spine_05") })
			{
				const int32 Bone = GetBoneIndex(Name);
				if (Bone == INDEX_NONE)
				{
					continue;
				}
				TArray<int32>& Subtree = SpineSubtrees.AddDefaulted_GetRef();
				for (int32 i = 0; i < Skeleton.GetNum(); ++i)
				{
					if (i == Bone || Skeleton.BoneIsChildOf(i, Bone)) Subtree.Add(i);
				}
				SpineChain.Add(Bone);
			}
			// The standing lean of the spine (calibration idle on this skeleton, or the reference pose).
			if (SpineChain.Num() >= 2)
			{
				auto ComponentSpace = [&Skeleton](int32 Bone, const UAnimSequence* Anim)
				{
					FTransform T = FTransform::Identity;
					for (int32 i = Bone; i != INDEX_NONE; i = Skeleton.GetParentIndex(i))
					{
						FTransform Local = Skeleton.GetRefBonePose()[i];
						if (Anim && Anim->GetSkeleton())
						{
							const int32 Track = Anim->GetSkeleton()->GetReferenceSkeleton().FindBoneIndex(Skeleton.GetBoneName(i));
							if (Track != INDEX_NONE)
							{
								Anim->GetBoneTransform(Local, FSkeletonPoseBoneIndex(Track), FAnimExtractContext(0.0), false);
							}
						}
						T *= Local;
					}
					return T;
				};
				const UAnimSequence* Idle = Character->GetBodycamSettings()->ExternalCalibrationPose.LoadSynchronous();
				if (Idle && Idle->GetSkeleton() != Mesh->GetSkeleton())
				{
					Idle = nullptr;
				}
				NeutralChestRot = ComponentSpace(SpineChain.Last(), Idle).GetRotation();
				PelvisBone = Pelvis;
				NeutralPelvisZ = Pelvis != INDEX_NONE ? ComponentSpace(Pelvis, Idle).GetLocation().Z : 0.f;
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
		if (Character->HasExternalLocomotion())
		{
			// The anim graph crouches the legs itself; only the torso is turned to the aim.
			if (Pose.Num() == Mesh->GetRefSkeleton().GetNum())
			{
				LiftHips(Pose, *Character);
				FaceTorsoToAim(Pose);
			}
		}
		else if (CrouchDrop > 0.01f && UpperBody.Num() && Pose.Num() == Mesh->GetRefSkeleton().GetNum())
		{
			ApplyCrouch(Pose, CrouchDrop);
		}
		if (Character->IsHandgun())
		{
			ApplyHandgunIK(Pose, *Character);
		}
		else if (Character->IsArmed() && Pose.IsValidIndex(LeftShoulder) && Pose.IsValidIndex(RightShoulder))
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

void ULFBodyMeshComponent::FaceTorsoToAim(TArray<FTransform>& Pose) const
{
	if (SpineChain.IsEmpty() || !Pose.IsValidIndex(0))
	{
		return;
	}
	// Component space: the root bone's yaw against its reference is the graph's turn lag. Undo it in equal parts up the spine.
	const FQuat RefRoot = GetSkeletalMeshAsset()->GetRefSkeleton().GetRefBonePose()[0].GetRotation();
	const FQuat Lag = Pose[0].GetRotation() * RefRoot.Inverse();
	const float LagYaw = FRotator::NormalizeAxis(Lag.Rotator().Yaw);
	auto RotateUpSpine = [this, &Pose](const FQuat& Step)
	{
		for (int32 k = 0; k < SpineChain.Num(); ++k)
		{
			const FVector Pivot = Pose[SpineChain[k]].GetLocation();
			for (int32 Index : SpineSubtrees[k])
			{
				FTransform& Bone = Pose[Index];
				Bone.SetLocation(Pivot + Step.RotateVector(Bone.GetLocation() - Pivot));
				Bone.SetRotation(Step * Bone.GetRotation());
			}
		}
	};
	if (FMath::Abs(LagYaw) >= 0.05f)
	{
		RotateUpSpine(FQuat(FVector::UpVector, FMath::DegreesToRadians(-LagYaw / SpineChain.Num())));
	}
	// Upright: take back a share of the lean beyond the standing one (more with the gun aimed), in equal parts up the spine.
	const ALFBodycamCharacter* Character = Cast<ALFBodycamCharacter>(GetOwner());
	if (Character && SpineChain.Num() >= 2)
	{
		const ULFBodycamSettings* S = Character->GetBodycamSettings();
		const float Aim = FMath::Clamp(Character->GetAimAlpha(), 0.f, 1.f);
		// Face the aim: take back a share of the chest's turn (about the vertical) away from its standing facing. Component
		// space faces the way the character does, so the standing chest is the target, whatever the hips do.
		{
			const float KT = FMath::Lerp(S->ExternalTorsoFaceAim, S->ExternalTorsoFaceAimAimed, Aim);
			const FQuat Turn = (Pose[SpineChain.Last()].GetRotation() * NeutralChestRot.Inverse()).GetNormalized();
			FQuat Swing, Twist;
			Turn.ToSwingTwist(FVector::UpVector, Swing, Twist);
			const float TwistYaw = FMath::RadiansToDegrees(Twist.GetTwistAngle(FVector::UpVector));
			if (KT > 0.f && FMath::Abs(TwistYaw) > 0.25f)
			{
				RotateUpSpine(FQuat(FVector::UpVector, FMath::DegreesToRadians(-TwistYaw * KT / SpineChain.Num())));
			}
		}
		const float K = FMath::Lerp(S->ExternalTorsoUpright, S->ExternalTorsoUprightAimed, Aim);
		// The chest's tilt from its standing pose (turned with the hips, so a turn is not read as a lean), without its
		// turn about the vertical: forward lean and side bend.
		const FQuat Neutral = (Pose[0].GetRotation() * RefRoot.Inverse()) * NeutralChestRot;
		const FQuat Delta = (Pose[SpineChain.Last()].GetRotation() * Neutral.Inverse()).GetNormalized();
		FQuat Swing, Twist;
		Delta.ToSwingTwist(FVector::UpVector, Swing, Twist);
		const FQuat Back = Swing.Inverse();
		const float Angle = Back.GetAngle();
		if (K > 0.f && Angle > FMath::DegreesToRadians(0.5f))
		{
			RotateUpSpine(FQuat(Back.GetRotationAxis(), Angle * K / SpineChain.Num()));
		}
	}
}

void ULFBodyMeshComponent::LiftHips(TArray<FTransform>& Pose, const ALFBodycamCharacter& Character)
{
	if (PelvisBone == INDEX_NONE || Legs.Num() != 2 || UpperBody.IsEmpty())
	{
		HipLift = 0.f;
		return;
	}
	const ULFBodycamSettings* S = Character.GetBodycamSettings();
	const float Target = Character.bIsCrouched ? 0.f : FMath::Max(0.f, S->ExternalHipLift * (NeutralPelvisZ - Pose[PelvisBone].GetLocation().Z));
	HipLift = FMath::FInterpTo(HipLift, Target, GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.f, 10.f);
	// No higher than the legs reach: hip over the planted ankle, the knee not quite straight.
	float Lift = HipLift;
	for (const FLeg& Leg : Legs)
	{
		const FVector Hip = Pose[Leg.Thigh].GetLocation(), Knee = Pose[Leg.Shin].GetLocation(), Ankle = Pose[Leg.Foot].GetLocation();
		const double Reach = 0.995 * (FVector::Dist(Hip, Knee) + FVector::Dist(Knee, Ankle));
		const double Flat = FVector::DistSquared2D(Hip, Ankle);
		Lift = FMath::Min(Lift, Reach * Reach > Flat ? float(FMath::Sqrt(Reach * Reach - Flat) - (Hip.Z - Ankle.Z)) : 0.f);
	}
	if (Lift > 0.1f)
	{
		ApplyCrouch(Pose, -Lift);
	}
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

void ULFBodyMeshComponent::SolveArm(TArray<FTransform>& Pose, const FArm& Arm, const FTransform& HandTarget, const FVector& Outward, const ULFBodycamSettings& S,
	const FVector* Lens, float* ElbowTurn) const
{
	// Outward: the elbow pole's pull off the shoulder-hand midpoint, cm (sideways and down).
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
	FVector Pole = 0.5f * (U0.GetLocation() + HandTarget.GetLocation()) + Outward;
	if (Lens && ElbowTurn)
	{
		// The elbow may lie anywhere on a circle round the shoulder-hand line. Take the place nearest to the usual one
		// where neither half of the arm passes close to the lens: a sleeve within a hand's width of it fills the picture
		// and is cut open by the near plane.
		const FVector Sh = U0.GetLocation(), Ha = HandTarget.GetLocation();
		const double A = FVector::Dist(Sh, L.GetLocation()), B = FVector::Dist(L.GetLocation(), H.GetLocation());
		const FVector Axis = (Ha - Sh).GetSafeNormal();
		const double D = FMath::Clamp(FVector::Dist(Sh, Ha), FMath::Abs(A - B) + 0.1, A + B - 0.01);
		const double Along = (A * A - B * B + D * D) / (2.0 * D), Radius = FMath::Sqrt(FMath::Max(0.0, A * A - Along * Along));
		const FVector Usual = FVector::VectorPlaneProject(Outward, Axis).GetSafeNormal();
		float Best = 0.f;
		double BestCost = TNumericLimits<double>::Max();
		for (int32 k = -24; k <= 24; ++k)
		{
			const double Turn = FMath::DegreesToRadians(6.0 * k);
			const FVector Elbow = Sh + Axis * Along + FQuat(Axis, Turn).RotateVector(Usual) * Radius;
			const double Near = FMath::Min(FMath::PointDistToSegment(*Lens, Sh, Elbow), FMath::PointDistToSegment(*Lens, Elbow, Ha));
			const double Cost = Turn * Turn + 0.5 * FMath::Square(FMath::Max(0.0, S.ArmLensClearanceCm - Near));
			if (Cost < BestCost) { BestCost = Cost; Best = float(Turn); }
		}
		*ElbowTurn = FMath::FInterpTo(*ElbowTurn, Best, GetWorld() ? GetWorld()->GetDeltaSeconds() : 1.f, 16.f);
		if (!Usual.IsNearlyZero() && FMath::Abs(*ElbowTurn) > 0.001f)
		{
			Pole = Sh + Axis * Along + FQuat(Axis, *ElbowTurn).RotateVector(Usual) * 60.f;
		}
	}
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

void ULFBodyMeshComponent::BuildFinger(FFinger& Finger, const TCHAR* Name, const TCHAR* Side)
{
	Finger = FFinger();
	const USkeletalMesh* Mesh = GetSkeletalMeshAsset();
	if (!Mesh)
	{
		return;
	}
	const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
	for (int32 k = 0; k < 3; ++k)
	{
		Finger.J[k] = GetBoneIndex(FName(*FString::Printf(TEXT("%s_0%d_%s"), Name, k + 1, Side)));
		if (Finger.J[k] == INDEX_NONE)
		{
			Finger.J[0] = INDEX_NONE;
			return;
		}
		for (int32 i = 0; i < Skeleton.GetNum(); ++i)
		{
			if (i == Finger.J[k] || Skeleton.BoneIsChildOf(i, Finger.J[k])) Finger.Carry[k].Add(i);
		}
	}
}

namespace LFFinger
{
	/** Joint positions plus an estimated tip (the last segment is ~0.8 of the middle one, along the same line). */
	struct FChain { FVector P[4]; };

	FChain Read(const TArray<FTransform>& Pose, const int32 J[3])
	{
		FChain C;
		for (int32 k = 0; k < 3; ++k) C.P[k] = Pose[J[k]].GetLocation();
		const FVector D = C.P[2] - C.P[1];
		C.P[3] = C.P[2] + D.GetSafeNormal() * (0.8f * D.Size());
		return C;
	}

	void RotatePoints(FChain& C, int32 From, const FQuat& Q)
	{
		const FVector Pivot = C.P[From];
		for (int32 k = From + 1; k < 4; ++k) C.P[k] = Pivot + Q.RotateVector(C.P[k] - Pivot);
	}

	void RotateBones(TArray<FTransform>& Pose, const TArray<int32>& Carry, const FVector& Pivot, const FQuat& Q)
	{
		for (int32 i : Carry)
		{
			Pose[i].SetLocation(Pivot + Q.RotateVector(Pose[i].GetLocation() - Pivot));
			Pose[i].SetRotation((Q * Pose[i].GetRotation()).GetNormalized());
		}
	}

	/** The finger's flex: Mcp at joint 01, Pip at joint 02, the last joint following at 0.7 of Pip (they move together
	 *  in a real finger), and Spread sideways at joint 01. Degrees; positive flex closes the finger. */
	struct FFlex { float Mcp = 0.f, Pip = 0.f, Spread = 0.f; };

	FChain Pose(FChain C, const FVector& CurlAxis, const FVector& SpreadAxis, const FFlex& F)
	{
		const FQuat Spread(SpreadAxis, FMath::DegreesToRadians(F.Spread));
		RotatePoints(C, 0, Spread);
		const FVector Axis = Spread.RotateVector(CurlAxis);
		const float Deg[3] = { F.Mcp, F.Pip, 0.7f * F.Pip };
		for (int32 k = 0; k < 3; ++k) RotatePoints(C, k, FQuat(Axis, FMath::DegreesToRadians(Deg[k])));
		return C;
	}

	void Apply(TArray<FTransform>& Pose, const int32 J[3], const TArray<int32> Carry[3], const FVector& CurlAxis, const FVector& SpreadAxis, const FFlex& F)
	{
		const FQuat Spread(SpreadAxis, FMath::DegreesToRadians(F.Spread));
		RotateBones(Pose, Carry[0], Pose[J[0]].GetLocation(), Spread);
		const FVector Axis = Spread.RotateVector(CurlAxis);
		const float Deg[3] = { F.Mcp, F.Pip, 0.7f * F.Pip };
		for (int32 k = 0; k < 3; ++k) RotateBones(Pose, Carry[k], Pose[J[k]].GetLocation(), FQuat(Axis, FMath::DegreesToRadians(Deg[k])));
	}

	/** A point to pull onto a target: At runs along the chain (0 = knuckle, 1 = middle joint, 2 = last joint, 3 = tip). */
	struct FGoal { float At = 2.5f; FVector Target = FVector::ZeroVector; float Weight = 1.f; };

	FVector PointAt(const FChain& C, float At)
	{
		const int32 K = FMath::Clamp(int32(At), 0, 2);
		return FMath::Lerp(C.P[K], C.P[K + 1], FMath::Clamp(At - float(K), 0.f, 1.f));
	}

	/** The flex (relative to the animated finger) that brings the goal points nearest their targets, preferring small
	 *  changes. Pip is limited so the finger never bends backwards past the animation. */
	FFlex Solve(const FChain& C, const FVector& CurlAxis, const FVector& SpreadAxis, const TArray<FGoal>& Goals)
	{
		auto Cost = [&](const FFlex& F)
		{
			const FChain P = Pose(C, CurlAxis, SpreadAxis, F);
			float K = 1e-4f * (FMath::Square(F.Mcp) + FMath::Square(F.Pip) + FMath::Square(F.Spread));
			for (const FGoal& G : Goals) K += G.Weight * FVector::DistSquared(PointAt(P, G.At), G.Target);
			return K;
		};
		FFlex Best;
		float BestCost = Cost(Best);
		auto Search = [&](const FFlex& Centre, float Range, float Step)
		{
			for (float Mcp = -Range; Mcp <= Range + 1e-3f; Mcp += Step)
				for (float Pip = -Range; Pip <= Range + 1e-3f; Pip += Step)
					for (float Spread = -Range; Spread <= Range + 1e-3f; Spread += Step)
					{
						const FFlex F{ FMath::Clamp(Centre.Mcp + Mcp, -60.f, 60.f), FMath::Clamp(Centre.Pip + Pip, -90.f, 100.f),
							FMath::Clamp(Centre.Spread + Spread, -40.f, 40.f) };
						const float K = Cost(F);
						if (K < BestCost) { BestCost = K; Best = F; }
					}
		};
		// Coarse over the whole range (about 1500 tries), then two finer passes round the best.
		for (float Mcp = -60.f; Mcp <= 60.f; Mcp += 10.f)
			for (float Pip = -90.f; Pip <= 100.f; Pip += 10.f)
				for (float Spread = -40.f; Spread <= 40.f; Spread += 10.f)
				{
					const FFlex F{ Mcp, Pip, Spread };
					const float K = Cost(F);
					if (K < BestCost) { BestCost = K; Best = F; }
				}
		Search(FFlex(Best), 10.f, 2.5f);
		Search(FFlex(Best), 2.5f, 0.5f);
		return Best;
	}
}

void ULFBodyMeshComponent::ApplyFingers(TArray<FTransform>& Pose, const ALFBodycamCharacter& Character) const
{
	FVector TriggerW, SupportThumbW, StrongThumbW;
	float Weight = 0.f, ThumbWeight = 0.f;
	if (!IndexR.IsValid() || !MiddleR.IsValid() || !Character.GetFingerTargets(TriggerW, SupportThumbW, StrongThumbW, Weight, ThumbWeight))
	{
		return;
	}
	const FTransform& ToWorld = GetComponentTransform();
	// The hand's curl axis, from the middle finger wrapped round the grip: positive curl closes a finger.
	const LFFinger::FChain Mid = LFFinger::Read(Pose, MiddleR.J);
	const FVector CurlR = FVector::CrossProduct(Mid.P[1] - Mid.P[0], Mid.P[2] - Mid.P[1]).GetSafeNormal();
	if (CurlR.IsNearlyZero() || Weight <= 0.f)
	{
		return;
	}
	// Trigger finger: pad of the last segment on the trigger face (or on the frame, off the trigger).
	{
		const LFFinger::FChain C = LFFinger::Read(Pose, IndexR.J);
		const FVector Spread = FVector::CrossProduct(CurlR, C.P[1] - C.P[0]).GetSafeNormal();
		LFFinger::FFlex F = LFFinger::Solve(C, CurlR, Spread, { LFFinger::FGoal{ 2.5f, ToWorld.InverseTransformPosition(TriggerW), 1.f } });
		F.Mcp *= Weight; F.Pip *= Weight; F.Spread *= Weight;
		LFFinger::Apply(Pose, IndexR.J, IndexR.Carry, CurlR, Spread, F);
	}
	// Thumbs forward along the left side of the frame: swing each thumb from its base so its tip reaches the target,
	// straightening the outer joints a little.
	auto Thumb = [&](const FFinger& F, const FVector& TargetW)
	{
		if (!F.IsValid() || ThumbWeight <= 0.f) return;
		LFFinger::FChain C = LFFinger::Read(Pose, F.J);
		const FVector Bend = FVector::CrossProduct(C.P[1] - C.P[0], C.P[2] - C.P[1]);
		if (!Bend.IsNearlyZero())
		{
			// Open joints 02 and 03 by half of their bend.
			const FVector Axis = Bend.GetSafeNormal();
			for (int32 k = 1; k < 3; ++k)
			{
				const FVector A = (C.P[k] - C.P[k - 1]).GetSafeNormal(), B = (C.P[k + 1] - C.P[k]).GetSafeNormal();
				const float Angle = FMath::Acos(FMath::Clamp(FVector::DotProduct(A, B), -1.f, 1.f));
				const FQuat Q(Axis, -0.5f * Angle * ThumbWeight);
				LFFinger::RotateBones(Pose, F.Carry[k], Pose[F.J[k]].GetLocation(), Q);
				LFFinger::RotatePoints(C, k, Q);
			}
		}
		const FVector Target = ToWorld.InverseTransformPosition(TargetW);
		FQuat Swing = FQuat::FindBetweenVectors(C.P[3] - C.P[0], Target - C.P[0]);
		const float Angle = Swing.GetAngle();
		const float MaxAngle = FMath::DegreesToRadians(55.f);
		Swing = FQuat::Slerp(FQuat::Identity, Swing, ThumbWeight * (Angle > MaxAngle ? MaxAngle / Angle : 1.f));
		LFFinger::RotateBones(Pose, F.Carry[0], C.P[0], Swing);
	};
	Thumb(ThumbL, SupportThumbW);
	Thumb(ThumbR, StrongThumbW);
	WrapGrip(Pose, Character);
}

FVector ULFBodyMeshComponent::PalmCentre(const TArray<FTransform>& Pose, bool bLeft) const
{
	const FArm& Arm = bLeft ? ArmL : ArmR;
	const FFinger* F[4] = { bLeft ? &IndexL : &IndexR, bLeft ? &MiddleL : &MiddleR, bLeft ? &RingL : &RingR, bLeft ? &PinkyL : &PinkyR };
	if (!Pose.IsValidIndex(Arm.Hand))
	{
		return FVector::ZeroVector;
	}
	FVector Knuckles = FVector::ZeroVector;
	int32 N = 0;
	for (const FFinger* Finger : F)
	{
		if (Finger->IsValid()) { Knuckles += Pose[Finger->J[0]].GetLocation(); ++N; }
	}
	return N ? 0.5f * (Pose[Arm.Hand].GetLocation() + Knuckles / N) : Pose[Arm.Hand].GetLocation();
}

void ULFBodyMeshComponent::WrapGrip(TArray<FTransform>& Pose, const ALFBodycamCharacter& Character) const
{
	FTransform FrameW;
	float StrongW = 0.f, SupportW = 0.f;
	if (!Character.GetLF9Grip(FrameW, StrongW, SupportW))
	{
		return;
	}
	const ULFBodycamSettings& S = *Character.GetBodycamSettings();
	const FTransform L = FrameW.GetRelativeTransform(GetComponentTransform());   // LF-9 frame -> component space
	// Grip cross-section at height Z: GripHalfWidthCm either side, front strap at FrontY(Z).
	auto FrontY = [&S](float Z)
	{
		const float T = FMath::Clamp((Z - S.LF9FrontStrapTop.Y) / (S.LF9FrontStrapBottom.Y - S.LF9FrontStrapTop.Y), 0.f, 1.5f);
		return FMath::Lerp(S.LF9FrontStrapTop.X, S.LF9FrontStrapBottom.X, T);
	};
	const float H = S.LF9GripHalfWidthCm, O = S.FingerStandOffCm, D = 0.7f * O;
	auto Wrap = [&](const FFinger& F, const FVector& Curl, const FVector Pts[3], float Weight)
	{
		if (!F.IsValid() || Weight <= 0.f) return;
		const LFFinger::FChain C = LFFinger::Read(Pose, F.J);
		const FVector Spread = FVector::CrossProduct(Curl, C.P[1] - C.P[0]).GetSafeNormal();
		// Middle joint at the near front corner, last joint at the far front corner, pad on the far panel.
		LFFinger::FFlex Flex = LFFinger::Solve(C, Curl, Spread, {
			LFFinger::FGoal{ 1.f, L.TransformPosition(Pts[0]), 0.6f },
			LFFinger::FGoal{ 2.f, L.TransformPosition(Pts[1]), 1.f },
			LFFinger::FGoal{ 2.5f, L.TransformPosition(Pts[2]), 1.f } });
		Flex.Mcp *= Weight; Flex.Pip *= Weight; Flex.Spread *= Weight;
		LFFinger::Apply(Pose, F.J, F.Carry, Curl, Spread, Flex);
	};
	auto CurlOf = [&Pose](const FFinger& Mid)
	{
		const LFFinger::FChain M = LFFinger::Read(Pose, Mid.J);
		return FVector::CrossProduct(M.P[1] - M.P[0], M.P[2] - M.P[1]).GetSafeNormal();
	};
	// Gun hand (right): round the grip from the right panel, across the front strap, tips on the left panel.
	if (MiddleR.IsValid())
	{
		const FVector Curl = CurlOf(MiddleR);
		const FFinger* Strong[3] = { &MiddleR, &RingR, &PinkyR };
		for (int32 k = 0; k < 3; ++k)
		{
			const float Z = S.LF9StrongFingerRowsZ[k], Y = FrontY(Z);
			const FVector Pts[3] = { FVector(-H - D, Y + D, Z), FVector(H + D, Y + D, Z), FVector(H + O, Y - 1.f, Z) };
			if (!Curl.IsNearlyZero()) Wrap(*Strong[k], Curl, Pts, StrongW);
		}
	}
	// Support hand (left): over the gun hand's fingers (a layer 2*O thick), from the left round to the right.
	if (MiddleL.IsValid() && SupportW > 0.f)
	{
		const FVector Curl = CurlOf(MiddleL);
		const FFinger* Support[4] = { &IndexL, &MiddleL, &RingL, &PinkyL };
		const float T = 2.f * O;
		for (int32 k = 0; k < 4; ++k)
		{
			const float Z = S.LF9SupportFingerRowsZ[k], Y = FrontY(Z) + T;
			const FVector Pts[3] = { FVector(H + 0.5f * T + D, Y + D, Z), FVector(-H - D, Y + D, Z), FVector(-H - T - O, Y - 1.5f, Z) };
			if (!Curl.IsNearlyZero()) Wrap(*Support[k], Curl, Pts, SupportW);
		}
	}
}

FTransform ULFBodyMeshComponent::ExternalSupportGrip(const ULFBodycamSettings& S)
{
	USkeletalMesh* Mesh = GetSkeletalMeshAsset();
	if (SupportGripMesh.Get() == Mesh && Mesh)
	{
		return SupportGrip;
	}
	SupportGripMesh = Mesh;
	SupportGrip = S.ExternalSupportHandOnGun;
	const USkeletalMesh* From = S.ExternalSupportHandSkeleton.LoadSynchronous();
	if (!Mesh || !From || From == Mesh)
	{
		return SupportGrip;
	}
	// Component-space reference rotation of a bone.
	auto RefRot = [](const FReferenceSkeleton& R, const TCHAR* Name, FQuat& Out)
	{
		int32 i = R.FindBoneIndex(Name);
		if (i == INDEX_NONE) return false;
		FTransform T = FTransform::Identity;
		for (; i != INDEX_NONE; i = R.GetParentIndex(i)) T = T * R.GetRefBonePose()[i];
		Out = T.GetRotation();
		return true;
	};
	FQuat FromL, FromR, ToL, ToR;
	if (!RefRot(From->GetRefSkeleton(), TEXT("hand_l"), FromL) || !RefRot(From->GetRefSkeleton(), TEXT("hand_r"), FromR)
		|| !RefRot(Mesh->GetRefSkeleton(), TEXT("hand_l"), ToL) || !RefRot(Mesh->GetRefSkeleton(), TEXT("hand_r"), ToR))
	{
		return SupportGrip;
	}
	// Each hand turns as the measured skeleton's does from its reference (as ULFMetaHumanPoseComponent copies a pose):
	// hand = measured hand * (measured ref^-1 * this ref). The grip in the gun hand's space follows from that.
	const FQuat OffL = FromL.Inverse() * ToL, OffR = FromR.Inverse() * ToR;
	SupportGrip = FTransform((OffR.Inverse() * S.ExternalSupportHandOnGun.GetRotation() * OffL).GetNormalized(),
		OffR.Inverse().RotateVector(S.ExternalSupportHandOnGun.GetLocation()));
	return SupportGrip;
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
	FTransform HandR = GripSocketLocal.Inverse() * GripCS;
	// The support hand keeps its animated grip on the gun (relative to the gun hand), or goes to its own target.
	// Full-body locomotion: that graph's arms swing free (it has no pistol pose), so the grip is the pistol idle's, fixed.
	const FTransform SupportRel = Character.HasExternalLocomotion() ? ExternalSupportGrip(*Character.GetBodycamSettings())
		: Pose[ArmL.Hand].GetRelativeTransform(Pose[ArmR.Hand]);
	const FTransform SupportOnGun = SupportRel * HandR;
	FTransform HandL = SupportOnGun;
	{
		// LF-9: the support palm goes onto the left grip panel (over the gun hand's fingertips).
		FTransform FrameW;
		float StrongW = 0.f, SupportW = 0.f;
		if (Character.GetLF9Grip(FrameW, StrongW, SupportW))
		{
			const ULFBodycamSettings& S = *Character.GetBodycamSettings();
			const FVector PalmLocal = Pose[ArmL.Hand].InverseTransformPosition(PalmCentre(Pose, true));
			FVector Palm = S.LF9SupportPalmCm;
			Character.GetLF9SupportSocket(Palm);   // the gun's VB_ik_hand_l socket, when it has one
			const FVector Target = FrameW.GetRelativeTransform(ToWorld).TransformPosition(Palm + FVector(S.SupportPalmStandOffCm, 0.f, 0.f));
			HandL.AddToTranslation(Target - HandL.TransformPosition(PalmLocal));
		}
	}
	if (OnGun < 1.f)
	{
		HandL.SetLocation(FMath::Lerp(ToWorld.InverseTransformPosition(SupportWorld), HandL.GetLocation(), OnGun));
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
	// The wearer's own view: looking up, the lens turns up but the shoulders would stay where they are, beside and above
	// it, and the arms ran across the picture. They turn about the lens with the look instead.
	ArmShift = FVector::ZeroVector;
	BodyShift = FVector::ZeroVector;
	FVector Lens = FVector::ZeroVector;
	const UCameraComponent* Camera = Character.IsLocallyControlled() ? Character.GetBodycamCamera() : nullptr;
	if (Camera)
	{
		Lens = ToWorld.InverseTransformPosition(Camera->GetComponentLocation());
		const float Up = FMath::Clamp(float(FRotator::NormalizeAxis(Character.GetAimRotation().Pitch)), 0.f, 89.f) * Character.GetBodycamSettings()->ArmPitchFollow;
		const FVector Wall = ToWorld.InverseTransformVector(Character.GetWallShift() + Character.GetSightLeanShift());
		if (Up > 0.1f || Wall.SizeSquared() > 0.01)
		{
			const FVector Mid = 0.5f * (Pose[ArmR.Upper].GetLocation() + Pose[ArmL.Upper].GetLocation());
			// Turning about the axis to the right by -Up lifts what is ahead and lowers what is behind.
			ArmShift = Lens + FQuat(Across, FMath::DegreesToRadians(-Up)).RotateVector(Mid - Lens) - Mid;
			ArmShift = (Up > 0.1f ? ArmShift : FVector::ZeroVector) + Wall;
			// The body stays behind its lens: pushed in alone, the lens saw the collar's edges from inside as black shards.
			BodyShift = ToWorld.InverseTransformVector(Character.GetWallPush());
			for (FTransform& Bone : Pose) Bone.AddToTranslation(BodyShift);
			const FVector ArmsOwn = ArmShift - BodyShift;
			for (const FArm* Arm : { &ArmL, &ArmR })
			{
				Pose[Arm->Upper].AddToTranslation(ArmsOwn);
				Pose[Arm->Lower].AddToTranslation(ArmsOwn);
				Pose[Arm->Hand].AddToTranslation(ArmsOwn);
				for (const TArray<int32>* Bones : { &Arm->UpperOnly, &Arm->LowerOnly, &Arm->HandChildren })
				{
					for (int32 i : *Bones) Pose[i].AddToTranslation(ArmsOwn);
				}
			}
		}
	}
	const ULFBodycamSettings& S = *Character.GetBodycamSettings();
	// Chest-camera aim and the reload have their own elbow pull (down and in: the forearms rise from the bottom
	// corners of the frame, and the elbows stay off the torso); low ready and sight view keep the general one.
	const float ChestAim = Character.GetElbowTuckAlpha();
	// Pulled back off a wall or car the gun hand is close to the shoulder: an elbow pushed outwards then lays the
	// forearm flat along the bottom of the frame (R0-30), so it hangs straight down instead.
	const float Tucked = FMath::SmoothStep(0.f, 0.5f, FMath::Max(Character.GetWallTuckAlpha(), Character.GetObstructionAlpha()));
	const FVector Down(0.f, 0.f, -FMath::Lerp(S.ElbowPoleDownCm, S.ChestAimElbowPoleDownCm, ChestAim) - 30.f * Tucked);
	// The gun was placed from last frame's shoulders and for the gun arm alone: in a stride a hand could be out of reach, and
	// the support hand slid on the grip. The gun comes back along the line of sight with both hands, as far as either needs.
	if (Character.GetAimAlpha() > 0.f)
	{
		const FVector Back = -ToWorld.InverseTransformVectorNoScale(Character.GetAimRotation().Vector()).GetSafeNormal();
		auto Need = [&Pose, &Back, &S](const FArm& Arm, const FVector& Hand)
		{
			const double Reach = 0.985 * FMath::Clamp(S.ArmLengthScale, 0.8f, 1.3f) * (FVector::Dist(Pose[Arm.Upper].GetLocation(), Pose[Arm.Lower].GetLocation())
				+ FVector::Dist(Pose[Arm.Lower].GetLocation(), Pose[Arm.Hand].GetLocation()));
			const FVector D = Hand - Pose[Arm.Upper].GetLocation();
			const double Over = D.SizeSquared() - Reach * Reach, Along = -(D | Back);
			if (Over <= 0.0 || Along <= 0.0) return 0.0;
			return Along - FMath::Sqrt(FMath::Max(Along * Along - Over, 0.0));
		};
		const double Pull = FMath::Min(FMath::Max(Need(ArmR, HandR.GetLocation()), OnGun >= 1.f ? Need(ArmL, HandL.GetLocation()) : 0.0), 12.0) * Character.GetAimAlpha();
		HandR.AddToTranslation(Back * Pull);
		HandL.AddToTranslation(Back * Pull);
	}
	SolveArm(Pose, ArmR, HandR, Down + Across * FMath::Lerp(S.ElbowPoleOutCm, S.ChestAimElbowPoleOutCm, ChestAim) * (1.f - Tucked), S, Camera ? &Lens : nullptr, &ElbowTurnR);
	// The support elbow has its own outward pull: tucked in, it hangs lower in the chest camera.
	SolveArm(Pose, ArmL, HandL, Down - Across * FMath::Lerp(S.SupportElbowPoleOutCm, S.ChestAimSupportElbowPoleOutCm, ChestAim), S, Camera ? &Lens : nullptr, &ElbowTurnL);
	ApplyFingers(Pose, Character);
}
