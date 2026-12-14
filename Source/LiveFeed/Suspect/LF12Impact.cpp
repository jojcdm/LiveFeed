#include "LF12Impact.h"
#include "Suspect/LFSuspectAnim.h"
#include "Components/AudioComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace LF12
{
static TAutoConsoleVariable<int32> Detail(TEXT("lf.Impact12"), 2,
    TEXT("Extra adult NPC response. 0 legacy, 1 lighter, 2 full."));
static TAutoConsoleVariable<int32> Blood(TEXT("lf.Impact12Blood"), 0,
    TEXT("1 = this layer's own drops, marks and pool as well. Off: filmed side by side they read as red petals next to LFBlood's strands."));
static TAutoConsoleVariable<float> SoundGain(TEXT("lf.Impact12Sound"), 1.f,
    TEXT("Extra character foley level, 0 muted to 1 normal."));
static constexpr int32 Limit = 96;
static constexpr int32 MaxStamps = 26;
static constexpr int32 MaxClots = 14;

static UDecalComponent* Decal(AActor* Host, UMaterialInterface* Mat)
{
    UDecalComponent* D = NewObject<UDecalComponent>(Host);
    D->SetMobility(EComponentMobility::Movable);
    D->SetAbsolute(true,true,true);
    D->SetVisibility(false);
    D->SetDecalMaterial(Mat);
    D->SetFadeScreenSize(.00032f);
    D->RegisterComponent();
    return D;
}
static void Place(UDecalComponent& D, const FHitResult& Hit, float Radius, float Ratio, float Roll)
{
    const FVector N = Hit.ImpactNormal;
    const FVector Tangent = (FMath::Abs(N.Z)>.88 ? FVector::RightVector : FVector::UpVector).RotateAngleAxis(Roll,N);
    D.DecalSize = FVector(1.6f, Radius, Radius*Ratio);
    D.SetWorldLocationAndRotation(Hit.ImpactPoint, FRotationMatrix::MakeFromXZ(-N,Tangent).Rotator());
    D.SetVisibility(true);
    D.MarkRenderStateDirty();
}
}

void FLF12Impact::Prepare(USkeletalMeshComponent& Body)
{
    AActor* Host = Body.GetOwner();
    if (!Host || Host->GetNetMode()==NM_DedicatedServer || Batch.IsValid()) return;
    UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    auto* Red = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/LiveFeed/Suspect/M_LF12_Drop.M_LF12_Drop"));
    auto* Stamp = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/LiveFeed/Suspect/M_LF12_Spray.M_LF12_Spray"));
    auto* Pool = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/LiveFeed/Suspect/M_LF12_Pool.M_LF12_Pool"));
    if (!Shape || !Red || !Stamp || !Pool)
    {
        UE_LOG(LogTemp,Warning,TEXT("LIVE FEED: CAPTURE R12 missing visual asset"));
        return;
    }
    auto* Group = NewObject<UInstancedStaticMeshComponent>(Host);
    Group->SetMobility(EComponentMobility::Movable);
    Group->SetAbsolute(true,true,true);
    Group->SetCanEverAffectNavigation(false);
    Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Group->SetGenerateOverlapEvents(false);
    Group->SetCastShadow(false);
    Group->bReceivesDecals = false;
    Group->SetStaticMesh(Shape);
    Group->SetMaterial(0, Red);
    // The two-array ISM update requires previous-transform storage before registration.
    Group->SetHasPerInstancePrevTransforms(true);
    Group->RegisterComponent();
    Batch = Group;
    Reservoir = LF12::Decal(Host,Pool);
    Fluid = Reservoir->CreateDynamicMaterialInstance();
    Marks.Add(LF12::Decal(Host,Stamp));
    for (int32 J=1; J<=3; ++J)
    {
        const FString Path = FString::Printf(TEXT("/Game/LiveFeed/Audio/Impacts/S_LF12_%d.S_LF12_%d"),J,J);
        if (USoundBase* Clip = LoadObject<USoundBase>(nullptr,*Path))
        {
            auto* Channel = NewObject<UAudioComponent>(Host);
            Channel->SetAutoActivate(false);
            Channel->bAllowSpatialization = false;
            Channel->SetSound(Clip);
            Channel->RegisterComponent();
            Foley.Add(Channel);
        }
    }
    if (Foley.Num()!=3) { UE_LOG(LogTemp,Warning,TEXT("LIVE FEED: CAPTURE R12 missing audio asset")); }
    Flying.Reserve(LF12::Limit);
    UE_LOG(LogTemp,Log,TEXT("LIVE FEED: CAPTURE R12 ready pool=%d"),int32(Fluid.IsValid()));
}

