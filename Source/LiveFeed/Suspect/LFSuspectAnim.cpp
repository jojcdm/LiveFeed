#include "Suspect/LFSuspectAnim.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimationPoseData.h"
#include "BoneContainer.h"
#include "TwoBoneIK.h"

namespace LFSuspectAnim
{
	/** A pose as local transforms with their component-space ones kept up to date. */
	struct FChain
	{
		TArray<FTransform>& Local;
		const TArray<int32>& Parent;
		TArray<FTransform> CS;

		FChain(TArray<FTransform>& InLocal, const TArray<int32>& InParent) : Local(InLocal), Parent(InParent)
		{
			CS.SetNum(Local.Num());
			Update(0);
		}
		void Update(int32 From)
		{
			for (int32 i = From; i < Local.Num(); ++i)
			{
				CS[i] = Parent[i] == INDEX_NONE ? Local[i] : Local[i] * CS[Parent[i]];
			}
		}
		/** Puts one bone somewhere in component space; everything below it follows. */
		void Set(int32 Bone, const FTransform& X)
		{
			Local[Bone] = Parent[Bone] == INDEX_NONE ? X : X.GetRelativeTransform(CS[Parent[Bone]]);
			Local[Bone].NormalizeRotation();
			Update(Bone);
		}
		void Rotate(int32 Bone, const FQuat& Delta)
		{
			if (Bone == INDEX_NONE) return;
			FTransform X = CS[Bone];
			X.SetRotation((Delta * X.GetRotation()).GetNormalized());
			Set(Bone, X);
		}
	};

	void Limb(FChain& C, int32 Root, int32 Joint, int32 End, const FVector& Pole, const FTransform& Target)
	{
		FTransform A = C.CS[Root], B = C.CS[Joint], E = C.CS[End];
		AnimationCore::SolveTwoBoneIK(A, B, E, Pole, Target.GetLocation(), false, 1.0, 1.0);
		C.Set(Root, A);
		C.Set(Joint, B);
		E.SetRotation(Target.GetRotation());
		C.Set(End, E);
	}
}

void FLFSuspectAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	if (const ULFSuspectAnimInstance* I = Cast<ULFSuspectAnimInstance>(InAnimInstance))
	{
		if (Idle != I->Idle)
		{
			Idle = I->Idle;
			Time = I->StartTime;
		}
		Pose = I->Pose;
		Rate = I->PlayRate;
		const double Len = Idle ? Idle->GetPlayLength() : 0.0;
		if (Len > 0.0)
		{
			Time = FMath::Fmod(Time + double(DeltaSeconds * Rate), Len);
		}
	}
}

bool FLFSuspectAnimProxy::Evaluate(FPoseContext& Output)
{
	if (Idle)
	{
		FAnimationPoseData Data(Output);
		Idle->GetAnimationPose(Data, FAnimExtractContext(Time, false, {}, true));
	}
	else
	{
		Output.ResetToRefPose();
	}
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	const int32 N = Output.Pose.GetNumBones();
	TArray<FTransform> Local, RefLocal;
	TArray<int32> Parent;
	Local.SetNum(N);
	RefLocal.SetNum(N);
	Parent.SetNum(N);
	for (int32 i = 0; i < N; ++i)
	{
		const FCompactPoseBoneIndex B(i);
		Local[i] = Output.Pose[B];
		RefLocal[i] = Bones.GetRefPoseTransform(B);
		const FCompactPoseBoneIndex P = Bones.GetParentBoneIndex(B);
		Parent[i] = P.GetInt();
	}
	const FReferenceSkeleton& RefSkel = Bones.GetReferenceSkeleton();
	Layer(Pose, Local, Parent, RefLocal, [&](const TCHAR* Name) -> int32
	{
		const int32 Mesh = RefSkel.FindBoneIndex(FName(Name));
		return Mesh == INDEX_NONE ? INDEX_NONE : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh)).GetInt();
	});
	for (int32 i = 0; i < N; ++i)
	{
		Output.Pose[FCompactPoseBoneIndex(i)] = Local[i];
	}
	return true;
}

