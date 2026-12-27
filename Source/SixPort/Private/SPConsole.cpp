#include "SPLogisticsTower.h"
#include "SPStationInventory.h"
#include "SPOutletMap.h"
#include "SPAssets.h"
#include "FGCharacterPlayer.h"
#include "FGFactoryConnectionComponent.h"
#include "FGPlayerController.h"
#include "Registry/ModContentRegistry.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Input/Reply.h"

using namespace SPStation;

namespace
{
FString TowerLabel(const ASPLogisticsTower* Tower)
{
    if(Tower->IsSupply())return Tower->IsFluid()?Language(TEXT("流体发送塔"),TEXT("Fluid Dispatch Tower")):
        Language(TEXT("固体发送塔"),TEXT("Solid Dispatch Tower"));
    return Tower->IsFluid()?Language(TEXT("流体接收塔"),TEXT("Fluid Receiving Tower")):
        Language(TEXT("固体接收塔"),TEXT("Solid Receiving Tower"));
}
FString Activity(SixPort::Step Step)
{
    using S=SixPort::Step;
    switch(Step)
    {
        case S::Load:return Language(TEXT("装货"),TEXT("Loading"));
        case S::Lift:return Language(TEXT("离台"),TEXT("Lifting off"));
        case S::Outbound:return Language(TEXT("送货中"),TEXT("Outbound"));
        case S::Descend:return Language(TEXT("降落"),TEXT("Landing"));
        case S::Unload:return Language(TEXT("卸货"),TEXT("Unloading"));
        case S::Leave:case S::Homeward:case S::LandHome:return Language(TEXT("返航"),TEXT("Returning"));
        case S::PutBack:return Language(TEXT("退货入仓"),TEXT("Restocking"));
        default:return Language(TEXT("待命"),TEXT("Ready"));
    }
}
TSharedRef<STextBlock> Field(TSharedPtr<STextBlock>& Ref,int Size=14,FLinearColor Tint=Orange,bool Bold=false)
{
    auto W=Text(TEXT(""),Size,Tint,Bold);
    Ref=W;
    return W;
}
View Vents()
{
    auto Row=SNew(SHorizontalBox);
    for(int j=0;j<2;++j)
    {
        auto Rack=SNew(SVerticalBox);
        for(int i=0;i<4;++i)Rack->AddSlot().AutoHeight().Padding(0,2)
            [High(6,Box(Grey(154),Box(Grey(12),SNullWidget::NullWidget,FMargin(0),true),FMargin(0,0,0,1),true))];
        Row->AddSlot().FillWidth(1).Padding(9,0)[Rack];
    }
    return Row;
}
View StatusLine(Symbol Shape,const FString& Title,TSharedPtr<STextBlock>& Target)
{
    auto Copy=SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight()[Text(Title,12,Light)]
        +SVerticalBox::Slot().AutoHeight()[Field(Target,14)];
    return High(53,Panel(Finish::Inset,SNew(SHorizontalBox)
        +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10,0,15,0)[Mark(Shape,29)]
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Copy],FMargin(5,0)));
}
}

class SSPConsole final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SSPConsole){}
        SLATE_ARGUMENT(ASPLogisticsTower*,Tower)
        SLATE_ARGUMENT(AFGCharacterPlayer*,Player)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args)
    {
        Node=Args._Tower;
        Pilot=Args._Player;
        auto* T=Node.Get();
        if(!T || !Pilot.IsValid()) return;
        bSender=T->bSender;
        bFluid=T->bLiquid;
        if(IsOutletPanel())
            for(int32 i=SixPort::Bays-1;i>=0;--i)
                if(T->OutletFilters.IsValidIndex(i) && T->OutletFilters[i]) {SelectedOutlet=i;break;}
        BuildPanel(!bSender && bFluid && !T->KindRequested && !T->Contents);
    }
    void BuildPanel(bool Picker)
    {
        const FString SavedSearch=Picker?Search:FString();
        Search.Empty(); Items.Reset();
        Track.Reset(); bKindInitialized=false;
        NoticeUntil=ConfirmClearUntil=0.;
        for(auto& Hint:PadHints)Hint.Reset();
        auto Modules=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().Padding(3,0,11,0)
                [SNew(SBox).WidthOverride(346)
                    [SNew(SVerticalBox)
                        +SVerticalBox::Slot().FillHeight(1)[IsOutletPanel()?OutletBoard():Flights()]
                        +SVerticalBox::Slot().AutoHeight().Padding(0,4,0,0)[High(205,bSender?FuelPanel():(bFluid?TargetPanel():OutletSettings()))]]]
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)
                [SNew(SVerticalBox)
                    +SVerticalBox::Slot().FillHeight(1)[MainPanel()]
                    +SVerticalBox::Slot().AutoHeight().Padding(0,10,0,0)[High(121,Controls())]];
        auto Station=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(3,3,4,5)[High(66,Identity())]
            +SVerticalBox::Slot().FillHeight(1).Padding(0,0,0,5)[Modules];
        auto Pair=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1)[Box(Grey(17,.966f),Station)]
            +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(430)[Backpack()]];
        auto Page=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[High(44,Header())]
            +SVerticalBox::Slot().FillHeight(1)[Pair]
            +SVerticalBox::Slot().AutoHeight()[High(36,Footer())];
        ChildSlot
        [
            Box(Grey(0,.21f),SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
                .HAlign(HAlign_Center).VAlign(VAlign_Center)
                [Fixed(1230,850,SNew(SOverlay)
                    +SOverlay::Slot()[Page]
                    +SOverlay::Slot()[SAssignNew(SplitPanel,SBox).Visibility(EVisibility::Collapsed)])],FMargin(19,18))
        ];
        if(Picker)
        {
            ShowPicker(true);
            if(!SavedSearch.IsEmpty())SearchInput->SetText(Txt(SavedSearch));
        }
        Refresh();
    }
    virtual bool SupportsKeyboardFocus() const override{return true;}
    virtual FReply OnPreviewKeyDown(const FGeometry& Geometry,const FKeyEvent& Event) override
    {
        if(Event.GetKey()==EKeys::Escape)
        {
            if(SplitInput)EndSplit();
            else if(Pages && Pages->GetActiveWidgetIndex()==1) ShowPicker(false);
            else Close();
            return FReply::Handled();
        }
        return SCompoundWidget::OnPreviewKeyDown(Geometry,Event);
    }
    virtual void Tick(const FGeometry& Area,const double Now,const float Dt) override
    {
        SCompoundWidget::Tick(Area,Now,Dt);
        if(!Node.IsValid() || !Pilot.IsValid()){Close();return;}
        if(bSwitchLanguage)
        {
            bSwitchLanguage=false;
            PanelChinese()=!PanelChinese();
            if(GConfig)
            {
                GConfig->SetBool(TEXT("SixPort"),TEXT("ChinesePanel"),PanelChinese(),GGameUserSettingsIni);
                GConfig->Flush(false,GGameUserSettingsIni);
            }
            BuildPanel(Pages && Pages->GetActiveWidgetIndex()==1);
        }
        Delay-=Dt;
        if(Delay<=0){Delay=.36f;Refresh();}
    }
    TWeakObjectPtr<AFGCharacterPlayer> Pilot;
    bool bShowedCursor=false;
