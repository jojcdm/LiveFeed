#include "Suspect/LFSuspectFall.h"

#include "Components/SkeletalMeshComponent.h"
#include "HAL/IConsoleManager.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/ConstraintInstance.h"

static TAutoConsoleVariable<float> CVarFallBrake(TEXT("lf.SuspectFallBrake"), 9.f, TEXT("Joint brake of a falling suspect at full muscle tone, 1/s."));
static TAutoConsoleVariable<float> CVarFallLimp(TEXT("lf.SuspectFallLimp"), 0.35f, TEXT("Share of the joint brake left once he is limp."));
static TAutoConsoleVariable<int32> CVarFallHard(TEXT("lf.SuspectFallHard"), 1, TEXT("1 = hard joint limits, 0 = the physics asset's soft ones."));
static TAutoConsoleVariable<float> CVarFallSink(TEXT("lf.SuspectFallSink"), 45.f, TEXT("How fast the hips start to drop, cm/s."));

namespace LFSuspectFall
{
	bool Is(const FString& S, const TCHAR* Start) { return S.StartsWith(Start); }

	/** How strongly each joint is braked, next to the others. */
	float Brake(const FString& Child)
	{
		if (Is(Child, TEXT("thigh")))    return 1.00f;
		if (Is(Child, TEXT("calf")))     return 0.55f;
		if (Is(Child, TEXT("foot")))     return 0.25f;
		if (Is(Child, TEXT("spine")))    return 1.30f;
		if (Is(Child, TEXT("neck")) || Child == TEXT("head")) return 0.22f;
		if (Is(Child, TEXT("upperarm"))) return 0.22f;
		if (Is(Child, TEXT("lowerarm"))) return 0.10f;
		return 0.06f;
	}
}

float FLFSuspectFall::MassShare(const FString& S)
{
	using namespace LFSuspectFall;
	if (S == TEXT("pelvis")) return 0.142f;
	if (Is(S, TEXT("spine"))) return 0.355f;   // shared by the spine bodies
	if (S == TEXT("head")) return 0.062f;
	if (Is(S, TEXT("neck"))) return 0.019f;
	if (Is(S, TEXT("clavicle"))) return 0.012f;
	if (Is(S, TEXT("upperarm"))) return 0.028f;
	if (Is(S, TEXT("lowerarm"))) return 0.016f;
	if (Is(S, TEXT("hand"))) return 0.006f;
	if (Is(S, TEXT("thigh"))) return 0.100f;
	if (Is(S, TEXT("calf"))) return 0.0465f;
	if (Is(S, TEXT("foot"))) return 0.0145f;
	return 0.f;
}

void FLFSuspectFall::Begin(USkeletalMeshComponent& Body, const FVector& Dir, int32 Seed)
{
	using namespace LFSuspectFall;
	*this = FLFSuspectFall();
	FRandomStream Rng(Seed);
	WeakLeg = Rng.FRand() < 0.5f ? -1.f : 1.f;

	static TWeakObjectPtr<UPhysicalMaterial> Cloth;
	if (!Cloth.IsValid())
	{
		UPhysicalMaterial* M = NewObject<UPhysicalMaterial>(GetTransientPackage(), TEXT("LF_FallenBody"));
		M->AddToRoot();
		M->Friction = 0.95f;
		M->StaticFriction = 1.1f;
		M->Restitution = 0.f;
		M->bOverrideRestitutionCombineMode = true;
		M->RestitutionCombineMode = EFrictionCombineMode::Min;
		Cloth = M;
	}

	FloorZ = float(Body.GetComponentLocation().Z);
	int32 SpineBodies = 0;
	auto NameOf = [](const FBodyInstance* BI) { return BI && BI->BodySetup.IsValid() ? BI->BodySetup->BoneName.ToString() : FString(); };
	for (const FBodyInstance* BI : Body.Bodies)
	{
		SpineBodies += NameOf(BI).StartsWith(TEXT("spine")) ? 1 : 0;
	}
	const FVector Flat = FVector(Dir.X, Dir.Y, 0.f).GetSafeNormal(UE_SMALL_NUMBER, -Body.GetRightVector());
	const FVector Across = FVector::CrossProduct(FVector::UpVector, Flat) * WeakLeg;
	for (FBodyInstance* BI : Body.Bodies)
	{
		if (!BI || !BI->IsValidBodyInstance())
		{
			continue;
		}
		const FString Name = NameOf(BI);
		float Share = MassShare(Name);
		if (Name.StartsWith(TEXT("spine")) && SpineBodies > 0)
		{
			Share /= SpineBodies;
		}
		if (Share > 0.f)
		{
			BI->SetMassOverride(Share * BodyMassKg);
			BI->UpdateMassProperties();
		}
		BI->LinearDamping = 0.05f;
		BI->AngularDamping = Name.StartsWith(TEXT("hand")) || Name.StartsWith(TEXT("foot")) ? 3.f : 1.4f;
		BI->UpdateDampingProperties();
		BI->SetPhysMaterialOverride(Cloth.Get());
		BI->SetMaxDepenetrationVelocity(60.f);   // parts that start out overlapping ease apart instead of popping
		BI->SetPositionSolverIterationCount(16);
		BI->SetVelocitySolverIterationCount(2);

		// He goes down, not over: the hips drop and sit back to the weak leg's side, the trunk follows the bullet a little.
		const float Z = float(BI->GetUnrealWorldTransform().GetLocation().Z - Body.GetComponentLocation().Z);
		const float H = FMath::Clamp(Z / 170.f, 0.f, 1.f);
		FVector V = Flat * (22.f * H) + Across * (48.f * H);
		if (Name == TEXT("pelvis") || Name.StartsWith(TEXT("spine")))
		{
			V.Z -= CVarFallSink.GetValueOnGameThread();
		}
		BI->AddVelocityChangeImpulseAtLocation(V, BI->GetUnrealWorldTransform().GetLocation());
	}
	for (FConstraintInstance* C : Body.Constraints)
	{
		if (!C)
		{
			continue;
		}
		// Hard, dead limits: no spring and no bounce at the end of a joint's travel.
		if (CVarFallHard.GetValueOnGameThread() > 0)
		{
			C->SetSoftSwingLimitParams(false, 0.f, 0.f, 0.f, 1.f);
			C->SetSoftTwistLimitParams(false, 0.f, 0.f, 0.f, 1.f);
		}
		C->SetOrientationDriveTwistAndSwing(false, false);
		C->SetOrientationDriveSLERP(false);
		C->SetAngularDriveMode(EAngularDriveMode::SLERP);
		C->SetAngularDriveAccelerationMode(true);   // the same brake whatever the part weighs (and stable on a light hand)
		C->SetAngularVelocityDriveSLERP(true);
		C->SetAngularVelocityTarget(FVector::ZeroVector);
	}
	SetBrake(Body, 1.f);
}

