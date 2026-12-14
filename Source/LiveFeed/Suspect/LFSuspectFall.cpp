#include "Suspect/LFSuspectFall.h"

#include "Components/SkeletalMeshComponent.h"
#include "HAL/IConsoleManager.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/ConstraintInstance.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/PhysicsConstraintTemplate.h"

static TAutoConsoleVariable<float> CVarFallBrake(TEXT("lf.SuspectFallBrake"), 8.f, TEXT("Joint brake of a falling suspect at full muscle tone, 1/s."));
static TAutoConsoleVariable<float> CVarFallLimp(TEXT("lf.SuspectFallLimp"), 0.06f, TEXT("Share of the joint brake left once he is limp."));
static TAutoConsoleVariable<int32> CVarFallHard(TEXT("lf.SuspectFallHard"), 1, TEXT("1 = hard joint limits, 0 = the physics asset's soft ones."));
static TAutoConsoleVariable<float> CVarFallSink(TEXT("lf.SuspectFallSink"), 70.f, TEXT("How fast the hips start to drop, cm/s."));

namespace LFSuspectFall
{
	bool Is(const FString& S, const TCHAR* Start) { return S.StartsWith(Start); }

	/** How strongly each joint is braked, next to the others, while he still has some tone. */
	float Brake(const FString& Child, ELFFallCause Cause)
	{
		const bool bLeg = Is(Child, TEXT("thigh")) || Is(Child, TEXT("calf")) || Is(Child, TEXT("foot"));
		const float Legs = Cause == ELFFallCause::Spine ? 0.1f : 1.f;   // nothing below the hit
		if (Is(Child, TEXT("thigh")))    return 0.70f * Legs;
		if (Is(Child, TEXT("calf")))     return 0.60f * Legs;
		if (bLeg)                        return 0.25f * Legs;
		if (Is(Child, TEXT("spine")))    return 0.90f;
		if (Is(Child, TEXT("neck")) || Child == TEXT("head")) return 0.30f;
		if (Is(Child, TEXT("upperarm"))) return 0.20f;
		if (Is(Child, TEXT("lowerarm"))) return 0.12f;
		return 0.06f;
	}

	/** Seconds of tone left after the hit, and how much of it there is at first. */
	float ToneFor(ELFFallCause C) { return C == ELFFallCause::Head ? 0.f : C == ELFFallCause::Chest ? 0.30f : 0.33f; }

	FString NameOf(const FBodyInstance* BI) { return BI && BI->BodySetup.IsValid() ? BI->BodySetup->BoneName.ToString() : FString(); }

