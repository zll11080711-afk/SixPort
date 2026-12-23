#pragma once
#include "SPStationStyle.h"
#include "Resources/FGItemDescriptor.h"
#include "Engine/Texture2D.h"
#include "UObject/StrongObjectPtr.h"
#include "Input/DragAndDrop.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Internationalization/TextLocalizationResource.h"
#include "Misc/Paths.h"

namespace SPStation
{
using Kind=TSubclassOf<UFGItemDescriptor>;
inline FString NameOf(Kind Item)
{
    if(!Item)return Language(TEXT("未选择"),TEXT("Not set"));
    const FText Name=UFGItemDescriptor::GetItemName(Item);
    if(!PanelChinese())
    {
        if(const auto* Source=FTextInspector::GetSourceString(Name);Source && !Source->IsEmpty())return *Source;
    }
    else if(!SixPort::Chinese())
    {
        // Read the installed game's translation for this key, never change the global culture.
        static const auto Simplified=[]{
            FTextLocalizationResource Strings;
            Strings.LoadFromDirectory(FPaths::ProjectContentDir()/TEXT("Localization/AllStringTables/zh-Hans"),0);
            return Strings;
        }();
        if(const auto* Entry=Simplified.Entries.Find(FTextInspector::GetTextId(Name));Entry && Entry->LocalizedString)
            return *Entry->LocalizedString;
    }
    return Name.ToString();
}
inline FString FormatCount(int32 Amount,bool Fluid)
{
    return Fluid?FString::Printf(TEXT("%.2f m³"),Amount/1000.):FText::AsNumber(Amount).ToString();
}

// The game's item descriptors provide the images. Keep the texture and brush alive
// for the lifetime of the Slate image, including its optional drag preview.
struct FItemArt
{
    TStrongObjectPtr<UTexture2D> Texture;
    FSlateBrush Brush;
    explicit FItemArt(UTexture2D* Image):Texture(Image)
    {
        Brush.SetResourceObject(Image);
        Brush.DrawAs=ESlateBrushDrawType::Image;
        Brush.ImageSize=FVector2f(64,64);
    }
};
inline View Picture(Kind Type,bool Big=false)
{
    auto* Image=Type && Big?UFGItemDescriptor::GetBigIcon(Type):nullptr;
    if(!Image && Type) Image=UFGItemDescriptor::GetSmallIcon(Type);
    if(!Image)return Middle(Mark(Symbol::Cargo,26,Grey(70)));
    auto Art=MakeShared<FItemArt>(Image);
    return SNew(SImage).Image_Lambda([Art]()->const FSlateBrush*{return &Art->Brush;});
}
inline View StackIcon(Kind Type,int32 Amount)
{
    auto Canvas=SNew(SOverlay);
    Canvas->AddSlot().Padding(1)[Picture(Type)];
    if(Amount>0)
    {
        const int32 Size=Amount>999?9:11;
        Canvas->AddSlot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)
            [Box(Orange,Text(FString::FromInt(Amount),Size,FLinearColor::White,true),FMargin(4,0),true)];
    }
    return Canvas;
}
enum class Bin:uint8 { Backpack, Storage, Fuel, Auto };
struct FSlotRef
{
    Bin Source=Bin::Backpack;
    int32 Slot=-1;
    Kind Type;
};
enum class Action:uint8 { Stack, All, Drop, Half, Split };
using FMove=TFunction<void(const FSlotRef&,Bin,int32,Action)>;

class FStationDrag final:public FDragDropOperation
{
public:
    DRAG_DROP_OPERATOR_TYPE(FStationDrag,FDragDropOperation)
    FSlotRef From;
    TSharedPtr<SWidget> Preview;
    FStationDrag(){bCreateNewWindow=false;}
    static TSharedRef<FStationDrag> Start(const FSlotRef& Slot,int32 Num)
    {
        auto Drag=MakeShared<FStationDrag>();
        Drag->From=Slot;
        Drag->Preview=Fixed(47,47,Box(Grey(208,.93f),StackIcon(Slot.Type,Num),FMargin(1),true));
        Drag->Construct();
        return Drag;
    }
    virtual TSharedPtr<SWidget> GetDefaultDecorator() const override{return Preview;}
};

