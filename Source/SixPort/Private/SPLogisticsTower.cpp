#include "SPLogisticsTower.h"
#include "SPText.h"
#include "SPAssets.h"
#include "SixPortNetwork.h"
#include "FGCharacterPlayer.h"
#include "FGFactoryConnectionComponent.h"
#include "FGPipeConnectionFactory.h"
#include "FGPipeSubsystem.h"
#include "FGPipeNetwork.h"
#include "FGPowerConnectionComponent.h"
#include "FGPowerInfoComponent.h"
#include "FGUseableInterface.h"
#include "FGDroneVehicle.h"
#include "Hologram/FGFactoryHologram.h"
#include "Resources/FGItemDescriptor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "UObject/UnrealType.h"
#include "Engine/World.h"

using SixPort::Translate;

namespace
{
template<class Prop,class Value>
void SetSetting(UObject* Obj,const TCHAR* Name,Value V)
{
    if(Prop* P=FindFProperty<Prop>(Obj->GetClass(),Name)) P->SetPropertyValue_InContainer(Obj,V);
}
}
ASPLogisticsTower::ASPLogisticsTower()
{
    if(!GetRootComponent())
    {
        SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("SixPortRoot")));
    }
    Structure=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TowerBody"));
    Structure->SetupAttachment(GetRootComponent());
    Structure->SetMobility(EComponentMobility::Static);
    Structure->SetCollisionProfileName(TEXT("BlockAll"));
    Structure->SetGenerateOverlapEvents(false);
    mHologramClass=AFGFactoryHologram::StaticClass();
    mFactoryTickFunction.bCanEverTick=true;
    mClearanceData.Reset();
    auto Space=[this](double HalfX,double HalfY,double MinZ,double MaxZ,bool Main)
    {
        FFGClearanceData& Box=mClearanceData.AddDefaulted_GetRef();
        const double HalfHeight=(MaxZ-MinZ)*0.5;
        Box.ClearanceBox=FBox(FVector(-HalfX,-HalfY,-HalfHeight),FVector(HalfX,HalfY,HalfHeight));
        Box.RelativeTransform=FTransform(FVector(0,0,MinZ+HalfHeight));
        Box.ExcludeForSnapping=!Main;
    };
    Space(800,800,0,400,true);
    Space(746,746,400,1250,false);
    Space(1480,1480,1250,2100,false);
    Space(1980,2040,2100,3210,false);
    PowerSocket=CreateDefaultSubobject<UFGPowerConnectionComponent>(TEXT("PowerConnection"));
    PowerSocket->SetupAttachment(GetRootComponent());
    // The native wall connector points along +X. Seat it upright on the front ledge.
    PowerHousing=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PowerHousing"));
    PowerHousing->SetupAttachment(GetRootComponent());
    PowerHousing->SetRelativeLocationAndRotation(FVector(545,735,428.),FRotator(90,0,0));
    PowerHousing->SetMobility(EComponentMobility::Static);
    PowerHousing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PowerSocket->SetRelativeLocation(FVector(545,735,516));
    SetSetting<FIntProperty>(PowerSocket,TEXT("mMaxNumConnectionLinks"),1);
    SetSetting<FBoolProperty>(this,TEXT("mIsUseable"),true);
    SetSetting<FFloatProperty>(this,TEXT("mPowerConsumption"),100.f);
    MaxRenderDistance=-1.f;
}
ASPSolidSender::ASPSolidSender(){ InitializeTower(true,false); }
ASPSolidReceiver::ASPSolidReceiver(){ InitializeTower(false,false); }
ASPLiquidSender::ASPLiquidSender(){ InitializeTower(true,true); }
ASPLiquidReceiver::ASPLiquidReceiver(){ InitializeTower(false,true); }

