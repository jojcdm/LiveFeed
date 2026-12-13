#include "Suspect/LFSuspectWounds.h"

#include "Bodycam/LFMetaHumanPoseComponent.h"
#include "Components/DecalComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Suspect/LFBlood.h"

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

bool FLFSuspectWounds::ToReference(const USkeletalMeshComponent& Body, const ULFMetaHumanPoseComponent& G, FName Bone, const FVector& Point, FVector& OutPoint, FQuat& OutTurn)
{
	const USkeletalMesh* Mesh = G.GetSkeletalMeshAsset();
	if (!Mesh)
	{
		return false;
	}
	const FReferenceSkeleton& R = Mesh->GetRefSkeleton();
	int32 b = INDEX_NONE;
	for (FName N = Bone; N != NAME_None && b == INDEX_NONE; N = Body.GetParentBone(N))
	{
		b = R.FindBoneIndex(N);
	}
	const TArray<FTransform>& Pose = G.GetComponentSpaceTransforms();
	if (!Pose.IsValidIndex(b))
	{
		return false;
	}
	FTransform Ref = FTransform::Identity;
	for (int32 i = b; i != INDEX_NONE; i = R.GetParentIndex(i))
	{
		Ref = Ref * R.GetRefBonePose()[i];
	}
	const FTransform Now = Pose[b] * G.GetComponentTransform();
	OutPoint = Ref.TransformPosition(Now.InverseTransformPosition(Point));
	OutTurn = Ref.GetRotation() * Now.GetRotation().Inverse();
	return true;
}

void FLFSuspectWounds::Add(const USkeletalMeshComponent& Body, const FLFWoundHit& Hit)
{
	const FVector Dir = Hit.Dir.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	const bool bTrunk = Hit.Place == ELFWoundPlace::Chest || Hit.Place == ELFWoundPlace::Gut;
	const bool bHead = Hit.Place == ELFWoundPlace::Head;
	ULFBloodSubsystem* Blood = Body.GetWorld() ? Body.GetWorld()->GetSubsystem<ULFBloodSubsystem>() : nullptr;
	if (Blood)
	{
		Blood->Burst(Hit.Point, Hit.Exit, Hit.bExit, Dir, bHead ? 1.25f : bTrunk ? 1.f : 0.75f, Body.GetOwner());
	}
	auto One = [&](FName Bone, const FVector& At, const FVector& Out, bool bExit)
	{
		FWound W;
		W.Bone = Bone;
		const FTransform B = Body.GetBoneTransform(Bone);
		W.Local = B.InverseTransformPosition(At);
		W.LocalOut = B.InverseTransformVectorNoScale(Out);
		W.bExit = bExit;
		W.bArtery = Hit.bArtery && bExit == Hit.bExit;   // it comes out of the bigger hole
		W.bSkin = bHead || Bone.ToString().StartsWith(TEXT("hand"));
		W.Hole = bExit ? Rng.FRandRange(0.85f, 1.35f) : Rng.FRandRange(0.42f, 0.52f);
		W.Most = (bTrunk ? 5.5f : 4.f) * (bExit ? 1.55f : 1.f) * (W.bArtery ? 1.45f : 1.f) * Rng.FRandRange(0.85f, 1.2f);
		W.RunMost = (bTrunk ? 19.f : 26.f) * (bExit ? 1.5f : 1.f) * (W.bArtery ? 1.5f : 1.f) * Rng.FRandRange(0.8f, 1.3f);
		W.Flow = (bTrunk ? 1.f : bHead ? 1.5f : 0.6f) * (bExit ? 1.5f : 0.7f) * (W.bArtery ? 2.2f : 1.f);
		W.NextDrip = Rng.FRandRange(0.5f, 1.3f) / W.Flow;
		for (const TWeakObjectPtr<ULFMetaHumanPoseComponent>& Weak : Garments)
		{
			FVector P(0.f, 0.f, -1000.f);
			FQuat Q = FQuat::Identity;
			if (const ULFMetaHumanPoseComponent* G = Weak.Get())
			{
				ToReference(Body, *G, Bone, At, P, Q);
			}
			const FVector O = Q.RotateVector(Out);
			W.P.Add(P);
			W.O.Add(O);
			W.R.Add(FVector::VectorPlaneProject(Q.RotateVector(-FVector::UpVector), O).GetSafeNormal(UE_SMALL_NUMBER, -FVector::UpVector));
			W.F.Add(-FVector::UpVector);
		}
		if (W.bSkin && Blood)
		{
			const float Size = bHead ? 7.f : 4.f;
			if (UDecalComponent* D = Blood->SkinWound(const_cast<USkeletalMeshComponent*>(&Body), Bone, At, Out, Size * (bExit ? 1.3f : 1.f)))
			{
				Skin.Add(D);
			}
		}
		Push(W);
		return W.P;
	};
	JoltAt = One(Hit.Bone, Hit.Point, -Dir, false);
	if (Hit.bExit)
	{
		One(Hit.ExitBone, Hit.Exit, Dir, true);
	}
	JoltAge = 0.f;
	JoltCm = 2.2f;
}

