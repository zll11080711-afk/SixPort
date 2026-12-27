#pragma once
#include "CoreMinimal.h"
#include "Buildables/FGBuildableFactory.h"
#include "FGInventoryComponent.h"
#include "SPDispatch.h"
#include "SPRemote.h"
#include "SPLogisticsTower.generated.h"

class ASPLogisticsTower;
class UFGFactoryConnectionComponent;
class UFGPipeConnectionFactory;
class UFGPowerConnectionComponent;
class UFGItemDescriptor;
class USkeletalMesh;
class USkeletalMeshComponent;
class UAnimSequence;
class UStaticMeshComponent;
class USixPortNetwork;
class SSPConsole;

USTRUCT()
struct SIXPORT_API FSPFlight
{
    GENERATED_BODY()

    UPROPERTY(SaveGame) TObjectPtr<ASPLogisticsTower> Destination;
    UPROPERTY(SaveGame) TSubclassOf<UFGItemDescriptor> Item;
    UPROPERTY(SaveGame) int32 Quantity = 0;
    UPROPERTY(SaveGame) int32 VisitorBay = -1;
    UPROPERTY(SaveGame) uint8 Phase = 0;
    UPROPERTY(SaveGame) float Elapsed = 0.f;
    UPROPERTY(SaveGame) float Speed = 7000.f;
    UPROPERTY(SaveGame) float CruiseSeconds = 0.f;
    UPROPERTY(SaveGame) FVector Departure = FVector::ZeroVector;
    UPROPERTY(SaveGame) FVector Arrival = FVector::ZeroVector;
    UPROPERTY(SaveGame) FRotator ArrivalFacing = FRotator::ZeroRotator;
    UPROPERTY(SaveGame) float Height = 0.f;
    UPROPERTY(SaveGame) bool bRecalled = false;
    SixPort::Step Stage() const { return static_cast<SixPort::Step>(Phase); }
    void Begin(SixPort::Step Value) { Phase=static_cast<uint8>(Value); Elapsed=0.f; }
};

USTRUCT()
struct SIXPORT_API FSPServiceBay
{
    GENERATED_BODY()
    // A departing visitor need not wait for the fork to retract.
    UPROPERTY(SaveGame) float ResetSeconds = 0.f;
    UPROPERTY(SaveGame) TSubclassOf<UFGItemDescriptor> Item;
};

// One request per distinct cargo. Several belt filters can share this request.
USTRUCT()
struct SIXPORT_API FSPStockRequest
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) TSubclassOf<UFGItemDescriptor> Item;
    UPROPERTY(SaveGame) int32 Target = -1; // -1 follows the available share, 0 drains only.
    UPROPERTY(Transient) int32 Incoming = 0;
    uint32 LastServed = 0;
    int32 Goal(int32 Limit) const { return Target<0?Limit:FMath::Min(Target,Limit); }
};