void FLF12Impact::Burst(USkeletalMeshComponent& Body, FName Joint, FVector Point, FVector Axis, bool Down)
{
    const int32 Mode = LF12::Detail.GetValueOnGameThread();
    if (Mode<=0 || !Batch.IsValid() || Point.ContainsNaN() || Axis.ContainsNaN()) return;
    Enabled = true;
    ++Sequence;
    UE_LOG(LogTemp,Log,TEXT("LIVE FEED: CAPTURE R12 start %d"),Sequence);
    const float Gain = FMath::Clamp(LF12::SoundGain.GetValueOnGameThread(),0.f,1.f);
    if (Gain>0.f && Foley.Num()>0)
    {
        if (auto* Channel = Foley[(Sequence-1)%Foley.Num()].Get())
        {
            const auto* Listener = UGameplayStatics::GetPlayerCameraManager(&Body,0);
            const float Distance = Listener ? float(FVector::Dist(Point,Listener->GetCameraLocation())) : 400.f;
            Channel->SetVolumeMultiplier(Gain*(Down ? .11f : .186f)*180.f/FMath::Max(180.f,Distance));
            Channel->Play();
        }
    }
    if (!Down || LastJoint==NAME_None) LastJoint = Joint;
    FRandomStream R(3851 + 7919*(Sequence%8191) + (int32(Point.X)&255));
    if (!Down)
    {
        const FVector Offset = Point - Body.GetComponentLocation();
        const float Sign = (Offset | Body.GetForwardVector()) < 0. ? -1.f : 1.f;
        Side = Sign * R.FRandRange(.63f,1.f);
        Strength = FMath::Min(1.f,R.FRandRange(.69f,.89f)+.22f*LF12::Brace(Age));
        Age = 0.f;
    }
    if (LF12::Blood.GetValueOnGameThread()<=0) return;
    const int32 Count = Mode>=2 ? (Down?26:46) : 14;
    // Retain drops approaching contact when repeated bursts saturate the batch.
    for (int32 I=Flying.Num()-1; I>=0 && Flying.Num()+Count>LF12::Limit; --I)
    {
        if (!Flying[I].Mark) Flying.RemoveAtSwap(I);
    }
    if (Flying.Num()+Count>LF12::Limit) Flying.RemoveAt(0,Flying.Num()+Count-LF12::Limit);
    const FVector Drift = Axis.GetSafeNormal(UE_SMALL_NUMBER,FVector::ForwardVector);
    const FVector Fan = FVector::CrossProduct(Drift,FVector::UpVector).GetSafeNormal(UE_SMALL_NUMBER,FVector::RightVector);
    const float Sweep = R.FRandRange(-.48f,.48f);
    for (int32 I=0; I<Count; ++I)
    {
        const bool Chunk = I%8==0;
        const float Width = Chunk ? R.FRandRange(1.35f,2.4f) : R.FRandRange(.32f,1.06f);
        const FVector Bias = Drift*(I%3==0 ? -.52f : .78f) + Fan*Sweep;
        const FVector Jitter = R.VRand();
        const FVector V = (Bias+Jitter*.82f+FVector::UpVector*.29f)*R.FRandRange(106.f,318.f);
        FDrop D;
        D.P = Point + Jitter*2.;
        D.V = V;
        D.Size = Width;
        D.Mark = I%5==0 || Chunk;
        D.Life = D.Mark ? 1.08f : R.FRandRange(.10f,.39f);
        Flying.Add(D);
    }
    UE_LOG(LogTemp,Log,TEXT("LIVE FEED: CAPTURE R12 submitting %d"),Flying.Num());
    Render();
    UE_LOG(LogTemp,Log,TEXT("LIVE FEED: CAPTURE R12 burst %d live=%d drops=%d"),Sequence,int32(!Down),Flying.Num());
}

