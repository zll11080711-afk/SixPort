#pragma once
#include "CoreMinimal.h"
#include "Module/GameWorldModule.h"
#include "Resources/FGBuildingDescriptor.h"
#include "FGRecipe.h"
#include "FGSchematic.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "SPContent.generated.h"

UCLASS(Abstract)
class SIXPORT_API USPDescriptor : public UFGBuildingDescriptor
{
    GENERATED_BODY()
public:
    void Configure(TSubclassOf<AFGBuildable> Building,TSubclassOf<UFGItemDescriptor> Template);
};
UCLASS(Abstract)
class SIXPORT_API USPRecipe : public UFGRecipe
{
    GENERATED_BODY()
public:
    void Configure(TSubclassOf<UFGItemDescriptor> Result,TSubclassOf<UFGRecipe> Station,const TArray<FItemAmount>& Materials);
};
UCLASS()
class SIXPORT_API USPDescSolidSender : public USPDescriptor
{
    GENERATED_BODY()
};
UCLASS()
class SIXPORT_API USPRecipeSolidSender : public USPRecipe
{
    GENERATED_BODY()
};
UCLASS()
class SIXPORT_API USPDescSolidReceiver : public USPDescriptor
{
    GENERATED_BODY()
};
UCLASS()
class SIXPORT_API USPRecipeSolidReceiver : public USPRecipe
{
    GENERATED_BODY()
};
UCLASS()
class SIXPORT_API USPDescLiquidSender : public USPDescriptor
{
    GENERATED_BODY()
};
UCLASS()
class SIXPORT_API USPRecipeLiquidSender : public USPRecipe
{
    GENERATED_BODY()
};
UCLASS()
class SIXPORT_API USPDescLiquidReceiver : public USPDescriptor
{
    GENERATED_BODY()
};
UCLASS()
class SIXPORT_API USPRecipeLiquidReceiver : public USPRecipe
{
    GENERATED_BODY()
};
UCLASS()
class SIXPORT_API USPUnlock : public UFGUnlockRecipe
{
    GENERATED_BODY()
public:
    USPUnlock();
};
UCLASS()
class SIXPORT_API USPSchematic : public UFGSchematic
{
    GENERATED_BODY()
public:
    USPSchematic();
};
UCLASS()
class SIXPORT_API USixPortWorldModule : public UGameWorldModule
{
    GENERATED_BODY()
public:
    USixPortWorldModule();
    virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;
};

