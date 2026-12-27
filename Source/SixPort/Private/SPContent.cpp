#include "SPContent.h"
#include "SPLogisticsTower.h"
#include "SPText.h"
#include "SPAssets.h"
#include "FGRecipeManager.h"
#include "FGGameMode.h"
#include "SPRemote.h"
#include "FGSchematicManager.h"
#include "FGCharacterPlayer.h"
#include "FGCategory.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "Modules/ModuleManager.h"
#include "Registry/ModContentRegistry.h"
#include "Resources/FGItemDescriptor.h"

DEFINE_LOG_CATEGORY_STATIC(LogSixPort, Log, All);

void USPDescriptor::Configure(TSubclassOf<AFGBuildable> Building, TSubclassOf<UFGItemDescriptor> Template, float Order)
{
    auto* Model = CastChecked<ASPLogisticsTower>(Building->GetDefaultObject());
    Model->RefreshLabels();
    mBuildableClass = Building;
    mDisplayName = Model->mDisplayName;
    mDescription = Model->mDescription;
    mMenuPriority = Order;
    mSubCategories.Reset();
    mCategory = UFGItemDescriptor::GetCategory(Template);
    UFGItemDescriptor::GetSubCategories(Template, mSubCategories);
    const FString Name = TEXT("T_SixPort_") + Model->ModelID();
    auto* Icon = SixPort::BuildAsset<UTexture2D>(TEXT("/SixPort/Icons/"), Name);
    UFGItemDescriptor::SetSmallIcon(GetClass(), Icon ? Icon : UFGItemDescriptor::GetSmallIcon(Template));
    UFGItemDescriptor::SetBigIcon(GetClass(), Icon ? Icon : UFGItemDescriptor::GetBigIcon(Template));
    UpdateCachedStackSize();
    Model->PrepareModels();
}

void USPRecipe::Configure(TSubclassOf<UFGItemDescriptor> Result, TSubclassOf<UFGRecipe> Station, const TArray<FItemAmount>& Materials)
{
    mDisplayNameOverride = true;
    mDisplayName = Result->GetDefaultObject<UFGItemDescriptor>()->mDisplayName;
    mProduct = {FItemAmount(Result, 1)};
    mIngredients = Materials;
    mProducedIn.Reset();
    for (const auto& Class : UFGRecipe::GetProducedIn(Station))
        if (Class) mProducedIn.Add(TSoftClassPtr<UObject>(Class.Get()));
    mManufactoringDuration = 1.f;
}

USPUnlock::USPUnlock()
{
    mRecipes = {
        USPRecipeSolidSender::StaticClass(),
        USPRecipeSolidReceiver::StaticClass(),
        USPRecipeLiquidSender::StaticClass(),
        USPRecipeLiquidReceiver::StaticClass()
    };
}

USPSchematic::USPSchematic()
{
    mType = ESchematicType::EST_Custom;
    RefreshLabel();
    mTechTier = 8;
    mTimeToComplete = 0.f;
    mUnlocks.Add(CreateDefaultSubobject<USPUnlock>(TEXT("TowerRecipes")));
}

void USPSchematic::RefreshLabel()
{
    mDisplayName = SixPort::Translate(TEXT("六臂物流塔"), TEXT("Six Port Logistics"));
}

namespace
{
bool ConfigureSixPort()
{
    auto* Station = LoadClass<UFGRecipe>(nullptr, TEXT("/Game/FactoryGame/Recipes/Buildings/Recipe_DroneStation.Recipe_DroneStation_C"));
    auto* Template = LoadClass<UFGItemDescriptor>(nullptr, TEXT("/Game/FactoryGame/Buildable/Factory/DroneStation/Desc_DroneStation.Desc_DroneStation_C"));
    if (!Station || !Template) {
        UE_LOG(LogSixPort, Error, TEXT("[SixPort] Missing vanilla drone port assets"));
        return false;
    }
    GetMutableDefault<USPSchematic>()->RefreshLabel();
    // Read the unmodified recipe, even in a world with free construction enabled.
    TArray<FItemAmount> Materials = Station->GetDefaultObject<UFGRecipe>()->GetIngredients();
    for (auto& Part : Materials) Part.Amount = SixPort::TowerCost(Part.Amount);
    GetMutableDefault<USPDescSolidSender>()->Configure(ASPSolidSender::StaticClass(), Template, 1.f);
    GetMutableDefault<USPRecipeSolidSender>()->Configure(USPDescSolidSender::StaticClass(), Station, Materials);
    GetMutableDefault<USPDescSolidReceiver>()->Configure(ASPSolidReceiver::StaticClass(), Template, 2.f);
    GetMutableDefault<USPRecipeSolidReceiver>()->Configure(USPDescSolidReceiver::StaticClass(), Station, Materials);
    GetMutableDefault<USPDescLiquidSender>()->Configure(ASPLiquidSender::StaticClass(), Template, 3.f);
    GetMutableDefault<USPRecipeLiquidSender>()->Configure(USPDescLiquidSender::StaticClass(), Station, Materials);
    GetMutableDefault<USPDescLiquidReceiver>()->Configure(ASPLiquidReceiver::StaticClass(), Template, 4.f);
    GetMutableDefault<USPRecipeLiquidReceiver>()->Configure(USPDescLiquidReceiver::StaticClass(), Station, Materials);
    UE_LOG(LogSixPort, Display, TEXT("[SixPort] Configured four tower recipes (%d ingredients)"), Materials.Num());
    return true;
}
}

