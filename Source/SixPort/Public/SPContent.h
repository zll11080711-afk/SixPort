#pragma once
#include "CoreMinimal.h"
#include "Resources/FGBuildingDescriptor.h"
#include "FGRecipe.h"
#include "FGSchematic.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "Subsystems/WorldSubsystem.h"
#include "SPContent.generated.h"

UCLASS(Abstract)
class SIXPORT_API USPDescriptor : public UFGBuildingDescriptor
{
    GENERATED_BODY()
public:
    void Configure(TSubclassOf<AFGBuildable> Building, TSubclassOf<UFGItemDescriptor> Template, float Order);
};
UCLASS(Abstract)
class SIXPORT_API USPRecipe : public UFGRecipe
{
    GENERATED_BODY()
public:
    void Configure(TSubclassOf<UFGItemDescriptor> Result, TSubclassOf<UFGRecipe> Station, const TArray<FItemAmount>& Materials);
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
    void RefreshLabel();
};
UCLASS()
class SIXPORT_API USixPortCatalog final : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void OnWorldBeginPlay(UWorld& W) override;
    virtual void Deinitialize() override;
private:
    UFUNCTION() void OnSchematicPurchased(TSubclassOf<UFGSchematic> Plan);
    void CheckUnlock();
    FTimerHandle PollTimer;
};