void FLFSuspectWounds::Push(FWound& W)
{
	int32 Slot = Wounds.Num();
	if (Slot < Slots)
	{
		Wounds.Add(W);
	}
	else
	{
		Slot = Oldest;
		Oldest = (Oldest + 1) % Slots;
		Wounds[Slot] = W;
	}
	Place(W, Slot);
}

void FLFSuspectWounds::Place(const FWound& W, int32 Slot)
{
	static TArray<FName> Names[4];
	if (Names[0].Num() == 0)
	{
		const TCHAR* Letter[4] = { TEXT("W"), TEXT("O"), TEXT("R"), TEXT("F") };
		for (int32 k = 0; k < 4; ++k)
		{
			for (int32 i = 0; i < Slots; ++i)
			{
				Names[k].Add(FName(*FString::Printf(TEXT("%s%d"), Letter[k], i)));
			}
		}
	}
	// Standing it runs one way; once he lies on the floor that run stops and a new one follows the new "down".
	const float Upright = W.FellAge >= 0.f ? W.FellAge : W.Age;
	const float Since = W.FellAge >= 0.f ? W.Age - W.FellAge : 0.f;
	for (int32 i = 0; i < Cloth.Num(); ++i)
	{
		if (UMaterialInstanceDynamic* M = Cloth[i].Get())
		{
			M->SetVectorParameterValue(Names[0][Slot], FLinearColor(W.P[i].X, W.P[i].Y, W.P[i].Z, W.bSkin ? 0.f : Spread(W.Age, W.Most)));
			M->SetVectorParameterValue(Names[1][Slot], FLinearColor(W.O[i].X, W.O[i].Y, W.O[i].Z, W.Hole));
			M->SetVectorParameterValue(Names[2][Slot], FLinearColor(W.R[i].X, W.R[i].Y, W.R[i].Z, Run(Upright, W.RunMost)));
			M->SetVectorParameterValue(Names[3][Slot], FLinearColor(W.F[i].X, W.F[i].Y, W.F[i].Z, Run(Since, W.RunMost * 0.8f)));
		}
	}
}

void FLFSuspectWounds::Bleed(const USkeletalMeshComponent& Body, FWound& W, float Dt, float FallenFor, bool bHeart)
{
	ULFBloodSubsystem* Blood = Body.GetWorld() ? Body.GetWorld()->GetSubsystem<ULFBloodSubsystem>() : nullptr;
	if (!Blood)
	{
		return;
	}
	const FTransform B = Body.GetBoneTransform(W.Bone);
	const FVector At = B.TransformPosition(W.Local), Out = B.TransformVectorNoScale(W.LocalOut);
	// A cut artery: a beat of the heart each time, weaker as he empties; it stops with the heart.
	if (W.bArtery && bHeart && W.Age < 45.f)
	{
		W.NextBeat -= Dt;
		if (W.NextBeat <= 0.f)
		{
			W.NextBeat = Rng.FRandRange(0.50f, 0.62f);
			Blood->Spurt(At + Out * 3.f, Out, FMath::Exp(-W.Age / 16.f));
		}
	}
	const float Left = FMath::Exp(-W.Age / 70.f);
	if (FallenFor <= 0.f)
	{
		W.NextDrip -= Dt;
		if (W.NextDrip <= 0.f)
		{
			W.NextDrip = Rng.FRandRange(0.35f, 1.1f) / FMath::Max(W.Flow * Left, 0.15f);
			Blood->Drip(At + Out * 3.f - FVector(0.f, 0.f, 4.f), FVector::ZeroVector, Rng.FRandRange(0.16f, 0.30f));
		}
		return;
	}
	if (FallenFor < 0.45f)
	{
		return;
	}
	// On the floor: a wound that slides paints it, one that lies still feeds a pool.
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(LFSuspectPool), false, Body.GetOwner());
	const bool bLow = Body.GetWorld()->LineTraceSingleByObjectType(H, At + FVector(0.f, 0.f, 8.f), At - FVector(0.f, 0.f, 34.f), FCollisionObjectQueryParams(FCollisionObjectQueryParams::InitType::AllStaticObjects), Q);
	if (!bLow)
	{
		W.bSmearing = false;
		return;
	}
	if (H.Distance < 22.f)
	{
		if (!W.bSmearing)
		{
			W.bSmearing = true;
			W.SmearAt = At;
		}
		else if (FVector::Dist2D(At, W.SmearAt) > 7.f)
		{
			Blood->Smear(W.SmearAt, At, (W.bExit ? 5.5f : 3.5f) * Rng.FRandRange(0.8f, 1.3f), Body.GetOwner());
			W.SmearAt = At;
		}
	}
	const bool bStill = Body.GetPhysicsLinearVelocity(W.Bone).Size() < 14.f;
	if (bStill && W.Flow * Left > 0.2f && (W.Pool < 0 || FVector::Dist2D(At, W.PoolAt) > 18.f))
	{
		const float Most = FMath::Clamp(17.f * FMath::Sqrt(W.Flow * Left) * 1.25f, 9.f, 36.f);
		// Two wounds side by side feed the same pool.
		for (FWound& X : Wounds)
		{
			if (&X != &W && X.Pool >= 0 && FVector::Dist2D(X.PoolAt, At) < 20.f)
			{
				W.Pool = X.Pool;
				W.PoolAt = X.PoolAt;
				Blood->FeedPool(W.Pool, FMath::Min(Most * 1.5f, 42.f));
				return;
			}
		}
		W.Pool = Blood->StartPool(At, Most, Rng.FRandRange(18.f, 30.f), Body.GetOwner());
		W.PoolAt = At;
		Pools += W.Pool >= 0 ? 1 : 0;
		if (W.Pool < 0)
		{
			W.Pool = INT32_MAX;   // no room or no floor: don't ask again every frame
		}
	}
}

