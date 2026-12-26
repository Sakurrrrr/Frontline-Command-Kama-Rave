#pragma once
#include "FCFullPortOrders.h"
#include "FCShilnaGroundVehiclePacing.h"
#include <algorithm>
#include <cmath>

namespace FCBoardPieceTurn {
// Presentation never feeds back into simulation. Coordinate units are arbitrary game-board units.
inline constexpr double Pi=3.14159265358979323846;
inline constexpr double Full=Pi/15., Pivot=2.*Pi/3.;
struct Sample {double Heading,TravelScale;};
inline double TravelYaw(double X,double Y,double Previous,bool Reverse)
{
    if(!std::isfinite(X)||!std::isfinite(Y)||std::abs(X)+std::abs(Y)<=1.e-9)return Previous;
    return FCShilnaGroundVehiclePacing::Angle(std::atan2(Y,X)+(Reverse?Pi:0.));
}
inline double Aim(const FCFullPortOrder::Queue& Q,double X,double Y,double Previous,bool Reverse)
{
    for(std::size_t I=0;I<Q.Count;++I){
        const auto P=Q.Items[I].Pos;
        const double DX=P.X-X,DY=P.Y-Y;
        if(std::abs(DX)+std::abs(DY)<=1.e-8)continue;
        const double Now=TravelYaw(DX,DY,Previous,Reverse);
        // Lead only mild internal road bends. A player's shift-click, passing
        // manoeuvre or a sharp hairpin must be reached before turning again.
        if(I+1>=Q.Count||Q.Items[I].IsCommandEnd||Q.Items[I].IsTrafficVia||Q.Items[I+1].IsTrafficVia)return Now;
        const double Lead=Q.Items[I].Travel==FCFullPortOrder::Pace::March?23.:15.;
        const double Range=std::hypot(DX,DY);
        if(Range>=Lead)return Now;
        const auto Next=Q.Items[I+1].Pos;
        const double Offset=FCShilnaGroundVehiclePacing::Angle(TravelYaw(Next.X-P.X,Next.Y-P.Y,Now,Reverse)-Now);
        if(std::abs(Offset)>Pi*.58)return Now;
        return FCShilnaGroundVehiclePacing::Angle(Now+Offset*(1.-Range/Lead)*.40);
    }
    return Previous;
}
// Integral of the travel fraction as a function of angular error. Integrating across
// a slice avoids crossing a turn threshold a frame early on fast or slow displays.
inline double Area(double E){
    const double Z=std::clamp(E-Full,0.,Pivot-Full);
    return std::min(E,Full)+Z-.5*Z*Z/(Pivot-Full);
}
inline Sample Solve(double Heading,double Desired,double Dt)
{
    namespace Pace=FCShilnaGroundVehiclePacing;
    if(!std::isfinite(Heading))Heading=0.;
    if(!(Dt>0.)||!std::isfinite(Dt)||!std::isfinite(Desired))return {Heading,0.};
    const double D=Pace::Angle(Desired-Heading), Old=std::abs(D), Budget=Pace::MaximumHeadingRadiansPerSecond*Dt;
    const double Used=std::min(Old,Budget),End=Old-Used;
    const double H=Pace::Angle(Heading+std::copysign(Used,D));
    if(Old<=Full)return {H,1.};
    if(End>=Pivot)return {H,0.};
    return {H,std::clamp((Area(Old)-Area(End)+Budget-Used)/Budget,0.,1.)};
}
}
