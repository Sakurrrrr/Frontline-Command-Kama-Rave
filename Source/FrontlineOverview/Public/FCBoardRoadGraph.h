#pragma once
#include "FCFullPortOrders.h"
#include <vector>
#include <cstddef>
#include <limits>
#include <cmath>
#include <utility>
#include <algorithm>

// Pure fictional-board authored path resource. The graph is made only from
// designer-designated in-game points/links. No extraction from art or mapping.
namespace FCBoardRoadGraph {
using Point=FCFullPortOrder::Point;
struct Node { int Id; Point Position; };
struct Edge { int A,B; };
struct View {
    bool Reviewed=false;
    double EntryLimit=0.; // Designer-set game-scene connector maximum.
    const Node* Nodes=nullptr; std::size_t NodeCount=0;
    const Edge* Edges=nullptr; std::size_t EdgeCount=0;
};
inline std::size_t Find(View G,int Id){
    for(std::size_t I=0;I<G.NodeCount;++I)if(G.Nodes[I].Id==Id)return I;
    return G.NodeCount;
}
inline bool Valid(View G,FCFullPortOrder::Bounds Board){
    if(!G.Reviewed||!std::isfinite(G.EntryLimit)||G.EntryLimit<=0.||!G.Nodes||!G.Edges||
       G.NodeCount<2||G.NodeCount>2048||!G.EdgeCount||G.EdgeCount>8192)return false;
    for(std::size_t I=0;I<G.NodeCount;++I){
        if(G.Nodes[I].Id<0||Find(G,G.Nodes[I].Id)!=I||!FCFullPortOrder::Fits(G.Nodes[I].Position,Board))return false;
    }
    for(std::size_t I=0;I<G.EdgeCount;++I){
        auto E=G.Edges[I];auto A=Find(G,E.A),B=Find(G,E.B);
        if(A==G.NodeCount||B==G.NodeCount||A==B||
           FCFullPortOrder::Length(FCFullPortOrder::Sub(G.Nodes[A].Position,G.Nodes[B].Position))<=1.e-7)return false;
    }
    return true;
}
// Resolve a route over explicitly linked abstract game nodes only. The caller
// supplies the existing board-segment validation, including the two connectors.
// Output excludes Start and includes the exact requested End.
template<class CanConnect>
bool Path(View G,Point Start,Point End,FCFullPortOrder::Bounds Board,const CanConnect& Clear,
          std::vector<Point>& Out){
    using namespace FCFullPortOrder;
    if(!Valid(G,Board)||!Fits(Start,Board)||!Fits(End,Board))return false;
    auto Closest=[&](Point P,bool Entry){
        auto Best=G.NodeCount;double Near=G.EntryLimit;
        for(std::size_t I=0;I<G.NodeCount;++I){
            auto Q=G.Nodes[I].Position;auto D=Length(Sub(P,Q));
            if(D<=Near&&(Best==G.NodeCount||D<Near||G.Nodes[I].Id<G.Nodes[Best].Id)&&
               (Entry?Clear(P,Q):Clear(Q,P))){Near=D;Best=I;}
        }
        return Best;
    };
    const auto A=Closest(Start,true),B=Closest(End,false),N=G.NodeCount;
    if(A==N||B==N||A==B)return false; // a road route must actually contain at least one authored edge
    std::vector<std::vector<std::size_t>> Neighbors(N);
    for(std::size_t I=0;I<G.EdgeCount;++I){
        auto E=G.Edges[I];auto L=Find(G,E.A),R=Find(G,E.B);
        Neighbors[L].push_back(R);Neighbors[R].push_back(L);
    }
    std::vector<std::size_t> Prev(N,N),Open;Prev[A]=A;Open.push_back(A);
    for(std::size_t Head=0;Head<Open.size()&&Prev[B]==N;++Head){
        const auto U=Open[Head];
        for(auto V:Neighbors[U])if(Prev[V]==N&&Clear(G.Nodes[U].Position,G.Nodes[V].Position)){
            Prev[V]=U;Open.push_back(V);
        }
    }
    if(Prev[B]==N)return false;
    std::vector<Point> Way;for(auto I=B;;I=Prev[I]){Way.push_back(G.Nodes[I].Position);if(I==A)break;}
    std::reverse(Way.begin(),Way.end());
    if(Way.front().X==Start.X&&Way.front().Y==Start.Y)Way.erase(Way.begin());
    if(Way.back().X!=End.X||Way.back().Y!=End.Y)Way.push_back(End);
    if(Way.empty())return false;
    Out=std::move(Way);return true;
}
// Generic game command queue adapter. No movement step, speed, or collisions
// are implemented here: either the complete authored waypoints fit and pass
// the supplied existing validator, or the caller keeps its ordinary fallback.
template<class CanConnect>
bool Issue(View G,FCFullPortOrder::Queue& Orders,Point Current,Point Target,
           FCFullPortOrder::Pace Pace,bool Append,FCFullPortOrder::Bounds Board,const CanConnect& Clear){
    using namespace FCFullPortOrder;
    if(!Valid(G,Board)||Orders.Count>Queue::RoutedCapacity)return false;
    Point Start=Append&&Orders.Count?Orders.Items[Orders.Count-1].Pos:Current;
    if(!Fits(Start,Board)||!Fits(Target,Board))return false;
    if(Append&&Orders.Count&&Length(Sub(Start,Target))<=.1&&Orders.Items[Orders.Count-1].Travel==Pace)
        return false; // let the existing ordinary path preserve duplicate-order semantics
    if(Append&&std::count_if(Orders.Items.begin(),Orders.Items.begin()+Orders.Count,
        [](auto const& W){return W.IsCommandEnd;})>=static_cast<int>(Queue::Capacity))return false;
    std::vector<Point> Way;
    if(!Path(G,Start,Target,Board,Clear,Way))return false;
    Queue Result=Append?Orders:Queue{};
    if(Way.size()>Queue::RoutedCapacity-Result.Count)return false;
    for(std::size_t I=0;I<Way.size();++I)Result.Items[Result.Count++]={Way[I],Pace,I+1==Way.size()};
    Orders=Result;return true;
}
}
