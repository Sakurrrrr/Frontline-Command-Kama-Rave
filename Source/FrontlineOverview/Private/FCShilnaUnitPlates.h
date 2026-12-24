#pragma once
#include "FCExpandedCards.h"
#include "FCSoloLabelLayout.h"
#include <cstdint>
#include <string_view>

namespace FCShilnaUnitPlates
{
    using FCOverviewMap::Rect;
    constexpr int MaxDrawn=40; // Canvas work remains bounded with a full reserve.
    constexpr std::uint64_t MaxPickAge=2;
    struct Card { std::string_view Name; unsigned SourceBaseHP; };
    inline constexpr Card Cards[]={
#include "FCShilnaUnitPlateCards.inl"
    };
    static_assert(sizeof(Cards)/sizeof(Cards[0])==FCExpanded::Total);
    constexpr int StableCardID(int Group,int Local)
    {
        if(Local==48)return 336; // One headquarters source row, independent of side.
        return FCExpanded::Stable(Group,Local);
    }
    constexpr const Card* FindCard(int Group,int Local)
    {
        const int Index=StableCardID(Group,Local);
        return Index<0?nullptr:&Cards[Index];
    }
    inline bool CacheIsCurrent(std::uint64_t Now,std::uint64_t Frame,int W,int H,int DrawW,int DrawH)
    {
        return W>0&&H>0&&W==DrawW&&H==DrawH&&Now>=Frame&&Now-Frame<=MaxPickAge;
    }
    inline bool ClickInside(Rect R,double X,double Y)
    {
        return R.w>0.&&R.h>0.&&X>=R.x&&Y>=R.y&&X<R.x+R.w&&Y<R.y+R.h;
    }
    inline bool MayClick(Rect R,FCOverviewMap::Point Click,bool Friendly,bool Visible)
    {
        return Friendly&&Visible&&ClickInside(R,Click.x,Click.y);
    }
    constexpr double HealthFraction(int HP,int Max)
    {
        return Max>0?static_cast<double>(std::clamp(HP,0,Max))/Max:0.;
    }
    struct Priority
    {
        bool Selected,Friendly;
        double Depth;
        int Id;
    };
    inline bool Before(const Priority& A,const Priority& B)
    {
        if(A.Selected!=B.Selected)return A.Selected;
        if(A.Friendly!=B.Friendly)return A.Friendly;
        if(A.Depth!=B.Depth)return A.Depth<B.Depth;
        return A.Id<B.Id;
    }
    inline std::optional<Rect> Place(int W,int H,double X,double Y,double Width,double Height,std::span<const Rect> Used)
    {
        constexpr double Edge=7., Rise=13.;
        if(W<220||H<160||!std::isfinite(X)||!std::isfinite(Y)||!std::isfinite(Width)||!std::isfinite(Height)||
           X<0.||Y<0.||X>=W||Y>=H||Width<=0.||Height<=0.||Width+2*Edge>W||Height+2*Edge>H)
            return {};
        const double Step=Height+6.;
        const std::array<Rect,9> Options={{
            {X-Width*.5,Y-Rise-Height,Width,Height},
            {X-Width*.5,Y-Rise-Height-Step,Width,Height},
            {X+12.,Y-Height*.5,Width,Height},
            {X-Width-12.,Y-Height*.5,Width,Height},
            {X+12.,Y-Rise-Height,Width,Height},
            {X-Width-12.,Y-Rise-Height,Width,Height},
            {X-Width*.5,Y+Rise,Width,Height},
            {X+12.,Y+Rise,Width,Height},
            {X-Width-12.,Y+Rise,Width,Height}
        }};
        const Rect Pin={X-5.,Y-5.,10.,10.};
        for(Rect R:Options)
        {
            R.x=std::clamp(R.x,Edge,W-Width-Edge);
            R.y=std::clamp(R.y,Edge,H-Height-Edge);
            if(FCSoloLabelLayout::Intersects(R,Pin))continue;
            if(std::none_of(Used.begin(),Used.end(),[R](Rect A){return FCSoloLabelLayout::Intersects(A,R);}))return R;
        }
        return {};
    }
}