void FLFSuspectFall::SetBrake(USkeletalMeshComponent& Body, float Tone)
{
	using namespace LFSuspectFall;
	LastTone = Tone;
	for (FConstraintInstance* C : Body.Constraints)
	{
		if (!C)
		{
			continue;
		}
		const FString Child = C->ConstraintBone1.ToString();
		float K = Brake(Child);
		// One leg goes before the other, so he does not drop into an even squat.
		if ((WeakLeg > 0.f && Child.EndsWith(TEXT("_l"))) || (WeakLeg < 0.f && Child.EndsWith(TEXT("_r"))))
		{
			K *= Is(Child, TEXT("thigh")) || Is(Child, TEXT("calf")) ? 0.35f : 1.f;
		}
		// Tone 1 -> 0 in the first second; what is left (0.25) is the friction of joints, flesh and clothes.
		C->SetAngularDriveParams(0.f, CVarFallBrake.GetValueOnGameThread() * K * FMath::Lerp(CVarFallLimp.GetValueOnGameThread(), 1.f, Tone), 0.f);
	}
}

void FLFSuspectFall::Tick(USkeletalMeshComponent& Body, float Dt)
{
	using namespace LFSuspectFall;
	Age += Dt;
	const float Tone = FMath::Clamp(1.f - Age / 0.9f, 0.f, 1.f);
	if (FMath::Abs(Tone - LastTone) > 0.08f || (Tone == 0.f && LastTone > 0.f))
	{
		SetBrake(Body, Tone);
	}
	float Fastest = 0.f;
	const FBodyInstance* Head = nullptr;
	for (FBodyInstance* BI : Body.Bodies)
	{
		if (BI && BI->IsValidBodyInstance())
		{
			Fastest = FMath::Max(Fastest, float(BI->GetUnrealWorldVelocity().Size()));
			// Nothing in a dead man lifts him: whatever a contact or a joint throws back up into the trunk and the head dies at once.
			const FString Name = BI->BodySetup.IsValid() ? BI->BodySetup->BoneName.ToString() : FString();
			FVector V = BI->GetUnrealWorldVelocity();
			if (Age > 0.3f && V.Z > 4.f && (Name == TEXT("head") || Is(Name, TEXT("neck")) || Is(Name, TEXT("spine"))))
			{
				V.Z = 4.f + (V.Z - 4.f) * 0.25f;
				BI->SetLinearVelocity(V, false);
			}
			if (Name == TEXT("head"))
			{
				Head = BI;
			}
		}
	}
	if (Head)
	{
		HeadZ = float(Head->GetUnrealWorldTransform().GetLocation().Z) - FloorZ;
		HeadLow = FMath::Min(HeadLow, HeadZ);
		HeadRise = FMath::Max(HeadRise, HeadZ - HeadLow);
	}
	// Once he has come to rest he stays put: no creeping or trembling on the floor.
	Quiet = Fastest < 6.f ? Quiet + Dt : 0.f;
	if (!bSettled && Age > 1.5f && (Quiet > 0.4f || Age > 7.f))
	{
		bSettled = true;
		Body.PutAllRigidBodiesToSleep();
	}
}

void FLFSuspectFall::End(USkeletalMeshComponent& Body)
{
	for (FConstraintInstance* C : Body.Constraints)
	{
		if (C)
		{
			C->SetAngularVelocityDriveSLERP(false);
			C->SetAngularDriveParams(0.f, 0.f, 0.f);
		}
	}
	bSettled = false;
}
