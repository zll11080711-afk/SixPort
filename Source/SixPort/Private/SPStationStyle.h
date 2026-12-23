#pragma once
#include "SPText.h"
#include "Misc/ConfigCacheIni.h"
#include "Styling/CoreStyle.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"

namespace SPStation
{
// Console-only preference. Keep the game's locale, build menu and save untouched.
inline bool& PanelChinese()
{
    static bool Chinese=[]{
        bool Value=SixPort::Chinese();
        if(GConfig)GConfig->GetBool(TEXT("SixPort"),TEXT("ChinesePanel"),Value,GGameUserSettingsIni);
        return Value;
    }();
    return Chinese;
}
inline FString Language(const TCHAR* CN,const TCHAR* EN){return PanelChinese()?CN:EN;}
inline FText Translate(const TCHAR* CN,const TCHAR* EN){return FText::FromString(Language(CN,EN));}
using View=TSharedRef<SWidget>;
inline FText Txt(const FString& S){return FText::FromString(S);}
inline FLinearColor Grey(uint8 N,float A=1.f)
{
    auto C=FLinearColor::FromSRGBColor(FColor(N,N,N)); C.A=A;return C;
}
inline const auto Orange=FLinearColor::FromSRGBColor(FColor(242,154,57));
inline const auto White=Grey(246);
inline const auto Light=Grey(207);
inline const auto Muted=Grey(166);
inline const auto Dark=Grey(27);
inline FSlateFontInfo Font(int32 Points,bool Bold=false)
{
    return FCoreStyle::GetDefaultFontStyle(Bold?"Bold":"Regular",Points);
}
inline TSharedRef<STextBlock> Text(const FString& S,int32 Size=13,FLinearColor Tint=White,bool Bold=false)
{
    return SNew(STextBlock).Text(Txt(S)).ColorAndOpacity(Tint).Font(Font(Size,Bold))
        .OverflowPolicy(ETextOverflowPolicy::Ellipsis);
}
inline View Box(FLinearColor Color,View Inner,FMargin Pad=FMargin(0),bool Round=false)
{
    static const FSlateRoundedBoxBrush Radius(FLinearColor::White,3.f);
    return SNew(SBorder).Padding(Pad).BorderImage(Round?&Radius:FCoreStyle::Get().GetBrush("WhiteBrush"))
        .BorderBackgroundColor(Color)[Inner];
}
inline View Fixed(float X,float Y,View Inner)
{
    return SNew(SBox).WidthOverride(X).HeightOverride(Y)[Inner];
}
inline View High(float Height,View Inner)
{
    return SNew(SBox).HeightOverride(Height)[Inner];
}
inline View Middle(View Inner)
{
    return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[Inner];
}
inline View Rule(FLinearColor Color=Grey(89),float H=1.f)
{
    return High(H,Box(Color,SNullWidget::NullWidget));
}

enum class Symbol:uint8 { Folder, Close, Power, Drone, Cargo, Inbound, Outbound, Fuel, Sort, Bag, Search, Dial, Return, Water, Berth };
class SMark final: public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SMark):_Mark(Symbol::Cargo),_Side(22.f),_Tint(White){}
        SLATE_ARGUMENT(Symbol,Mark)
        SLATE_ARGUMENT(float,Side)
        SLATE_ARGUMENT(FLinearColor,Tint)
    SLATE_END_ARGS()
    void Construct(const FArguments& In)
    {
        Shape=In._Mark; Side=In._Side; Tint=In._Tint;
        SetVisibility(EVisibility::HitTestInvisible);
    }
    virtual FVector2D ComputeDesiredSize(float) const override{return FVector2D(Side);}
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,
        int32 Layer,const FWidgetStyle& Style,bool) const override
    {
        const auto Size=G.GetLocalSize();
        const float K=float(FMath::Min(Size.X,Size.Y)/24.);
        const FVector2f Base((Size.X-24*K)*.5f,(Size.Y-24*K)*.5f);
        auto Draw=[&](std::initializer_list<FVector2f> Vertices,float Width=2.f)
        {
            TArray<FVector2f> P;
            P.Reserve(int32(Vertices.size()));
            for(auto V:Vertices) P.Add(Base+K*V);
            FSlateDrawElement::MakeLines(Out,Layer,G.ToPaintGeometry(),MoveTemp(P),ESlateDrawEffect::None,
                Tint*Style.GetColorAndOpacityTint(),true,FMath::Max(1.f,Width*K));
        };
        switch(Shape)
        {
            case Symbol::Folder:
                Draw({{2,21},{2,3},{9,3},{11,7},{22,7},{22,21},{2,21},{2,7},{11,7}},1.6f); break;
            case Symbol::Close: Draw({{5,5},{19,19}},3);Draw({{5,19},{19,5}},3);break;
            case Symbol::Power:
                Draw({{12,2},{8,12},{15,12},{10,22}},4.5f);Draw({{15,2},{11,11},{17,11},{10,22}},1.5f);break;
            case Symbol::Drone:
                Draw({{1,6},{8,6}},2.2f);Draw({{16,6},{23,6}},2.2f);
                Draw({{4,8},{4,12},{20,12},{20,8}},2.6f);
                Draw({{8,10},{16,10},{15,16},{9,16},{8,10}},2.3f);
                Draw({{9,16},{7,19},{5,19}});Draw({{15,16},{17,19},{19,19}});break;
            case Symbol::Cargo:
                Draw({{2,7},{12,2},{22,7},{22,17},{12,22},{2,17},{2,7},{12,12},{22,7}});
                Draw({{12,12},{12,22}});Draw({{7,5},{17,10}},1.5f);break;
            case Symbol::Inbound: case Symbol::Outbound:
            {
                Draw({{3,14},{3,20},{21,20},{21,14}});
                const float Y=Shape==Symbol::Inbound?15:3;
                Draw({{12,18-Y},{12,Y}},2.5f); Draw({{7,9},{12,Y},{17,9}},2.6f);
                break;
            }
            case Symbol::Fuel:
                Draw({{4,20},{4,4},{14,4},{14,20},{2,20},{16,20}});Draw({{5,10},{13,10}});
                Draw({{14,13},{17,13},{17,17},{20,17},{20,8},{17,5}});break;
            case Symbol::Bag:
                Draw({{3,21},{3,9},{5,6},{19,6},{21,9},{21,21},{3,21}});
                Draw({{9,6},{9,3},{15,3},{15,6}});Draw({{7,20},{7,13},{17,13},{17,20}});break;
            case Symbol::Sort:
                Draw({{6,3},{6,20}},2.5f);Draw({{2,15},{6,20},{10,15}},2.5f);
                Draw({{11,5},{23,5}},2.5f);Draw({{11,10},{20,10}},2.5f);Draw({{11,15},{17,15}},2.5f);break;
            case Symbol::Search:
                Draw({{15,15},{21,21}},3);Draw({{4,5},{8,3},{12,3},{16,6},{17,10},{15,15},{10,17},{6,16},{3,12},{3,8},{4,5}});break;
            case Symbol::Dial:
                Draw({{3,17},{3,11},{6,6},{12,4},{18,6},{21,11},{21,17}});Draw({{9,18},{17,9}},2.5f);break;
            case Symbol::Return:
                Draw({{8,4},{2,10},{8,16}});Draw({{2,10},{17,10},{21,14},{21,20}});break;
            case Symbol::Water:
                Draw({{12,2},{19,13},{19,17},{16,21},{12,22},{8,21},{5,17},{5,13},{12,2}});Draw({{9,14},{9,16},{11,18}});break;
            case Symbol::Berth:
                Draw({{2,16},{4,20},{20,20},{22,16}});Draw({{8,3},{8,15}});Draw({{16,3},{16,15}});Draw({{8,9},{16,9}});break;
        }
        return Layer;
    }