	UPhysicalMaterial* Surface(const TCHAR* Name, float Friction, float Bounce)
	{
		UPhysicalMaterial* M = NewObject<UPhysicalMaterial>(GetTransientPackage(), Name);
		M->AddToRoot();
		M->Friction = Friction;
		M->StaticFriction = Friction * 1.15f;
		M->Restitution = Bounce;
		M->bOverrideRestitutionCombineMode = true;
		M->RestitutionCombineMode = Bounce > 0.f ? EFrictionCombineMode::Max : EFrictionCombineMode::Min;
		return M;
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

void FLFSuspectFall::Begin(USkeletalMeshComponent& Body, const FVector& Dir, int32 Seed, ELFFallCause InCause, const FVector& Moving)
{
	using namespace LFSuspectFall;
	*this = FLFSuspectFall();
	Cause = InCause;
	FRandomStream Rng(Seed);
	WeakLeg = Rng.FRand() < 0.5f ? -1.f : 1.f;

	static UPhysicalMaterial* Cloth = Surface(TEXT("LF_FallenBody"), 0.80f, 0.f);
	static UPhysicalMaterial* Skull = Surface(TEXT("LF_FallenHead"), 0.60f, 0.12f);
	static UPhysicalMaterial* Shoe = Surface(TEXT("LF_FallenShoe"), 0.45f, 0.f);   // a loaded sole that rolls and slips, so he can't balance on it

	FloorZ = float(Body.GetComponentLocation().Z);
	int32 SpineBodies = 0;
	for (const FBodyInstance* BI : Body.Bodies)
	{
		SpineBodies += NameOf(BI).StartsWith(TEXT("spine")) ? 1 : 0;
	}
	const FVector Flat = FVector(Dir.X, Dir.Y, 0.f).GetSafeNormal(UE_SMALL_NUMBER, -Body.GetRightVector());
	const FVector Front = Body.GetRightVector(), Across = Body.GetForwardVector() * WeakLeg;   // the mannequin looks along +Y
	// Which way he goes over. A bullet doesn't throw him: it is how he stood, which knee went first, and what he was doing.
	float Topple = 70.f, Hips = 20.f;
	switch (Cause)
	{
	case ELFFallCause::Head:  Over = Front * Rng.FRandRange(-0.55f, 0.75f) + Across * Rng.FRandRange(0.5f, 1.f); Topple = Rng.FRandRange(45.f, 80.f); Hips = 8.f; break;
	case ELFFallCause::Spine: Over = Flat * 0.4f - Front * Rng.FRandRange(-0.2f, 0.8f) + Across * 0.7f; Topple = 75.f; Hips = -10.f; break;
	case ELFFallCause::Gut:   Over = Front * Rng.FRandRange(0.5f, 0.9f) + Across * Rng.FRandRange(0.6f, 1.f); Topple = 85.f; Hips = -25.f; break;
	case ELFFallCause::Faint: Over = Front * Rng.FRandRange(-0.3f, 0.6f) + Across; Topple = 60.f; Hips = 10.f; break;
	default:                  Over = Flat * Rng.FRandRange(0.35f, 1.f) + Front * Rng.FRandRange(-0.1f, 0.35f) + Across * Rng.FRandRange(0.45f, 0.9f); Topple = 95.f; Hips = 30.f; break;
	}
	Over = FVector(Over.X, Over.Y, 0.f).GetSafeNormal(UE_SMALL_NUMBER, Across);
	// Going forward he goes over his knees: the hips come along and the feet are left behind. Otherwise he sits down first.
	const bool bKnees = (Over | Front) > 0.4;
	if (bKnees)
	{
		Hips = 55.f;
	}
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
		const bool bEnd = Name.StartsWith(TEXT("hand")) || Name.StartsWith(TEXT("foot"));
		BI->LinearDamping = 0.02f;
		BI->AngularDamping = bEnd ? 1.5f : 0.45f;
		BI->UpdateDampingProperties();
		BI->SetPhysMaterialOverride(Name == TEXT("head") ? Skull : Name.StartsWith(TEXT("foot")) ? Shoe : Cloth);
		BI->SetMaxDepenetrationVelocity(60.f);   // parts that start out overlapping ease apart instead of popping
		BI->SetPositionSolverIterationCount(16);
		BI->SetVelocitySolverIterationCount(2);

		const FVector At = BI->GetUnrealWorldTransform().GetLocation();
		const float Z = float(At.Z - FloorZ);
		// The trunk tips, more the higher up; the hips drop, and go the way the knees let them.
		const float High = FMath::Clamp((Z - 95.f) / 75.f, 0.f, 1.f);
		FVector V = Moving + Over * (High * Topple);
		if (Name == TEXT("pelvis") || Name.StartsWith(TEXT("spine")))
		{
			V.Z -= CVarFallSink.GetValueOnGameThread() * (Cause == ELFFallCause::Head || Cause == ELFFallCause::Spine ? 1.3f : 0.8f);
			V += Over * Hips;
		}
		// The knees give: forward, and the weak one inwards.
		if (Name.StartsWith(TEXT("calf")))
		{
			const bool bWeak = Name.EndsWith(TEXT("_l")) == (WeakLeg > 0.f);
			V += Front * (bWeak ? 130.f : 85.f) - Across * (bWeak ? 25.f : -10.f);
		}
		if (bKnees && Name.StartsWith(TEXT("foot")))
		{
			V += Front * -130.f + FVector(0.f, 0.f, 40.f);
		}
		// Hit in the chest he still gets one foot back or out under him, too late.
		if (Cause == ELFFallCause::Chest && Name.EndsWith(WeakLeg > 0.f ? TEXT("_r") : TEXT("_l")) && (Name.StartsWith(TEXT("foot")) || Name.StartsWith(TEXT("calf"))))
		{
			V += Flat * (Name.StartsWith(TEXT("foot")) ? 190.f : 90.f) + FVector(0.f, 0.f, 55.f);
		}
		// No two sides alike: one arm goes out ahead, the other stays behind; one leg is drawn up, the other trails.
		const bool bLeft = Name.EndsWith(TEXT("_l"));
		if (bLeft || Name.EndsWith(TEXT("_r")))
		{
			const bool bLead = bLeft == (WeakLeg > 0.f);
			if (Name.StartsWith(TEXT("hand")) || Name.StartsWith(TEXT("lowerarm")))
			{
				V += bLead ? Front * 150.f + Across * 60.f : Front * -110.f + Across * 45.f;
			}
			else if (Name.StartsWith(TEXT("foot")) || Name.StartsWith(TEXT("calf")))
			{
				V += bLead ? Front * 35.f : Front * -95.f + Across * 40.f;
			}
		}
		BI->AddVelocityChangeImpulseAtLocation(V, At);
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
	Loosen(Body);
	SetBrake(Body, ToneFor(Cause) > 0.f ? 1.f : 0.f);
}

void FLFSuspectFall::Loosen(USkeletalMeshComponent& Body)
{
	using namespace LFSuspectFall;
	for (FConstraintInstance* C : Body.Constraints)
	{
		if (!C)
		{
			continue;
		}
		const FString Child = C->ConstraintBone1.ToString(), Parent = C->ConstraintBone2.ToString();
		auto Reach = [C](float Swing1, float Swing2, float Twist)
		{
			C->SetAngularSwing1Limit(ACM_Limited, Swing1);
			C->SetAngularSwing2Limit(ACM_Limited, Swing2);
			C->SetAngularTwistLimit(ACM_Limited, Twist);
		};
		const bool bCalf = Is(Child, TEXT("calf"));
		if (bCalf && Parent == TEXT("pelvis"))
		{
			// A second joint across the hip, which would not let him fold up on his knees.
			C->SetAngularSwing1Limit(ACM_Free, 0.f);
			C->SetAngularSwing2Limit(ACM_Free, 0.f);
			C->SetAngularTwistLimit(ACM_Free, 0.f);
		}
		else if (bCalf || Is(Child, TEXT("lowerarm")))
		{
			// A hinge that closes to 145 degrees and does not open past straight. The asset's is 60 or 70 either way of its middle.
			const FVector P = Body.GetBoneLocation(C->ConstraintBone2), J = Body.GetBoneLocation(C->ConstraintBone1);
			const FVector E = Body.GetBoneLocation(FName(*Child.Replace(TEXT("lowerarm"), TEXT("hand")).Replace(TEXT("calf"), TEXT("foot"))));
			const float Flex = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float((J - P).GetSafeNormal() | (E - J).GetSafeNormal()), -1.f, 1.f)));
			const float Twist = FMath::RadiansToDegrees(C->GetCurrentTwist());
			const float Middle = Twist + (Child == TEXT("lowerarm_r") ? -1.f : 1.f) * (70.f - Flex);
			const FTransform F = C->GetRefFrame(EConstraintFrame::Frame1);
			C->SetRefFrame(EConstraintFrame::Frame1, FTransform(F.GetRotation() * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(-Middle)), F.GetLocation()));
			Reach(8.f, 8.f, 76.f);
		}
		else if (Is(Child, TEXT("upperarm"))) { Reach(112.f, 112.f, 95.f); }
		else if (Is(Child, TEXT("thigh")))    { Reach(115.f, 65.f, 50.f); }
		else if (Is(Child, TEXT("clavicle"))) { Reach(24.f, 24.f, 24.f); }
		else if (Is(Child, TEXT("hand")))     { Reach(60.f, 75.f, 70.f); }
		else if (Is(Child, TEXT("foot")))     { Reach(25.f, 30.f, 45.f); }
		else if (Is(Child, TEXT("spine")))    { Reach(17.f, 17.f, 15.f); }
		else if (Is(Child, TEXT("neck")))     { Reach(24.f, 24.f, 22.f); }   // a dead neck lets the head hang (P2-16)
		else if (Child == TEXT("head"))       { Reach(30.f, 30.f, 32.f); }
	}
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
		float K = Brake(Child, Cause);
		// One leg goes before the other, so he does not drop into an even squat.
		if ((WeakLeg > 0.f && Child.EndsWith(TEXT("_l"))) || (WeakLeg < 0.f && Child.EndsWith(TEXT("_r"))))
		{
			K *= Is(Child, TEXT("thigh")) || Is(Child, TEXT("calf")) ? 0.35f : 1.f;
		}
		// What is left at tone 0 is the friction of joints, flesh and clothes.
		C->SetAngularDriveParams(0.f, CVarFallBrake.GetValueOnGameThread() * K * FMath::Lerp(CVarFallLimp.GetValueOnGameThread(), 1.f, Tone), 0.f);
	}
}