void FLFSuspectAnimProxy::Layer(const FLFSuspectPose& P, TArray<FTransform>& Local, const TArray<int32>& Parent,
	const TArray<FTransform>& RefLocal, TFunctionRef<int32(const TCHAR*)> Index)
{
	using namespace LFSuspectAnim;
	if (Local.Num() == 0)
	{
		return;
	}
	FChain C(Local, Parent);
	const FVector Up = FVector::UpVector, Left = FVector::ForwardVector, Ahead = FVector::RightVector;   // component axes

	// 1. Hips, with the feet kept on the ground where the idle has them (plus the soles).
	const int32 Pelvis = Index(TEXT("pelvis"));
	const int32 Thigh[2] = { Index(TEXT("thigh_l")), Index(TEXT("thigh_r")) };
	const int32 Calf[2] = { Index(TEXT("calf_l")), Index(TEXT("calf_r")) };
	const int32 Foot[2] = { Index(TEXT("foot_l")), Index(TEXT("foot_r")) };
	if (Pelvis != INDEX_NONE && Thigh[0] != INDEX_NONE && Thigh[1] != INDEX_NONE && Calf[0] != INDEX_NONE && Calf[1] != INDEX_NONE && Foot[0] != INDEX_NONE && Foot[1] != INDEX_NONE)
	{
		FTransform Feet[2] = { C.CS[Foot[0]], C.CS[Foot[1]] };
		const FVector Knees[2] = { C.CS[Calf[0]].GetLocation(), C.CS[Calf[1]].GetLocation() };
		FTransform H = C.CS[Pelvis];
		H.AddToTranslation(P.Hips + FVector(0.f, 0.f, P.RootLift));
		// The loaded hip rides up as the weight goes onto that leg.
		H.SetRotation(FQuat(Ahead, FMath::DegreesToRadians(FMath::Clamp(P.Hips.X * -0.7f, -4.f, 4.f))) * H.GetRotation());
		C.Set(Pelvis, H);
		// Kneeling: the hips come down until that knee is on the floor, with the foot behind on its toes and the other foot ahead.
		const float K = FMath::Clamp(P.Kneel, 0.f, 1.f);
		if (K > 0.f)
		{
			FTransform Low = C.CS[Pelvis];
			const float Drop = FMath::Max(float(Low.GetLocation().Z) - FMath::Lerp(51.f, 31.f, P.Sit), 0.f);
			Low.AddToTranslation(FVector((P.KneelSide == 0 ? 7.f : -7.f) * P.Sit, -14.f * P.Sit, -Drop * K));
			C.Set(Pelvis, Low);
		}
		for (int32 s = 0; s < 2; ++s)
		{
			const bool bDown = s == P.KneelSide;
			const float Dn = bDown ? 1.f : FMath::Clamp(P.Sit, 0.f, 1.f);   // sitting back, the other knee comes down too
			const float Slack = s == P.SlackSide ? P.LegSlack * (1.f - K) : 0.f;
			FVector Off = P.Feet[s].Offset * (1.f - 0.6f * K) + FVector(0.f, 0.f, P.RootLift);
			Off += FMath::Lerp(FVector(s == 0 ? 3.f : -3.f, 25.f, 0.f), FVector(0.f, -36.f, -1.f), Dn) * K;
			Off += FVector(0.f, 5.f, 4.5f) * Slack;
			Feet[s].AddToTranslation(Off);
			const float Heel = P.Feet[s].Pitch * (1.f - K) + 1.15f * K * Dn + 0.42f * Slack;
			Feet[s].SetRotation(FQuat(Left, -Heel) * Feet[s].GetRotation());
			if (Heel > 0.f)
			{
				Feet[s].AddToTranslation(FVector(0.f, 0.f, 11.f * FMath::Sin(Heel)));   // it turns about the ball of the foot, not the ankle
			}
			const FVector Pole = FMath::Lerp(Knees[s] + Ahead * 60.f + P.Hips, FVector(Knees[s].X + (s == 0 ? 12.f : -12.f) * P.Sit, FMath::Lerp(90.f, 40.f, Dn), FMath::Lerp(70.f, -10.f, Dn)), K);
			Limb(C, Thigh[s], Calf[s], Foot[s], Pole, Feet[s]);
		}
	}

	// 2. The trunk: breathing, the bend at the waist and the turn, spread along the spine. The pelvis tilt is undone.
	static const TCHAR* Spine[] = { TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03"), TEXT("spine_04"), TEXT("spine_05") };
	const float Untilt = FMath::DegreesToRadians(FMath::Clamp(P.Hips.X * 0.7f, -4.f, 4.f));
	for (int32 i = 0; i < 5; ++i)
	{
		const int32 B = Index(Spine[i]);
		const FQuat Q = FQuat(Up, P.ChestYaw / 5.f) * FQuat(Left, -P.Bend / 5.f) * FQuat(Ahead, (P.SideBend + Untilt * 1.1f) / 5.f);
		C.Rotate(B, Q);
	}
	const float Br = P.Breath * P.BreathDepth;
	C.Rotate(Index(TEXT("spine_04")), FQuat(Left, FMath::DegreesToRadians(0.9f * Br)));
	C.Rotate(Index(TEXT("neck_01")), FQuat(Left, FMath::DegreesToRadians(-0.8f * Br)));
	C.Rotate(Index(TEXT("clavicle_l")), FQuat(Ahead, FMath::DegreesToRadians(-1.3f * Br)));
	C.Rotate(Index(TEXT("clavicle_r")), FQuat(Ahead, FMath::DegreesToRadians(1.3f * Br)));

	// 3. The look: neck first, then the head. Yaw about the vertical, pitch about the turned side axis.
	{
		static const TPair<const TCHAR*, float> Neck[] = { { TEXT("neck_01"), 0.2f }, { TEXT("neck_02"), 0.25f }, { TEXT("head"), 0.55f } };
		float Turned = P.ChestYaw;
		for (const TPair<const TCHAR*, float>& K : Neck)
		{
			Turned += P.LookYaw * K.Value;
			const FVector Side = FQuat(Up, Turned).RotateVector(Left);
			C.Rotate(Index(K.Key), FQuat(Side, P.LookPitch * K.Value) * FQuat(Up, P.LookYaw * K.Value));
		}
	}

	// 4. Arms.
	for (int32 s = 0; s < 2; ++s)
	{
		FLFSuspectArm A = s == 0 ? P.ArmL : P.ArmR;
		if (A.Weight < 0.002f && A.Hang < 0.002f)
		{
			continue;
		}
		const TCHAR* Sfx = s == 0 ? TEXT("_l") : TEXT("_r");
		auto Bone = [&](const TCHAR* N) { return Index(*(FString(N) + Sfx)); };
		const int32 Clav = Bone(TEXT("clavicle")), Upper = Bone(TEXT("upperarm")), Fore = Bone(TEXT("lowerarm")), Hand = Bone(TEXT("hand"));
		const int32 Index1 = Bone(TEXT("index_01")), Pinky1 = Bone(TEXT("pinky_01")), Middle1 = Bone(TEXT("middle_01"));
		if (Upper == INDEX_NONE || Fore == INDEX_NONE || Hand == INDEX_NONE)
		{
			continue;
		}
		const float Side = s == 0 ? 1.f : -1.f;   // its left is +X
		if (A.Hang > 0.f)
		{
			const FVector At = C.CS[Upper].GetLocation();
			const double Len = FVector::Dist(At, C.CS[Fore].GetLocation()) + FVector::Dist(C.CS[Fore].GetLocation(), C.CS[Hand].GetLocation());
			const float K = A.Hang;
			A.Hand = FMath::Lerp(A.Hand, At + FVector(Side * 3.f, 4.f, -Len * 0.975), K);
			A.Fingers = FMath::Lerp(A.Fingers, FVector(0.f, 0.12f, -1.f), K);
			A.Palm = FMath::Lerp(A.Palm, FVector(-Side, -0.35f, 0.f), K);
			A.Elbow = FMath::Lerp(A.Elbow, At + FVector(Side * 20.f, -40.f, -30.f), K);
			A.Open *= 1.f - 0.5f * K;
			A.Weight = FMath::Max(A.Weight, K);
		}
		const float W = A.Weight;
		const FTransform Rest = C.CS[Hand];
		const FVector RestElbow = C.CS[Fore].GetLocation();
		// Fingers straighten towards the reference hand.
		if (A.Open > 0.f)
		{
			for (const TCHAR* F : { TEXT("thumb"), TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") })
			{
				for (int32 k = 1; k <= 3; ++k)
				{
					const int32 B = Index(*FString::Printf(TEXT("%s_0%d%s"), F, k, Sfx));
					if (B != INDEX_NONE)
					{
						// Not all equally straight: the little finger side stays a bit curled.
						const float K = A.Open * (F[0] == 'p' ? 0.7f : (F[0] == 'r' ? 0.82f : 0.92f));
						Local[B].SetRotation(FQuat::Slerp(Local[B].GetRotation(), RefLocal[B].GetRotation(), K * W));
					}
				}
			}
			C.Update(0);
		}
		// The shoulder comes up with a raised hand.
		const float Rise = FMath::Clamp((A.Hand.Z - C.CS[Upper].GetLocation().Z + 15.f) / 45.f, 0.f, 1.f) * W;
		C.Rotate(Clav, FQuat(Ahead, -Side * FMath::DegreesToRadians(11.f * Rise)));

		// The hand travels on an arc in front of the body, not in a straight line through the hip.
		const float Arc = FMath::Sin(W * PI);
		FVector To = FMath::Lerp(Rest.GetLocation(), A.Hand, W) + Ahead * (10.f * Arc) + Left * (Side * 5.f * Arc);
		FQuat Rot = C.CS[Hand].GetRotation();
		if (Index1 != INDEX_NONE && Pinky1 != INDEX_NONE && Middle1 != INDEX_NONE)
		{
			const FVector F0 = (C.CS[Middle1].GetLocation() - C.CS[Hand].GetLocation()).GetSafeNormal();
			const FVector Across = (C.CS[Index1].GetLocation() - C.CS[Pinky1].GetLocation()).GetSafeNormal();
			const FVector N0 = (s == 0 ? FVector::CrossProduct(Across, F0) : FVector::CrossProduct(F0, Across)).GetSafeNormal();
			const FQuat Q0 = FRotationMatrix::MakeFromXZ(F0, N0).ToQuat();
			const FQuat Q1 = FRotationMatrix::MakeFromXZ(A.Fingers, A.Palm).ToQuat();
			Rot = FQuat::Slerp(Rest.GetRotation(), (Q1 * Q0.Inverse() * C.CS[Hand].GetRotation()).GetNormalized(), FMath::SmoothStep(0.f, 1.f, W));
		}
		const FVector Pole = FMath::Lerp(RestElbow, A.Elbow, W);
		const FQuat ForeBefore = C.CS[Hand].GetRotation().Inverse() * C.CS[Fore].GetRotation();
		Limb(C, Upper, Fore, Hand, Pole, FTransform(Rot, To));

		// Share the wrist's twist along the forearm's twist bones, so the skin and the sleeve do not wring at the wrist.
		const FVector Axis = (C.CS[Hand].GetLocation() - C.CS[Fore].GetLocation()).GetSafeNormal();
		const double Len = FVector::Dist(C.CS[Hand].GetLocation(), C.CS[Fore].GetLocation());
		const FQuat Moved = C.CS[Hand].GetRotation() * ForeBefore * C.CS[Fore].GetRotation().Inverse();
		FQuat Swing, Twist;
		Moved.ToSwingTwist(Axis, Swing, Twist);
		double Angle = Twist.GetTwistAngle(Axis);
		Angle = FMath::Clamp(FMath::UnwindRadians(Angle), -2.3, 2.3);
		for (const TCHAR* T : { TEXT("lowerarm_twist_01"), TEXT("lowerarm_twist_02") })
		{
			const int32 B = Bone(T);
			if (B != INDEX_NONE && Len > 1.0)
			{
				const double Along = FMath::Clamp(((C.CS[B].GetLocation() - C.CS[Fore].GetLocation()) | Axis) / Len, 0.0, 1.0);
				C.Rotate(B, FQuat(Axis, Angle * Along));
			}
		}
	}
}