float FLF12Impact::Stain(float Base) const
{
    if (!Enabled) return Base;
    return Base * (LF12::Detail.GetValueOnGameThread()>=2 ? 1.58f : 1.22f);
}

void FLF12Impact::Animate(FLFSuspectPose& Pose) const
{
    if (!Enabled || Age>=.88f) return;
    const float Press = Strength*LF12::Brace(Age);
    const float Lag = Strength*LF12::Settle(Age);
    Pose.Bend += .083f*Press+.039f*Lag;
    Pose.SideBend += Side*(.052f*Press-.016f*Lag);
    Pose.ChestYaw += Side*.064f*Lag;
    Pose.LookPitch -= .073f*Lag;
    Pose.BreathDepth *= 1.f-.62f*Press;
}

void FLF12Impact::Render()
{
    auto* G = Batch.Get();
    if (!G) return;
    Current.Reset();
    Previous.Reset();
    for (FDrop& D : Flying)
    {
        const float W = D.Size*(D.Mark ? 1.f : .25f+.75f*LF12::Ease(D.Life/.085f));
        const float L = W+FMath::Min(float(D.V.Size())*.009f,4.6f);
        const FTransform X(D.V.Rotation().Quaternion(),D.P,FVector(L,W,W*.84f)*.01);
        Current.Add(X);
        Previous.Add(D.Drawn?D.Last:X);
        D.Last = X;
        D.Drawn = true;
    }
    Current.Append(Remains);
    Previous.Append(Remains);
    if (G->GetInstanceCount()!=Current.Num())
    {
        G->ClearInstances();
        if (Current.Num()) G->AddInstances(Current,false,true);
    }
    if (Current.Num())
    {
        G->BatchUpdateInstancesTransforms(0,Current,Previous,true,false,false);
        G->UpdateBounds();
        G->MarkRenderStateDirty();
    }
}