class SInventoryCell final:public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SInventoryCell):_Source(Bin::Storage),_Index(0){}
        SLATE_ARGUMENT(Bin,Source)
        SLATE_ARGUMENT(int32,Index)
        SLATE_ARGUMENT(FMove,MoveStack)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args)
    {
        From.Source=Args._Source;
        From.Slot=Args._Index;
        Move=Args._MoveStack;
        ChildSlot[SNew(SBorder).Padding(1.6f).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
            .BorderBackgroundColor_Lambda([this]{
                if(IsHovered() || Highlight) return Orange;
                if(From.Type && IsFuel && From.Source==Bin::Backpack)return Grey(235);
                return Grey(0,0);
            })
            [SAssignNew(Face,SBorder).Padding(0).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                .BorderBackgroundColor_Lambda([this]{
                    if(From.Type)return IsHovered()?Grey(252):Grey(207);
                    return From.Source==Bin::Backpack?Grey(117,.53f):Grey(93);
                })]];
    }
    void Update(Kind Item,int32 Count,bool Fuel,bool CanSend,bool CanLoad)
    {
        if(From.Type==Item && Count==Num && IsFuel==Fuel)return;
        From.Type=Item;Num=Count;IsFuel=Fuel;
        if(!Item)
        {
            Face->SetContent(SNullWidget::NullWidget);
            SetToolTipText(FText::GetEmpty());
            return;
        }
        Face->SetContent(StackIcon(Item,Count));
        FString Hint=NameOf(Item)+TEXT("   × ")+FString::FromInt(Count);
        if(From.Source!=Bin::Backpack || (CanSend && (CanLoad || Fuel)))
        {
            Hint+=Language(TEXT("\nShift + 左键转移一组，Ctrl + 左键转移同类"),TEXT("\nShift-click to transfer one stack, Ctrl-click for all of this type"));
            if(Fuel && From.Source==Bin::Backpack)
                Hint+=CanLoad?Language(TEXT("\n快捷转移到燃料舱，拖进货仓可作为货物"),TEXT("\nQuick transfer refuels. Drag to storage to ship as cargo.")):
                    Language(TEXT("\n快捷转移到燃料舱"),TEXT("\nQuick transfer refuels"));
        }
        if(Num>1)Hint+=Language(TEXT("\n右键平分，长按右键指定数量"),TEXT("\nRight-click to split in half, hold for a custom amount"));
        SetToolTipText(Txt(Hint));
    }
    virtual FReply OnMouseButtonDown(const FGeometry&,const FPointerEvent& E) override
    {
        if(!From.Type)return FReply::Unhandled();
        if(E.GetEffectingButton()==EKeys::RightMouseButton)
        {
            Pressed=From.Type;
            RightDown=FPlatformTime::Seconds();
            return FReply::Handled().CaptureMouse(AsShared());
        }
        if(E.GetEffectingButton()!=EKeys::LeftMouseButton)return FReply::Unhandled();
        RightDown=0.;
        Pressed=From.Type;
        return FReply::Handled().CaptureMouse(AsShared()).DetectDrag(AsShared(),EKeys::LeftMouseButton);
    }
    virtual FReply OnMouseButtonDoubleClick(const FGeometry& Area,const FPointerEvent& E) override
    {
        return OnMouseButtonDown(Area,E);
    }
    virtual void Tick(const FGeometry& Area,const double Time,const float Delta) override
    {
        SCompoundWidget::Tick(Area,Time,Delta);
        if(RightDown>0. && HasMouseCapture() && FPlatformTime::Seconds()-RightDown>=.35)
        {
            RightDown=0.;
            if(Pressed && From.Type==Pressed && Num>1)Move(From,From.Source,-1,Action::Split);
            Pressed=nullptr;
        }
    }
    virtual FReply OnMouseButtonUp(const FGeometry& Area,const FPointerEvent& E) override
    {
        if(!HasMouseCapture())return FReply::Unhandled();
        if(From.Type && Pressed==From.Type && Area.IsUnderLocation(E.GetScreenSpacePosition()))
        {
            if(E.GetEffectingButton()==EKeys::RightMouseButton && RightDown>0. && Num>1)
                Move(From,From.Source,-1,FPlatformTime::Seconds()-RightDown>=.35?Action::Split:Action::Half);
            else if(E.GetEffectingButton()==EKeys::LeftMouseButton && !RightDown && (E.IsControlDown() || E.IsShiftDown()))
                Move(From,From.Source==Bin::Backpack?Bin::Auto:Bin::Backpack,-1,E.IsControlDown()?Action::All:Action::Stack);
        }
        Pressed=nullptr;RightDown=0.;
        return FReply::Handled().ReleaseMouseCapture();
    }
    virtual FReply OnDragDetected(const FGeometry&,const FPointerEvent& E) override
    {
        if(!From.Type || From.Type!=Pressed || !E.IsMouseButtonDown(EKeys::LeftMouseButton))return FReply::Unhandled();
        Pressed=nullptr;
        return FReply::Handled().BeginDragDrop(FStationDrag::Start(From,Num));
    }
    virtual void OnDragEnter(const FGeometry&,const FDragDropEvent& E) override
    {
        if(auto Op=E.GetOperationAs<FStationDrag>()) Highlight=Op->From.Source!=From.Source || Op->From.Slot!=From.Slot;
    }
    virtual void OnDragLeave(const FDragDropEvent&) override{Highlight=false;}
    virtual FReply OnDrop(const FGeometry&,const FDragDropEvent& E) override
    {
        Highlight=false;
        if(auto Op=E.GetOperationAs<FStationDrag>())
        {
            Move(Op->From,From.Source,From.Slot,E.IsControlDown() && Op->From.Source!=From.Source?Action::All:Action::Drop);
            return FReply::Handled();
        }
        return FReply::Unhandled();
    }
