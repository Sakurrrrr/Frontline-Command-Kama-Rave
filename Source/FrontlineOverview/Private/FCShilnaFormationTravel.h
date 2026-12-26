#pragma once
#include "FCFullPortOrders.h"
#include <algorithm>
#include <limits>
#include <numeric>
#include <vector>

// Shilna gameplay: assign existing formation destinations once when an order is issued.
// Never changes waypoints, pace, roster order, network state or unit positions directly.
namespace FCShilnaFormationTravel
{
using FCFullPortOrder::Point;
using FCFullPortOrder::Queue;
using Indices = std::vector<std::size_t>;

// Both play modes compare formation destinations in this map's own board units.
inline bool SlotFree(Point Candidate,const std::vector<Point>& Claimed,double BoardScale)
{
    if(!FCFullPortOrder::Finite(Candidate)||!std::isfinite(BoardScale)||BoardScale<=0.)return false;
    const double MinGap=12.*BoardScale;
    for(const auto P:Claimed)
        if(FCFullPortOrder::Length(FCFullPortOrder::Sub(Candidate,P))<MinGap)return false;
    return true;
}

inline Point ApproachOrigin(Point Current, const Queue& Orders, bool bAppend)
{
    return bAppend && Orders.Count && Orders.Count <= Orders.Items.size()
        ? Orders.Items[Orders.Count - 1].Pos : Current;
}

inline void MatchLarge(const std::vector<Point>& From,const std::vector<Point>& Slots,
                       Indices& Units,Indices& Places,Indices& Out,std::size_t L,std::size_t R)
{
    if(R-L==1){ Out[Units[L]]=Places[L]; return; }
    Point Lo=Slots[Places[L]],Hi=Lo;
    for(std::size_t I=L+1;I<R;++I){
        const Point P=Slots[Places[I]];
        Lo.X=std::min(Lo.X,P.X); Lo.Y=std::min(Lo.Y,P.Y);
        Hi.X=std::max(Hi.X,P.X); Hi.Y=std::max(Hi.Y,P.Y);
    }
    const bool X=Hi.X-Lo.X>=Hi.Y-Lo.Y;
    auto Sort=[&](Indices& Id,const std::vector<Point>& P){
        std::sort(Id.begin()+L,Id.begin()+R,[&](std::size_t A,std::size_t B){
            const auto PA=P[A],PB=P[B];
            if(X && PA.X!=PB.X)return PA.X<PB.X;
            if(PA.Y!=PB.Y)return PA.Y<PB.Y;
            if(PA.X!=PB.X)return PA.X<PB.X;
            return A<B;
        });
    };
    Sort(Units,From); Sort(Places,Slots);
    const auto M=L+(R-L)/2;
    MatchLarge(From,Slots,Units,Places,Out,L,M);
    MatchLarge(From,Slots,Units,Places,Out,M,R);
}

inline Indices Assign(const std::vector<Point>& From,const std::vector<Point>& Slots)
{
    const std::size_t N=From.size();
    Indices Out(N); std::iota(Out.begin(),Out.end(),std::size_t{0});
    if(N!=Slots.size()||N<2)return Out;
    for(std::size_t I=0;I<N;++I)
        if(!FCFullPortOrder::Finite(From[I])||!FCFullPortOrder::Finite(Slots[I]))return Out;
    // Large selections bound the work per click, independent of frame rate. No per-tick search.
    if(N>64){ Indices Units=Out,Places=Out; MatchLarge(From,Slots,Units,Places,Out,0,N); return Out; }
    // Minimum sum of straight-line travel, not squared distance: crossed straight segments can
    // be uncrossed to strictly reduce their total length. Actual routes still obey obstacles.
    std::vector<double> Cost(N*N);
    for(std::size_t I=0;I<N;++I)for(std::size_t J=0;J<N;++J){
        const auto D=FCFullPortOrder::Length(FCFullPortOrder::Sub(From[I],Slots[J]));
        if(!std::isfinite(D))return Out;
        Cost[I*N+J]=D;
    }
    std::vector<double> U(N+1),V(N+1),Best(N+1);
    Indices P(N+1),Prev(N+1);
    std::vector<unsigned char> Used(N+1);
    for(std::size_t I=1;I<=N;++I){
        P[0]=I;
        std::fill(Used.begin(),Used.end(),static_cast<unsigned char>(0));
        std::fill(Best.begin(),Best.end(),std::numeric_limits<double>::infinity());
        std::size_t J=0;
        do{
            Used[J]=1;
            const auto Row=P[J]; double Delta=std::numeric_limits<double>::infinity();
            std::size_t Next=0;
            for(std::size_t K=1;K<=N;++K)if(!Used[K]){
                const double C=Cost[(Row-1)*N+K-1]-U[Row]-V[K];
                if(C<Best[K]){Best[K]=C;Prev[K]=J;}
                if(Best[K]<Delta){Delta=Best[K];Next=K;}
            }
            if(!Next||!std::isfinite(Delta))return Out;
            for(std::size_t K=0;K<=N;++K){
                if(Used[K]){U[P[K]]+=Delta;V[K]-=Delta;}
                else Best[K]-=Delta;
            }
            J=Next;
        }while(P[J]!=0);
        do{ const auto Last=Prev[J];P[J]=P[Last];J=Last; }while(J!=0);
    }
    for(std::size_t J=1;J<=N;++J)Out[P[J]-1]=J-1;
    return Out;
}
}
