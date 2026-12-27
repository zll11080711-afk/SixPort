#include "SixPortNetwork.h"
#include "SPLogisticsTower.h"
#include "Resources/FGItemDescriptor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Modules/ModuleManager.h"

using namespace SixPort;

bool USixPortNetwork::ShouldCreateSubsystem(UObject* Outer) const
{
    return FModuleManager::Get().IsModuleLoaded(TEXT("SixPort")) && Super::ShouldCreateSubsystem(Outer);
}
TStatId USixPortNetwork::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(USixPortNetwork,STATGROUP_Tickables);
}
bool USixPortNetwork::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type==EWorldType::Game || Type==EWorldType::PIE;
}
void USixPortNetwork::Join(ASPLogisticsTower* Tower)
{
    Towers.AddUnique(TWeakObjectPtr<ASPLogisticsTower>(Tower));
}
void USixPortNetwork::Leave(ASPLogisticsTower* Tower)
{
    if(Towers.Remove(TWeakObjectPtr<ASPLogisticsTower>(Tower)))
        OrderDelay=0.f; // Drop reservations made by this tower on the next network tick.
}
void USixPortNetwork::RecallDeliveriesTo(ASPLogisticsTower* Receiver,TSubclassOf<UFGItemDescriptor> Only)
{
    for(const auto& Entry:Towers)
    {
        auto* Home=Entry.Get();
        if(!Home || !Home->bSender)continue;
        for(int32 i=0;i<Home->Fleet.Num();++i)
            if(Home->Fleet[i].Destination.Get()==Receiver && (!Only || Home->Fleet[i].Item==Only)) Home->CancelFlight(i);
    }
    Receiver->Incoming=0;
    for(auto& Rule:Receiver->StockRequests)
    {
        if(!Only || Only==Rule.Item) Rule.Incoming=0;
        Receiver->Incoming+=Rule.Incoming;
    }
}
namespace
{
constexpr double Clearance=3000.;
float TravelSeconds(const FVector& Start,const FVector& End,float Z,float Speed)
{
    const double Rise=FMath::Max(0.,Z-Start.Z)+FMath::Max(0.,Z-End.Z);
    return FMath::Max(2.f,float((FVector::Dist2D(Start,End)+Rise)/FMath::Max(500.f,Speed)));
}
}
void ASPLogisticsTower::CancelFlight(int32 Index)
{
    FSPFlight& Trip=Fleet[Index];
    const auto Stage=Trip.Stage();
    if(Trip.bRecalled || !CanRecall(Stage)) return;
    const FTransform Where=Pose(Index,Trip);
    Trip.bRecalled=true;
    const auto NextStage=Recall(Stage);
    if(NextStage==Step::Homeward)
    {
        Trip.Departure=Where.GetLocation();
        const FVector End=Berth(Index).GetLocation()+FVector(0,0,Clearance);
        Trip.CruiseSeconds=TravelSeconds(Trip.Departure,End,Trip.Height,Trip.Speed);
    }
    else if(NextStage==Step::Leave)
    {
        Trip.Arrival=Where.GetLocation();
        Trip.ArrivalFacing=Where.Rotator();
    }
    Trip.Begin(NextStage);
}
void USixPortNetwork::Tick(float Delta)
{
    if(Delta<=0.f || Towers.IsEmpty()) return;
    if(GetWorld()->GetNetMode()==NM_Client)
    {
        // Local interpolation only. A stage transition, stock change or
        // reservation must always come from the authoritative scheduler.
        for(const auto& Ref:Towers) if(auto* T=Ref.Get())
        {
            if(T->bRemoteOnline)
                for(auto& Bay:T->Docks) Bay.ResetSeconds=FMath::Max(0.f,Bay.ResetSeconds-Delta);
            for(auto& Trip:T->Fleet)
            {
                const auto Stage=Trip.Stage();
                if(!IsAway(Stage) || (NeedsHomePower(Stage) && !T->bRemoteOnline && Trip.Quantity>0)) continue;
                if(NeedsReceiverPower(Stage) && (!IsValid(Trip.Destination) || !Trip.Destination->bRemoteOnline)) continue;
                Trip.Elapsed=FMath::Min(Trip.Elapsed+Delta,Duration(Stage,Trip.CruiseSeconds));
            }
        }
        UpdateVisuals(Delta);
        return;
    }
    Clock+=Delta;
    for(auto& Entry:Towers)
    {
        auto* T=Entry.Get();
        if(!T) continue;
        if(T->bUpdateFluids) T->UpdateFluidPorts();
        for(auto& Bay:T->Docks)
            if(Bay.ResetSeconds>0.f && T->Running())
            {
                Bay.ResetSeconds=FMath::Max(0.f,Bay.ResetSeconds-Delta);
                if(Bay.ResetSeconds<=0.f) Bay.Item=nullptr;
            }
        for(int32 i=0;i<T->Fleet.Num();++i)
            if(IsAway(T->Fleet[i].Stage())) UpdateFlight(*T,i,Delta);
    }
    OrderDelay-=Delta;
    if(OrderDelay<=0.f)
    {
        OrderDelay=.5f;
        Schedule();
    }
    UpdateVisuals(Delta);
}
void USixPortNetwork::UpdateFlight(ASPLogisticsTower& Home,int32 Index,float Delta)
{
    FSPFlight& Trip=Home.Fleet[Index];
    auto Stage=Trip.Stage();
    ASPLogisticsTower* Dest=Trip.Destination.Get();
    bool Valid=IsValid(Dest) && Dest->Docks.IsValidIndex(Trip.VisitorBay);
    if(!Trip.bRecalled && CanRecall(Stage) && (!Valid || !Dest->HasRequest(Trip.Item) || Dest->IsActorBeingDestroyed() || Dest->GetIsDismantled()))
    {
        Home.CancelFlight(Index);
        Stage=Trip.Stage();
    }
    if(!Valid) Trip.Destination=nullptr;
    if(NeedsHomePower(Stage) && !Home.Running() && Trip.Quantity>0) return;
    if(NeedsReceiverPower(Stage) && (!Valid || !Dest->Running())) return;
    Trip.Elapsed+=Delta;
    if(Trip.Elapsed<Duration(Stage,Trip.CruiseSeconds)) return;
    if(Stage==Step::PutBack)
    {
        if(Trip.Quantity>0) Trip.Quantity-=Home.Deposit(Trip.Item,Trip.Quantity);
        if(Trip.Quantity>0){Trip.Elapsed=-.5f;return;}
        Trip=FSPFlight{};
        return;
    }
    if(Stage==Step::Load)
    {
        Home.Docks[Index].ResetSeconds=RestowSeconds;
        Home.Docks[Index].Item=Trip.Item;
    }
    if(Stage==Step::Lift)
    {
        Trip.Departure=Home.Berth(Index).GetLocation()+FVector(0,0,Clearance);
        Trip.CruiseSeconds=TravelSeconds(Trip.Departure,Trip.Arrival+FVector(0,0,Clearance),Trip.Height,Trip.Speed);
    }
    if(Stage==Step::Unload)
    {
        const int32 Stored=Dest->Deposit(Trip.Item,Trip.Quantity);
        Trip.Quantity-=Stored;
        Dest->Docks[Trip.VisitorBay].ResetSeconds=RestowSeconds;
        Dest->Docks[Trip.VisitorBay].Item=Trip.Item;
        Dest->Incoming=FMath::Max(0,Dest->Incoming-Stored);
        if(auto* Rule=Dest->FindRequest(Trip.Item)) Rule->Incoming=FMath::Max(0,Rule->Incoming-Stored);
    }
    if(Stage==Step::Leave)
    {
        Trip.Departure=Trip.Arrival+FVector(0,0,Clearance);
        const FVector End=Home.Berth(Index).GetLocation()+FVector(0,0,Clearance);
        Trip.CruiseSeconds=TravelSeconds(Trip.Departure,End,Trip.Height,Trip.Speed);
        Trip.Destination=nullptr;
    }
    Trip.Begin(Next(Stage));
}

