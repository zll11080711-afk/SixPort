#pragma once
#include "SPDispatch.h"
#include "SPStationStyle.h"

namespace SPStation
{
// Local +Y is the control panel. The player facing it sees +X on the right.
// Centres are slightly outside the footprint to leave space for the belt arrows.
inline FVector2f OutletCenter(int32 Index)
{
    static const FVector2f Centers[]={{280,220},{280,96},{218,32},{94,32},{32,96},{32,220}};
    return Centers[Index];
}
inline FString OutletName(int32 Index)
{
    switch(Index)
    {
        case 0: return Language(TEXT("右侧 · 靠前"),TEXT("Right · Front"));
        case 1: return Language(TEXT("右侧 · 靠后"),TEXT("Right · Rear"));
        case 2: return Language(TEXT("后侧 · 靠右"),TEXT("Rear · Right"));
        case 3: return Language(TEXT("后侧 · 靠左"),TEXT("Rear · Left"));
        case 4: return Language(TEXT("左侧 · 靠后"),TEXT("Left · Rear"));
        default:return Language(TEXT("左侧 · 靠前"),TEXT("Left · Front"));
    }
}

// Painted under the six real Slate buttons. The outer frame represents the base,
// not the six landing pads, which are assigned to flights independently.
class SOutletPlan final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SOutletPlan){}
    SLATE_END_ARGS()
    void Construct(const FArguments&) { SetVisibility(EVisibility::HitTestInvisible); }
    void Highlight(int32 Index)
    {
        if(Index!=Selected){Selected=Index;Invalidate(EInvalidateWidgetReason::Paint);}
    }
    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(312,302); }
    virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,
        int32 Layer,const FWidgetStyle& Style,bool) const override
    {
        using V=FVector2f;
        auto Stroke=[&](TArray<V> Points,FLinearColor Color,float Thickness=1.5f)
        {
            FSlateDrawElement::MakeLines(Out,Layer,G.ToPaintGeometry(),MoveTemp(Points),ESlateDrawEffect::None,
                Color*Style.GetColorAndOpacityTint(),true,Thickness);
        };
        auto Bar=[&](float X,float Y,float W,float H,FLinearColor Color)
        {
            FSlateDrawElement::MakeBox(Out,Layer,G.ToPaintGeometry(V(W,H),FSlateLayoutTransform(V(X,Y))),
                FCoreStyle::Get().GetBrush("WhiteBrush"),ESlateDrawEffect::None,Color*Style.GetColorAndOpacityTint());
        };
        const V Hub(156,158);
        const auto Screen=FLinearColor::FromSRGBColor(FColor(111,208,218));
        auto Ring=[&](float Radius,int32 Sides,FLinearColor Ink,float Width)
        {
            TArray<V> Loop;
            for(int32 n=0;n<=Sides+1;++n)
            {
                const float A=(float(n)+.5f)*UE_TWO_PI/float(Sides);
                Loop.Add(Hub+Radius*V(FMath::Cos(A),FMath::Sin(A)));
            }
            Stroke(MoveTemp(Loop),Ink,Width);
        };
        // Chamfered concrete base, recessed belt housings and front console.
        Bar(60,56,192,204,Grey(49));
        Bar(51,65,210,186,Grey(49));
        ++Layer;
        Stroke({{51,66},{61,56},{251,56},{261,66},{261,250},{251,260},{61,260},{51,250},{51,66}},Grey(136),2.f);
        Stroke({{58,73},{68,63},{244,63},{254,73},{254,243},{244,253},{68,253},{58,243},{58,73}},Grey(74),1.f);
        for(float X:{66.f,246.f})
            for(float Y:{71.f,245.f}) Bar(X-2,Y-2,4,4,Grey(151));
        for(int32 i=0;i<SixPort::Bays;++i)
        {
            const V Tip=OutletCenter(i);
            const V D=i<2?V(1,0):(i<4?V(0,-1):V(-1,0));
            const V Side(-D.Y,D.X);
            const V A=Tip-D*31.f,B=Tip-D*48.f;
            Stroke({A,B},Grey(22),25);
            Stroke({A+Side*13.f,B+Side*13.f},Grey(124),2);
            Stroke({A-Side*13.f,B-Side*13.f},Grey(124),2);
            for(float Dist:{33.f,41.f})
            {
                const V Head=Tip-D*Dist;
                Stroke({Head-D*5.f+Side*5.f,Head,Head-D*5.f-Side*5.f},i==Selected?Orange:Muted,2.5f);
            }
        }
        ++Layer;
        // Top cap and six outriggers of the lift.
        Ring(57,12,Grey(30),12);
        Ring(50,12,Grey(112),2);
        for(int32 i=0;i<6;++i)
        {
            const float A=(float(i)+.5f)*UE_TWO_PI/6.f;
            const V D(FMath::Cos(A),FMath::Sin(A));
            const V Side(-D.Y,D.X);
            Stroke({Hub+D*31.f,Hub+D*57.f},Grey(91),12);
            Stroke({Hub+D*31.f,Hub+D*57.f},Grey(158),3);
            Stroke({Hub+D*59.f+Side*10.f,Hub+D*59.f-Side*10.f},Grey(189),7);
        }
        ++Layer;
        Ring(33,32,Grey(19),10);
        Ring(30,32,Orange,4);
        Ring(23,24,Grey(83),6);
        Ring(17,24,Grey(145),1.5f);
        for(int32 i=-2;i<=2;++i)
        {
            const float W=i==2 || i==-2?8.f:11.f;
            Bar(156-W,157.f+float(i)*4,2*W,2,Grey(147));
        }
        Bar(122,248,68,22,Grey(19));
        Bar(128,253,56,12,Grey(69));
        Bar(132,256,33,6,Screen);
        Bar(172,256,7,6,Orange);
        Bar(228,249,22,22,Grey(24));
        ++Layer;
        Stroke({{241,252},{235,261},{242,260},{237,268}},Orange,2.5f);
        return Layer;
    }
private:
    int32 Selected=INDEX_NONE;
};
}
