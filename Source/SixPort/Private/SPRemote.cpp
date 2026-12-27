#include "SPRemote.h"
#include "SPLogisticsTower.h"
#include "Components/StaticMeshComponent.h"
#include "FGCharacterPlayer.h"
#include "FGPlayerController.h"
#include "FGInventoryLibrary.h"
#include "Net/UnrealNetwork.h"
#include "Resources/FGItemDescriptor.h"

using namespace SPStation;

void USPTowerCommands::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(USPTowerCommands,Registered);
}
void ASPLogisticsTower::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ASPLogisticsTower,StationName);
    DOREPLIFETIME(ASPLogisticsTower,Channel);
    DOREPLIFETIME(ASPLogisticsTower,Target);
    DOREPLIFETIME(ASPLogisticsTower,KindRequested);
    DOREPLIFETIME(ASPLogisticsTower,RemainingKind);
    DOREPLIFETIME(ASPLogisticsTower,OutletFilters);
    DOREPLIFETIME(ASPLogisticsTower,StockRequests);
    DOREPLIFETIME(ASPLogisticsTower,Contents);
    DOREPLIFETIME(ASPLogisticsTower,bStopOrders);
    DOREPLIFETIME(ASPLogisticsTower,Fleet);
    DOREPLIFETIME(ASPLogisticsTower,Docks);
    DOREPLIFETIME(ASPLogisticsTower,ReserveEnergy);
    DOREPLIFETIME(ASPLogisticsTower,Incoming);
    DOREPLIFETIME(ASPLogisticsTower,Occupied);
    DOREPLIFETIME(ASPLogisticsTower,bNeedsFuel);
    DOREPLIFETIME(ASPLogisticsTower,bRemoteOnline);
}

void USPTowerCommands::Submit_Implementation(ASPLogisticsTower* Tower,const FSPTowerEdit& Edit)
{
    auto* PC=GetOwnerPlayerController();
    auto* Player=PC?Cast<AFGCharacterPlayer>(PC->GetPawn()):nullptr;
    if(!IsValid(Player) || !IsValid(Tower) || Player->GetWorld()!=Tower->GetWorld()) return;
    const auto Result=Tower->ApplyEdit(Player,Edit);
    if(Result!=ESPResult::Done) Feedback(Tower,uint8(Result));
}
void USPTowerCommands::Feedback_Implementation(ASPLogisticsTower* Tower,uint8 Result)
{
    if(IsValid(Tower)) Tower->ReportEdit(ESPResult(Result));
}
void ASPLogisticsTower::OnRep_Fleet()
{
    if(HasActorBegunPlay() && bSender) RefreshFleet();
}