void ASPLogisticsTower::InitializeTower(bool bSupply,bool bFluid)
{
    bSender=bSupply;
    bLiquid=bFluid;
    mDisplayName=bSender?
        (bLiquid?Translate(TEXT("流体发送塔"),TEXT("Fluid Dispatch Tower")):Translate(TEXT("固体发送塔"),TEXT("Solid Dispatch Tower"))):
        (bLiquid?Translate(TEXT("流体接收塔"),TEXT("Fluid Receiving Tower")):Translate(TEXT("固体接收塔"),TEXT("Solid Receiving Tower")));
    if(bLiquid)
        mDescription=bSender?
            Translate(TEXT("自带六架无人机。液体和气体直接接管，一塔一种。正面左侧的独立带口补给燃料。"),TEXT("Includes six drones. Pipe in one liquid or gas. Refuel via the front left belt.")):
            Translate(TEXT("选择一种液体或气体，设置目标库存和频道。六个管口均可出料。"),TEXT("Select one liquid or gas, target stock and channel. All six pipe ports supply it."));
    else mDescription=bSender?
        Translate(TEXT("自带六架无人机。正面左侧接燃料，另外三面进货。自动为同频道的接收塔补货。"),TEXT("Includes six drones. Fuel enters at the front left and cargo on the other three sides. Supplies matching receivers.")):
        Translate(TEXT("在面板选择货物、目标库存和频道。六个泊位独立接货，三个侧面出货。"),TEXT("Select a resource, target stock and channel. Six visitor berths and six output ports."));
    if(!bLiquid)
    {
        Warehouse=CreateDefaultSubobject<UFGInventoryComponent>(TEXT("Warehouse"));
        Warehouse->SetDefaultSize(SixPort::StockSlots);
    }
    auto AddFace=[this](FString Label,FVector P,FRotator R)
    {
        auto* Mesh=CreateDefaultSubobject<UStaticMeshComponent>(FName(*(Label+TEXT("_Housing"))));
        Mesh->SetupAttachment(GetRootComponent());
        // Vanilla sockets face +Y in mesh space. Belt meshes pivot on the floor,
        // roughly 90 cm outside their connection, unlike pipe meshes.
        const bool Pipe=Label.StartsWith(TEXT("Pipe"));
        FVector Offset=R.RotateVector(Pipe?FVector(10,0,0):FVector(90,0,-100));
        Mesh->SetRelativeLocationAndRotation(P+Offset,FRotator(0,R.Yaw-90.,0));
        Mesh->SetMobility(EComponentMobility::Static);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Faces.Add(Mesh);
    };
    auto Belt=[this,AddFace](FString Label,FVector P,FRotator R)
    {
        auto* Port=CreateDefaultSubobject<UFGFactoryConnectionComponent>(FName(*Label));
        Port->SetupAttachment(GetRootComponent());
        Port->SetRelativeLocationAndRotation(P,R);
        Port->SetDirection(bSender?EFactoryConnectionDirection::FCD_INPUT:EFactoryConnectionDirection::FCD_OUTPUT);
        Port->SetConnectorClearance(100.f);
        Port->SetForwardPeekAndGrabToBuildable(!bSender);
        AddFace(Label,P,R);
        return Port;
    };
    // Foundation grid is 100 cm. The straight belt clearance adds another metre,
    // placing both types of spline at the 8 m edge of the foundation footprint.
    for(int32 i=0;i<SixPort::Bays;i++)
    {
        const FRotator R(0,-90.*(i/2),0);
        const FString Label=FString::Printf(TEXT("%s%d"),bLiquid?TEXT("PipeConnection"):TEXT("FactoryConnection"),i);
        FVector P=R.RotateVector(FVector(bLiquid?800.:700.,(i&1)?-400.:400.,bLiquid?175.:100.));
        if(bLiquid)
        {
            auto* Port=CreateDefaultSubobject<UFGPipeConnectionFactory>(FName(*Label));
            Port->SetupAttachment(GetRootComponent());
            Port->SetRelativeLocationAndRotation(P,R);
            Port->SetPipeConnectionType(bSender?EPipeConnectionType::PCT_CONSUMER:EPipeConnectionType::PCT_PRODUCER);
            Port->SetConnectorClearance(0.f);
            SetSetting<FFloatProperty>(Port,TEXT("mFluidBoxVolume"),5.f);
            SetSetting<FBoolProperty>(Port,TEXT("mApplyAdditionalPressure"),!bSender);
            Pipes.Add(Port);
            AddFace(Label,P,R);
        }
        else Belts.Add(Belt(Label,P,R));
    }
    if(bSender)
    {
        FuelStore=CreateDefaultSubobject<UFGInventoryComponent>(TEXT("FuelStore"));
        FuelStore->SetDefaultSize(6);
        FuelInlet=Belt(TEXT("FuelInput"),FVector(-500,700,100),FRotator(0,90,0));
    }
}