void FLFSuspectWounds::Tick(const USkeletalMeshComponent& Body, float Dt, float FallenFor, bool bHeart)
{
	if (Wounds.Num() == 0)
	{
		return;
	}
	if (JoltAge < 1.f)
	{
		JoltAge += Dt;
		const float Cm = JoltAge >= 1.f ? 0.f : JoltCm * FMath::Exp(-JoltAge * 9.f) * FMath::Cos(JoltAge * 38.f);
		for (int32 i = 0; i < Cloth.Num(); ++i)
		{
			if (UMaterialInstanceDynamic* M = Cloth[i].Get(); M && JoltAt.IsValidIndex(i))
			{
				M->SetVectorParameterValue(TEXT("Jolt"), FLinearColor(JoltAt[i].X, JoltAt[i].Y, JoltAt[i].Z, Cm));
			}
		}
	}
	for (FWound& W : Wounds)
	{
		W.Age += Dt;
		if (FallenFor > 1.1f && W.FellAge < 0.f)
		{
			W.FellAge = W.Age;
			const FTransform B = Body.GetBoneTransform(W.Bone);
			for (int32 i = 0; i < Garments.Num(); ++i)
			{
				FVector P;
				FQuat Q;
				if (const ULFMetaHumanPoseComponent* G = Garments[i].Get(); G && ToReference(Body, *G, W.Bone, B.TransformPosition(W.Local), P, Q))
				{
					W.F[i] = FVector::VectorPlaneProject(Q.RotateVector(-FVector::UpVector), W.O[i]).GetSafeNormal(UE_SMALL_NUMBER, W.R[i]);
				}
			}
		}
		Bleed(Body, W, Dt, FallenFor, bHeart);
	}
	Wait -= Dt;
	if (Wait <= 0.f)
	{
		Wait = 0.1f;
		for (int32 i = 0; i < Wounds.Num(); ++i)
		{
			if (Wounds[i].Age < 180.f)
			{
				Place(Wounds[i], i);
			}
		}
		for (const TWeakObjectPtr<UMaterialInstanceDynamic>& M : Cloth)
		{
			if (M.IsValid())
			{
				M->SetScalarParameterValue(TEXT("Dry"), FMath::Clamp((Wounds[0].Age - 20.f) / 260.f, 0.f, 1.f));
			}
		}
	}
}

void FLFSuspectWounds::Clear()
{
	for (int32 i = 0; i < Wounds.Num(); ++i)
	{
		for (const TWeakObjectPtr<UMaterialInstanceDynamic>& M : Cloth)
		{
			if (M.IsValid())
			{
				M->SetVectorParameterValue(FName(*FString::Printf(TEXT("W%d"), i)), FLinearColor(0.f, 0.f, 0.f, 0.f));
			}
		}
	}
	for (const TWeakObjectPtr<UDecalComponent>& D : Skin)
	{
		if (D.IsValid())
		{
			D->DestroyComponent();
		}
	}
	Skin.Reset();
	Wounds.Reset();
	Oldest = 0;
	Pools = 0;
}