ESPResult ASPLogisticsTower::ApplyEdit(AFGCharacterPlayer* Player,const FSPTowerEdit& Edit)
{
    using R=ESPResult;
    using C=ESPControl;
    if(!HasAuthority() || !bOperational || GetIsDismantled() || !IsValid(Player) || Player->GetWorld()!=GetWorld())
        return R::Changed;

    // Measure from the surface, including the upper decks, not the foundation centre.
    if(!Player->IsLocallyControlled() && Structure && Structure->GetStaticMesh() &&
       Structure->Bounds.GetBox().ComputeSquaredDistanceToPoint(Player->GetPawnViewLocation()) >
           FMath::Square(double(Player->GetUseDistance())+600.)) return R::Changed;

    const auto Kind=Edit.Item;
    if(Kind && Kind->HasAnyClassFlags(CLASS_Abstract)) return R::Changed;
    const int32 V=Edit.Value;
    const int32 Slot=Edit.Index;
    auto Inventory=[this,Player](Bin Area)->UFGInventoryComponent* {
        switch(Area) {
        case Bin::Backpack: return Player->GetInventory();
        case Bin::Storage: return Warehouse.Get();
        case Bin::Fuel: return FuelStore.Get();
        default: return nullptr;
        }
    };
    auto Accepts=[this](Bin Area,const FInventoryStack& Stack) {
        if(Area==Bin::Backpack) return true;
        if(!bSender || Stack.Item.HasState()) return false;
        const auto Type=Stack.Item.GetItemClass();
        return Area==Bin::Fuel?Fuels.Contains(Type):(Area==Bin::Storage && !bLiquid && AcceptsCargo(Type));
    };
    auto Perform=[&]()->R {
        switch(Edit.Op) {
        case C::Name:
            StationName=Edit.Text.TrimStartAndEnd().Left(48);
            break;
        case C::Channel:
            if(V<0 || V>9999) return R::Changed;
            if(Channel!=V) {Channel=V;Waiting.Reset();}
            break;
        case C::Pause:
            bStopOrders=V!=0;
            break;
        case C::Recall:
            if(!bSender) return R::Changed;
            RecallAll();
            break;
        case C::Outlet:
            if(!SetOutlet(Slot,Kind)) return R::Changed;
            break;
        case C::Fill:
            if(!FilteredReceiver() || !Kind || !OutletFilters.IsValidIndex(Slot) || OutletFilters[Slot]!=Kind)
                return R::Changed;
            for(int32 I=0;I<OutletFilters.Num();++I)
                if(!OutletFilters[I]) SetOutlet(I,Kind);
            break;
        case C::Target:
            if(bSender || !Kind) return R::Changed;
            if(FilteredReceiver()) {
                auto* Rule=FindRequest(Kind);
                if(!Rule) return R::Changed;
                Rule->Target=FMath::Clamp(V,-1,StockLimit(Kind));
            } else {
                if(Kind!=KindRequested) return R::Changed;
                Target=FMath::Clamp(V,0,StockLimit(Kind));
            }
            break;
        case C::Request:
            if(!bLiquid || !SetRequest(Kind)) return R::Busy;
            break;
        case C::Cancel:
            if(bSender || !bLiquid || KindRequested!=Kind) return R::Changed;
            CancelRequest();
            break;
        case C::Flush:
            if(!bLiquid || OutputKind()!=Kind) return R::Changed;
            ResetTank();
            return KindRequested || Contents>0 ? R::InFlight : R::Flush;
        case C::Sort:
        case C::Split:
        case C::Move: {
            FScopeLock Guard(&StockLock);
            const auto Source=Bin(Edit.Source);
            auto* From=Inventory(Source);
            if(!From || From->IsLocked()) return R::Changed;
            if(Edit.Op==C::Sort) {
                if(Source==Bin::Fuel) return R::Changed;
                From->SortInventory();
                break;
            }
            FInventoryStack St;
            if(!Kind || Slot<0 || Slot>=From->GetSizeLinear() || !From->GetStackFromIndex(Slot,St) ||
               !St.HasItems() || St.Item.GetItemClass()!=Kind) return R::Changed;
            if(Edit.Op==C::Split) {
                if(V<0 || V>=St.NumItems || !From->CanSplitStackAtIdx(Slot)) return R::Split;
                From->SplitStackAtIdx(Slot,V?V:St.NumItems/2);
                break;
            }
            const auto How=Action(Edit.How);
            const Bin End=Bin(Edit.End)==Bin::Auto?(Fuels.Contains(Kind)?Bin::Fuel:Bin::Storage):Bin(Edit.End);
            auto* To=Inventory(End);
            if(From==To && (How!=Action::Drop || V==Slot)) return R::Changed;
            if(From!=To && (!To || !Accepts(End,St))) {
                if(!bSender) return R::Receiver;
                return End==Bin::Fuel?R::Fuel:(bLiquid?R::Pipe:R::Cargo);
            }
            if(!To || To->IsLocked()) return R::Changed;
            if(How==Action::Drop) {
                if(V<0 || V>=To->GetSizeLinear()) return R::Changed;
                FInventoryStack Other;
                const bool Has=To->GetStackFromIndex(V,Other) && Other.HasItems();
                if(From!=To && Has && Other.Item.GetItemClass()!=Kind && !Accepts(Source,Other)) return R::Swap;
                if(!Has && !St.Item.HasState()) {
                    const int32 Added=To->AddStackToIndex(V,St,true,From);
                    if(Added<=0) return R::Space;
                    From->RemoveFromIndex(Slot,Added,To);
                } else if(!UFGInventoryLibrary::MoveInventoryItem(From,Slot,To,V)) return R::Space;
                break;
            }
            if(How!=Action::Stack && How!=Action::All) return R::Changed;
            auto Send=[&](int32 Id,const FInventoryStack& Stack) {
                const int32 Added=To->AddStack(Stack,true);
                if(Added>0) From->RemoveFromIndex(Id,Added,To);
                return Added;
            };
            const int32 Added=Send(Slot,St);
            if(Added<=0) return R::Space;
            if(Added==St.NumItems && How==Action::All) {
                for(int32 I=0;I<From->GetSizeLinear();++I) {
                    FInventoryStack Other;
                    if(I==Slot || !From->GetStackFromIndex(I,Other) || !Other.HasItems() ||
                       Other.Item.GetItemClass()!=Kind || !Accepts(End,Other)) continue;
                    if(Send(I,Other)<Other.NumItems) break;
                }
            }
            break;
        }
        default: return R::Changed;
        }
        return R::Done;
    };
    const auto Result=Perform();
    if(Result==R::Done || Result==R::Flush) {
        FlushNetDormancy();
        ForceNetUpdate();
    }
    return Result;
}