private:
    TWeakObjectPtr<ASPLogisticsTower> Node;
    bool bSender=false,bFluid=false;
    bool bSwitchLanguage=false;
    TSharedPtr<SButton> LanguageButton;
    TSharedPtr<SButton> CancelButton;
    TSharedPtr<SBox> SplitPanel;
    TSharedPtr<SSpinBox<int32>> SplitInput;
    TSharedPtr<STextBlock> PowerState,FleetValue,Orders,Message,FuelEnergy,TargetName,BagCount,Stored,Transit,FluidCount,FluidName;
    TSharedPtr<STextBlock> Labels[SixPort::Bays];
    TSharedPtr<SBorder> Lamps[SixPort::Bays];
    TSharedPtr<SWidget> Pads[SixPort::Bays];
    FString PadHints[SixPort::Bays];
    TSharedPtr<STextBlock> OffLabel,OnLabel;
    TSharedPtr<SBox> ToggleBox,FluidIcon,Fill,TargetIcon;
    TSharedPtr<SBorder> Track,FillColor;
    TSharedPtr<SSpinBox<int32>> TargetInput;
    TSharedPtr<SWidgetSwitcher> Pages;
    TSharedPtr<SScrollBox> Choices;
    TSharedPtr<SEditableTextBox> SearchInput;
    TArray<TPair<FString,Kind>> Items;
    FString Search;
    Kind Shown,TankItem;
    FGrid Bag,Stock,Fuel;
    float Delay=0.f;
    double ConfirmClearUntil=0.,NoticeUntil=0.;
    friend class ASPLogisticsTower;
    TOptional<int32> DragChannel,DragTarget;
    void Feedback(ESPResult Code)
    {
        using R=ESPResult;
        switch(Code)
        {
        case R::Done: return;
        case R::Busy: Notice(Language(TEXT("换货前请等待航次结束，清空储罐和外部管网。"),TEXT("Wait for flights to finish and empty the tank and pipe network.")));break;
        case R::Space: Notice(Language(TEXT("无法转移，请检查剩余空间。"),TEXT("Cannot transfer. Check available space.")));break;
        case R::Fuel: Notice(Language(TEXT("这种物品不能作为无人机燃料。"),TEXT("Drones cannot use this fuel.")));break;
        case R::Pipe: Notice(Language(TEXT("请用管道输入流体。"),TEXT("Supply fluids through the pipes.")));break;
        case R::Cargo: Notice(Language(TEXT("该物品不能装入货仓。"),TEXT("This item cannot be shipped.")));break;
        case R::Receiver: Notice(Language(TEXT("接收塔只接收无人机送来的货物。"),TEXT("Only drones can supply receiving towers.")));break;
        case R::Swap: Notice(Language(TEXT("无法交换，请拖到空格或同类物品上。"),TEXT("Drop onto an empty slot or a matching item.")));break;
        case R::Split: Notice(Language(TEXT("无法拆分，请检查空格和数量。"),TEXT("Cannot split. Check the amount and free slots.")));break;
        case R::InFlight: Notice(Language(TEXT("请等待航次结束后再清空储罐。"),TEXT("Wait for active flights to finish before flushing.")));break;
        case R::Flush: Notice(Language(TEXT("储罐已清空。换货前请排空相连的管网。"),TEXT("Tank empty. Flush connected pipes before switching fluids.")));break;
        default: Notice(Language(TEXT("无法应用更改，请靠近物流塔并检查当前设置。"),TEXT("Move closer to the tower and check its current settings.")));break;
        }
    }
    bool Issue(const FSPTowerEdit& Edit)
    {
        if(!Node.IsValid() || !Pilot.IsValid())return false;
        if(Node->HasAuthority()) {
            const auto Result=Node->ApplyEdit(Pilot.Get(),Edit);
            Feedback(Result);
            return Result==ESPResult::Done || Result==ESPResult::Flush;
        }
        auto* PC=Cast<AFGPlayerController>(Pilot->GetController());
        if(auto* Link=PC?PC->GetRemoteCallObjectOfClass<USPTowerCommands>():nullptr) {
            Link->Submit(Node.Get(),Edit);
            return true;
        }
        Feedback(ESPResult::Changed);
        return false;
    }
    bool Issue(ESPControl Op,int32 V=0,Kind Item=nullptr,int32 Index=0)
    {
        FSPTowerEdit Edit;
        Edit.Op=Op; Edit.Value=V; Edit.Item=Item; Edit.Index=Index;
        return Issue(Edit);
    }
    #include "SPOutletPanel.inl"

    void Close(){if(Node.IsValid())Node->CloseConsole();}
    void Notice(const FString& S,float Duration=3.f)
    {
        Message->SetText(Txt(S));
        Message->SetColorAndOpacity(Orange);
        NoticeUntil=FPlatformTime::Seconds()+Duration;
    }
    FString Tip() const
    {
        if(IsOutletPanel())return Language(TEXT("面对控制面板，点击图中对应的出口选货。相同货物共用库存目标。目标设为 0 可只出货、不补货。"),TEXT("Face the control panel and click an outlet to choose cargo. Same items share a target. Set it to 0 to drain stock."));
        if(!bSender)return Language(TEXT("关闭自动请求可暂停补货。取消接收会移除选品，未卸货的无人机带货返航。"),TEXT("Turn off requests to pause. Cancel a request to clear the selection and return undelivered cargo."));
        if(bFluid)return Language(TEXT("拖入燃料舱或按 Shift + 左键补给一组，Ctrl + 左键补给同类。流体由管道输送。"),TEXT("Drag to fuel or Shift-click for one stack, Ctrl-click for all of a kind. Use pipes for fluids."));
        return Language(TEXT("Shift + 左键转移一组，Ctrl + 左键转移同类。燃料默认补给，拖进货仓可作为货物运输。"),TEXT("Shift-click for one stack, Ctrl-click for all of a kind. Drag fuel to storage to ship it as cargo."));
    }
    View Header()
    {
        return Box(Grey(64),SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(11,0,9,0)[Mark(Symbol::Folder,23)]
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Text(TowerLabel(Node.Get()),16)]
            +SHorizontalBox::Slot().AutoWidth().Padding(0,0,2,0)[Fixed(130,44,SAssignNew(LanguageButton,SButton)
                .ButtonStyle(ButtonStyle()).ContentPadding(FMargin(0)).HAlign(HAlign_Center).VAlign(VAlign_Center)
                .ToolTipText(Translate(TEXT("将物流塔面板切换为英文"),TEXT("Switch the tower panel to Chinese")))
                .OnClicked_Lambda([this]{bSwitchLanguage=true;return FReply::Handled();})
                [SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(TEXT("中文"),13,PanelChinese()?Orange:White,true)]
                    +SHorizontalBox::Slot().AutoWidth().Padding(12,0).VAlign(VAlign_Center)[Fixed(1,17,Rule(Grey(148)))]
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(TEXT("EN"),13,PanelChinese()?White:Orange,true)]] )]
            +SHorizontalBox::Slot().AutoWidth()[Fixed(95,44,SNew(SButton).ButtonStyle(ButtonStyle())
                .HAlign(HAlign_Center).VAlign(VAlign_Center).ContentPadding(FMargin(0)).ToolTipText(Translate(TEXT("关闭  Esc"),TEXT("Close  Esc")))
                .OnClicked_Lambda([this]{Close();return FReply::Handled();})[Mark(Symbol::Close,21)])]);
    }
    View Identity()
    {
        auto Name=SNew(SEditableTextBox).Style(EditStyle())
            .Text_Lambda([this]{
                return Node.IsValid()?Txt(Node->StationName.IsEmpty()?TowerLabel(Node.Get()):Node->StationName):FText::GetEmpty();
            }).SelectAllTextWhenFocused(true)
            .OnTextCommitted_Lambda([this](const FText& V,ETextCommit::Type Commit){
                if(!Node.IsValid() || Commit==ETextCommit::OnCleared) return;
                FSPTowerEdit Edit;
                Edit.Op=ESPControl::Name;
                Edit.Text=V.ToString().TrimStartAndEnd().Left(48);
                if(Edit.Text!=Node->StationName && !(Node->StationName.IsEmpty() && Edit.Text==TowerLabel(Node.Get()))) Issue(Edit);
            });
        auto Channel=SNew(SSpinBox<int32>).Style(NumberStyle()).Font(Font(15))
            .MinValue(0).MaxValue(9999).Value_Lambda([this]{return DragChannel.Get(Node.IsValid()?Node->Channel:0);})
            .ToolTipText(Translate(TEXT("只与同一频道的塔配送"),TEXT("Only connects to towers on this channel")))
            .OnBeginSliderMovement_Lambda([this]{if(Node.IsValid()) DragChannel=Node->Channel;})
            .OnValueChanged_Lambda([this](int32 V){if(DragChannel.IsSet()) DragChannel=V;})
            .OnValueCommitted_Lambda([this](int32 V,ETextCommit::Type){
                DragChannel.Reset();
                if(Node.IsValid() && Node->Channel!=V) Issue(ESPControl::Channel,V);
            });
        auto Lane=[](FString Title,View Control)->View{
            return SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight()[Text(Title,12,Light)]
                +SVerticalBox::Slot().AutoHeight().Padding(0,1,0,0)[High(30,Control)];
        };
        return Panel(Finish::Bezel,SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,13,0)[Lane(Language(TEXT("站点名称"),TEXT("Station name")),Name)]
            +SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(138)
                [Lane(Language(TEXT("物流频道"),TEXT("Channel")),Channel)]],FMargin(10,4));
    }
    View Footer()
    {
        return Box(Grey(43,.992f),SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().Padding(13,0,8,0).VAlign(VAlign_Center)[Mark(Symbol::Outbound,17,Light)]
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Field(Message,12,Light)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Box(Grey(96),Text(TEXT("Esc"),11,White,true),FMargin(6,1),true)]
            +SHorizontalBox::Slot().AutoWidth().Padding(7,0,16,0).VAlign(VAlign_Center)[Text(Language(TEXT("关闭"),TEXT("Close")),12,Light)]);
    }
    View Flights()
    {
        auto Gauge=[](Symbol Shape,View Value)->View{
            return SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Mark(Shape,34)]
                +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Value];
        };
        auto Info=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[Caption(Language(TEXT("站点数据"),TEXT("Station data")))]
            +SVerticalBox::Slot().FillHeight(1).VAlign(VAlign_Center)
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1)[Gauge(bSender?Symbol::Drone:Symbol::Berth,Field(FleetValue,13))]
                +SHorizontalBox::Slot().AutoWidth().Padding(0,6)[Fixed(1,43,Rule(Grey(85)))]
                +SHorizontalBox::Slot().FillWidth(1)[Gauge(Symbol::Power,Field(PowerState,13))]];
        auto Board=SNew(SVerticalBox);
        Board->AddSlot().AutoHeight().Padding(0,1,0,8)[Caption(bSender?Language(TEXT("无人机状态"),TEXT("Drone status")):Language(TEXT("停机坪状态"),TEXT("Landing pads")))];
        for(int j=0;j<3;++j)
        {
            auto Row=SNew(SHorizontalBox);
            for(int n=0;n<2;++n)
            {
                const int I=j*2+n;
                auto State=SNew(SVerticalBox)
                    +SVerticalBox::Slot().AutoHeight()[Text(FString::Printf(TEXT("%02d"),I+1),11,Muted,true)]
                    +SVerticalBox::Slot().AutoHeight()[Field(Labels[I],12,White)];
                auto Tile=SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,9,0)[Mark(bSender?Symbol::Drone:Symbol::Berth,32)]
                    +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[State]
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Fixed(4,28,
                        SAssignNew(Lamps[I],SBorder).Padding(0).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")))];
                Pads[I]=Box(Grey(52),Tile,FMargin(9,4),true);
                Row->AddSlot().FillWidth(1).Padding(3,3)[Pads[I].ToSharedRef()];
            }
            Board->AddSlot().FillHeight(1)[Row];
        }
        auto Rack=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,13)[High(112,Panel(Finish::Inset,Info,FMargin(17,9)))]
            +SVerticalBox::Slot().FillHeight(1)[Panel(Finish::Inset,Board,FMargin(8,10))]
            +SVerticalBox::Slot().AutoHeight().Padding(5,14,5,0)[Vents()];
        return Panel(Finish::Casing,Rack,FMargin(19,21,19,29));
    }
    View Grid(FGrid& G,Bin Store,float Stride,int32 Columns)
    {
        return G.Create(Store,Stride,Columns,[this](const FSlotRef& Cell,Bin End,int32 Slot,Action How){MoveStack(Cell,End,Slot,How);});
    }
    View FuelPanel()
    {
        auto Line=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Mark(Symbol::Fuel,23)]
            +SHorizontalBox::Slot().AutoWidth().Padding(7,0).VAlign(VAlign_Center)[Text(Language(TEXT("燃料舱"),TEXT("Fuel")))]
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Right)[Field(FuelEnergy,13)];
        TArray<FString> Names;
        for(const auto& Entry:Node->Fuels) Names.Add(NameOf(Entry.Key));
        Names.Sort();
        Line->SetToolTipText(Txt(Language(TEXT("燃料总能量包含未消耗的燃料和往返后结余的能量。\n可用燃料"),TEXT("Total energy includes fuel in storage and unused energy from previous flights.\nAccepted fuels"))+
            TEXT("\n")+FString::Join(Names,TEXT("\n"))));
        auto Tray=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[Line]
            +SVerticalBox::Slot().AutoHeight().Padding(0,9,0,8)
                [Box(Grey(21),Middle(Grid(Fuel,Bin::Fuel,47.f,6)),FMargin(3),true)]
            +SVerticalBox::Slot().AutoHeight()[High(27,Middle(Text(Language(TEXT("正面左侧带口或背包补给"),TEXT("Front left belt or inventory")),12,Light)))]
            +SVerticalBox::Slot().FillHeight(1).Padding(0,8,0,0)[Button(Language(TEXT("召回并暂停"),TEXT("Recall and pause")),Symbol::Return,[this]{
                if(Issue(ESPControl::Recall)){Refresh();Notice(Language(TEXT("已暂停派单，未交货的无人机将带货返航。"),TEXT("Orders paused. Undelivered cargo will return with the drones.")));}
            })];
        return Panel(Finish::Foot,Tray,FMargin(22,15,22,18));
    }
    View TargetPanel()
    {
        auto Picker=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth()[Fixed(41,41,SAssignNew(TargetIcon,SBox))]
            +SHorizontalBox::Slot().FillWidth(1).Padding(10,0).VAlign(VAlign_Center)[Field(TargetName,14)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Mark(Symbol::Search,23)];
        auto Selected=SNew(SButton).ButtonStyle(FCoreStyle::Get(),"NoBorder").ContentPadding(FMargin(0))
            .OnClicked_Lambda([this]{ShowPicker(Pages->GetActiveWidgetIndex()!=1);return FReply::Handled();})
            [Panel(Finish::Inset,Picker,FMargin(9,6))];
        auto Inputs=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,9,0)
            [SAssignNew(TargetInput,SSpinBox<int32>).Style(NumberStyle()).Font(Font(16))
                .MinValue(0).MaxValue_Lambda([this]()->TOptional<int32>{return MaxRequest();})
                .Value_Lambda([this]{return DragTarget.Get(Node.IsValid()?Node->Target/Unit():0);})
                .OnBeginSliderMovement_Lambda([this]{if(Node.IsValid()) DragTarget=Node->Target/Unit();})
                .OnValueChanged_Lambda([this](int32 V){if(DragTarget.IsSet()) DragTarget=V;})
                .OnValueCommitted_Lambda([this](int32 V,ETextCommit::Type){DragTarget.Reset();SetTarget(V);})]
            +SHorizontalBox::Slot().AutoWidth()[Fixed(99,35,Button(Language(TEXT("最大"),TEXT("Max")),Symbol::Dial,[this]{SetTarget(MaxRequest());}))];
        auto Heading=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Text(Language(TEXT("接收货物"),TEXT("Requested item")),13,Light)]
            +SHorizontalBox::Slot().AutoWidth()[Fixed(142,30,SAssignNew(CancelButton,SButton).ButtonStyle(ButtonStyle())
                .ContentPadding(FMargin(0)).VAlign(VAlign_Center).HAlign(HAlign_Center)
                .ToolTipText(Translate(TEXT("取消选品并召回在途货物。已有库存会继续输出。"),TEXT("Clear the request and return goods in transit. Stored goods will keep flowing out.")))
                .OnClicked_Lambda([this]{
                    if(Node.IsValid() && Node->KindRequested)
                    {
                        if(!Issue(ESPControl::Cancel,0,Node->KindRequested))return FReply::Handled();
                        ConfirmClearUntil=0.;
                        ShowPicker(false);Refresh();
                        Notice(Language(TEXT("已取消接收。未交货的无人机将返航，已有库存保留。"),TEXT("Request cancelled. Undelivered goods will return. Stored cargo is kept.")));
                    }
                    return FReply::Handled();
                })
                [SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Mark(Symbol::Close,15)]
                    +SHorizontalBox::Slot().AutoWidth().Padding(6,0,0,0).VAlign(VAlign_Center)[Text(Language(TEXT("取消接收"),TEXT("Cancel request")),12)]] )];
        auto Fields=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[Heading]
            +SVerticalBox::Slot().AutoHeight()[Selected]
            +SVerticalBox::Slot().AutoHeight().Padding(0,9,0,5)[Text(bFluid?Language(TEXT("目标库存  (m³)"),TEXT("Target volume (m³)")):Language(TEXT("目标库存  (件)"),TEXT("Target stock (items)")),13,Light)]
            +SVerticalBox::Slot().AutoHeight()[High(35,Inputs)];
        return Panel(Finish::Foot,Fields,FMargin(23,16,23,14));
    }
    int32 Unit() const{return bFluid?SixPort::LitresPerM3:1;}
    int32 MaxRequest() const{return Node.IsValid() && Node->KindRequested?Node->StockLimit(Node->KindRequested)/Unit():0;}
    void SetTarget(int32 Number)
    {
        if(!Node.IsValid() || !Node->KindRequested)return;
        const int32 Goal=FMath::Clamp(Number,0,MaxRequest())*Unit();
        if(Goal!=Node->Target) Issue(ESPControl::Target,Goal,Node->KindRequested);
    }
    View Backpack()
    {
        auto Title=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Mark(Symbol::Bag,22)]
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(8,0)[Text(Language(TEXT("背包"),TEXT("Inventory")),14)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Field(BagCount,13,Light)];
        auto Slots=Grid(Bag,Bin::Backpack,45.f,9);
        auto Pack=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(12,0,17,0)[High(42,Title)]
            +SVerticalBox::Slot().FillHeight(1).Padding(10,0,3,7)
                [SNew(SScrollBox).ScrollBarThickness(FVector2f(6,6)).ScrollBarPadding(FMargin(2))
                    +SScrollBox::Slot()[Slots]]
            +SVerticalBox::Slot().AutoHeight()[High(50,Box(Grey(74,.61f),SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth()[Fixed(150,50,SortButton(Bin::Backpack))]
                +SHorizontalBox::Slot().FillWidth(1).Padding(12,0).HAlign(HAlign_Right).VAlign(VAlign_Center)
                [Text(bSender?Language(TEXT("拖放物品 · 右键拆分"),TEXT("Drag items · Right-click to split")):Language(TEXT("个人物品栏"),TEXT("Personal inventory")),12,Light)]))];
        return Box(Grey(18,.902f),Pack);
    }
    View SortButton(Bin Where)
    {
        return Button(Language(TEXT("排序"),TEXT("Sort")),Symbol::Sort,[this,Where]{
            if(!Node.IsValid() || !Pilot.IsValid())return;
            FSPTowerEdit Edit;
            Edit.Op=ESPControl::Sort; Edit.Source=uint8(Where);
            Issue(Edit);
            Refresh();
        });
    }
    UFGInventoryComponent* Inventory(Bin Place) const
    {
        if(Place==Bin::Backpack)return Pilot->GetInventory();
        return Place==Bin::Fuel?Node->FuelStore.Get():Node->Warehouse.Get();
    }
    void EndSplit()
    {
        SplitInput.Reset();
        SplitPanel->SetContent(SNullWidget::NullWidget);
        SplitPanel->SetVisibility(EVisibility::Collapsed);
    }
    void StartSplit(const FSlotRef& Cell,int32 Count)
    {
        auto Values=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[Caption(Language(TEXT("拆分物品"),TEXT("Split stack")))]
            +SVerticalBox::Slot().AutoHeight().Padding(0,14)[SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth()[Fixed(53,53,StackIcon(Cell.Type,Count))]
                +SHorizontalBox::Slot().FillWidth(1).Padding(12,0).VAlign(VAlign_Center)[Text(NameOf(Cell.Type),15)]]
            +SVerticalBox::Slot().AutoHeight()[Text(Language(TEXT("拖动或输入要拆出的数量"),TEXT("Drag or enter the amount to split off")),12,Light)]
            +SVerticalBox::Slot().AutoHeight().Padding(0,5,0,18)[High(40,
                SAssignNew(SplitInput,SSpinBox<int32>).Style(NumberStyle()).Font(Font(17))
                    .MinValue(1).MaxValue(Count-1).Value(Count/2).Delta(1))]
            +SVerticalBox::Slot().AutoHeight()[High(39,SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,5,0)[Button(Language(TEXT("取消"),TEXT("Cancel")),Symbol::Close,[this]{EndSplit();})]
                +SHorizontalBox::Slot().FillWidth(1).Padding(5,0,0,0)[Button(Language(TEXT("拆分"),TEXT("Split")),Symbol::Cargo,[this,Cell]{
                    const int32 Amount=SplitInput->GetValue();
                    EndSplit();
                    SplitStack(Cell,Amount);
                })])];
        SplitPanel->SetContent(Box(Grey(4,.72f),Middle(SNew(SBox).WidthOverride(368)
            [Panel(Finish::Console,Values,FMargin(21,18))])));
        SplitPanel->SetVisibility(EVisibility::Visible);
    }
    void SplitStack(const FSlotRef& Cell,int32 Amount=0)
    {
        if(!Node.IsValid() || !Pilot.IsValid())return;
        if(Amount<0) {
            auto* From=Inventory(Cell.Source);
            FInventoryStack St;
            if(From && From->GetStackFromIndex(Cell.Slot,St) && St.Item.GetItemClass()==Cell.Type && St.NumItems>1)
                StartSplit(Cell,St.NumItems);
            return;
        }
        FSPTowerEdit Edit;
        Edit.Op=ESPControl::Split;Edit.Source=uint8(Cell.Source);Edit.Index=Cell.Slot;
        Edit.Item=Cell.Type;Edit.Value=Amount;
        Issue(Edit);Refresh();
    }
    void MoveStack(const FSlotRef& Cell,Bin End,int32 TargetSlot,Action How)
    {
        if(!Node.IsValid() || !Pilot.IsValid() || !Cell.Type)return;
        if(How==Action::Half || How==Action::Split){SplitStack(Cell,How==Action::Split?-1:0);return;}
        if(Cell.Source==End && (TargetSlot<0 || Cell.Slot==TargetSlot))return;
        FSPTowerEdit Edit;
        Edit.Op=ESPControl::Move;Edit.Source=uint8(Cell.Source);Edit.Index=Cell.Slot;Edit.Item=Cell.Type;
        Edit.End=uint8(End);Edit.Value=TargetSlot;Edit.How=uint8(How);
        if(Issue(Edit)) NoticeUntil=0.;
        Refresh();
    }
    View MainPanel()
    {
        auto Content=SNew(SVerticalBox);
        Content->AddSlot().AutoHeight()[StatusLine(bFluid?Symbol::Water:Symbol::Cargo,
            bFluid?Language(TEXT("储罐容量"),TEXT("Fluid buffer")):Language(TEXT("货仓占用"),TEXT("Storage slots")),Stored)];
        Content->AddSlot().AutoHeight().Padding(0,4,0,10)[StatusLine(bSender?Symbol::Outbound:Symbol::Inbound,
            bSender?Language(TEXT("正在运送"),TEXT("In transit")):Language(TEXT("即将到货"),TEXT("Incoming cargo")),Transit)];
        Content->AddSlot().AutoHeight()[Rule(Grey(82),2)];
        if(!bFluid)
        {
            Content->AddSlot().FillHeight(1).HAlign(HAlign_Center).VAlign(VAlign_Center)
                [Grid(Stock,Bin::Storage,43.5f,9)];
            auto Bottom=SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth()[Fixed(140,44,SortButton(Bin::Storage))]
                +SHorizontalBox::Slot().FillWidth(1).Padding(9,0).HAlign(HAlign_Right).VAlign(VAlign_Center)
                [Text(Language(TEXT("Shift + 左键取回一组"),TEXT("Shift-click to take a stack")),11,Light)];
            Content->AddSlot().AutoHeight()[High(44,Box(Grey(40),Bottom))];
        }
        else
        {
            Content->AddSlot().FillHeight(1).Padding(0,12,0,10)[TankDisplay()];
            Content->AddSlot().AutoHeight()[High(44,Button(Language(TEXT("清空储罐"),TEXT("Flush tank")),Symbol::Water,[this]{Flush();}))];
        }
        Pages=SNew(SWidgetSwitcher);
        Pages->AddSlot()[Panel(Finish::Console,Content,FMargin(16,15))];
        if(!bSender) Pages->AddSlot()[Catalog()];
        return Pages.ToSharedRef();
    }
    View TankDisplay()
    {
        auto Gauge=SNew(SOverlay);
        Gauge->AddSlot()[Box(Grey(12),SNullWidget::NullWidget,FMargin(0),true)];
        Gauge->AddSlot().Padding(4).VAlign(VAlign_Bottom)
            [SAssignNew(Fill,SBox).HeightOverride(0)
                [SAssignNew(FillColor,SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).Padding(0)]];
        auto Levels=SNew(SVerticalBox);
        for(int j=0;j<21;++j)
        {
            Levels->AddSlot().AutoHeight().HAlign(HAlign_Right)
                [Fixed((j%5==0)?34.f:15.f,2,Rule(Grey(232,.8f),2))];
            if(j<20) Levels->AddSlot().FillHeight(1)[SNullWidget::NullWidget];
        }
        Gauge->AddSlot().Padding(0,4,4,4)[Levels];
        Gauge->AddSlot().HAlign(HAlign_Left).Padding(10,4,0,4)[SNew(SBox).WidthOverride(7)[Box(Grey(250,.11f),SNullWidget::NullWidget)]];
        auto IdentityBox=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Fixed(132,132,SAssignNew(FluidIcon,SBox))]
            +SVerticalBox::Slot().AutoHeight().Padding(0,12,0,3).HAlign(HAlign_Center)[Field(FluidName,16,White)]
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Field(FluidCount,19,Orange,true)];
        auto Pair=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(15,0,6,0)[Fixed(73,290,Gauge)]
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[IdentityBox];
        return Panel(Finish::Inset,Pair,FMargin(8));
    }
    void Flush()
    {
        if(!Node.IsValid())return;
        if(ConfirmClearUntil<FPlatformTime::Seconds())
        {
            ConfirmClearUntil=FPlatformTime::Seconds()+4.;
            Notice(Language(TEXT("清空将丢弃储罐中的流体。请在 4 秒内再点一次确认。"),TEXT("This discards the fluid in the tank. Click again within four seconds to confirm.")),4.f);
            return;
        }
        ConfirmClearUntil=0.;
        Issue(ESPControl::Flush,0,Node->OutputKind());
        Refresh();
    }
    View Controls()
    {
        OffLabel=Text(Language(TEXT("关"),TEXT("Off")),13,Light);
        OnLabel=Text(Language(TEXT("开"),TEXT("On")),13,Orange);
        auto Switch=SNew(SButton).ButtonStyle(FCoreStyle::Get(),"NoBorder").ContentPadding(FMargin(0))
            .OnClicked_Lambda([this]{
                if(Node.IsValid()){Issue(ESPControl::Pause,!Node->bStopOrders);Refresh();}
                return FReply::Handled();
            })
            .ToolTipText(Translate(TEXT("暂停后，已派出的无人机继续执行原航次。"),TEXT("Pausing stops new orders. Drones already in flight complete their trips.")))
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[OffLabel.ToSharedRef()]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8,0)[Fixed(60,25,SAssignNew(ToggleBox,SBox))]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[OnLabel.ToSharedRef()]];
        auto Body=SNew(SVerticalBox);
        Body->AddSlot().AutoHeight()[Caption(bSender?Language(TEXT("自动派单"),TEXT("Automatic dispatch")):Language(TEXT("自动请求"),TEXT("Automatic requests")))];
        auto Row=SNew(SHorizontalBox);
        Row->AddSlot().FillWidth(1).VAlign(VAlign_Center).HAlign(HAlign_Center)[Switch];
        if(IsOutletPanel())
            Row->AddSlot().AutoWidth().VAlign(VAlign_Center)[Fixed(169,36,FillOutletsButton())];
        else if(!bSender)
            Row->AddSlot().AutoWidth().VAlign(VAlign_Center)[Fixed(163,36,Button(Language(TEXT("选择货物"),TEXT("Choose item")),Symbol::Search,
                [this]{ShowPicker(Pages->GetActiveWidgetIndex()!=1);}))];
        Body->AddSlot().FillHeight(1).VAlign(VAlign_Center)[Row];
        Body->AddSlot().AutoHeight().HAlign(HAlign_Center)[Field(Orders,12,Light)];
        return Panel(Finish::Foot,Body,FMargin(27,11,27,15));
    }
    bool WasActive=false;
    void UpdateSwitch(bool Active)
    {
        if(WasActive==Active && Track)return;
        WasActive=Active;
        OffLabel->SetColorAndOpacity(Active?Light:Orange);
        OnLabel->SetColorAndOpacity(Active?Orange:Light);
        static const FSlateRoundedBoxBrush Groove(FLinearColor::White,13.f,Grey(36),1.5f);
        static const FSlateRoundedBoxBrush Cap(Grey(230),11.f,Grey(115),1.4f);
        ToggleBox->SetContent(SAssignNew(Track,SBorder).BorderImage(&Groove).BorderBackgroundColor(Active?Orange:Grey(100))
            .Padding(FMargin(3,2)).HAlign(Active?HAlign_Right:HAlign_Left).VAlign(VAlign_Center)
            [Fixed(21,21,SNew(SBorder).BorderImage(&Cap).Padding(0))]);
    }
    View Catalog()
    {
        auto Main=SNew(SVerticalBox);
        auto Title=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Mark(Symbol::Search,23)]
            +SHorizontalBox::Slot().FillWidth(1).Padding(9,0).VAlign(VAlign_Center)
            [IsOutletPanel()?View(Field(OutletPickerLabel,14,Orange,true)):View(Text(Language(TEXT("选择流体"),TEXT("Select a fluid")),15))]
            +SHorizontalBox::Slot().AutoWidth()[Fixed(106,34,Button(Language(TEXT("返回"),TEXT("Back")),Symbol::Return,[this]{ShowPicker(false);}))];
        Main->AddSlot().AutoHeight()[Title];
        Main->AddSlot().AutoHeight().Padding(0,10,0,11)[High(36,SAssignNew(SearchInput,SEditableTextBox)
            .Style(EditStyle()).HintText(bFluid?Translate(TEXT("搜索名称、液体或气体"),TEXT("Search name, liquid or gas")):Translate(TEXT("搜索物品名称"),TEXT("Search items")))
            .OnTextChanged_Lambda([this](const FText& Input){Search=Input.ToString().TrimStartAndEnd();Filter();}))];
        Main->AddSlot().FillHeight(1)[SAssignNew(Choices,SScrollBox).ScrollBarThickness(FVector2f(8,8))];
        return Panel(Finish::Console,Main,FMargin(16,16));
    }
    void ShowPicker(bool Visible)
    {
        if(bSender || !Pages || !Node.IsValid())return;
        Pages->SetActiveWidgetIndex(Visible?1:0);
        if(!Visible){Choices->ClearChildren();return;}
        if(Items.IsEmpty())
        {
            UModContentRegistry* Registry=UModContentRegistry::Get(Node->GetWorld());
            if(!Registry)return;
            TArray<FGameObjectRegistration> List;
            Registry->GetObtainableItemDescriptors(List,EGetObtainableItemDescriptorsFlags::IncludeNonSolid);
            for(auto& Row:List)
            {
                auto* C=Cast<UClass>(Row.RegisteredObject);
                if(!C || !C->IsChildOf(UFGItemDescriptor::StaticClass()) || !Node->AcceptsCargo(C)) continue;
                FString Name=NameOf(C);
                if(Name.IsEmpty())continue;
                if(bFluid)
                {
                    const bool Gas=UFGItemDescriptor::GetForm(C)==EResourceForm::RF_GAS;
                    Name=(Gas?Language(TEXT("气体  ·  "),TEXT("Gas  ·  ")):Language(TEXT("液体  ·  "),TEXT("Liquid  ·  ")))+Name;
                }
                Items.Emplace(Name,C);
            }
            Items.Sort([](const auto& A,const auto& B){return A.Key<B.Key;});
        }
        if(SearchInput->GetText().IsEmpty())Filter();
        else SearchInput->SetText(FText::GetEmpty());
    }
    void Filter()
    {
        if(!Choices || !Node.IsValid())return;
        Choices->ClearChildren();
        Choices->SetScrollOffset(0.f);
        static const auto Style=FButtonStyle(*ButtonStyle()).SetNormal(FSlateRoundedBoxBrush(Grey(33),2.f));
        int32 Matches=0;
        for(const auto& Pair:Items)
        {
            if(!Search.IsEmpty() && !Pair.Key.Contains(Search) && !Pair.Value->GetName().Contains(Search))
            {
                const FText ItemName=UFGItemDescriptor::GetItemName(Pair.Value);
                const auto* English=FTextInspector::GetSourceString(ItemName);
                const bool Gas=bFluid && UFGItemDescriptor::GetForm(Pair.Value)==EResourceForm::RF_GAS;
                const FString Category=bFluid?(Gas?TEXT("气体 Gas"):TEXT("液体 Liquid")):TEXT("");
                if(!Category.Contains(Search) && !ItemName.ToString().Contains(Search) && (!English || !English->Contains(Search))) continue;
            }
            ++Matches;
            auto Line=SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Fixed(41,41,Box(Grey(201),Picture(Pair.Value),FMargin(2),true))]
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(11,0)[Text(Pair.Key,13)];
            if(Pair.Value==CurrentKind())
                Line->AddSlot().AutoWidth().VAlign(VAlign_Center)[Mark(Symbol::Inbound,20)];
            Choices->AddSlot().Padding(0,2,4,2)[High(51,
                SNew(SButton).ButtonStyle(&Style).ContentPadding(FMargin(5,0))
                    .OnClicked_Lambda([this,What=Pair.Value]{Choose(What);return FReply::Handled();})[Line])];
        }
        if(!Matches)Choices->AddSlot().Padding(0,35)[Middle(Text(Language(TEXT("找不到匹配的货物"),TEXT("No matching items")),14,Light))];
    }
    void Choose(Kind Item)
    {
        if(!Node.IsValid())return;
        if(Item==CurrentKind()){ShowPicker(false);return;}
        if(IsOutletPanel()){AssignOutlet(Item);return;}
        if(Issue(ESPControl::Request,0,Item))
        {
            ShowPicker(false);
            Notice(Language(TEXT("已选择  "),TEXT("Requesting  "))+NameOf(Item));Refresh();
        }
    }
    void Refresh()
    {
        auto* T=Node.Get();
        if(!T || !Pilot.IsValid())return;
        FScopeLock Lock(&T->StockLock);
        auto* Inv=Pilot->GetInventory();
        Bag.Read(Inv,T->Fuels,bSender,!bFluid);
        Stock.Read(T->Warehouse,T->Fuels);
        Fuel.Read(T->FuelStore,T->Fuels);
        BagCount->SetText(Txt(FString::Printf(TEXT("%d / %d"),Bag.Used,Bag.Cells.Num())));
        const bool Online=T->HasAuthority()?T->Running():T->bRemoteOnline;
        PowerState->SetText(Online?Txt(TEXT("100 MW")):Translate(TEXT("未供电"),TEXT("Offline")));
        PowerState->SetColorAndOpacity(Online?Orange:Light);
        UpdateSwitch(!T->bStopOrders);
        int32 Away=0,Moving=0;
        for(int i=0;i<SixPort::Bays;++i)
        {
            FString Stage,Hint;
            bool Active=false;
            if(bSender && T->Fleet.IsValidIndex(i))
            {
                const auto& Trip=T->Fleet[i];
                Stage=Activity(Trip.Stage());
                Active=SixPort::IsAway(Trip.Stage());
                if(Trip.Quantity>0)
                {
                    Moving+=Trip.Quantity;
                    Hint=NameOf(Trip.Item)+TEXT("   × ")+FormatCount(Trip.Quantity,bFluid);
                }
                if(IsValid(Trip.Destination.Get()))
                {
                    auto* Dest=Trip.Destination.Get();
                    if(!Hint.IsEmpty())Hint+=TEXT("\n");
                    Hint+=Dest->StationName.IsEmpty()?TowerLabel(Dest):Dest->StationName;
                }
            }
            else
            {
                Active=(T->Occupied&(1u<<i))!=0;
                Stage=Active?Language(TEXT("已占用"),TEXT("Reserved")):Language(TEXT("空闲"),TEXT("Free"));
            }
            Away+=Active?1:0;
            if(IsOutletPanel())
            {
                Lamps[i]->SetBorderBackgroundColor(Active?Orange:Grey(100));
                continue;
            }
            Labels[i]->SetText(Txt(Stage));
            Labels[i]->SetColorAndOpacity(Active?Orange:White);
            if(PadHints[i]!=Hint)
            {
                PadHints[i]=Hint;
                Pads[i]->SetToolTipText(Txt(Hint));
            }
            Lamps[i]->SetBorderBackgroundColor(Active?Orange:Grey(119));
        }
        FleetValue->SetText(Txt(FString::Printf(TEXT("%d / 6  "),SixPort::Bays-Away)+
            (bSender?Language(TEXT("待命"),TEXT("ready")):Language(TEXT("空闲"),TEXT("free")))));
        FString Status;
        if(T->bStopOrders)Status=Language(TEXT("已暂停新订单"),TEXT("New orders paused"));
        else if(!Online)Status=Language(TEXT("请检查供电和待机开关"),TEXT("Check power and standby"));
        else if(IsOutletPanel())Status=OutletStatus(Away);
        else if(!bSender && !T->KindRequested && (T->Contents>0 || Stock.Units>0))Status=Language(TEXT("接收已取消，剩余库存继续输出"),TEXT("Request cancelled. Stored goods still available."));
        else if(!bSender && !T->KindRequested) Status=Language(TEXT("请先选择接收货物"),TEXT("Choose an item to receive"));
        else if(bSender && T->bNeedsFuel)Status=Language(TEXT("往返燃料不足"),TEXT("Insufficient fuel for a round trip"));
        else if(bSender && !Fuel.Used && T->ReserveEnergy<=0)Status=Language(TEXT("等待补充燃料"),TEXT("Waiting for fuel"));
        else if(Away>0)Status=Language(TEXT("正在执行配送任务"),TEXT("Delivery in progress"));
        else if(bSender)Status=Language(TEXT("等待匹配同频道订单"),TEXT("Waiting for matching orders"));
        else if((bFluid?T->Contents:Stock.Units)>=T->Target)Status=Language(TEXT("已达到目标库存"),TEXT("Target stock reached"));
        else Status=Language(TEXT("等待同频道发送塔供货"),TEXT("Waiting for a matching supplier"));
        Orders->SetText(Txt(Status));
        Orders->SetColorAndOpacity((Online && !T->bNeedsFuel && !T->bStopOrders)?Light:Orange);
        const FString UnitText=bFluid?TEXT(""):Language(TEXT(" 件"),TEXT(" items"));
        Transit->SetText(Txt(FormatCount(bSender?Moving:T->Incoming,bFluid)+UnitText));
        if(FuelEnergy)
        {
            const int64 TotalMJ=FMath::RoundToInt64(Fuel.StoredMJ+T->ReserveEnergy);
            FuelEnergy->SetText(Txt(FText::AsNumber(TotalMJ).ToString()+TEXT(" MJ")));
        }
        if(!bFluid)
        {
            Stored->SetText(Txt(FString::Printf(TEXT("%d / %d"),Stock.Used,Stock.Cells.Num())+Language(TEXT(" 格     "),TEXT(" slots    "))+FormatCount(Stock.Units,false)+UnitText));
        }
        else
        {
            Stored->SetText(Txt(FormatCount(T->Contents,true)+TEXT("  /  3,200 m³")));
            const float Portion=FMath::Clamp(float(T->Contents)/SixPort::Tank,0.f,1.f);
            Fill->SetHeightOverride(282.f*Portion);
            FluidCount->SetText(Txt(FString::Printf(TEXT("%.1f %%"),Portion*100.f)));
        }
        if(IsOutletPanel()) RefreshOutlets();
        if(Shown!=CurrentKind() || (bFluid && TankItem!=T->OutputKind()) || !bKindInitialized)
        {
            bKindInitialized=true;Shown=CurrentKind();
            if(TargetName)
            {
                CancelButton->SetEnabled(Shown!=nullptr);
                TargetName->SetText(Txt(!Shown && IsOutletPanel()?Language(TEXT("点击选择货物"),TEXT("Choose cargo")):NameOf(Shown)));
                TargetIcon->SetContent(Shown?Picture(Shown):Middle(Mark(bFluid?Symbol::Water:Symbol::Cargo,30,Light)));
            }
            if(bFluid)
            {
                TankItem=T->OutputKind();
                FluidName->SetText(Txt(TankItem?NameOf(TankItem):Language(TEXT("空罐"),TEXT("Empty tank"))));
                FluidIcon->SetContent(TankItem?Picture(TankItem,true):Middle(Mark(Symbol::Water,84,Grey(94))));
                FLinearColor Color=TankItem?UFGItemDescriptor::GetFluidColorLinear(TankItem):Orange;
                if(Color.GetMax()<.10f || Color.GetLuminance()<.035f) Color=Grey(143);
                Color.A=1.f;
                FillColor->SetBorderBackgroundColor(Color);
            }
        }
        if(NoticeUntil>=0. && NoticeUntil<=FPlatformTime::Seconds())
        {
            NoticeUntil=-1.;
            Message->SetText(Txt(Tip()));
            Message->SetColorAndOpacity(Light);
        }
    }
    bool bKindInitialized=false;
};