void USixPortNetwork::Schedule()
{
    // Rebuild the short reservation list from the actual flights. This also restores it on loading a save.
    Towers.RemoveAllSwap([](const auto& Ref){return !Ref.IsValid();});
    TArray<ASPLogisticsTower*> Senders,Receivers;
    for(auto& Ref:Towers)
    {
        auto* T=Ref.Get();
        T->bRemoteOnline=T->Running();
        if(T->bSender) Senders.Add(T);
        else
        {
            if(T->bLiquid) T->UpdateFluidPorts();
            T->Incoming=0;
            T->Occupied=0;
            for(int32 i=0;i<T->Docks.Num();i++)
                if(T->Docks[i].ResetSeconds>0.f) T->Occupied|=1u<<i;
            for(auto& Rule:T->StockRequests) Rule.Incoming=0;
            if(T->KindRequested || !T->StockRequests.IsEmpty()) Receivers.Add(T);
        }
    }
    for(auto* Home:Senders)
        for(const auto& Trip:Home->Fleet)
        {
            auto* R=Trip.Destination.Get();
            if(!IsValid(R) || !R->Docks.IsValidIndex(Trip.VisitorBay)) continue;
            if(HoldsDestination(Trip.Stage())) R->Occupied|=1u<<Trip.VisitorBay;
            if(HasIncoming(Trip.Stage()))
            {
                R->Incoming+=Trip.Quantity;
                if(auto* Rule=R->FindRequest(Trip.Item)) Rule->Incoming+=Trip.Quantity;
            }
        }

    // Goods have individual targets. The landing pads and empty warehouse slots
    // belong to the tower, so every booking is visible to all of its goods.
    struct FOrder : Demand
    {
        ASPLogisticsTower* Tower;
        TSubclassOf<UFGItemDescriptor> Kind;
        FSPStockRequest* Rule;
        SlotBudget Slots;
        int32* Free;
    };
    TArray<FOrder> Requests;
    TArray<int32> FreeSlots;
    FreeSlots.SetNumZeroed(Receivers.Num());
    int32 ReceiverIndex=0;
    for(auto* Dest:Receivers)
    {
        int32& Free=FreeSlots[ReceiverIndex++];
        if(!Dest->Running() || Dest->bStopOrders) continue;
        auto AddOrder=[&](TSubclassOf<UFGItemDescriptor> Kind,FSPStockRequest* Rule)
        {
            auto& D=Requests.AddDefaulted_GetRef();
            D.Tower=Dest;
            D.Kind=Kind;
            D.Rule=Rule;
            D.Free=&Free;
            D.Channel=Dest->Channel;
            D.Liquid=Dest->bLiquid;
            D.Item=reinterpret_cast<std::uintptr_t>(Kind.Get());
            D.Capacity=Dest->StockLimit(Kind);
            D.Target=Rule?Rule->Goal(D.Capacity):Dest->Target;
            D.Incoming=Rule?Rule->Incoming:Dest->Incoming;
            D.LastService=Rule?Rule->LastServed:Dest->LastServed;
            if(Rule) D.Slots.Stack=FMath::Clamp(int32(UFGItemDescriptor::GetStackSize(Kind)),1,10000000);
            else D.Stored=Dest->StockOf(Kind);
        };
        if(Dest->bLiquid)
        {
            AddOrder(Dest->KindRequested,nullptr);
            continue;
        }
        const int32 First=Requests.Num();
        for(auto& Rule:Dest->StockRequests) if(Rule.Item) AddOrder(Rule.Item,&Rule);
        FScopeLock Guard(&Dest->StockLock);
        const int32 Count=Dest->Warehouse->GetSizeLinear();
        for(int32 i=0;i<Count;++i)
        {
            FInventoryStack Stack;
            if(!Dest->Warehouse->GetStackFromIndex(i,Stack) || !Stack.HasItems()) { ++Free; continue; }
            for(int32 r=First;r<Requests.Num();++r)
            {
                auto& D=Requests[r];
                if(D.Kind!=Stack.Item.GetItemClass()) continue;
                D.Stored+=Stack.NumItems;
                D.Slots.Partial+=Max0(D.Slots.Stack-Stack.NumItems);
                break;
            }
        }
        for(int32 r=First;r<Requests.Num();++r) Requests[r].Slots.Reserve(Requests[r].Incoming,Free);
    }
    // Rotate who gets first choice of a newly free receiver.
    if(Senders.IsEmpty()) return;
    Round=(Round+1)%Senders.Num();
    for(int32 s=0;s<Senders.Num();s++)
    {
        auto* H=Senders[(s+Round)%Senders.Num()];
        if(!H->Running() || H->bStopOrders || H->Fleet.IsEmpty()) continue;
        TMap<TSubclassOf<UFGItemDescriptor>,Offer> Goods;
        for(int32 r=0;r<Requests.Num();r++)
        {
            const auto& D=Requests[r];
            auto Item=D.Kind;
            if(!D.Enabled || D.Liquid!=H->bLiquid || D.Channel!=H->Channel || D.Missing()<=0 || Goods.Contains(Item)) continue;
            const int32 Have=H->StockOf(Item);
            if(Have<=0) continue;
            const int32 Stack=H->bLiquid?1:UFGItemDescriptor::GetStackSize(Item);
            const double Since=H->Waiting.FindOrAdd(Item,Clock);
            Goods.Add(Item,Offer{D.Channel,D.Liquid,D.Item,Have,Stack,Clock-Since});
        }
        for(auto It=H->Waiting.CreateIterator();It;++It) if(!Goods.Contains(It.Key())) It.RemoveCurrent();
        if(Goods.IsEmpty()) {H->bNeedsFuel=false;continue;}
        for(int32 i=0;i<H->Fleet.Num();i++)
        {
            auto& Plane=H->Fleet[i];
            if(Plane.Stage()!=Step::Park || H->Docks[i].ResetSeconds>0.f) continue;
            Match Best;
            for(int32 r=0;r<Requests.Num();r++)
            {
                auto& D=Requests[r];
                auto* Dest=D.Tower;
                const auto* Stock=Goods.Find(D.Kind);
                if(!Stock) continue;
                D.Busy=Dest->Occupied;
                if(D.Rule) D.Capacity=D.Stored+D.Incoming+D.Slots.Space(*D.Free);
                auto Bid=Quote(*Stock,D,r,FVector::Dist2D(H->GetActorLocation(),Dest->GetActorLocation())*.01);
                if(Better(Bid,Best)) Best=Bid;
            }
            if(!Best) break;
            auto& Request=Requests[Best.Destination];
            auto* Dest=Request.Tower;
            auto Item=Request.Kind;
            if(!H->LoadOrder(Item,Best.Quantity,Best.Meters,Plane.Speed)) break;
            Book(Request,Best,++Ticket);
            Dest->Occupied=Request.Busy;
            Dest->Incoming+=Best.Quantity;
            if(Request.Rule)
            {
                Request.Slots.Reserve(Best.Quantity,*Request.Free);
                Request.Rule->Incoming=Request.Incoming;
                Request.Rule->LastServed=Ticket;
            }
            else Dest->LastServed=Ticket;
            auto& Stock=Goods.FindChecked(Item);
            Stock.Available-=Best.Quantity;
            if(Stock.Available==0) H->Waiting.Remove(Item);
            Plane.Item=Item;
            Plane.Quantity=Best.Quantity;
            Plane.Destination=Dest;
            Plane.VisitorBay=Best.Bay;
            const FTransform Dock=Dest->Berth(Best.Bay);
            Plane.Arrival=Dock.GetLocation();
            Plane.ArrivalFacing=Dock.Rotator();
            // The landing pad is reserved. Airborne paths are free to cross.
            Plane.Height=float(FMath::Max(H->Berth(i).GetLocation().Z,Plane.Arrival.Z)+Clearance);
            Plane.Begin(Step::Load);
        }
    }
}

