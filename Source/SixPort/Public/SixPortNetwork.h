#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SixPortNetwork.generated.h"

class ASPLogisticsTower;

UCLASS()
class SIXPORT_API USixPortNetwork : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual TStatId GetStatId() const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float Delta) override;
    void Join(ASPLogisticsTower* Tower);
    void Leave(ASPLogisticsTower* Tower);
    void RecallDeliveriesTo(ASPLogisticsTower* Receiver);
private:
    TArray<TWeakObjectPtr<ASPLogisticsTower>> Towers;
    double Clock = 0.;
    float OrderDelay = 0.5f;
    uint32 Ticket = 0;
    int32 Round = 0;
    void Schedule();
    void UpdateFlight(ASPLogisticsTower& Home,int32 Index,float Delta);
    void UpdateVisuals(float Delta);
};