private:
    Symbol Shape;
    float Side;
    FLinearColor Tint;
};
inline View Mark(Symbol Shape,float Size=22,FLinearColor Tint=White)
{
    return Fixed(Size,Size,SNew(SMark).Mark(Shape).Side(Size).Tint(Tint));
}

enum class Finish:uint8 { Casing, Console, Inset, Foot, Bezel };
class SFinish final: public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SFinish):_Surface(Finish::Inset){}
        SLATE_ARGUMENT(Finish,Surface)
    SLATE_END_ARGS()
    void Construct(const FArguments& In){Surface=In._Surface;SetVisibility(EVisibility::HitTestInvisible);}
    virtual FVector2D ComputeDesiredSize(float)const override{return FVector2D::ZeroVector;}
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,
        int32 Layer,const FWidgetStyle&,bool) const override
    {
        const auto Size=G.GetLocalSize();
        const float W=float(Size.X),H=float(Size.Y);
        TArray<FSlateGradientStop> Stops;
        auto Tone=[&](float Fraction,int32 Value){Stops.Emplace(FVector2f(0,Fraction*H),Grey(uint8(Value)));};
        switch(Surface)
        {
            case Finish::Casing:
                Tone(0,172);Tone(.009f,131);Tone(.77f,118);Tone(.966f,101);Tone(.973f,121);Tone(1,38);break;
            case Finish::Foot:
                Tone(0,111);Tone(.025f,77);Tone(.8f,63);Tone(.95f,52);Tone(1,24);break;
            case Finish::Console:
                Tone(0,72);Tone(.04f,56);Tone(.97f,47);Tone(1,30);break;
            case Finish::Inset:
                Tone(0,13);Tone(.055f,29);Tone(.89f,28);Tone(1,34);break;
            case Finish::Bezel:
                Tone(0,51);Tone(.2f,61);Tone(.81f,54);Tone(1,20);break;
        }
        const float Radius=Surface==Finish::Casing?9.f:5.f;
        FSlateDrawElement::MakeGradient(Out,Layer,G.ToPaintGeometry(),MoveTemp(Stops),Orient_Horizontal,ESlateDrawEffect::None,FVector4f(Radius));
        if(Surface!=Finish::Casing && W>80 && H>28)
        {
            // Subtle angled reflection on recessed displays.
            for(float X=.11f*W;X<W;X+=.43f*W)
            {
                const float Span=FMath::Min(H-12.f,W*.18f);
                if(X+Span>W-12.f)continue;
                const float Y=H*.5f;
                TArray<FVector2f> P{{X,Y+Span*.44f},{X+Span,Y-Span*.44f}};
                FSlateDrawElement::MakeLines(Out,Layer+1,G.ToPaintGeometry(),MoveTemp(P),ESlateDrawEffect::None,Grey(194,.018f),true,Span*.32f);
            }
        }
        return Layer+1;
    }
