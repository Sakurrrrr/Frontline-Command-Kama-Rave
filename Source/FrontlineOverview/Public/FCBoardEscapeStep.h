#pragma once
#include "FCFullPortOrders.h"
namespace FCBoardEscapeStep {
using namespace FCFullPortOrder;
// Validate the *outgoing* route as well as approach to a virtual bypass. A valid
// first leg by itself cannot establish that the object will clear an obstruction.
template<class Open> bool ClearPrefix(const Queue& Route,std::size_t Index,Point From,double Horizon,const Open& Free){
    if(!Finite(From)||!(Horizon>0.)||!std::isfinite(Horizon)||Route.Count>Queue::RoutedCapacity||Index>=Route.Count)return false;
    for(;Index<Route.Count&&Horizon>1.e-7;++Index){
        const Point To=Route.Items[Index].Pos;if(!Finite(To))return false;
        const Point V=Sub(To,From);const double L=Length(V);
        if(L>1.e-8){
            const double Look=std::min(Horizon,L);
            const Point P=Look==L?To:Add(From,Scale(V,Look/L));
            if(!Free(From,P))return false;
            Horizon-=Look;
        }
        // Do not test unrelated future commands beyond a properly reached stop.
        if(Route.Items[Index].IsCommandEnd)break;
        From=To;
    }
    return true;
}
// Search only a few local screen-board offsets after a collision. Check the first
// and second legs with the same physical predicate, then prove a usable way out.
template<class Open,class RebuildTail>
bool TryDetour(Queue& Out,Point From,Point Goal,Pace Travel,Bounds B,double Unit,const Open& Free,const RebuildTail& Rebuild){
    if(!Valid(B)||!Fits(From,B)||!Fits(Goal,B)||!(Unit>0.)||!std::isfinite(Unit))return false;
    const auto D=Sub(Goal,From);const double L=Length(D);
    if(!(L>1.e-8))return false;
    const Point F=Scale(D,1./L),Side{-F.Y,F.X};const double Look=32.*Unit;
    for(double Width:{12.*Unit,24.*Unit,48.*Unit})for(int Sign:{1,-1}){
        const Point A=Add(From,Scale(Side,Sign*Width));
        if(!Fits(A,B)||!Free(From,A))continue;
        // First try a single bend. If that points back into the obstruction,
        // carry the offset forward before merging; never silently drop a command.
        for(double Span:{0.,Width,2.*Width}){
            const Point V=Add(A,Scale(F,std::min(Span,L)));
            if(!Fits(V,B)||(Span>0.&&!Free(A,V)))continue;
            Queue Q;Q.Items[Q.Count++]={A,Travel,false};
            if(Span>0.)Q.Items[Q.Count++]={V,Travel,false};
            const std::size_t FirstTail=Q.Count;
            if(Rebuild(V,Q)&&ClearPrefix(Q,FirstTail,V,Look,Free)){Out=Q;return true;}
        }
    }
    return false;
}
}