void FLFSuspectFall::Tick(USkeletalMeshComponent& Body, float Dt)
{
	using namespace LFSuspectFall;
	Age += Dt;
	const float Long = ToneFor(Cause);
	const float Tone = Long > 0.f ? FMath::Square(FMath::Clamp(1.f - Age / Long, 0.f, 1.f)) : 0.f;
	if (FMath::Abs(Tone - LastTone) > 0.08f || (Tone == 0.f && LastTone > 0.f))
	{
		SetBrake(Body, Tone);
	}
	// Once he is down the flesh takes up what is left of the movement: loose, but no creeping and no leg that goes on
	// stretching by itself for seconds. Anything that stirs him starts this again.
	const FBodyInstance* Hips = Body.GetBodyInstance(TEXT("pelvis"));
	const FBodyInstance* Waist = Body.GetBodyInstance(TEXT("spine_02"));
	const float BackZ = Hips && Waist ? float(FMath::Max(Hips->GetUnrealWorldTransform().GetLocation().Z, Waist->GetUnrealWorldTransform().GetLocation().Z)) - FloorZ : 0.f;
	const bool bOverKnees = BackZ > 23.f && Age < FMath::Max(Stirred, 0.f) + 3.f;
	const float Calm = DownTime > 0.f && !bOverKnees ? FMath::Clamp((Age - FMath::Max(DownTime + 0.30f, Stirred + 0.25f)) / 0.6f, 0.f, 1.f) : 0.f;
	if (FMath::Abs(Calm - Damp) > 0.06f || (Calm >= 1.f && Damp < 1.f))
	{
		Damp = Calm;
		for (FBodyInstance* BI : Body.Bodies)
		{
			if (BI && BI->IsValidBodyInstance())
			{
				const FString Name = NameOf(BI);
				const bool bEnd = Name.StartsWith(TEXT("hand")) || Name.StartsWith(TEXT("foot"));
				BI->LinearDamping = FMath::Lerp(0.02f, 3.0f, Calm);
				BI->AngularDamping = FMath::Lerp(bEnd ? 1.5f : 0.45f, 13.f, Calm);
				BI->UpdateDampingProperties();
			}
		}
	}
	// Knees that stay up like a tent roll outwards and the legs lie down.
	if (DownTime > 0.f && !bSettled && Age < FMath::Max(DownTime, Stirred) + 2.2f)
	{
		const FBodyInstance* Hip = Body.GetBodyInstance(TEXT("pelvis"));
		for (int32 s = 0; s < 2 && Hip; ++s)
		{
			FBodyInstance* Knee = Body.GetBodyInstance(s == 0 ? TEXT("calf_l") : TEXT("calf_r"));
			if (!Knee)
			{
				continue;
			}
			const FVector At = Knee->GetUnrealWorldTransform().GetLocation();   // the knee itself
			const FVector Leg = (At - Hip->GetUnrealWorldTransform().GetLocation()) * FVector(1.f, 1.f, 0.f);
			const FVector Side = FVector::CrossProduct(FVector::UpVector, Leg.GetSafeNormal(UE_SMALL_NUMBER, Over)) * (s == 0 ? -1.f : 1.f);
			if (At.Z - FloorZ > 22.f && (Knee->GetUnrealWorldVelocity() | Side) < 110.0)
			{
				Knee->AddVelocityChangeImpulseAtLocation(Side * (520.f * Dt) - FVector(0.f, 0.f, 260.f * Dt), At);
			}
		}
	}
	float Fastest = 0.f, PelvisZ = 100.f;
	const FBodyInstance* Head = nullptr;
	for (FBodyInstance* BI : Body.Bodies)
	{
		if (BI && BI->IsValidBodyInstance())
		{
			Fastest = FMath::Max(Fastest, float(BI->GetUnrealWorldVelocity().Size()));
			const FString Name = NameOf(BI);
			FVector V = BI->GetUnrealWorldVelocity();
			// Nothing in a dead man lifts him: whatever a contact or a joint throws back up into the trunk and the head dies at once.
			if (Age > 0.3f && V.Z > 4.f && (Name == TEXT("head") || Is(Name, TEXT("neck")) || Is(Name, TEXT("spine"))))
			{
				const float Free = Name == TEXT("head") ? 12.f : 4.f;   // a skull knocks and comes up a finger's breadth
				V.Z = FMath::Min(V.Z, Free + (V.Z - Free) * 0.25f);
				// Folded over his own legs, he slides off them sideways; the trunk does not unfold upwards again.
				if (HeadZ > HeadLow + 4.f && HeadLow < 60.f)
				{
					const FVector Off = FVector::CrossProduct(FVector::UpVector, Over) * WeakLeg;
					V.Z = FMath::Min(V.Z, 0.f);
					V += Off * (FMath::Max(0.f, 110.f - float(V | Off)) * FMath::Min(6.f * Dt, 1.f));
				}
				BI->SetLinearVelocity(V, false);
			}
			if (Name == TEXT("head"))
			{
				Head = BI;
			}
			if (Name == TEXT("pelvis"))
			{
				PelvisZ = float(BI->GetUnrealWorldTransform().GetLocation().Z) - FloorZ;
			}
		}
	}
	if (Head)
	{
		HeadZ = float(Head->GetUnrealWorldTransform().GetLocation().Z) - FloorZ;
		HeadLow = FMath::Min(HeadLow, HeadZ);
		HeadRise = FMath::Max(HeadRise, HeadZ - HeadLow);
	}
	if (DownTime == 0.f && PelvisZ < 35.f && HeadZ < 35.f)
	{
		DownTime = Age;
	}
	// A trunk that sits upright on its hips has nothing left to hold it there: it goes over to the side it was going.
	if (!bSettled && Age > 0.35f && Age < 5.f && HeadZ > 30.f)
	{
		const float Push = FMath::Clamp((Age - 0.35f) / 0.5f, 0.f, 1.f) * 420.f * Dt;
		for (FBodyInstance* BI : Body.Bodies)
		{
			const FString Name = NameOf(BI);
			if (Name == TEXT("head") || Is(Name, TEXT("neck")) || Name == TEXT("spine_03") || Name == TEXT("spine_04") || Name == TEXT("spine_05"))
			{
				if ((BI->GetUnrealWorldVelocity() | Over) < 170.0)
				{
					BI->AddVelocityChangeImpulseAtLocation(Over * Push, BI->GetUnrealWorldTransform().GetLocation());
				}
			}
		}
	}
	// Fallen forward off his knees he would stay folded over them with his back up. Nothing balances a dead man there:
	// hips and trunk roll off to one side and the legs come out from under him.
	const bool bFolded = BackZ > 23.f && HeadZ < 45.f;
	// Flat on his front or back with both hips square to the floor nobody comes to lie: going down, the hips roll onto one side.
	if (!bSettled && !bFolded && Age > 0.35f && Age < 1.15f && BackZ < 60.f)
	{
		const FVector Off = FVector::CrossProduct(FVector::UpVector, Over) * WeakLeg;
		for (const TCHAR* Part : { TEXT("pelvis"), TEXT("spine_01"), WeakLeg > 0.f ? TEXT("thigh_r") : TEXT("thigh_l") })
		{
			FBodyInstance* BI = Body.GetBodyInstance(Part);
			if (BI && (BI->GetUnrealWorldVelocity() | Off) < 95.0)
			{
				BI->AddVelocityChangeImpulseAtLocation(Off * (900.f * Dt), BI->GetUnrealWorldTransform().GetLocation() + FVector(0.f, 0.f, 12.f));
			}
		}
	}
	if (!bSettled && bFolded && Age > 1.05f && Age < FMath::Max(Stirred, 0.f) + 4.f)
	{
		const FVector Off = FVector::CrossProduct(FVector::UpVector, Over) * WeakLeg;
		const float Push = FMath::Clamp((Age - 1.05f) / 0.3f, 0.f, 1.f) * 1300.f * Dt;
		for (FBodyInstance* BI : Body.Bodies)
		{
			const FString Name = BI && BI->IsValidBodyInstance() ? NameOf(BI) : FString();
			if ((Name == TEXT("pelvis") || Is(Name, TEXT("spine"))) && (BI->GetUnrealWorldVelocity() | Off) < 150.0)
			{
				// High on the body, so that it rolls instead of sliding.
				BI->AddVelocityChangeImpulseAtLocation(Off * Push, BI->GetUnrealWorldTransform().GetLocation() + FVector(0.f, 0.f, 10.f));
			}
		}
	}
	// Once he has come to rest he stays put: no creeping or trembling on the floor.
	Quiet = Fastest < 9.f ? Quiet + Dt : 0.f;
	const bool bLate = DownTime > 0.f && Age > FMath::Max(DownTime, Stirred) + 2.f && Fastest < 30.f;
	if (!bSettled && Age > 1.f && (!bFolded || Age > FMath::Max(Stirred, 0.f) + 4.f) && Age > Stirred + 0.5f && ((Quiet > 0.25f && DownTime > 0.f) || Quiet > 1.2f || bLate || Age > FMath::Max(Stirred + 2.5f, 7.f)))
	{
		bSettled = true;
		Body.PutAllRigidBodiesToSleep();
	}
}

