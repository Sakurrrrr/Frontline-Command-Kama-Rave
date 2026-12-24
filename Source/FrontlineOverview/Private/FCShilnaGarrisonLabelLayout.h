#pragma once
#include "FCSoloLabelLayout.h"

namespace FCShilnaGarrisonLabelLayout
{
    using FCOverviewMap::Point;
    using FCOverviewMap::Rect;
    constexpr int Priority(int Occupied,int Incoming)
    {
        return Occupied>0?2:Incoming>0?1:0; // Selecting must not move hit rectangles.
    }
    inline std::optional<Rect> Place(int W,int H,Point Anchor,std::span<const Rect> Used)
    {
        constexpr double Edge=7.,Height=35.;
        const double Width=W<720?116.:W<1055?140.:166.;
        if(W<390||H<220||!std::isfinite(Anchor.x)||!std::isfinite(Anchor.y)||
           Anchor.x<Edge||Anchor.x>W-Edge||Anchor.y<Edge||Anchor.y>H-Edge)return std::nullopt;
        // Actual painted/interactive rectangle. Start directly above the parcel; only go
        // sideways when another card or board panel is already there.
        const std::array<Point,7> Offsets={{{0.,-23.},{0.,-44.},{0.,-65.},
            {Width*.54,-22.},{-Width*.54,-22.},{Width*.54,-43.},{-Width*.54,-43.}}};
        for(const auto &[X,Y]:Offsets)
        {
            Rect R{std::clamp(Anchor.x-Width*.5+X,Edge,W-Width-Edge),Anchor.y-Height+Y,Width,Height};
            if(R.y<Edge||R.y+R.h>H-Edge)continue;
            if(std::none_of(Used.begin(),Used.end(),[&](Rect Other){return FCSoloLabelLayout::Intersects(R,Other);}))
                return R;
        }
        Rect Below{std::clamp(Anchor.x-Width*.5,Edge,W-Width-Edge),Anchor.y+10.,Width,Height};
        if(Below.y+Below.h>H-Edge||std::any_of(Used.begin(),Used.end(),[&](Rect Other){return FCSoloLabelLayout::Intersects(Below,Other);}))
            return std::nullopt;
        return Below;
    }
    inline bool Hit(Rect R,Point Cursor)
    {
        return std::isfinite(Cursor.x)&&std::isfinite(Cursor.y)&&
            R.w>0.&&R.h>0.&&Cursor.x>=R.x&&Cursor.y>=R.y&&Cursor.x<R.x+R.w&&Cursor.y<R.y+R.h;
    }
}