void ASPLogisticsTower::ReportEdit(ESPResult Result)
{
    if(Console.IsValid())Console->Feedback(Result);
}
void ASPLogisticsTower::OpenConsole(AFGCharacterPlayer* Player)
{
    if(Console.IsValid() || !Player || !GetWorld()) return;
    auto* Screen=GetWorld()->GetGameViewport();
    auto* PC=Cast<APlayerController>(Player->GetController());
    if(!Screen || !PC)return;
    SAssignNew(Console,SSPConsole).Tower(this).Player(Player);
    Console->bShowedCursor=PC->bShowMouseCursor;
    Screen->AddViewportWidgetContent(Console.ToSharedRef(),9000);
    PC->bShowMouseCursor=true;
    FInputModeUIOnly Mode;
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    Mode.SetWidgetToFocus(Console);
    PC->SetInputMode(Mode);
}
void ASPLogisticsTower::CloseConsole()
{
    if(!Console.IsValid()) return;
    auto Panel=Console;
    Console.Reset();
    if(GetWorld())
        if(auto* Screen=GetWorld()->GetGameViewport()) Screen->RemoveViewportWidgetContent(Panel.ToSharedRef());
    if(Panel->Pilot.IsValid())
        if(auto* PC=Cast<APlayerController>(Panel->Pilot->GetController()))
        {
            PC->bShowMouseCursor=Panel->bShowedCursor;
            PC->SetInputMode(FInputModeGameOnly());
        }
}