void FLFSuspectFall::Hit(USkeletalMeshComponent& Body, FName Bone, const FVector& Point, const FVector& Dir)
{
	FBodyInstance* BI = Body.GetBodyInstance(Bone);
	if (!BI || !BI->IsInstanceSimulatingPhysics())
	{
		return;
	}
	Body.WakeAllRigidBodies();
	bSettled = false;
	Quiet = 0.f;
	Stirred = Age;
	// 3 N s would hardly move him; the flesh jumps, and that is what you see. A heavy part moves less than a hand.
	const float Speed = FMath::Clamp(380.f / FMath::Sqrt(FMath::Max(BI->GetBodyMass(), 0.5f)), 80.f, 195.f);
	FVector V = Dir.GetSafeNormal() * Speed;
	if (V.Z < 0.f)
	{
		V.Z *= -0.5f;   // into the floor it goes: the part jumps off it
	}
	V.Z = FMath::Max(V.Z, 0.3f * Speed);   // also one that lies wedged under another
	BI->AddVelocityChangeImpulseAtLocation(V, BI->GetUnrealWorldTransform().GetLocation());
	BI->AddImpulseAtPosition(V * (BI->GetBodyMass() * 0.3f), Point);   // and it turns a little
	// The shock goes on into what hangs on it: a shin alone, held by a heavy thigh, would hardly stir.
	for (FBodyInstance* Next : Body.Bodies)
	{
		if (Next && Next != BI && Next->IsValidBodyInstance())
		{
			const float Near = 1.f - float(FVector::Dist(Next->GetUnrealWorldTransform().GetLocation(), Point)) / 52.f;
			if (Near > 0.f)
			{
				const float Light = FMath::Clamp(6.f / FMath::Max(Next->GetBodyMass(), 1.f), 0.35f, 1.f);
				Next->AddVelocityChangeImpulseAtLocation(V * (0.8f * Near * Light), Next->GetUnrealWorldTransform().GetLocation());
			}
		}
	}
}

