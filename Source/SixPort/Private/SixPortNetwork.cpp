#include "SixPortNetwork.h"
#include "SPLogisticsTower.h"
#include "Resources/FGItemDescriptor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

using namespace SixPort;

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
    Towers.Remove(TWeakObjectPtr<ASPLogisticsTower>(Tower));
}
void USixPortNetwork::RecallDeliveriesTo(ASPLogisticsTower* Receiver)
{
    for(const auto& Entry:Towers)
    {
        auto* Home=Entry.Get();
        if(!Home || !Home->bSender)continue;
        for(int32 i=0;i<Home->Fleet.Num();++i)
            if(Home->Fleet[i].Destination.Get()==Receiver)Home->CancelFlight(i);
    }
    Receiver->Incoming=0;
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
    if(!Trip.bRecalled && CanRecall(Stage) && (!Valid || Dest->KindRequested!=Trip.Item || Dest->IsActorBeingDestroyed() || Dest->GetIsDismantled()))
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
        if(T->bSender) Senders.Add(T);
        else
        {
            if(T->bLiquid) T->UpdateFluidPorts();
            T->Incoming=0;
            T->Occupied=0;
            for(int32 i=0;i<T->Docks.Num();i++)
                if(T->Docks[i].ResetSeconds>0.f) T->Occupied|=1u<<i;
            if(T->KindRequested) Receivers.Add(T);
        }
    }
    for(auto* Home:Senders)
        for(const auto& Trip:Home->Fleet)
        {
            auto* R=Trip.Destination.Get();
            if(!IsValid(R) || !R->Docks.IsValidIndex(Trip.VisitorBay)) continue;
            if(HoldsDestination(Trip.Stage())) R->Occupied|=1u<<Trip.VisitorBay;
            if(HasIncoming(Trip.Stage())) R->Incoming+=Trip.Quantity;
        }

    TArray<Demand> Requests;
    for(auto* Dest:Receivers)
    {
        Demand D;
        D.Channel=Dest->Channel;
        D.Liquid=Dest->bLiquid;
        D.Item=reinterpret_cast<std::uintptr_t>(Dest->KindRequested.Get());
        D.Target=Dest->Target;
        D.Stored=Dest->StockOf(Dest->KindRequested);
        D.Incoming=Dest->Incoming;
        D.Capacity=Dest->StockLimit(Dest->KindRequested);
        D.Enabled=Dest->Running() && !Dest->bStopOrders;
        D.Busy=Dest->Occupied;
        D.LastService=Dest->LastServed;
        Requests.Add(D);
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
            auto Item=Receivers[r]->KindRequested;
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
                auto* Dest=Receivers[r];
                const auto* Stock=Goods.Find(Dest->KindRequested);
                if(!Stock) continue;
                auto Bid=Quote(*Stock,Requests[r],r,FVector::Dist2D(H->GetActorLocation(),Dest->GetActorLocation())*.01);
                if(Better(Bid,Best)) Best=Bid;
            }
            if(!Best) break;
            auto* Dest=Receivers[Best.Destination];
            auto Item=Dest->KindRequested;
            if(!H->LoadOrder(Item,Best.Quantity,Best.Meters,Plane.Speed)) break;
            auto& Request=Requests[Best.Destination];
            Book(Request,Best,++Ticket);
            Dest->Occupied=Request.Busy;
            Dest->Incoming=Request.Incoming;
            Dest->LastServed=Ticket;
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

