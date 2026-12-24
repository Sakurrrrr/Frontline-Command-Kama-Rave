// Runtime detours for the miniature Shilna board. All waypoints remain in board cm.
// Uses the same rotated footprints and clearance as the per-tick guard, not a second grid.
#pragma once
#include "FCFullPortOrders.h"
#include <queue>
#include <vector>
#include <array>
#include <unordered_map>
#include <utility>
#include <functional>
#include <algorithm>
#include <limits>

namespace FCShilnaLocalRoute {
using FCFullPortOrder::Point;
using FCFullPortOrder::Bounds;
inline double Gap(Point A,Point B){return std::hypot(A.X-B.X,A.Y-B.Y);}

// Discover only the corners of obstructions that block a potential route; no scan of all homes.
// Counters bound pathological commands on dense/unreachable targets. Failure never mutates output.
template<class WaterClear,class FirstHit,class Corners>
bool Detour(Point A,Point B,Bounds Area,const WaterClear& Dry,const FirstHit& Hit,const Corners& CornersOf,
            std::vector<Point>& Out){
    if(!FCFullPortOrder::Fits(A,Area)||!FCFullPortOrder::Fits(B,Area))return false;
    const auto Clear=[&](Point P,Point Q){return Hit(P,Q)<0 && Dry(P,Q);};
    if(Clear(A,B)){Out.push_back(B);return true;}
    struct Node{Point P;int Building=-1,Parent=-1;double G=0.;};
    using OpenEntry=std::pair<double,int>;
    constexpr int MaxExpand=384,MaxNodes=1536,MaxTest=16000,MaxBlockers=14;
    std::vector<Node> Nodes;Nodes.reserve(96);Nodes.push_back({A,-1,-1,0.});
    std::unordered_map<unsigned long long,int> Lookup;Lookup.reserve(96);
    std::priority_queue<OpenEntry,std::vector<OpenEntry>,std::greater<OpenEntry>> Open;
    const auto Rank=[&](double G,Point P){return G+1.12*Gap(P,B);};
    Open.emplace(Rank(0.,A),0);
    int End=-1,Expanded=0,Tests=0;
    while(!Open.empty() && Expanded<MaxExpand && Tests<MaxTest){
        const auto Entry=Open.top();Open.pop();
        const int U=Entry.second; const Node From=Nodes[U]; // local copy: vector may grow
        if(Entry.first>Rank(From.G,From.P)+1.e-7)continue;
        ++Expanded;
        const int Forward=Hit(From.P,B);++Tests;
        if(Forward<0 && Dry(From.P,B)){End=U;break;}
        std::array<int,MaxBlockers> Obstacles{};int Used=0;
        const auto Offer=[&](int Id){if(Id<0||Used>=MaxBlockers)return;
            for(int I=0;I<Used;++I)if(Obstacles[I]==Id)return;Obstacles[Used++]=Id;};
        Offer(Forward);Offer(From.Building);
        if(Forward>=0){Offer(Hit(B,From.P));++Tests;}
        for(int K=0;K<Used&&Tests<MaxTest;++K){
            const int House=Obstacles[K];const auto Candidates=CornersOf(House);
            for(int J=0;J<4;++J){
                const Point P=Candidates[J];if(!FCFullPortOrder::Fits(P,Area))continue;
                const double Delta=Gap(From.P,P);if(Delta<1.e-5)continue;
                const double G=From.G+Delta;
                const auto Key=4ull*static_cast<unsigned long long>(House)+static_cast<unsigned>(J);
                auto It=Lookup.find(Key);
                if(It!=Lookup.end() && G>=Nodes[It->second].G-1.e-7)continue;
                ++Tests;const int Block=Hit(From.P,P);
                if(Block>=0){Offer(Block);continue;}
                if(!Dry(From.P,P))continue;
                int V=-1;
                if(It==Lookup.end()){
                    if(static_cast<int>(Nodes.size())>=MaxNodes)continue;
                    V=static_cast<int>(Nodes.size());Nodes.push_back({P,House,U,G});Lookup.emplace(Key,V);
                }else{V=It->second;Nodes[V].G=G;Nodes[V].Parent=U;}
                Open.emplace(Rank(G,P),V);
            }
        }
    }
    if(End<0)return false;
    std::vector<Point> Back{B};
    for(int I=End;I>0;I=Nodes[I].Parent)Back.push_back(Nodes[I].P);
    std::reverse(Back.begin(),Back.end());
    // Simpler legs and lower queue pressure. Greedy forward scan never skips an unchecked chord.
    Point Prev=A;
    for(std::size_t I=0;I<Back.size();){
        std::size_t J=I;
        while(J+1<Back.size()&&Clear(Prev,Back[J+1]))++J;
        Out.push_back(Back[J]);Prev=Back[J];I=J+1;
    }
    return true;
}
}
