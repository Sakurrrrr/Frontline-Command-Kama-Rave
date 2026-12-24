#pragma once
#include "FCOverviewMap.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <span>

namespace FCSoloLabelLayout
{
    using FCOverviewMap::Rect;
    inline constexpr bool HideCaptions(bool Solo,bool KeyHeld){return Solo&&KeyHeld;}

    // Screen-space bounds only. This never contributes to movement or order validation.
    inline bool ClipOrderLine(int W,int H,FCOverviewMap::Point& A,FCOverviewMap::Point& B)
    {
        if(W<9||H<9||!std::isfinite(A.x)||!std::isfinite(A.y)||!std::isfinite(B.x)||!std::isfinite(B.y))return false;
        constexpr double Margin=4.;
        const double DX=B.x-A.x,DY=B.y-A.y;
        double Low=0.,High=1.;
        const auto Bound=[&](double P,double Q){
            if(std::abs(P)<1.e-10)return Q>=0.;
            const double T=Q/P;
            if(P<0.)Low=std::max(Low,T);else High=std::min(High,T);
            return Low<=High;
        };
        if(!Bound(-DX,A.x-Margin)||!Bound(DX,W-Margin-A.x)||!Bound(-DY,A.y-Margin)||!Bound(DY,H-Margin-A.y))return false;
        B={A.x+High*DX,A.y+High*DY}; A={A.x+Low*DX,A.y+Low*DY};
        return std::abs(B.x-A.x)+std::abs(B.y-A.y)>.01;
    }

    inline bool Intersects(Rect A,Rect B)
    {
        constexpr double Gutter=2.;
        return B.w>0 && B.h>0 && A.w>0 && A.h>0 &&
            A.x<B.x+B.w+Gutter && A.x+A.w+Gutter>B.x &&
            A.y<B.y+B.h+Gutter && A.y+A.h+Gutter>B.y;
    }

    // Keep this exact screen rectangle unobstructed by selected-unit labels.
    inline std::optional<Rect> MarkerCaption(double W,double H,double PointX,double PointY,double TextW,double TextH)
    {
        if(W<620.||H<400.||!std::isfinite(TextW)||!std::isfinite(TextH)||TextW<=0.||TextH<=0.
           ||TextW+18.>W||TextH+18.>H||!FCOverviewMap::Contains({0,0,W,H},PointX,PointY))
           return std::nullopt;
        const double TextX=std::clamp(PointX-TextW*.5,8.,W-TextW-8.);
        const double TextY=std::clamp(PointY-TextH*.5,8.,H-TextH-8.);
        return Rect{TextX-4.,TextY-2.,TextW+8.,TextH+4.};
    }
    // Display placement only. The projected unit marker stays fixed for selection.
    inline std::optional<Rect> Place(int W,int H,double X,double Y,double Width,double Height,std::span<const Rect> Used)
    {
        constexpr double Edge=6., Dot=9.;
        if(!std::isfinite(X)||!std::isfinite(Y)||!std::isfinite(Width)||!std::isfinite(Height)||
           X<0.||Y<0.||X>W||Y>H||Width<=0.||Height<=0.||Width+2*Edge>W||Height+2*Edge>H)
            return std::nullopt;
        const double Step=Height+3.;
        const std::array<double,5> Levels={0.,-Step,Step,-2*Step,2*Step};
        for(double Level:Levels)
        {
            for(double Left:{X+Dot,X-Width-Dot})
            {
                const Rect R{std::clamp(Left,Edge,W-Width-Edge),std::clamp(Y-Height*.5+Level,Edge,H-Height-Edge),Width,Height};
                if(Intersects(R,{X-3.,Y-3.,6.,6.}))continue;
                if(std::none_of(Used.begin(),Used.end(),[R](Rect A){return Intersects(R,A);}))return R;
            }
        }
        return std::nullopt;
    }
}