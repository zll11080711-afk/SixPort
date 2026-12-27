#pragma once
#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"
#include "Resources/FGItemDescriptor.h"
#include "FGRemoteCallObject.h"
#include "SPRemote.generated.h"

class ASPLogisticsTower;

namespace SPStation
{
enum class Bin:uint8 { Backpack, Storage, Fuel, Auto };
enum class Action:uint8 { Stack, All, Drop, Half, Split };
}

UENUM()
enum class ESPControl:uint8
{
    Name,Channel,Pause,Recall,Outlet,Fill,Target,Request,Cancel,Flush,Sort,Split,Move
};

// Each command describes one UI action. No player references, inventories or
// client-supplied stock counts. The game supplies the player who owns this RCO.
USTRUCT()
struct SIXPORT_API FSPTowerEdit
{
    GENERATED_BODY()
    UPROPERTY() ESPControl Op=ESPControl::Channel;
    UPROPERTY() TSubclassOf<UFGItemDescriptor> Item;
    UPROPERTY() int32 Index=0;
    UPROPERTY() int32 Value=0;
    UPROPERTY() uint8 Source=0;
    UPROPERTY() uint8 End=0;
    UPROPERTY() uint8 How=0;
    UPROPERTY() FString Text;
};

enum class ESPResult:uint8
{
    Done,Busy,Space,Fuel,Pipe,Cargo,Receiver,Swap,Split,InFlight,Flush,Changed
};

UCLASS()
class SIXPORT_API USPTowerCommands : public UFGRemoteCallObject
{
    GENERATED_BODY()
public:
    UPROPERTY(Replicated) bool Registered=true;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
    UFUNCTION(Server,Reliable) void Submit(ASPLogisticsTower* Tower,const FSPTowerEdit& Edit);
    UFUNCTION(Client,Reliable) void Feedback(ASPLogisticsTower* Tower,uint8 Result);
};