private:
    TSharedPtr<SBorder> Face;
    FSlotRef From;
    FMove Move;
    Kind Pressed;
    double RightDown=0.;
    int32 Num=0;
    bool IsFuel=false,Highlight=false;
};

struct FGrid
{
    TArray<TSharedPtr<SInventoryCell>> Cells;
    TSharedPtr<SVerticalBox> Rows;
    Bin Source=Bin::Backpack;
    int32 Columns=9;
    float Pitch=44.f;
    FMove Transfer;
    int32 Used=0,Units=0;
    double StoredMJ=0.;
    View Create(Bin Store,float Stride,int32 Width,FMove Callback)
    {
        Cells.Reset();
        Source=Store;
        Columns=Width;
        Pitch=Stride;
        Transfer=MoveTemp(Callback);
        Rows=SNew(SVerticalBox);
        return Rows.ToSharedRef();
    }
    void Read(UFGInventoryComponent* Store,const TMap<Kind,float>& Fuels,bool CanSend=false,bool CanLoad=false)
    {
        if(!Store || !Rows)return;
        const int32 Count=Store->GetSizeLinear();
        if(Cells.Num()!=Count)
        {
            Cells.Reset();Rows->ClearChildren();
            TSharedPtr<SHorizontalBox> Row;
            for(int32 i=0;i<Count;++i)
            {
                if(i%Columns==0)
                {
                    Row=SNew(SHorizontalBox);
                    Rows->AddSlot().AutoHeight()[Row.ToSharedRef()];
                }
                auto Cell=SNew(SInventoryCell).Source(Source).Index(i).MoveStack(Transfer);
                Cells.Add(Cell);
                Row->AddSlot().AutoWidth()[Fixed(Pitch,Pitch,Cell)];
            }
        }
        Used=0;Units=0;StoredMJ=0.;
        for(int32 i=0;i<Count;++i)
        {
            FInventoryStack S;
            const bool Valid=Store->GetStackFromIndex(i,S) && S.HasItems();
            Kind Item=Valid?S.Item.GetItemClass():Kind{};
            const bool Fuel=Source==Bin::Backpack && Fuels.Contains(Item);
            Cells[i]->Update(Item,Valid?S.NumItems:0,Fuel,CanSend,CanLoad);
            if(Valid)
            {
                ++Used;Units+=S.NumItems;
                if(Source==Bin::Fuel) StoredMJ+=double(S.NumItems)*UFGItemDescriptor::GetEnergyValue(Item);
            }
        }
    }
};
}