private:
    Finish Surface;
};
inline View Panel(Finish Surface,View Inner,FMargin Pad=FMargin(0))
{
    return SNew(SOverlay)
        +SOverlay::Slot()[SNew(SFinish).Surface(Surface)]
        +SOverlay::Slot().Padding(Pad)[Inner];
}
inline const FButtonStyle* ButtonStyle()
{
    static const auto Style=FButtonStyle()
        .SetNormal(FSlateRoundedBoxBrush(Grey(99),2.f))
        .SetHovered(FSlateRoundedBoxBrush(Orange,2.f))
        .SetPressed(FSlateRoundedBoxBrush(Grey(53),2.f))
        .SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0,1,0,0));
    return &Style;
}
inline const FEditableTextBoxStyle* EditStyle()
{
    static const auto Style=FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
    static const auto Field=FEditableTextBoxStyle(Style).SetFont(Font(15)).SetForegroundColor(Orange)
        .SetBackgroundImageNormal(FSlateRoundedBoxBrush(Grey(26),2.f))
        .SetBackgroundImageHovered(FSlateRoundedBoxBrush(Grey(32),2.f,Grey(140),1.f))
        .SetBackgroundImageFocused(FSlateRoundedBoxBrush(Grey(24),2.f,Orange,1.f))
        .SetPadding(FMargin(8,2));
    return &Field;
}
inline const FSpinBoxStyle* NumberStyle()
{
    static const auto Style=FSpinBoxStyle(FCoreStyle::Get().GetWidgetStyle<FSpinBoxStyle>("SpinBox"))
        .SetBackgroundBrush(FSlateRoundedBoxBrush(Grey(25),2.f))
        .SetActiveBackgroundBrush(FSlateRoundedBoxBrush(Grey(25),2.f,Orange,1.f))
        .SetHoveredBackgroundBrush(FSlateRoundedBoxBrush(Grey(27),2.f,Grey(136),1.f))
        .SetActiveFillBrush(FSlateRoundedBoxBrush(Grey(55),1.f))
        .SetHoveredFillBrush(FSlateRoundedBoxBrush(Grey(46),1.f)).SetInactiveFillBrush(FSlateNoResource())
        .SetForegroundColor(Orange).SetTextPadding(FMargin(6,1));
    return &Style;
}
inline View Button(const FString& Label,Symbol Icon,TFunction<void()> Click)
{
    return SNew(SButton).ButtonStyle(ButtonStyle()).ContentPadding(FMargin(5,0)).HAlign(HAlign_Center).VAlign(VAlign_Center)
        .OnClicked_Lambda([Fn=MoveTemp(Click)]{Fn();return FReply::Handled();})
        [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Mark(Icon,20)]
            +SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(7,0,0,0)[Text(Label,13)]];
}
inline View Caption(const FString& Label)
{
    auto Line=[](){return Rule(Grey(124));};
    return SNew(SHorizontalBox)
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Line()]
        +SHorizontalBox::Slot().AutoWidth().Padding(11,0).VAlign(VAlign_Center)[Text(Label,12)]
        +SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Line()];
}
}