void FLF12Impact::Update(USkeletalMeshComponent& Body, float Seconds, bool Down)
{
    if (!Enabled || !Batch.IsValid() || Seconds<=0.f) return;
    if (LF12::Detail.GetValueOnGameThread()<=0) { Reset(); return; }
    UWorld* World = Body.GetWorld();
    if (!World) return;
    Age += Seconds;
    if (Down && PoolClock>=25.f && !Flying.Num()) return;
    FCollisionQueryParams Q(SCENE_QUERY_STAT(LF12Drops),false,Body.GetOwner());
    const bool Changed = Flying.Num()>0;
    for (int32 I=Flying.Num()-1; I>=0; --I)
    {
        FDrop& D = Flying[I];
        const float Dt = FMath::Min(Seconds,D.Life);
        const FVector End = D.P + D.V*Dt - FVector(0,0,490.*Dt*Dt);
        D.V.Z -= 980.*Dt;
        D.Life -= Dt;
        FHitResult H;
        if (World->LineTraceSingleByObjectType(H,D.P,End,FCollisionObjectQueryParams(ECC_WorldStatic),Q))
        {
            if (D.Mark && !H.bStartPenetrating && H.GetComponent() && H.GetComponent()->Mobility==EComponentMobility::Static
                && Marks.Num()>0 && Marks[0].IsValid())
            {
                const float Twist = FMath::Fmod(73.f*float(I)+117.f*Sequence+float(H.ImpactPoint.Z),360.f);
                UDecalComponent* Spot = nullptr;
                for (auto& Weak : Marks)
                {
                    if (Weak.IsValid() && !Weak->IsVisible()) { Spot=Weak.Get(); break; }
                }
                if (!Spot && Marks.Num()<LF12::MaxStamps)
                {
                    Spot = LF12::Decal(Body.GetOwner(),Marks[0]->GetDecalMaterial());
                    Marks.Add(Spot);
                }
                else if (!Spot)
                {
                    Spot = Marks[0].Get();
                    Marks.RemoveAt(0);
                    Marks.Add(Spot);
                }
                if (Spot) LF12::Place(*Spot,H,4.f+5.4f*D.Size,.55f+.34f*float(I%4)/3.f,Twist);
                if (D.Size>1.3f && H.ImpactNormal.Z>.72 && LF12::Detail.GetValueOnGameThread()>=2)
                {
                    if (Remains.Num()>=LF12::MaxClots) Remains.RemoveAt(0);
                    const FVector Along = FVector::RightVector.RotateAngleAxis(Twist,H.ImpactNormal);
                    const FQuat Rot = FRotationMatrix::MakeFromZX(H.ImpactNormal,Along).ToQuat();
                    Remains.Emplace(Rot,H.ImpactPoint+H.ImpactNormal*.12,FVector(.016,.009,.004)*D.Size);
                }
            }
            D.Life = 0.f;
        }
        D.P = End;
        if (D.Life<=0.f) Flying.RemoveAtSwap(I);
    }
    if (Changed) Render();
    if (!Down || !Reservoir.IsValid() || !Fluid.IsValid() || LF12::Blood.GetValueOnGameThread()<=0) return;
    DownAge += Seconds;
    Retry -= Seconds;
    if (Reservoir->IsVisible())
    {
        PoolClock += Seconds;
        if (Retry<=0.f && PoolClock<25.f)
        {
            Fluid->SetScalarParameterValue(TEXT("Front12"),LF12::PoolFront(PoolClock));
            Retry = PoolClock<2.f ? .033f : .10f;
        }
        return;
    }
    if (DownAge<.65f || Retry>0.f || DownAge>12.f) return;
    Retry = .14f;
    const FVector At = LastJoint!=NAME_None && Body.GetBoneIndex(LastJoint)!=INDEX_NONE ?
        Body.GetBoneLocation(LastJoint) : Body.GetComponentLocation();
    FHitResult Hit;
    if (!World->LineTraceSingleByObjectType(Hit,At+FVector(0,0,14),At-FVector(0,0,90),FCollisionObjectQueryParams(ECC_WorldStatic),Q)
        || Hit.bStartPenetrating || Hit.ImpactNormal.Z<.78 || !Hit.GetComponent()
        || Hit.GetComponent()->Mobility!=EComponentMobility::Static) { Tracking=false; return; }
    const bool Rest = Tracking && FVector::DistSquared(Anchor,Hit.ImpactPoint)<9.;
    Tracking = true;
    Anchor = Hit.ImpactPoint;
    StillSamples = Rest ? StillSamples + 1 : 0;
    if (StillSamples < 2) return;
    Fluid->SetScalarParameterValue(TEXT("Front12"),LF12::PoolFront(0.f));
    LF12::Place(*Reservoir.Get(),Hit,LF12::Detail.GetValueOnGameThread()>=2 ? 62.f : 43.f,.81f,Sequence*59.f);
    UE_LOG(LogTemp,Log,TEXT("LIVE FEED: CAPTURE R12 pool after %.2f seconds marks=%d"),DownAge,Marks.Num());
}

void FLF12Impact::Reset()
{
    for (auto& Weak : Foley) if (auto* Channel = Weak.Get()) Channel->Stop();
    Flying.Reset();
    Remains.Reset();
    if (Batch.IsValid()) Batch->ClearInstances();
    for (auto& Weak : Marks) if (auto* D = Weak.Get()) D->SetVisibility(false);
    if (Reservoir.IsValid()) Reservoir->SetVisibility(false);
    Sequence = StillSamples = 0;
    LastJoint = NAME_None;
    Age = 5.f;
    Strength = Side = DownAge = PoolClock = Retry = 0.f;
    Tracking = Enabled = false;
}