FString ASPLogisticsTower::ModelID() const
{
    return bSender?(bLiquid?TEXT("S2"):TEXT("S1")):(bLiquid?TEXT("R2"):TEXT("R1"));
}
void ASPLogisticsTower::PrepareModels()
{
    const FString Name=TEXT("SM_Tower_")+ModelID();
    if(!Structure->GetStaticMesh())
    {
        UStaticMesh* Body=SixPort::BuildAsset<UStaticMesh>(TEXT("/SixPort/Models/"),Name);
        if(Body) Structure->SetStaticMesh(Body);
    }
    if(!PowerHousing->GetStaticMesh())
    {
        PowerHousing->SetStaticMesh(SixPort::BuildAsset<UStaticMesh>(TEXT("/Game/FactoryGame/Buildable/Factory/PowerPoleWall/Mesh/"),TEXT("SM_PowerPoleWall_MK1")));
    }
    for(int32 i=0;i<Faces.Num();++i)
    {
        if(Faces[i]->GetStaticMesh()) continue;
        const FString Part=(bLiquid&&i<SixPort::Bays)?TEXT("SM_Pipe_InPut_01"):(bSender?TEXT("SM_Input_01"):TEXT("SM_Output_01"));
        UStaticMesh* Native=SixPort::BuildAsset<UStaticMesh>(TEXT("/Game/FactoryGame/Buildable/Factory/FactoryInputs/Mesh/"),Part);
        if(Native) Faces[i]->SetStaticMesh(Native);
    }
}
void ASPLogisticsTower::PreRegisterAllComponents()
{
    if(!IsTemplate() && Structure && !IsRunningCommandlet()) PrepareModels();
    Super::PreRegisterAllComponents();
}
void ASPLogisticsTower::BeginPlay()
{
    // Bind ports before the factory starts processing. No changes to any vanilla buildable.
    for(auto& Port:Belts)
    {
        Port->SetInventory(Warehouse);
        Port->SetInventoryAccessIndex(0);
    }
    if(FuelInlet)
    {
        FuelInlet->SetInventory(FuelStore);
        FuelInlet->SetInventoryAccessIndex(0);
    }
    for(auto& Port:Pipes) Port->SetInventoryAccessIndex(0);
    if(GetPowerInfo()) PowerSocket->SetPowerInfo(GetPowerInfo());
    Super::BeginPlay();
    if(GetPowerInfo() && PowerSocket->GetPowerInfo()!=GetPowerInfo()) PowerSocket->SetPowerInfo(GetPowerInfo());
    if(!HasAuthority()) return;
    Docks.SetNum(SixPort::Bays);
    if(bSender)
    {
        // Append only missing planes. Existing indices own the cargo, route and current phase.
        if(Fleet.Num()<SixPort::Bays) Fleet.SetNum(SixPort::Bays);
        LoadFuelTypes();
    }
    if(Warehouse && Warehouse->GetSizeLinear()<SixPort::StockSlots) Warehouse->Resize(SixPort::StockSlots);
    if(FuelStore && FuelStore->GetSizeLinear()<6) FuelStore->Resize(6);
    if(bLiquid) UpdateFluidPorts();
    InitVisuals();
    if(USixPortNetwork* Network=GetWorld()->GetSubsystem<USixPortNetwork>()) Network->Join(this);
    FScopeLock Guard(&StockLock);
    bOperational=true;
}
void ASPLogisticsTower::EndPlay(const EEndPlayReason::Type Reason)
{
    {
        FScopeLock Guard(&StockLock);
        bOperational=false;
    }
    CloseConsole();
    if(GetWorld())
        if(auto* Network=GetWorld()->GetSubsystem<USixPortNetwork>()) Network->Leave(this);
    Super::EndPlay(Reason);
}
bool ASPLogisticsTower::CanProduce_Implementation() const {return true;}
bool ASPLogisticsTower::Running() const
{
    return bOperational && !GetIsDismantled() && HasPower() && !IsProductionPaused();
}
void ASPLogisticsTower::LoadFuelTypes()
{
    if(auto* BP=LoadClass<AFGDroneVehicle>(nullptr,TEXT("/Game/FactoryGame/Buildable/Factory/DroneStation/BP_DroneTransport.BP_DroneTransport_C")))
    {
        const auto* CDO=BP->GetDefaultObject<AFGDroneVehicle>();
        for(const auto& Type:CDO->GetDroneFuelTypes())
            if(Type.Item) Fuels.Add(Type.Item,Type.TravelSpeed>0.f?Type.TravelSpeed:7000.f);
        UE_LOG(LogTemp,Display,TEXT("[SixPort] Vehicle defaults: %d slots, %d fuel classes"),CDO->GetDroneInventorySize(),Fuels.Num());
    }
}
// Every connector needs a valid inventory index. The dispatch side can accept
// different items, while all six receiver outputs draw from the same 72 slots.
bool ASPLogisticsTower::Factory_PeekOutput_Implementation(const UFGFactoryConnectionComponent*,TArray<FInventoryItem>& Items,TSubclassOf<UFGItemDescriptor> Filter) const
{
    FScopeLock Guard(&StockLock);
    const auto Kind=OutputKind();
    if(bSender || !Warehouse || !Kind || (Filter && Kind!=Filter) || !Running() || Warehouse->GetNumItems(Kind)<1) return false;
    Items.Emplace(Kind);
    return true;
}
bool ASPLogisticsTower::Factory_GrabOutput_Implementation(UFGFactoryConnectionComponent*,FInventoryItem& Item,float& Offset,TSubclassOf<UFGItemDescriptor> Filter)
{
    FScopeLock Guard(&StockLock);
    const auto Kind=OutputKind();
    if(bSender || !Warehouse || !Kind || (Filter && Kind!=Filter) || !Running() || Warehouse->GetNumItems(Kind)<1) return false;
    Offset=0.f;
    Item=FInventoryItem(Kind);
    Warehouse->Remove(Kind,1);
    return true;
}
void ASPLogisticsTower::Collect(UFGFactoryConnectionComponent* Port,UFGInventoryComponent* Store,bool bFuel)
{
    if(!Port || !Port->IsConnected()) return;
    UFGFactoryConnectionComponent* Source=Port->GetConnection();
    if(!Source) return;
    TArray<FInventoryItem> Options;
    FInventoryItem Got;
    float Offset=0.f;
    if(!Source->Factory_PeekOutput(Options)) return;
    for(const FInventoryItem& Item:Options)
    {
        const auto Kind=Item.GetItemClass();
        if(!Kind || Item.HasState() || (bFuel ? !Fuels.Contains(Kind) : !AcceptsCargo(Kind))) continue;
        if(!Store->HasEnoughSpaceForItem(Item)) continue;
        if(Source->Factory_GrabOutput(Got,Offset,Kind))
        {
            Store->AddStack(FInventoryStack(Got));
            return;
        }
    }
}
void ASPLogisticsTower::Factory_Tick(float Dt)
{
    Super::Factory_Tick(Dt);
    FScopeLock Guard(&StockLock);
    if(!Running()) return;
    if(bSender)
    {
        Collect(FuelInlet,FuelStore,true);
        for(int32 n=0;n<Belts.Num();n++) Collect(Belts[(FirstInput+n)%Belts.Num()],Warehouse,false);
    }
    for(int32 n=0;n<Pipes.Num();n++)
    {
        UFGPipeConnectionFactory* Port=Pipes[(FirstInput+n)%Pipes.Num()];
        if(!Port->IsConnected()) continue;
        const auto Type=Port->GetFluidDescriptor();
        if(Type && KindRequested && Type!=KindRequested) continue;
        if(bSender && Contents<SixPort::Tank && AcceptsCargo(Type))
        {
            FInventoryStack Pulled;
            if(Port->Factory_PullPipeInput(Dt,Pulled,Type,SixPort::Tank-Contents) && Pulled.HasItems())
            {
                if(!KindRequested) { KindRequested=Type; bUpdateFluids=true; }
                Contents+=Pulled.NumItems;
            }
        }
        else if(!bSender && Contents>0 && Type && Type==OutputKind())
        {
            const int32 Sent=Port->Factory_PushPipeOutput(Dt,FInventoryStack(Contents,Type));
            Contents-=FMath::Clamp(Sent,0,Contents);
            if(!Contents)RemainingKind=nullptr;
        }
    }
    FirstInput=(FirstInput+1)%SixPort::Bays;
}
void ASPLogisticsTower::UpdateFluidPorts()
{
    FScopeLock Guard(&StockLock);
    bUpdateFluids=false;
    if(bSender || !OutputKind() || Contents<=0) return;
    auto* Subsystem=AFGPipeSubsystem::Get(GetWorld());
    if(!Subsystem) return;
    for(auto& Port:Pipes)
    {
        if(!Port->IsConnected()) continue;
        // A newly built line must be primed through its network, never by
        // changing the descriptor on just one end of the pipe.
        const int32 Id=Port->GetPipeNetworkID();
        auto* Network=Subsystem->FindPipeNetwork(Id);
        if(Network && !Network->GetFluidDescriptor())
            Subsystem->TrySetNetworkFluidDescriptor(Id,OutputKind());
    }
}

