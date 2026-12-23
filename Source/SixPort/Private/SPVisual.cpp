#include "SPLogisticsTower.h"
#include "SixPortNetwork.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Resources/FGItemDescriptor.h"
#include "GameFramework/PlayerController.h"

using namespace SixPort;
namespace
{
constexpr float LiftHeight=3000.f;
template<class T>
T* LocalAsset(const FString& Name)
{
    return LoadObject<T>(nullptr,*(TEXT("/SixPort/Models/")+Name+TEXT(".")+Name));
}
template<class T>
T* DroneAsset(const FString& Folder,const FString& Name)
{
    return LoadObject<T>(nullptr,*(TEXT("/Game/FactoryGame/Buildable/Factory/DroneStation/")+Folder+TEXT("/")+Name+TEXT(".")+Name));
}
USkeletalMeshComponent* MovingPart(AActor* Owner,USkeletalMesh* Mesh)
{
    auto* C=NewObject<USkeletalMeshComponent>(Owner,NAME_None,RF_Transient);
    C->SetMobility(EComponentMobility::Movable);
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->SetGenerateOverlapEvents(false);
    C->SetCanEverAffectNavigation(false);
    // The flight clock drives the dock and takeoff/landing clips. Only cruise loops on its own.
    C->PrimaryComponentTick.bStartWithTickEnabled=false;
    C->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
    C->SetSkeletalMesh(Mesh);
    C->SetAnimationMode(EAnimationMode::AnimationSingleNode);
    return C;
}
// Vanilla sequences animate both Root and Drone around a single-port station origin.
// Use the translations stored in the clip so each aircraft sits on its own physical pad.
FVector ClipOffset(UAnimSequence* Clip,double Time)
{
    if(!Clip || !Clip->GetSkeleton())return FVector::ZeroVector;
    const auto& Bones=Clip->GetSkeleton()->GetReferenceSkeleton();
    int32 Body=Bones.FindBoneIndex(TEXT("Drone"));
    FAnimExtractContext Context(Time);
    FTransform WorldBone=FTransform::Identity;
    for(int32 i=Body;i>=0;i=Bones.GetParentIndex(i))
    {
        FTransform Local;
        Clip->GetBoneTransform(Local,FSkeletonPoseBoneIndex(i),Context,false);
        WorldBone=WorldBone*Local;
    }
    return WorldBone.GetLocation();
}
// Factory update-rate throttling can reuse the previous clip's bones after a seek.
// Evaluate this specific pose immediately and keep the game's normal cruise settings.
void ApplyPose(USkeletalMeshComponent* Mesh)
{
    const bool Throttled=Mesh->bEnableUpdateRateOptimizations;
    Mesh->bEnableUpdateRateOptimizations=false;
    Mesh->TickAnimation(0.f,false);
    Mesh->RefreshBoneTransforms();
    Mesh->bEnableUpdateRateOptimizations=Throttled;
}
void TimePose(USkeletalMeshComponent* Mesh,UAnimSequence* Anim,float Time)
{
    if(!Mesh || !Anim) return;
    auto* Inst=Mesh->GetSingleNodeInstance();
    if(!Inst || Inst->GetCurrentAsset()!=Anim) Mesh->SetAnimation(Anim);
    Mesh->SetPlayRate(0.f);
    Mesh->SetPosition(FMath::Clamp(Time,0.f,Anim->GetPlayLength()),false);
    ApplyPose(Mesh);
}
}
FTransform ASPLogisticsTower::Berth(int32 I) const
{
    const FRotator Rotation(0,90.-I*60.,0);
    return FTransform(Rotation,Rotation.RotateVector(FVector(1800.,0.,2796.45)))*GetActorTransform();
}
void ASPLogisticsTower::InitVisuals()
{
    if(GetNetMode()==NM_DedicatedServer) return;
    const FString Name=TEXT("SK_Berth_")+ModelID();
    auto* Mechanism=LocalAsset<USkeletalMesh>(Name);
    Cycle=LocalAsset<UAnimSequence>(Name+TEXT("_Anim"));
    if(Mechanism)
    {
        for(int32 i=0;i<Bays;i++)
        {
            auto* Part=MovingPart(this,Mechanism);
            Part->SetupAttachment(GetRootComponent());
            Part->SetRelativeRotation(FRotator(0,-60.*i,0));
            Part->RegisterComponent();
            Arms.Add(Part);
            TimePose(Part,Cycle,0.f);
            if(!bLiquid)
            {
                auto* Cargo=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
                Cargo->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Cargo->SetMobility(EComponentMobility::Movable);
                Cargo->SetCanEverAffectNavigation(false);
                Cargo->SetupAttachment(Part,TEXT("load"));
                Cargo->SetVisibility(false);
                Cargo->RegisterComponent();
                Loads.Add(Cargo);
            }
        }
    }
    if(bSender)
    {
        AircraftMesh=DroneAsset<USkeletalMesh>(TEXT("Mesh"),TEXT("SK_DroneTransport_01"));
        Fly=DroneAsset<UAnimSequence>(TEXT("Animation"),TEXT("FlyingIdle_01"));
        Depart=DroneAsset<UAnimSequence>(TEXT("Animation"),TEXT("TakeOff_01"));
        Arrive=DroneAsset<UAnimSequence>(TEXT("Animation"),TEXT("Land_01"));
        RefreshFleet();
    }
}
void ASPLogisticsTower::RefreshFleet()
{
    if(!AircraftMesh) return;
    while(Aircraft.Num()<Fleet.Num())
    {
        const int32 i=Aircraft.Num();
        auto* Machine=MovingPart(this,AircraftMesh);
        Machine->SetWorldTransform(Berth(i));
        Machine->RegisterComponent();
        Aircraft.Add(Machine);
        MoveAircraft(i,Fleet[i],true);
    }
}
void ASPLogisticsTower::SetNearby(bool bNearby)
{
    if(bRangeVisible==bNearby) return;
    bRangeVisible=bNearby;
    for(auto& Part:Arms) Part->SetVisibility(bNearby);
    if(!bNearby) for(auto& Load:Loads) Load->SetVisibility(false);
}
void ASPLogisticsTower::SetArm(int32 Index,float Seconds,TSubclassOf<UFGItemDescriptor> Kind)
{
    if(!bRangeVisible || !Arms.IsValidIndex(Index) || !Cycle) return;
    auto* Arm=Arms[Index].Get();
    const float Frame=DockFrame(Seconds,!bSender);
    const float Position=(Frame-1.f)/24.f;
    if(FMath::Abs(Arm->GetPosition()-Position)>.0001f) TimePose(Arm,Cycle,Position);
    if(!Loads.IsValidIndex(Index)) return;
    auto* Load=Loads[Index].Get();
    const bool Carry=Kind && (bSender?Frame<141.f:(Frame>=130.f && Frame<277.f));
    if(Carry && !Load->IsVisible())
    {
        auto* Package=UFGItemDescriptor::GetItemMesh(Kind);
        if(Package)
        {
            Load->SetStaticMesh(Package);
            const auto Bounds=Package->GetBounds();
            const float S=FMath::Clamp(72.f/FMath::Max(1.f,float(Bounds.BoxExtent.GetMax())),.02f,8.f);
            Load->SetRelativeScale3D(FVector(S));
            Load->SetRelativeLocation(FVector(-Bounds.Origin.X,-Bounds.Origin.Y,Bounds.BoxExtent.Z-Bounds.Origin.Z)*S);
        }
        else Load->SetStaticMesh(nullptr);
    }
    Load->SetVisibility(Carry);
}
FTransform ASPLogisticsTower::Pose(int32 Index,const FSPFlight& Trip) const
{
    const FTransform Home=Berth(Index);
    const FTransform TargetDock(Trip.ArrivalFacing,Trip.Arrival);
    const Step State=Trip.Stage();
    const float T=Progress(Trip.Elapsed,Duration(State,Trip.CruiseSeconds));
    const FVector Up(0,0,LiftHeight);
    if(State==Step::Lift || State==Step::Leave || State==Step::Descend || State==Step::LandHome)
    {
        const bool Rise=State==Step::Lift || State==Step::Leave;
        FTransform At=(State==Step::Lift || State==Step::LandHome)?Home:TargetDock;
        At.AddToTranslation(Up*Smooth(Rise?T:1.f-T));
        return At;
    }
    if(State==Step::Unload) return TargetDock;
    if(State==Step::Outbound || State==Step::Homeward)
    {
        const bool Out=State==Step::Outbound;
        const FVector A=Trip.Departure;
        const FVector B=(Out?TargetDock:Home).GetLocation()+Up;
        const double Z=FMath::Max3(A.Z,B.Z,double(Trip.Height));
        const double D=FVector::Dist2D(A,B);
        const double H1=Z-A.Z,H2=Z-B.Z;
        const double Dist=(D+H1+H2)*T;
        FVector Point;
        if(Dist<H1) Point=A+FVector(0,0,Dist);
        else if(Dist>H1+D) Point=B+FVector(0,0,FMath::Max(0.,H1+H2+D-Dist));
        else
        {
            const double P=(Dist-H1)/FMath::Max(.001,D);
            Point=FMath::Lerp(A,B,P);
            Point.Z=Z;
        }
        const FQuat Heading=FRotator(0,(B-A).Rotation().Yaw,0).Quaternion();
        const float Turn=FMath::Min(.43f,1.45f/FMath::Max(1.f,Trip.CruiseSeconds));
        FQuat Facing=FQuat::Slerp((Out?Home:TargetDock).GetRotation(),Heading,Smooth(T/Turn));
        Facing=FQuat::Slerp(Facing,(Out?TargetDock:Home).GetRotation(),Smooth((T+Turn-1.f)/Turn));
        return FTransform(Facing,Point);
    }
    return Home;
}
void ASPLogisticsTower::MoveAircraft(int32 Index,const FSPFlight& Trip,bool bVisible)
{
    if(!Aircraft.IsValidIndex(Index)) return;
    auto* Plane=Aircraft[Index].Get();
    const bool VisibilityChanged=Plane->IsVisible()!=bVisible;
    if(VisibilityChanged) Plane->SetVisibility(bVisible);
    const auto Stage=Trip.Stage();
    const bool Cruise=Stage==Step::Outbound || Stage==Step::Homeward;
    const bool AutoTick=bVisible && Cruise;
    if(Plane->IsComponentTickEnabled()!=AutoTick) Plane->SetComponentTickEnabled(AutoTick);
    if(!bVisible) return;
    // An empty visitor and a parked aircraft share the same pose. A return trip can
    // finish while hidden, so always restore the home transform when shown again.
    if(!VisibilityChanged && Stage==Step::Park && Plane->GetSingleNodeInstance() &&
        Plane->GetSingleNodeInstance()->GetCurrentAsset()==Depart && Plane->GetPosition()==0.f &&
        Plane->IsBoneHiddenByName(TEXT("cargo"))) return;
    FTransform To=Pose(Index,Trip);
    // Flight-space origin is at the engine cowling. Cargo extends 235 cm below it.
    To.AddToTranslation(FVector(0,0,151.5));
    const float T=Progress(Trip.Elapsed,Duration(Stage,Trip.CruiseSeconds));
    const bool Carry=Trip.Quantity>0 && (Stage!=Step::Load || Trip.Elapsed>5.80f) &&
        (Stage!=Step::Unload || Trip.Elapsed<5.37f) && Stage!=Step::PutBack;
    static const FName CargoBone(TEXT("cargo"));
    if(Carry==Plane->IsBoneHiddenByName(CargoBone))
    {
        if(Carry) Plane->UnHideBoneByName(CargoBone);
        else Plane->HideBoneByName(CargoBone,EPhysBodyOp::PBO_None);
    }
    if(Cruise)
    {
        if(Fly && (!Plane->GetSingleNodeInstance() || Plane->GetSingleNodeInstance()->GetCurrentAsset()!=Fly))
        {
            Plane->SetPlayRate(1.f);
            Plane->PlayAnimation(Fly,true);
            ApplyPose(Plane);
        }
    }
    else
    {
        UAnimSequence* Clip=Depart;
        float Fraction=Carry?.60f:0.f;
        if(Stage==Step::Lift || Stage==Step::Leave)
        {
            // The first half of vanilla takeoff lifts the depot's pallet. We have our own lift.
            Fraction=Carry?.60f+.40f*T:T;
        }
        else if(Stage==Step::LandHome || Stage==Step::Descend)
        {
            Clip=Arrive;
            Fraction=Carry?.34f*T:T;
        }
        if(Clip)
        {
            const float At=Clip->GetPlayLength()*Fraction;
            auto* Instance=Plane->GetSingleNodeInstance();
            const bool Changed=VisibilityChanged || !Instance || Instance->GetCurrentAsset()!=Clip || FMath::Abs(Plane->GetPosition()-At)>.0001f;
            if(Changed) TimePose(Plane,Clip,At);
            To.AddToTranslation(-To.TransformVectorNoScale(ClipOffset(Clip,At)));
        }
    }
    if(!To.Equals(Plane->GetComponentTransform(),.001f)) Plane->SetWorldTransform(To,false,nullptr,ETeleportType::TeleportPhysics);
}
void USixPortNetwork::UpdateVisuals(float Delta)
{
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(!PC || GetWorld()->GetNetMode()==NM_DedicatedServer) return;
    FVector View;
    FRotator ViewAngle;
    PC->GetPlayerViewPoint(View,ViewAngle);
    for(auto& Ref:Towers)
    {
        if(auto* T=Ref.Get())
        {
            const bool Near=FVector::DistSquared(T->GetActorLocation(),View)<FMath::Square(60000.);
            T->SetNearby(Near);
            if(!Near) continue;
            for(int32 i=0;i<T->Docks.Num();i++)
            {
                auto& Bay=T->Docks[i];
                if(Bay.ResetSeconds>0.f) T->SetArm(i,LoadSeconds+RestowSeconds-Bay.ResetSeconds,Bay.Item);
                else if(T->bSender && T->Fleet.IsValidIndex(i) && T->Fleet[i].Stage()==Step::Load)
                {
                    auto& Trip=T->Fleet[i];
                    T->SetArm(i,Trip.Elapsed,Trip.Item);
                }
                else if(T->bSender || !(T->Occupied&(1u<<i))) T->SetArm(i,0.f,nullptr);
            }
        }
    }
    for(auto& Ref:Towers)
    {
        auto* H=Ref.Get();
        if(!H || !H->bSender) continue;
        for(int32 i=0;i<H->Fleet.Num();++i)
        {
            const auto& Trip=H->Fleet[i];
            if(Trip.Stage()==Step::Unload && IsValid(Trip.Destination))
                Trip.Destination->SetArm(Trip.VisitorBay,Trip.Elapsed,Trip.Item);
            const bool Visible=IsAway(Trip.Stage())?
                FVector::DistSquared(H->Pose(i,Trip).GetLocation(),View)<FMath::Square(140000.):H->bRangeVisible;
            H->MoveAircraft(i,Trip,Visible);
        }
    }
}

