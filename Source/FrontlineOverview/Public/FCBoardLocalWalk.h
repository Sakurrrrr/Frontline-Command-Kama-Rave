#pragma once
#include "FCFullPortOrders.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <functional>
#include <queue>
#include <utility>
#include <vector>

// Short mouse orders on the fictional board. This virtual lattice exists only
// for a single request; it contains no terrain data and cannot assert a link
// is traversable. The exact same swept-footprint predicate as normal movement
// remains authoritative. Never snap a click, replace the old queue on failure,
// or search large portions of the board for a nearby move.
namespace FCBoardLocalWalk {
using namespace FCFullPortOrder;
inline constexpr int MaxExpand=192, MaxTests=1280, Half=18, Side=2*Half+1;
template<class CanTraverse>
bool Plan(Point Start,Point Goal,Bounds Board,double Radius,const CanTraverse& Can,std::vector<Point>& Out){
    if(!Fits(Start,Board)||!Fits(Goal,Board)||!std::isfinite(Radius)||Radius<=0.)return false;
    const auto Dist=[](Point A,Point B){return Length(Sub(A,B));};
    const double L=Dist(Start,Goal);
    if(!std::isfinite(L)||L>96.*Radius)return false;
    int Work=0;
    const auto Clear=[&](Point A,Point B){if(Work>=MaxTests)return false;++Work;return Can(A,B);};
    if(Clear(Start,Goal)){Out={Goal};return true;}
    // Detect an occupied click without spending the search budget around it.
    if(!Clear(Start,Start)||!Clear(Goal,Goal))return false;
    const double Spacing=std::max(2.*Radius,L/14.);
    constexpr int N=Side*Side,Origin=Half*Side+Half;
    const auto Position=[&](int Id){return Point{Start.X+(Id%Side-Half)*Spacing,Start.Y+(Id/Side-Half)*Spacing};};
    const auto H=[&](int Id){return Dist(Position(Id),Goal);};
    std::array<double,N> Cost;Cost.fill(std::numeric_limits<double>::infinity());
    std::array<int,N> Prev{}; std::array<bool,N> Closed{};
    using Entry=std::pair<double,int>;
    std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> Open;
    Cost[Origin]=0.;Prev[Origin]=Origin;Open.emplace(L,Origin);
    constexpr int DX[]={1,0,-1,0,1,-1,-1,1},DY[]={0,1,0,-1,1,1,-1,-1};
    int Expansions=0,Finish=-1;
    while(!Open.empty()&&Expansions<MaxExpand&&Work<MaxTests){
        const int U=Open.top().second;Open.pop();
        if(Closed[U])continue;
        Closed[U]=true;++Expansions;
        const Point P=Position(U);
        if(U!=Origin&&Clear(P,Goal)){Finish=U;break;}
        for(int D=0;D<8&&Work<MaxTests;++D){
            const int X=U%Side+DX[D],Y=U/Side+DY[D];if(X<0||Y<0||X>=Side||Y>=Side)continue;
            const int V=Y*Side+X;if(Closed[V])continue;
            const double New=Cost[U]+(D>=4?1.4142135623730951:1.)*Spacing;
            const Point Q=Position(V);
            if(New>=Cost[V]||!Fits(Q,Board)||!Clear(P,Q))continue;
            Cost[V]=New;Prev[V]=U;Open.emplace(New+H(V),V);
        }
    }
    if(Finish<0)return false;
    std::vector<Point> Chain;
    for(int V=Finish;V!=Origin;V=Prev[V])Chain.push_back(Position(V));
    std::reverse(Chain.begin(),Chain.end());
    if(Chain.empty()||Dist(Chain.back(),Goal)>0.)Chain.push_back(Goal);
    // Farthest visible corner, but adjacent edges are proof-carrying: reducing
    // the budget for smoothing cannot destroy a route we have already checked.
    std::vector<Point> Result;Point From=Start;
    for(std::size_t I=0;I<Chain.size();){
        std::size_t J=std::min(I+8,Chain.size()-1);
        while(J>I&&!Clear(From,Chain[J]))--J;
        Result.push_back(Chain[J]);From=Chain[J];I=J+1;
    }
    if(Result.size()>Queue::RoutedCapacity)return false;
    Out=std::move(Result);return true;
}
}
