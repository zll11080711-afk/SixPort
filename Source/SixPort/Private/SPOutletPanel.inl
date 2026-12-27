// Solid receiving station controls, part of SSPConsole.
    int32 SelectedOutlet=5;
    TSharedPtr<SOutletPlan> Plan;
    TSharedPtr<SButton> OutletButtons[SixPort::Bays];
    TSharedPtr<SBox> OutletFaces[SixPort::Bays];
    TSharedPtr<SBorder> BeltLights[SixPort::Bays];
    TSharedPtr<STextBlock> LocationLabel,OutletPickerLabel,OutletCount,ItemFigures,TargetLimit;
    TSharedPtr<SWidget> FillEmpty,TargetRow;
    Kind Displayed[SixPort::Bays];
    bool WasConnected[SixPort::Bays]={};
    bool IsOutletPanel() const { return !bSender && !bFluid; }
    Kind CurrentKind() const
    {
        if(!Node.IsValid()) return nullptr;
        if(!IsOutletPanel()) return Node->KindRequested;
        return Node->OutletFilters.IsValidIndex(SelectedOutlet)?Node->OutletFilters[SelectedOutlet]:Kind{};
    }
    void SelectOutlet(int32 Index)
    {
        if(!Node.IsValid() || !Node->OutletFilters.IsValidIndex(Index)) return;
        SelectedOutlet=Index;
        NoticeUntil=0.;
        Refresh();
        ShowPicker(true);
    }
    void AssignOutlet(Kind Item)
    {
        if(!Node.IsValid())return;
        const Kind Previous=CurrentKind();
        if(!Issue(ESPControl::Outlet,0,Item,SelectedOutlet))return;
        ShowPicker(false);
        Refresh();
        if(Previous && !Node->HasRequest(Previous) && Node->StockOf(Previous)>0)
            Notice(NameOf(Previous)+Language(TEXT("  已留在货仓。可重新指定出口，或按 Shift + 左键取出。"),TEXT(" is still in storage. Assign another outlet or Shift-click to take it.")),5.f);
        else if(Item) Notice(OutletName(SelectedOutlet)+TEXT("    →    ")+NameOf(Item));
        else Notice(OutletName(SelectedOutlet)+Language(TEXT("    已关闭"),TEXT("    Closed")));
    }
    void CopyToEmpty()
    {
        const Kind Item=CurrentKind();
        if(!Item)return;
        if(!Issue(ESPControl::Fill,0,Item,SelectedOutlet))return;
        ShowPicker(false);
        Refresh();
        Notice(Language(TEXT("其余空口已设为  "),TEXT("Empty outlets set to  "))+NameOf(Item));
    }
    View FillOutletsButton()
    {
        FillEmpty=Button(Language(TEXT("填充空口"),TEXT("Fill empty")),Symbol::Outbound,[this]{CopyToEmpty();});
        FillEmpty->SetToolTipText(Translate(TEXT("把选中货物分给所有未设置的出口，保留已有筛选。"),TEXT("Apply this item to all empty outlets. Keep existing filters.")));
        return FillEmpty.ToSharedRef();
    }
    static FLinearColor ConnectedLight(){return FLinearColor::FromSRGBColor(FColor(111,208,218));}
    View OutletBoard()
    {
        auto Map=SNew(SOverlay);
        Map->AddSlot()[SAssignNew(Plan,SOutletPlan)];
        static const FSlateRoundedBoxBrush Edge(FLinearColor::White,5.f);
        for(int32 i=0;i<SixPort::Bays;++i)
        {
            const auto P=OutletCenter(i);
            auto Tile=SNew(SOverlay)
                +SOverlay::Slot().Padding(0,0,0,4)[SAssignNew(OutletFaces[i],SBox)]
                +SOverlay::Slot().VAlign(VAlign_Bottom).HAlign(HAlign_Center)
                    [Fixed(27,4,SAssignNew(BeltLights[i],SBorder).Padding(0).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")))];
            Map->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(P.X-29,P.Y-29,0,0)
                [Fixed(58,58,SAssignNew(OutletButtons[i],SButton).ButtonStyle(FCoreStyle::Get(),"NoBorder")
                    .ContentPadding(FMargin(0)).HAlign(HAlign_Fill).VAlign(VAlign_Fill)
                    .OnClicked_Lambda([this,i]{SelectOutlet(i);return FReply::Handled();})
                    [SNew(SBorder).BorderImage(&Edge).Padding(3)
                        .BorderBackgroundColor_Lambda([this,i]{
                            if(SelectedOutlet==i) return Orange;
                            if(OutletButtons[i] && OutletButtons[i]->IsHovered())return White;
                            return Grey(102);
                        })
                        [Box(Grey(30),Tile,FMargin(2),true)]] )];
        }
        Map->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0,0,0,6)
            [Text(Language(TEXT("正面 · 控制面板"),TEXT("Front · Control panel")),12,Light,true)];
        auto Key=[](FLinearColor Tint,FString Name)->View{
            return SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,7,0)[Fixed(18,4,Rule(Tint,4))]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(Name,11,Light)];
        };
        auto Legend=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().Padding(0,0,22,0)[Key(ConnectedLight(),Language(TEXT("已接传送带"),TEXT("Belt connected")))]
            +SHorizontalBox::Slot().AutoWidth()[Key(Grey(120),Language(TEXT("未接传送带"),TEXT("No belt")))];
        auto Title=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Mark(Symbol::Outbound,23)]
            +SHorizontalBox::Slot().FillWidth(1).Padding(8,0).VAlign(VAlign_Center)[Text(Language(TEXT("出料口 · 俯视图"),TEXT("Outlets · Top view")),14,White,true)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Field(OutletCount,12,Orange,true)];
        auto Rack=SNew(SHorizontalBox);
        for(int32 i=0;i<SixPort::Bays;++i)
        {
            Rack->AddSlot().AutoWidth().Padding(0,0,3,0)[Fixed(12,4,SAssignNew(Lamps[i],SBorder).Padding(0)
                .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")))];
            Lamps[i]->SetToolTipText(Txt(Language(TEXT("泊位 "),TEXT("Landing pad "))+FString::FromInt(i+1)));
        }
        auto Data=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Mark(Symbol::Berth,26)]
            +SHorizontalBox::Slot().FillWidth(1).Padding(9,0,0,0).VAlign(VAlign_Center)
                [SNew(SVerticalBox)
                    +SVerticalBox::Slot().AutoHeight()[Field(FleetValue,12)]
                    +SVerticalBox::Slot().AutoHeight().Padding(0,3,0,0)[Rack]]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,16,0)[Fixed(1,27,Rule(Grey(79)))]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Mark(Symbol::Power,23)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6,0,0,0)[Field(PowerState,13)];
        auto Layout=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight().Padding(13,6,13,4)[High(32,Title)]
            +SVerticalBox::Slot().AutoHeight().Padding(13,0,13,0)[Rule()]
            +SVerticalBox::Slot().FillHeight(1).VAlign(VAlign_Center).HAlign(HAlign_Center)[Fixed(312,302,Map)]
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,0,0,9)[Legend];
        return Panel(Finish::Casing,SNew(SVerticalBox)
            +SVerticalBox::Slot().FillHeight(1)[Panel(Finish::Inset,Layout)]
            +SVerticalBox::Slot().AutoHeight().Padding(0,9,0,0)[High(53,Panel(Finish::Inset,Data,FMargin(21,0)))],FMargin(13,13,13,19));
    }
    View OutletSettings()
    {
        auto Heading=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Field(LocationLabel,14,White,true)]
            +SHorizontalBox::Slot().AutoWidth()[Fixed(126,29,SAssignNew(CancelButton,SButton).ButtonStyle(ButtonStyle())
                .ContentPadding(FMargin(0)).VAlign(VAlign_Center).HAlign(HAlign_Center)
                .ToolTipText(Translate(TEXT("仅清除此出口。若这是最后一个同类出口，将召回该货物的在途订单，保留仓内库存。"),TEXT("Clear this outlet. Removing the last outlet for an item recalls its shipments and keeps stored cargo.")))
                .OnClicked_Lambda([this]{AssignOutlet(nullptr);return FReply::Handled();})
                [SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Mark(Symbol::Close,15)]
                    +SHorizontalBox::Slot().AutoWidth().Padding(6,0,0,0).VAlign(VAlign_Center)[Text(Language(TEXT("关闭出口"),TEXT("Clear outlet")),12)]])];
        auto ItemRow=SNew(SButton).ButtonStyle(FCoreStyle::Get(),"NoBorder").ContentPadding(FMargin(0))
            .OnClicked_Lambda([this]{ShowPicker(Pages->GetActiveWidgetIndex()!=1);return FReply::Handled();})
            [Panel(Finish::Inset,SNew(SHorizontalBox)
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Fixed(39,39,SAssignNew(TargetIcon,SBox))]
                +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(9,0)
                    [SNew(SVerticalBox)
                        +SVerticalBox::Slot().AutoHeight()[Field(TargetName,13,Orange,true)]
                        +SVerticalBox::Slot().AutoHeight()[Field(ItemFigures,11,Light)]]
                +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Mark(Symbol::Search,21)],FMargin(9,5))];
        auto Info=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Text(Language(TEXT("目标库存"),TEXT("Target stock")),12,White)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Field(TargetLimit,11,Light)];
        TargetRow=SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1).Padding(0,0,9,0)
            [SAssignNew(TargetInput,SSpinBox<int32>).Style(NumberStyle()).Font(Font(15))
                .MinValue(0).MaxValue_Lambda([this]()->TOptional<int32>{return CurrentKind()?Node->StockLimit(CurrentKind()):0;})
                .Value_Lambda([this]{
                    auto* Rule=Node.IsValid()?Node->FindRequest(CurrentKind()):nullptr;
                    return DragTarget.Get(Rule?Rule->Goal(Node->StockLimit(Rule->Item)):0);
                })
                .OnBeginSliderMovement_Lambda([this]{if(TargetInput)DragTarget=TargetInput->GetValue();})
                .OnValueChanged_Lambda([this](int32 V){if(DragTarget.IsSet()) DragTarget=V;})
                .OnValueCommitted_Lambda([this](int32 V,ETextCommit::Type){
                    DragTarget.Reset();
                    if(CurrentKind()) Issue(ESPControl::Target,V,CurrentKind());
                })]
            +SHorizontalBox::Slot().AutoWidth()[Fixed(103,35,Button(Language(TEXT("最大"),TEXT("Max")),Symbol::Dial,[this]{
                if(CurrentKind()) Issue(ESPControl::Target,-1,CurrentKind());
                Refresh();
            }))];
        TargetRow->SetToolTipText(Translate(TEXT("每种货物平均分配仓位。多个出口共用同一种货物的目标。设为 0 只出货，点最大随货物种类自动调整。"),TEXT("Items split storage evenly. Identical items share one target. Set 0 to drain or Max to follow the available share.")));
        auto Fields=SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[Heading]
            +SVerticalBox::Slot().FillHeight(1).Padding(0,8,0,7)[ItemRow]
            +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)[High(23,Info)]
            +SVerticalBox::Slot().AutoHeight()[High(35,TargetRow.ToSharedRef())];
        return Panel(Finish::Foot,Fields,FMargin(20,15,20,18));
    }
    FString OutletStatus(int32 Away) const
    {
        int32 Assigned=0;
        bool Full=true;
        for(const auto& Rule:Node->StockRequests)
        {
            const int32 Held=Node->Warehouse->GetNumItems(Rule.Item);
            Assigned+=Held;
            if(Held<Rule.Goal(Node->StockLimit(Rule.Item)))Full=false;
        }
        if(Stock.Units>Assigned)return Language(TEXT("仓内有未分配的货物，请指定出口或取出"),TEXT("Assign or remove unfiltered stock"));
        if(Node->StockRequests.IsEmpty())return Language(TEXT("点击左图的 ＋ 选择出口货物"),TEXT("Click + on the map to assign cargo"));
        if(Away>0)return Language(TEXT("正在执行配送任务"),TEXT("Delivery in progress"));
        if(Full)return Language(TEXT("无需补货"),TEXT("No restock needed"));
        if(Stock.Used==Stock.Cells.Num())return Language(TEXT("仓库已满，请检查出料"),TEXT("Storage full. Check output belts."));
        return Language(TEXT("等待同频道发送塔供货"),TEXT("Waiting for a matching supplier"));
    }
    void RefreshOutlets()
    {
        auto* T=Node.Get();
        Plan->Highlight(SelectedOutlet);
        int32 Count=0,Shared=0;
        const Kind Selected=CurrentKind();
        for(int32 i=0;i<SixPort::Bays;++i)
        {
            const Kind Item=T->OutletFilters.IsValidIndex(i)?T->OutletFilters[i]:Kind{};
            const bool Connected=T->Belts.IsValidIndex(i) && T->Belts[i]->IsConnected();
            if(Item) ++Count;
            if(Item && Item==Selected)++Shared;
            if(!bKindInitialized || Displayed[i]!=Item || WasConnected[i]!=Connected)
            {
                Displayed[i]=Item;
                WasConnected[i]=Connected;
                BeltLights[i]->SetBorderBackgroundColor(Connected?ConnectedLight():Grey(120));
                OutletFaces[i]->SetContent(Item?Box(Grey(207),Picture(Item),FMargin(2),true):
                    Box(Grey(56),Middle(Text(TEXT("+"),22,Light,true)),FMargin(0),true));
                OutletButtons[i]->SetToolTipText(Txt(OutletName(i)+TEXT("\n")+
                    (Item?NameOf(Item):Language(TEXT("点击选择货物"),TEXT("Choose cargo")))+TEXT("\n")+
                    (Connected?Language(TEXT("已接传送带"),TEXT("Belt connected")):Language(TEXT("未接传送带"),TEXT("No belt")))));
            }
        }
        OutletCount->SetText(Txt(FString::Printf(TEXT("%d / 6"),Count)));
        LocationLabel->SetText(Txt(OutletName(SelectedOutlet)));
        OutletPickerLabel->SetText(Txt(OutletName(SelectedOutlet)));
        TargetRow->SetEnabled(Selected!=nullptr);
        FillEmpty->SetEnabled(Selected && Count<SixPort::Bays);
        if(const auto* Rule=T->FindRequest(Selected))
        {
            const auto Limit=T->StockLimit(Selected);
            const int32 Held=T->Warehouse->GetNumItems(Selected);
            ItemFigures->SetText(Txt(PanelChinese()?FString::Printf(TEXT("库存 %d    在途 %d"),Held,Rule->Incoming):
                FString::Printf(TEXT("Stock %d    Inbound %d"),Held,Rule->Incoming)));
            TargetLimit->SetText(Txt(PanelChinese()?FString::Printf(TEXT("%d 个出口  ·  上限 %d"),Shared,Limit):
                FString::Printf(TEXT("%d %s  ·  Max %d"),Shared,Shared==1?TEXT("outlet"):TEXT("outlets"),Limit)));
        }
        else
        {
            ItemFigures->SetText(Translate(TEXT("此出口已关闭"),TEXT("Outlet closed")));
            TargetLimit->SetText(FText::GetEmpty());
        }
    }
