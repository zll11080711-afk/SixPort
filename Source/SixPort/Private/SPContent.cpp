#include "SPContent.h"
#include "SPLogisticsTower.h"
#include "SPText.h"
#include "FGRecipeManager.h"
#include "FGSchematicManager.h"
#include "FGCharacterPlayer.h"
#include "Engine/Texture2D.h"
#include "SPAssets.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "Resources/FGItemDescriptor.h"

DEFINE_LOG_CATEGORY_STATIC(LogSixPort,Log,All);

void USPDescriptor::Configure(TSubclassOf<AFGBuildable> Building,TSubclassOf<UFGItemDescriptor> Template)
{
    mBuildableClass=Building;
    auto* Model=CastChecked<ASPLogisticsTower>(Building->GetDefaultObject());
    mDisplayName=Model->mDisplayName;
    mDescription=Model->mDescription;
    mCategory=UFGItemDescriptor::GetCategory(Template);
    mSubCategories.Reset();
    UFGItemDescriptor::GetSubCategories(Template,mSubCategories);
    const FString Name=TEXT("T_SixPort_")+Model->ModelID();
    auto* Icon=SixPort::BuildAsset<UTexture2D>(TEXT("/SixPort/Icons/"),Name);
    UFGItemDescriptor::SetSmallIcon(GetClass(),Icon?Icon:UFGItemDescriptor::GetSmallIcon(Template));
    UFGItemDescriptor::SetBigIcon(GetClass(),Icon?Icon:UFGItemDescriptor::GetBigIcon(Template));
    Model->PrepareModels();
}
void USPRecipe::Configure(TSubclassOf<UFGItemDescriptor> Result,TSubclassOf<UFGRecipe> Station,const TArray<FItemAmount>& Materials)
{
    mDisplayNameOverride=true;
    mDisplayName=Result->GetDefaultObject<UFGItemDescriptor>()->mDisplayName;
    mProduct={FItemAmount(Result,1)};
    mIngredients=Materials;
    mProducedIn.Reset();
    for(const auto& Class:UFGRecipe::GetProducedIn(Station))
        if(Class) mProducedIn.Add(TSoftClassPtr<UObject>(Class.Get()));
    mManufactoringDuration=1.f;
}
USPUnlock::USPUnlock()
{
    mRecipes={USPRecipeSolidSender::StaticClass(),USPRecipeSolidReceiver::StaticClass(),USPRecipeLiquidSender::StaticClass(),USPRecipeLiquidReceiver::StaticClass()};
}
USPSchematic::USPSchematic()
{
    mType=ESchematicType::EST_Custom;
    mDisplayName=SixPort::Translate(TEXT("六臂物流塔"),TEXT("Six Port Logistics"));
    mTechTier=8;
    mTimeToComplete=0.f;
    mUnlocks.Add(CreateDefaultSubobject<USPUnlock>(TEXT("TowerRecipes")));
}
USixPortWorldModule::USixPortWorldModule()
{
    bRootModule=true;
    mSchematics.Add(USPSchematic::StaticClass());
}

namespace
{
void ConfigureSixPort(UWorld* World)
{
    auto* Station=LoadClass<UFGRecipe>(nullptr,TEXT("/Game/FactoryGame/Recipes/Buildings/Recipe_DroneStation.Recipe_DroneStation_C"));
    auto* Template=LoadClass<UFGItemDescriptor>(nullptr,TEXT("/Game/FactoryGame/Buildable/Factory/DroneStation/Desc_DroneStation.Desc_DroneStation_C"));
    if(!Station || !Template)
    {
        UE_LOG(LogSixPort,Error,TEXT("[SixPort] Missing vanilla drone port assets"));
        return;
    }
    // Read the unmodified recipe, even in a world with free construction enabled.
    TArray<FItemAmount> Materials=Station->GetDefaultObject<UFGRecipe>()->GetIngredients();
    for(auto& Part:Materials) Part.Amount=SixPort::TowerCost(Part.Amount);
    GetMutableDefault<USPDescSolidSender>()->Configure(ASPSolidSender::StaticClass(),Template);
    GetMutableDefault<USPRecipeSolidSender>()->Configure(USPDescSolidSender::StaticClass(),Station,Materials);
    GetMutableDefault<USPDescSolidReceiver>()->Configure(ASPSolidReceiver::StaticClass(),Template);
    GetMutableDefault<USPRecipeSolidReceiver>()->Configure(USPDescSolidReceiver::StaticClass(),Station,Materials);
    GetMutableDefault<USPDescLiquidSender>()->Configure(ASPLiquidSender::StaticClass(),Template);
    GetMutableDefault<USPRecipeLiquidSender>()->Configure(USPDescLiquidSender::StaticClass(),Station,Materials);
    GetMutableDefault<USPDescLiquidReceiver>()->Configure(ASPLiquidReceiver::StaticClass(),Template);
    GetMutableDefault<USPRecipeLiquidReceiver>()->Configure(USPDescLiquidReceiver::StaticClass(),Station,Materials);
    UE_LOG(LogSixPort,Log,TEXT("[SixPort] Configured four tower recipes. %d types of material"),Materials.Num());
}
void AwaitDronePort(UWorld* World)
{
    if(!World || World->GetNetMode()==NM_Client) return;
    TWeakObjectPtr<UWorld> WeakWorld(World);
    auto* Station=LoadClass<UFGRecipe>(nullptr,TEXT("/Game/FactoryGame/Recipes/Buildings/Recipe_DroneStation.Recipe_DroneStation_C"));
    if(!Station) return;
    TSharedRef<FTimerHandle> Handle=MakeShared<FTimerHandle>();
    World->GetTimerManager().SetTimer(*Handle,FTimerDelegate::CreateLambda([WeakWorld,Station,Handle]()
    {
        auto* W=WeakWorld.Get();
        if(!W || !W->HasBegunPlay()) return;
        auto* Manager=AFGRecipeManager::Get(W);
        auto* Schemes=AFGSchematicManager::Get(W);
        if(!Manager || !Schemes || !Manager->IsRecipeAvailable(Station)) return;
        if(!Schemes->IsSchematicPurchased(USPSchematic::StaticClass()))
        {
            auto* Owner=Cast<AFGCharacterPlayer>(UGameplayStatics::GetPlayerCharacter(W,0));
            if(!Owner) return;
            Schemes->GiveAccessToSchematic(USPSchematic::StaticClass(),Owner);
        }
        if(!Manager->IsRecipeAvailable(USPRecipeSolidSender::StaticClass()))
            Manager->AddAvailableRecipes(GetDefault<USPUnlock>()->GetRecipesToUnlock());
        W->GetTimerManager().ClearTimer(*Handle);
        UE_LOG(LogSixPort,Log,TEXT("[SixPort] Drone port unlocked. Tower recipes available."));
    }),2.f,true,1.f);
}
}
void USixPortWorldModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
    if(Phase==ELifecyclePhase::CONSTRUCTION) ConfigureSixPort(GetWorld());
    Super::DispatchLifecycleEvent(Phase);
    if(Phase==ELifecyclePhase::INITIALIZATION) AwaitDronePort(GetWorld());
}