int32 ASPLogisticsTower::StockLimit(TSubclassOf<UFGItemDescriptor> Kind) const
{
    if(bLiquid) return SixPort::Tank;
    return Kind?SixPort::StorageLimit(false,UFGItemDescriptor::GetStackSize(Kind)):0;
}
int32 ASPLogisticsTower::StockOf(TSubclassOf<UFGItemDescriptor> Kind) const
{
    FScopeLock Guard(&StockLock);
    if(!Kind) return 0;
    return bLiquid?(Kind==OutputKind()?Contents:0):Warehouse->GetNumItems(Kind);
}
bool ASPLogisticsTower::AcceptsCargo(TSubclassOf<UFGItemDescriptor> Kind) const
{
    if(!Kind) return false;
    const auto Form=UFGItemDescriptor::GetForm(Kind);
    if(!bLiquid) return Form==EResourceForm::RF_SOLID;
    return Form==EResourceForm::RF_LIQUID || Form==EResourceForm::RF_GAS;
}
bool ASPLogisticsTower::SetRequest(TSubclassOf<UFGItemDescriptor> Kind)
{
    if(bSender || Occupied || Incoming || !AcceptsCargo(Kind)) return false;
    FScopeLock Guard(&StockLock);
    if(Kind!=RemainingKind && (Contents>0 || (Warehouse && !Warehouse->IsEmpty()))) return false;
    if(bLiquid)
        for(auto& Port:Pipes)
            if(Port->IsConnected() && Port->GetFluidDescriptor() && Port->GetFluidDescriptor()!=Kind) return false;
    RemainingKind=nullptr;
    KindRequested=Kind;
    Target=StockLimit(Kind);
    bUpdateFluids=bLiquid;
    return true;
}
void ASPLogisticsTower::CancelRequest()
{
    if(bSender || !KindRequested || !HasAuthority())return;
    if(auto* Network=GetWorld()->GetSubsystem<USixPortNetwork>())Network->RecallDeliveriesTo(this);
    FScopeLock Guard(&StockLock);
    if(Contents>0 || (Warehouse && !Warehouse->IsEmpty()))RemainingKind=KindRequested;
    KindRequested=nullptr;
    Target=0;
}
void ASPLogisticsTower::ResetTank()
{
    if(!bLiquid || Occupied || Incoming) return;
    for(auto& Trip:Fleet) if(Trip.Quantity>0) return;
    FScopeLock Guard(&StockLock);
    Contents=0;
    RemainingKind=nullptr;
    KindRequested=nullptr;
    Target=0;
    bUpdateFluids=true;
}
int32 ASPLogisticsTower::Deposit(TSubclassOf<UFGItemDescriptor> Kind,int32 Amount)
{
    if(!Kind || Amount<=0) return 0;
    FScopeLock Guard(&StockLock);
    if((!bSender||bLiquid) && KindRequested!=Kind) return 0;
    if(!bLiquid) return Warehouse->AddStack(FInventoryStack(Amount,Kind),true);
    const int32 Added=FMath::Min(Amount,SixPort::Tank-Contents);
    Contents+=Added;
    return Added;
}
bool ASPLogisticsTower::LoadOrder(TSubclassOf<UFGItemDescriptor> Kind,int32 Amount,double Meters,float& Speed)
{
    FScopeLock Guard(&StockLock);
    if(!Running() || !bSender || bStopOrders || Amount<=0) return false;
    if(bLiquid?(Kind!=KindRequested || Amount>Contents):Warehouse->GetNumItems(Kind)<Amount) return false;
    const double Energy=24000.+12.*Meters;
    if(ReserveEnergy<Energy)
    {
        TSubclassOf<UFGItemDescriptor> Use;
        int32 Need=0;
        float BestSpeed=0.f;
        for(const auto& Pair:Fuels)
        {
            if(Pair.Value<=BestSpeed) continue;
            const double MJ=UFGItemDescriptor::GetEnergyValue(Pair.Key);
            int32 Count=SixPort::FuelUnits(Meters,24000.-ReserveEnergy,6.,MJ);
            if(Count<=0 || FuelStore->GetNumItems(Pair.Key)<Count) continue;
            Use=Pair.Key;
            Need=Count;
            BestSpeed=Pair.Value;
        }
        if(!Use){bNeedsFuel=true;return false;}
        FuelStore->Remove(Use,Need);
        ReserveEnergy+=Need*double(UFGItemDescriptor::GetEnergyValue(Use));
        ReserveSpeed=BestSpeed;
    }
    bNeedsFuel=false;
    Speed=ReserveSpeed;
    ReserveEnergy-=Energy;
    if(bLiquid) Contents-=Amount;
    else Warehouse->Remove(Kind,Amount);
    return true;
}
void ASPLogisticsTower::RecallAll()
{
    bStopOrders=true;
    for(int32 i=0;i<Fleet.Num();i++) CancelFlight(i);
}
bool ASPLogisticsTower::CanDismantle_Implementation() const
{
    for(const auto& Trip:Fleet) if(SixPort::IsAway(Trip.Stage()) || Trip.Quantity>0) return false;
    return Super::CanDismantle_Implementation();
}
void ASPLogisticsTower::GetDismantleInventoryReturns(TArray<FInventoryStack>& Refund) const
{
    FScopeLock Guard(&StockLock);
    Super::GetDismantleInventoryReturns(Refund);
    // Paid drones from earlier saves keep their original refund. Built-in aircraft add none.
    Refund.Append(AircraftRefund);
}
void ASPLogisticsTower::UpdateUseState_Implementation(AFGCharacterPlayer*,const FVector&,UPrimitiveComponent*,FUseState& State)
{
    State.SetUseState(UFGUseState_Valid::StaticClass());
}
FText ASPLogisticsTower::GetLookAtDecription_Implementation(AFGCharacterPlayer*,const FUseState&) const
{
    return StationName.IsEmpty()?mDisplayName:FText::FromString(StationName);
}
void ASPLogisticsTower::OnUse_Implementation(AFGCharacterPlayer* Player,const FUseState&)
{
    if(Player && Player->IsLocallyControlled() && HasAuthority()) OpenConsole(Player);
}

