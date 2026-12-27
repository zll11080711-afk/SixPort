#pragma once
// The same rules run in the world subsystem and the standalone regression suite.
// Quantities are always inventory units (1000 units per cubic metre of liquid or gas).
#include <cmath>
#include <cstdint>
namespace SixPort
{
inline constexpr int Bays = 6;
inline constexpr int DroneSlots = 9;
inline constexpr int StockSlots = 72;
inline constexpr int LitresPerM3 = 1000;
inline constexpr int Tank = 3200 * LitresPerM3;
inline constexpr int Canister = 400 * LitresPerM3;
inline constexpr double PartialDelay = 30.;
inline constexpr float LoadSeconds = 6.8f;
inline constexpr float TakeoffSeconds = 4.25f;
inline constexpr float LandingSeconds = 4.75f;
inline constexpr float UnloadSeconds = 6.8f;
inline constexpr float RestowSeconds = 4.9f;

inline int Smaller(int a, int b) { return a < b ? a : b; }
inline int Max0(int a) { return a < 0 ? 0 : a; }
// Use half the vanilla port bill per ingredient, rounded up to whole items.
inline constexpr int TowerCost(int amount) { return amount<=0 ? 0 : amount/2 + amount%2; }
inline int PlaneLimit(bool liquid, int stack)
{
    return liquid ? Canister : Smaller(Max0(stack), 10000000) * DroneSlots;
}
inline int StorageLimit(bool liquid, int stack)
{
    return liquid ? Tank : Smaller(Max0(stack), 10000000) * StockSlots;
}
inline int ItemLimit(int stack, int types)
{
    return Smaller(Max0(stack),10000000) * (StockSlots / (types>0?types:1));
}
// Partial stacks are usable only by their own item. Empty slots are shared.
// Book existing flights first, then new ones against the same free slot count.
struct SlotBudget
{
    int Stack = 1;
    int Partial = 0;
    int Space(int freeSlots) const { return Partial+Max0(freeSlots)*Stack; }
    void Reserve(int amount,int& freeSlots)
    {
        const int slots=(Max0(amount-Partial)+Stack-1)/Stack;
        freeSlots-=slots;
        Partial+=slots*Stack-amount;
    }
};
inline int FirstFree(unsigned occupied, int count=Bays)
{
    for(int i=0;i<Smaller(count,Bays);++i) if(!(occupied & (1u<<i))) return i;
    return -1;
}
struct Demand
{
    int Channel = 0;
    bool Liquid = false;
    std::uintptr_t Item = 0;
    int Target = 0;
    int Stored = 0;
    int Incoming = 0;
    int Capacity = 0;
    unsigned Busy = 0;
    unsigned LastService = 0;
    bool Enabled = true;
    int Missing() const
    {
        return Max0(Smaller(Target,Capacity)-Max0(Stored)-Max0(Incoming));
    }
};
struct Offer
{
    int Channel = 0;
    bool Liquid = false;
    std::uintptr_t Item = 0;
    int Available = 0;
    int Stack = 0;
    double Wait = 0;
};
struct Match
{
    int Destination = -1;
    int Bay = -1;
    int Quantity = 0;
    double Fraction = 0.;
    double Meters = 0.;
    unsigned LastService = 0;
    explicit operator bool() const { return Destination >= 0 && Bay >= 0 && Quantity > 0; }
};
inline Match Quote(const Offer& src, const Demand& dst, int id, double meters)
{
    if(!dst.Enabled || !src.Item || src.Channel!=dst.Channel || src.Item!=dst.Item || src.Liquid!=dst.Liquid) return {};
    const int bay=FirstFree(dst.Busy);
    const int need=dst.Missing();
    const int limit=PlaneLimit(src.Liquid,src.Stack);
    const int amount=Smaller(need,Smaller(src.Available,limit));
    if (bay<0 || amount<=0 || (amount<limit && src.Wait<PartialDelay)) return {};
    return {id,bay,amount, double(need)/Smaller(dst.Capacity,dst.Target),meters,dst.LastService};
}
inline bool Better(const Match& a, const Match& b)
{
    if (!a) return false;
    if (!b) return true;
    // Five percentage point bands keep distance meaningful without starving an empty outpost.
    const int ua=int(a.Fraction*20.+0.00001), ub=int(b.Fraction*20.+0.00001);
    if(ua!=ub) return ua>ub;
    if(std::fabs(a.Meters-b.Meters)>1.) return a.Meters<b.Meters;
    return a.LastService<b.LastService;
}
inline void Book(Demand& d,const Match& m,unsigned ticket)
{
    d.Incoming+=m.Quantity;
    d.Busy|=1u<<m.Bay;
    d.LastService=ticket;
}

enum class Step : std::uint8_t
{
    Park, Load, Lift, Outbound, Descend, Unload, Leave, Homeward, LandHome, PutBack
};
inline bool IsAway(Step s){return s!=Step::Park;}
inline bool HoldsDestination(Step s){return s>=Step::Load && s<=Step::Leave;}
inline bool HasIncoming(Step s){return s>=Step::Load && s<=Step::Unload;}
inline bool CanRecall(Step s){return s>=Step::Load && s<=Step::Unload;}
inline bool NeedsHomePower(Step s){return s==Step::Load || s==Step::PutBack;}
inline bool NeedsReceiverPower(Step s){return s==Step::Unload;}
inline float Duration(Step s,float cruise)
{
    switch(s)
    {
    case Step::Load:return LoadSeconds;
    case Step::Lift:case Step::Leave:return TakeoffSeconds;
    case Step::Outbound:case Step::Homeward:return cruise<1.f?1.f:cruise;
    case Step::Descend:case Step::LandHome:return LandingSeconds;
    case Step::Unload:return UnloadSeconds;
    default:return 0.f;
    }
}
inline Step Next(Step s)
{
    switch(s)
    {
    case Step::Load:return Step::Lift;
    case Step::Lift:return Step::Outbound;
    case Step::Outbound:return Step::Descend;
    case Step::Descend:return Step::Unload;
    case Step::Unload:return Step::Leave;
    case Step::Leave:return Step::Homeward;
    case Step::Homeward:return Step::LandHome;
    case Step::LandHome:return Step::PutBack;
    case Step::PutBack:return Step::Park;
    default:return Step::Park;
    }
}
// When a destination goes away, continue from the current physical position.
inline Step Recall(Step s)
{
    if(s==Step::Load) return Step::PutBack;
    if(s==Step::Unload || s==Step::Descend) return Step::Leave;
    if(s==Step::Outbound || s==Step::Lift) return Step::Homeward;
    return s;
}
inline float Smooth(float x)
{
    if(x<=0.f)return 0.f;
    if(x>=1.f)return 1.f;
    return x*x*(3.f-2.f*x);
}
inline float Progress(float elapsed,float duration)
{
    return duration<=0.f ? 1.f : (elapsed>=duration?1.f:(elapsed<=0.f?0.f:elapsed/duration));
}
// Only the first 164 frames need a vehicle. Once it departs a lift can continue moving.
inline float DockFrame(float seconds,bool receiving)
{
    float f=1.f+seconds*24.f;
    const float end=receiving?277.f:255.f;
    return f>end?end:f;
}
inline int FuelUnits(double distanceMetres,double takeoffPerTrip,double perMetre,double perUnit)
{
    if(perUnit<=0.)return 0;
    const double need=(takeoffPerTrip+2.*distanceMetres*perMetre)/perUnit;
    return need>1.?int(std::ceil(need)):1;
}
}