bool FLFSuspectFall::Boots(USkeletalMeshComponent& Body, const FVector& Feet, const FVector& Vel)
{
	using namespace LFSuspectFall;
	if (Age < 0.4f || FMath::Abs(Feet.Z - Body.GetComponentLocation().Z) > 400.f)
	{
		return false;
	}
	const FVector Flat(Vel.X, Vel.Y, 0.f);
	const float Speed = float(Flat.Size());
	bool bIn = false;
	for (FBodyInstance* BI : Body.Bodies)
	{
		if (!BI || !BI->IsValidBodyInstance())
		{
			continue;
		}
		const FVector Centre = BI->GetUnrealWorldTransform().GetLocation();
		if (Centre.Z > Feet.Z + 45.f || FVector::DistSquared2D(Centre, Feet) > FMath::Square(70.f))
		{
			continue;
		}
		const FBoxSphereBounds Box(BI->GetBodyBounds());
		const FVector Near(FMath::Clamp(Feet.X, Box.Origin.X - Box.BoxExtent.X, Box.Origin.X + Box.BoxExtent.X), FMath::Clamp(Feet.Y, Box.Origin.Y - Box.BoxExtent.Y, Box.Origin.Y + Box.BoxExtent.Y), Centre.Z);
		const float Away = float(FVector::Dist2D(Near, Feet));
		if (Away > 17.f)
		{
			continue;
		}
		bIn = true;
		if (Speed < 12.f)
		{
			continue;
		}
		// Walking into it shoves what is light a hand's breadth; hips and chest hardly give at all.
		const float Mass = BI->GetBodyMass();
		const FVector Out = ((Centre - Feet) * FVector(1.f, 1.f, 0.f)).GetSafeNormal(UE_SMALL_NUMBER, Flat / Speed);
		const FVector Go = (Out + Flat / Speed).GetSafeNormal(UE_SMALL_NUMBER, Out);
		const float Most = FMath::Min(Speed, 70.f) * FMath::Clamp(4.f / FMath::Max(Mass, 0.5f), 0.12f, 1.f);
		const float Has = float(BI->GetUnrealWorldVelocity() | Go);
		if (Has < Most)
		{
			if (bSettled)
			{
				bSettled = false;
				Body.WakeAllRigidBodies();
			}
			Stirred = Age;
			Quiet = 0.f;
			BI->AddVelocityChangeImpulseAtLocation(Go * FMath::Min(Most - Has, 25.f), Centre);
		}
	}
	return bIn;
}

void FLFSuspectFall::End(USkeletalMeshComponent& Body)
{
	const UPhysicsAsset* Asset = Body.GetPhysicsAsset();
	for (int32 i = 0; i < Body.Constraints.Num(); ++i)
	{
		if (FConstraintInstance* C = Body.Constraints[i])
		{
			C->SetAngularVelocityDriveSLERP(false);
			C->SetAngularDriveParams(0.f, 0.f, 0.f);
			if (Asset && Asset->ConstraintSetup.IsValidIndex(i) && Asset->ConstraintSetup[i])
			{
				const FConstraintInstance& D = Asset->ConstraintSetup[i]->DefaultInstance;
				C->SetRefFrame(EConstraintFrame::Frame1, D.GetRefFrame(EConstraintFrame::Frame1));
				C->SetAngularSwing1Limit(D.GetAngularSwing1Motion(), D.GetAngularSwing1Limit());
				C->SetAngularSwing2Limit(D.GetAngularSwing2Motion(), D.GetAngularSwing2Limit());
				C->SetAngularTwistLimit(D.GetAngularTwistMotion(), D.GetAngularTwistLimit());
			}
		}
	}
	bSettled = false;
}
