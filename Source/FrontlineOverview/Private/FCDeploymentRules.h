#pragma once
#include "FCFullPortOrders.h"
#include <algorithm>
#include <cmath>

namespace FCDeployment
{
using FCFullPortOrder::Bounds;
using FCFullPortOrder::Point;
enum class Depth { Legacy, Half, HalfAtRearEdge };
// Keep the dominant frontage. The edge variant translates the existing half strip without resizing it.
inline Bounds Zone(Bounds Board,Point Own,Point Opp,Depth StripDepth=Depth::Legacy,Point* Translation=nullptr)
{
    if(Translation)*Translation={};
    if(!FCFullPortOrder::Valid(Board)||!FCFullPortOrder::Fits(Own,Board)||!FCFullPortOrder::Fits(Opp,Board))
        return {{1.,1.},{-1.,-1.}};
    const bool X=std::abs(Opp.X-Own.X)>=std::abs(Opp.Y-Own.Y);
    const double P=X?Own.X:Own.Y,Q=X?Opp.X:Opp.Y;
    if(std::abs(P-Q)<100.)return {{1.,1.},{-1.,-1.}};
    const double Gap=std::min(960.,std::abs(P-Q)*.5-20.);
    double& MinNormal=X?Board.Min.X:Board.Min.Y;
    double& MaxNormal=X?Board.Max.X:Board.Max.Y;
    if(P<Q)MaxNormal=std::min(MaxNormal,P+Gap);else MinNormal=std::max(MinNormal,P-Gap);
    if(StripDepth!=Depth::Legacy)
    {
        const double Rear=P<Q?MinNormal:MaxNormal;
        const double Mid=MinNormal+(MaxNormal-MinNormal)*.5;
        if(P<Q)MinNormal=Mid;else MaxNormal=Mid;
        if(StripDepth==Depth::HalfAtRearEdge)
        {
            const double Shift=Rear-(P<Q?MinNormal:MaxNormal);
            MinNormal+=Shift;MaxNormal+=Shift;
            if(Translation)*Translation=X?Point{Shift,0.}:Point{0.,Shift};
        }
    }
    return Board;
}
inline bool FitsFootprint(Bounds Zone,Point Center,Point Half)
{
    return std::isfinite(Half.X)&&std::isfinite(Half.Y)&&Half.X>=0.&&Half.Y>=0.
        &&FCFullPortOrder::Fits({Center.X-Half.X,Center.Y-Half.Y},Zone)
        &&FCFullPortOrder::Fits({Center.X+Half.X,Center.Y+Half.Y},Zone);
}
inline bool Overlap(Point A,Point HalfA,Point B,Point HalfB)
{
    constexpr double Pad=3.;
    return std::abs(A.X-B.X)<HalfA.X+HalfB.X+Pad&&std::abs(A.Y-B.Y)<HalfA.Y+HalfB.Y+Pad;
}
inline bool IntroducesInternalOverlap(Point BeforeA,Point AfterA,Point HalfA,
                                      Point BeforeB,Point AfterB,Point HalfB)
{
    if(!Overlap(AfterA,HalfA,AfterB,HalfB))return false;
    if(!Overlap(BeforeA,HalfA,BeforeB,HalfB))return true;
    // A surviving overlap is safe only when the relative pose in XY is unchanged.
    constexpr double Epsilon=1.e-6;
    return std::abs((AfterB.X-AfterA.X)-(BeforeB.X-BeforeA.X))>Epsilon
        || std::abs((AfterB.Y-AfterA.Y)-(BeforeB.Y-BeforeA.Y))>Epsilon;
}
}
