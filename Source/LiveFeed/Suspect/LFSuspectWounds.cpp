#include "Suspect/LFSuspectWounds.h"

#include "Bodycam/LFMetaHumanPoseComponent.h"
#include "Components/DecalComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

void FLFSuspectWounds::Start(const TArray<TObjectPtr<ULFMetaHumanPoseComponent>>& InGarments)
{
	Garments.Reset();
	Cloth.Reset();
	for (ULFMetaHumanPoseComponent* G : InGarments)
	{
		G->bReceivesDecals = false;   // the pool lies on the floor, not on him
		Garments.Add(G);
		Cloth.Add(G->CreateDynamicMaterialInstance(0));
	}
}

void FLFSuspectWounds::Add(const USkeletalMeshComponent& Body, FName Bone, const FVector& Point, const FVector& Dir, bool bThrough, float SpreadCm)
{
	if (Garments.Num() == 0)
	{
		return;
	}
	FWound W;
	W.Bone = Bone;
	W.Most = SpreadCm;
	for (const TWeakObjectPtr<ULFMetaHumanPoseComponent>& Weak : Garments)
	{
		FVector P(0.f, 0.f, -1000.f), A = FVector::RightVector;
		const ULFMetaHumanPoseComponent* G = Weak.Get();
		const USkeletalMesh* Mesh = G ? G->GetSkeletalMeshAsset() : nullptr;
		if (Mesh)
		{
			const FReferenceSkeleton& R = Mesh->GetRefSkeleton();
			int32 b = INDEX_NONE;
			for (FName N = Bone; N != NAME_None && b == INDEX_NONE; N = Body.GetParentBone(N))
			{
				b = R.FindBoneIndex(N);
			}
			const TArray<FTransform>& Pose = G->GetComponentSpaceTransforms();
			if (Pose.IsValidIndex(b))
			{
				FTransform Ref = FTransform::Identity;
				for (int32 i = b; i != INDEX_NONE; i = R.GetParentIndex(i))
				{
					Ref = Ref * R.GetRefBonePose()[i];
				}
				const FTransform Now = Pose[b] * G->GetComponentTransform();
				P = Ref.TransformPosition(Now.InverseTransformPosition(Point));
				A = Ref.TransformVectorNoScale(Now.InverseTransformVectorNoScale(Dir)).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
			}
		}
		W.Point.Add(P);
		W.Axis.Add(A);
	}
	auto Push = [this](const FWound& X)
	{
		int32 Slot = Wounds.Num();
		if (Slot < Slots)
		{
			Wounds.Add(X);
		}
		else
		{
			Slot = Oldest;
			Oldest = (Oldest + 1) % Slots;
			Wounds[Slot] = X;
		}
		Place(X, Slot, Spread(0.f, X.Most));
	};
	Push(W);
	if (bThrough)
	{
		// Out of the back: a hand's breadth and a half further on, and it bleeds more.
		for (int32 i = 0; i < W.Point.Num(); ++i)
		{
			W.Point[i] += W.Axis[i] * 22.f;
		}
		W.Most *= 1.25f;
		Push(W);
	}
}

void FLFSuspectWounds::Place(const FWound& W, int32 Slot, float Radius)
{
	for (int32 i = 0; i < Cloth.Num(); ++i)
	{
		if (UMaterialInstanceDynamic* M = Cloth[i].Get())
		{
			const FVector P = W.Point[i], A = W.Axis[i];
			M->SetVectorParameterValue(FName(*FString::Printf(TEXT("W%d"), Slot)), FLinearColor(P.X, P.Y, P.Z, Radius));
			M->SetVectorParameterValue(FName(*FString::Printf(TEXT("D%d"), Slot)), FLinearColor(A.X, A.Y, A.Z, 0.f));
		}
	}
}

void FLFSuspectWounds::Tick(const USkeletalMeshComponent& Body, float Dt, float FallenFor)
{
	if (Wounds.Num() == 0)
	{
		return;
	}
	for (FWound& W : Wounds)
	{
		W.Age += Dt;
	}
	Wait -= Dt;
	if (Wait <= 0.f)
	{
		Wait = 0.1f;
		for (int32 i = 0; i < Wounds.Num(); ++i)
		{
			if (Wounds[i].Age < 25.f)
			{
				Place(Wounds[i], i, Spread(Wounds[i].Age, Wounds[i].Most));
			}
		}
	}
	// The pool starts a few seconds after he is down, at the last wound, and creeps out to a hand or two across.
	if (FallenFor > 2.6f && !Pool.IsValid() && PoolAge == 0.f)
	{
		UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LiveFeed/Suspect/M_SuspectPool"));
		const FVector At = Body.GetBoneLocation(Wounds.Last().Bone);
		FHitResult Floor;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(LFSuspectPool), false, Body.GetOwner());
		if (M && Body.GetWorld()->LineTraceSingleByChannel(Floor, At + FVector(0.f, 0.f, 30.f), At - FVector(0.f, 0.f, 120.f), ECC_Visibility, Q))
		{
			const FRotator Rot = FRotationMatrix::MakeFromXZ(-Floor.ImpactNormal, Body.GetForwardVector()).Rotator();
			Pool = UGameplayStatics::SpawnDecalAtLocation(Body.GetWorld(), M, FVector(5.f, 4.f, 4.f), Floor.ImpactPoint, Rot, 0.f);
		}
		PoolAge = 0.001f;
	}
	if (UDecalComponent* D = Pool.Get())
	{
		PoolAge += Dt;
		if (PoolAge < 40.f)
		{
			const float R = 5.f + 27.f * (1.f - FMath::Exp(-PoolAge / 8.f));
			D->DecalSize = FVector(5.f, R, R * 0.82f);
			D->MarkRenderStateDirty();
		}
	}
}

void FLFSuspectWounds::Clear()
{
	for (int32 i = 0; i < Wounds.Num(); ++i)
	{
		Place(Wounds[i], i, 0.f);
	}
	Wounds.Reset();
	Oldest = 0;
	PoolAge = 0.f;
	if (UDecalComponent* D = Pool.Get())
	{
		D->DestroyComponent();
	}
	Pool = nullptr;
}