UCLASS(Abstract, NotBlueprintable)
class SIXPORT_API ASPLogisticsTower : public AFGBuildableFactory
{
    GENERATED_BODY()
public:
    ASPLogisticsTower();
    void InitializeTower(bool bSupply, bool bFluid);
    void RefreshLabels();
    void PrepareModels();
    virtual void PreRegisterAllComponents() override;
    virtual void BeginPlay() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    UFUNCTION() void OnRep_Fleet();
    ESPResult ApplyEdit(AFGCharacterPlayer* Player,const FSPTowerEdit& Edit);
    void ReportEdit(ESPResult Result);
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Factory_Tick(float DeltaSeconds) override;
    virtual bool Factory_PeekOutput_Implementation(const UFGFactoryConnectionComponent* Port,TArray<FInventoryItem>& Items,TSubclassOf<UFGItemDescriptor> Filter) const override;
    virtual bool Factory_GrabOutput_Implementation(UFGFactoryConnectionComponent* Port,FInventoryItem& Item,float& Offset,TSubclassOf<UFGItemDescriptor> Filter) override;
    virtual bool CanProduce_Implementation() const override;
    virtual void Dismantle_Implementation() override;
    virtual FText GetDismantleDisplayName_Implementation(AFGCharacterPlayer* Player) const override;
    virtual void GetDismantleInventoryReturns(TArray<FInventoryStack>& Refund) const override;
    virtual void UpdateUseState_Implementation(AFGCharacterPlayer* Player,const FVector& Point,UPrimitiveComponent* Hit,FUseState& State) override;
    virtual FText GetLookAtDecription_Implementation(AFGCharacterPlayer* Player,const FUseState& State) const override;
    virtual bool IsUseable_Implementation() const override { return true; }
    virtual void OnUse_Implementation(AFGCharacterPlayer* Player,const FUseState& State) override;
    bool IsSupply() const { return bSender; }
    bool IsFluid() const { return bLiquid; }
    bool Running() const;
    FString ModelID() const;
    int32 StockOf(TSubclassOf<UFGItemDescriptor> Kind) const;
    int32 StockLimit(TSubclassOf<UFGItemDescriptor> Kind) const;
    bool AcceptsCargo(TSubclassOf<UFGItemDescriptor> Kind) const;
    bool SetRequest(TSubclassOf<UFGItemDescriptor> Kind);
    void CancelRequest();
    bool SetOutlet(int32 Index,TSubclassOf<UFGItemDescriptor> Kind);
    void RecallAll();
    void OpenConsole(AFGCharacterPlayer* Player);
    void CloseConsole();
    void ResetTank();
    FTransform Berth(int32 Index) const;

private:
    friend class USixPortNetwork;
    friend class SSPConsole;
    UPROPERTY() bool bSender = false;
    // Existing S2/R2 classes and flags also represent gases, keeping v0.1 saves intact.
    UPROPERTY() bool bLiquid = false;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Structure;
    UPROPERTY() TObjectPtr<UFGInventoryComponent> Warehouse;
    UPROPERTY() TObjectPtr<UFGInventoryComponent> FuelStore;
    UPROPERTY() TObjectPtr<UFGFactoryConnectionComponent> FuelInlet;
    UPROPERTY() TObjectPtr<UFGPowerConnectionComponent> PowerSocket;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> PowerHousing;
    UPROPERTY() TArray<TObjectPtr<UFGFactoryConnectionComponent>> Belts;
    UPROPERTY() TArray<TObjectPtr<UFGPipeConnectionFactory>> Pipes;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Faces;
    UPROPERTY(SaveGame,Replicated) FString StationName;
    UPROPERTY(SaveGame,Replicated) int32 Channel = 0;
    UPROPERTY(SaveGame,Replicated) int32 Target = 0;
    UPROPERTY(SaveGame,Replicated) TSubclassOf<UFGItemDescriptor> KindRequested;
    // A cancelled order can still have stock to send down its belt or pipe.
    UPROPERTY(SaveGame,Replicated) TSubclassOf<UFGItemDescriptor> RemainingKind;
    UPROPERTY(SaveGame,Replicated) TArray<TSubclassOf<UFGItemDescriptor>> OutletFilters;
    UPROPERTY(SaveGame,Replicated) TArray<FSPStockRequest> StockRequests;
    bool FilteredReceiver() const { return !bSender && !bLiquid; }
    TSubclassOf<UFGItemDescriptor> OutletItem(const UFGFactoryConnectionComponent* Port) const;
    FSPStockRequest* FindRequest(TSubclassOf<UFGItemDescriptor> Kind);
    bool HasRequest(TSubclassOf<UFGItemDescriptor> Kind) const;
    TSubclassOf<UFGItemDescriptor> OutputKind() const
    {
        return KindRequested?KindRequested:RemainingKind;
    }
    UPROPERTY(SaveGame,Replicated) int32 Contents = 0;
    UPROPERTY(SaveGame,Replicated) bool bStopOrders = false;
    UPROPERTY(SaveGame,ReplicatedUsing=OnRep_Fleet) TArray<FSPFlight> Fleet;
    UPROPERTY(SaveGame,Replicated) TArray<FSPServiceBay> Docks;
    UPROPERTY(SaveGame) TArray<FInventoryStack> AircraftRefund;
    UPROPERTY(SaveGame,Replicated) double ReserveEnergy = 0.;
    UPROPERTY(SaveGame) float ReserveSpeed = 7000.f;
    UPROPERTY(Transient) TMap<TSubclassOf<UFGItemDescriptor>,float> Fuels;
    UPROPERTY(Transient) TArray<TObjectPtr<USkeletalMeshComponent>> Arms;
    UPROPERTY(Transient) TArray<TObjectPtr<USkeletalMeshComponent>> Aircraft;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Loads;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> Cycle;
    UPROPERTY(Transient) TObjectPtr<USkeletalMesh> AircraftMesh;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> Fly;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> Depart;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> Arrive;

    TMap<TSubclassOf<UFGItemDescriptor>,double> Waiting;
    TSharedPtr<SSPConsole> Console;
    mutable FCriticalSection StockLock;
    UPROPERTY(Transient,Replicated) int32 Incoming = 0;
    UPROPERTY(Transient,Replicated) uint32 Occupied = 0;
    uint32 LastServed = 0;
    int32 FirstInput = 0;
    UPROPERTY(Transient,Replicated) bool bNeedsFuel = false;
    UPROPERTY(Transient,Replicated) bool bRemoteOnline = false;
    bool bOperational = false;
    bool bRangeVisible = true;
    TAtomic<bool> bUpdateFluids{false};
    void LoadFuelTypes();
    void UpdateFluidPorts();
    void Collect(UFGFactoryConnectionComponent* Port,UFGInventoryComponent* Inventory,bool bFuel);
    int32 Deposit(TSubclassOf<UFGItemDescriptor> Item,int32 Amount);
    bool LoadOrder(TSubclassOf<UFGItemDescriptor> Kind,int32 Amount,double Meters,float& Speed);
    void InitVisuals();
    void RefreshFleet();
    void MoveAircraft(int32 Index,const FSPFlight& Trip,bool bVisible);
    void SetArm(int32 Index,float Seconds,TSubclassOf<UFGItemDescriptor> Item);
    void SetNearby(bool bNearby);
    void CancelFlight(int32 Index);
    FTransform Pose(int32 Index,const FSPFlight& Trip) const;
};

UCLASS()
class SIXPORT_API ASPSolidSender : public ASPLogisticsTower
{
    GENERATED_BODY()
public:
    ASPSolidSender();
};
UCLASS()
class SIXPORT_API ASPSolidReceiver : public ASPLogisticsTower
{
    GENERATED_BODY()
public:
    ASPSolidReceiver();
};
UCLASS()
class SIXPORT_API ASPLiquidSender : public ASPLogisticsTower
{
    GENERATED_BODY()
public:
    ASPLiquidSender();
};
UCLASS()
class SIXPORT_API ASPLiquidReceiver : public ASPLogisticsTower
{
    GENERATED_BODY()
public:
    ASPLiquidReceiver();
};