bool USixPortCatalog::ShouldCreateSubsystem(UObject* Outer) const
{
    auto* W = Cast<UWorld>(Outer);
    return W && W->IsGameWorld() && FModuleManager::Get().IsModuleLoaded(TEXT("SixPort")) && Super::ShouldCreateSubsystem(Outer);
}

void USixPortCatalog::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Collection.InitializeDependency(UModContentRegistry::StaticClass());
    auto* Registry = UModContentRegistry::Get(GetWorld());
    if (!Registry || !ConfigureSixPort()) {
        UE_LOG(LogSixPort, Error, TEXT("[SixPort] Failed to register logistics tower content"));
        return;
    }
    Registry->RegisterSchematic(TEXT("SixPort"), USPSchematic::StaticClass());
    for (auto* Recipe : {
        USPRecipeSolidSender::StaticClass(),
        USPRecipeSolidReceiver::StaticClass(),
        USPRecipeLiquidSender::StaticClass(),
        USPRecipeLiquidReceiver::StaticClass()
    }) {
        Registry->RegisterRecipe(TEXT("SixPort"), Recipe);
    }
}

void USixPortCatalog::OnWorldBeginPlay(UWorld& W)
{
    Super::OnWorldBeginPlay(W);
    if (W.GetNetMode() != NM_Client && W.GetMapName().Contains(TEXT("Persistent_Level"))) {
        if (auto* Mode=W.GetAuthGameMode<AFGGameMode>()) Mode->RegisterRemoteCallObjectClass(USPTowerCommands::StaticClass());
        W.GetTimerManager().SetTimer(PollTimer, this, &USixPortCatalog::CheckUnlock, 2.f, true, 0.5f);
    }
}

void USixPortCatalog::OnSchematicPurchased(TSubclassOf<UFGSchematic>)
{
    CheckUnlock();
}

void USixPortCatalog::CheckUnlock()
{
    auto* W = GetWorld();
    if (!W || W->bIsTearingDown || !W->HasBegunPlay()) return;
    auto* Manager = AFGRecipeManager::Get(W);
    auto* Schemes = AFGSchematicManager::Get(W);
    if (!Manager || !Schemes) return;
    Schemes->PurchasedSchematicDelegate.AddUniqueDynamic(this, &USixPortCatalog::OnSchematicPurchased);
    auto* Station = LoadClass<UFGRecipe>(nullptr, TEXT("/Game/FactoryGame/Recipes/Buildings/Recipe_DroneStation.Recipe_DroneStation_C"));
    bool Eligible = (Station && Manager->IsRecipeAvailable(Station)) ||
                    Schemes->IsSchematicPurchased(USPSchematic::StaticClass());
    if (!Eligible) {
        for (TActorIterator<ASPLogisticsTower> It(W); It; ++It) {
            if (!It->GetIsDismantled()) { Eligible = true; break; }
        }
    }
    if (!Eligible) return;
    if (!Schemes->IsSchematicPurchased(USPSchematic::StaticClass())) {
        if (auto* Owner = Cast<AFGCharacterPlayer>(UGameplayStatics::GetPlayerCharacter(W, 0))) {
            Schemes->GiveAccessToSchematic(USPSchematic::StaticClass(), Owner);
        }
    }
    const auto ToUnlock = GetDefault<USPUnlock>()->GetRecipesToUnlock();
    bool AllAvailable = true;
    for (auto R : ToUnlock) if (R && !Manager->IsRecipeAvailable(R)) { AllAvailable = false; break; }
    if (!AllAvailable) Manager->AddAvailableRecipes(ToUnlock);
    if (Schemes->IsSchematicPurchased(USPSchematic::StaticClass())) {
        W->GetTimerManager().ClearTimer(PollTimer);
        UE_LOG(LogSixPort, Display, TEXT("[SixPort] Logistics towers unlocked and ready."));
    }
}

void USixPortCatalog::Deinitialize()
{
    if (auto* W = GetWorld()) {
        W->GetTimerManager().ClearTimer(PollTimer);
        if (auto* Schemes = AFGSchematicManager::Get(W))
            Schemes->PurchasedSchematicDelegate.RemoveDynamic(this, &USixPortCatalog::OnSchematicPurchased);
    }
    Super::Deinitialize();
}
