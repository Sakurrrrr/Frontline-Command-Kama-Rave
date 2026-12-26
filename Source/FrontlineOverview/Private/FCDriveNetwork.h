#pragma once
#include "FCAuthoredMap.h"
#include "FCBoardRoadPacked.h"
#include "FCShilnaDrivingRecovery.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>
#include <functional>
#include <queue>
#include <mutex>

// Static travel graph for the two miniature game boards. Edges are swept at
// bake time and every accepted leg is checked again by the current world.
// Coverage is a preference, never a water permit or a vehicle speed bonus.
namespace FCDrive {
using namespace FCFullPortOrder;
using U=std::uint32_t;
using Id=FCAuthoredMap::Id;
inline constexpr int BinsX=148,BinsY=111;
inline constexpr double Bin=160.;
inline constexpr std::size_t MaxBytes=16*1024*1024;
struct Vertex {Point P;U First;bool Road;std::array<U,8> Landmarks{};};
struct Edge {U To;float Distance,OffRoad;};
struct Network {
    struct BaseLayer {std::vector<unsigned char> Clear;std::vector<U> Component;};
    BaseLayer Base[2];
    std::vector<Vertex> Nodes;
    std::vector<Edge> Links;
    std::vector<std::vector<U>> Bins;
    int X(double V)const{return std::clamp(int((V+11800.)/Bin),0,BinsX-1);}
    int Y(double V)const{return std::clamp(int((V+8850.)/Bin),0,BinsY-1);}
};
inline std::shared_ptr<const Network> Parse(std::string_view B,Id Map){
    namespace Pack=FCBoardRoadPacked;
    const int Index=Pack::BoardIndex(Map);
    if(Index<0||B.size()<92||B.size()>MaxBytes||B.substr(0,8)!="FCDRIVE3"||
       Pack::U32(B,8)!=U(Index)||B.substr(12,64)!=FCAuthoredMap::MapSetRevision||
       Pack::U64(B,B.size()-8)!=Pack::Digest(B.substr(0,B.size()-8)))return {};
    const U N=Pack::U32(B,76),E=Pack::U32(B,80);
    if(!N||N>120000||!E||E>1500000||B.size()<100ull+48ull*N+8ull*E)return {};
    auto G=std::make_shared<Network>();G->Nodes.reserve(N+1);G->Links.reserve(E);
    G->Bins.resize(BinsX*BinsY);
    std::size_t At=84;
    auto Read=[&](){auto V=Pack::U32(B,At);At+=4;return V;};
    auto Coord=[&](){auto V=Read();float F;std::memcpy(&F,&V,4);return double(F);};
    for(U i=0;i<N;++i){
        if(At+16>B.size()-8)return {};
        Point P{Coord(),Coord()};const U Road=Read(),Count=Read();
        if(!Fits(P,FCAuthoredMap::Bounds(Map))||Road>1||Count>E-G->Links.size()||At+8ull*Count>B.size()-8)return {};
        G->Nodes.push_back({P,U(G->Links.size()),Road!=0});
        if(Count)G->Bins[G->Y(P.Y)*BinsX+G->X(P.X)].push_back(i);
        for(U j=0;j<Count;++j){
            auto V=Read(),Paint=Read();if(V>=N||V==i||Paint>1000)return {};
            G->Links.push_back({V,0.f,float(1000-Paint)*.001f});
        }
    }
    if(G->Links.size()!=E||At+32ull*N+8>B.size()-8)return {};
    for(int K=0;K<8;++K)for(U I=0;I<N;++I)G->Nodes[I].Landmarks[K]=Read();
    const U Count=Read(),Arcs=Read();
    if(Count>100000||Arcs>1500000||At+8ull*Count+2ull*Arcs!=B.size()-8)return {};
    for(auto& Layer:G->Base){
        Layer.Clear.resize(Arcs);
        for(auto& C:Layer.Clear){C=Pack::Byte(B,At++);if(C>1)return {};}
        Layer.Component.resize(Count);
        for(auto& C:Layer.Component){C=Read();if(C>=Count)return {};}
    }
    G->Nodes.push_back({{},E,false});
    for(U i=0;i<N;++i)for(U j=G->Nodes[i].First;j<G->Nodes[i+1].First;++j){
        auto& L=G->Links[j];const auto D=Sub(G->Nodes[i].P,G->Nodes[L.To].P);
        L.Distance=float(std::sqrt(D.X*D.X+D.Y*D.Y));if(!(L.Distance>0.f))return {};
    }
    return G;
}
inline std::shared_ptr<const Network> Layers[2];
inline std::mutex Gate;
inline std::shared_ptr<const Network> Get(Id M){
    const int I=FCBoardRoadPacked::BoardIndex(M);if(I<0)return {};
    std::lock_guard<std::mutex> Lock(Gate);return Layers[I];
}
inline bool Install(std::string_view Bytes,Id M){
    auto Layer=Parse(Bytes,M);if(!Layer)return false;
    std::lock_guard<std::mutex> Lock(Gate);
    Layers[FCBoardRoadPacked::BoardIndex(M)]=std::move(Layer);return true;
}
inline double DistanceSq(Point A,Point B){auto D=Sub(A,B);return D.X*D.X+D.Y*D.Y;}
using Sweep=std::function<bool(Point,Point)>;
using Option=std::pair<double,U>;
inline std::vector<Option> Approaches(const Network& G,Point P,bool Start,Bounds Area,const Sweep& Clear){
    std::vector<Option> Near,Out;
    const int X=G.X(P.X),Y=G.Y(P.Y);
    for(int y=std::max(0,Y-2);y<=std::min(BinsY-1,Y+2);++y)
    for(int x=std::max(0,X-2);x<=std::min(BinsX-1,X+2);++x)
    for(U I:G.Bins[y*BinsX+x]){
        const Point Q=G.Nodes[I].P;double D=DistanceSq(P,Q);
        if(D<=320.*320.&&Fits(Q,Area))Near.emplace_back(D,I);
    }
    const auto K=std::min<std::size_t>(Near.size(),64);
    std::partial_sort(Near.begin(),Near.begin()+K,Near.end());
    for(std::size_t J=0;J<K&&Out.size()<10;++J){
        auto [D,I]=Near[J];const Point Q=G.Nodes[I].P;
        if(Start?Clear(P,Q):Clear(Q,P))Out.emplace_back(std::sqrt(D),I);
    }
    return Out;
}
// Keep road bends at low tolerance; relax only for queues that would overflow.
// Split blocked chords even on nearly straight runs. No waypoint replaces an order end.
inline bool Compact(const std::vector<Point>& Raw,std::size_t Budget,double Tolerance,
                    const Sweep& Clear,std::vector<Point>& Path){
    using Span=std::pair<int,int>;
    std::vector<Span> Stack{{0,int(Raw.size())-1}};
    Path.clear();int Tests=0;
    while(!Stack.empty()){
        const auto [A,B]=Stack.back();Stack.pop_back();
        if(Path.size()>=Budget||++Tests>640)return false;
        Point P=Raw[A],Q=Raw[B],D=Sub(Q,P);double D2=DistanceSq(P,Q);
        double Worst=-1.;int Cut=-1;
        for(int I=A+1;I<B;++I){
            auto V=Sub(Raw[I],P);
            const auto T=std::clamp((V.X*D.X+V.Y*D.Y)/std::max(.000001,D2),0.,1.);
            const double Gap=DistanceSq(V,Scale(D,T));
            if(Gap>Worst){Worst=Gap;Cut=I;}
        }
        if(Worst<=Tolerance*Tolerance&&Clear(P,Q)){Path.push_back(Q);continue;}
        if(Cut<0)return false;
        if(Worst<1.e-6)Cut=(A+B)/2;
        Stack.emplace_back(Cut,B);Stack.emplace_back(A,Cut);
    }
    return !Path.empty();
}
// When many bends exhaust the queue, search along the raw corridor for
// longer clear legs. Keep the chosen road path unless the normal fit failed.
// Sweep the actual chord each time, including the first and last metres.
inline bool FitLongRoute(const std::vector<Point>& Raw,std::size_t Budget,
                         const Sweep& Clear,std::vector<Point>& Path){
    Path.clear();
    const auto End=Raw.size()-1;
    std::size_t At=0;
    while(At<End&&Path.size()<Budget){
        auto Good=At,Bad=End+1;
        for(std::size_t Step=1;Good<End;Step*=2){
            const auto I=std::min(At+Step,End);
            if(!Clear(Raw[At],Raw[I])){Bad=I;break;}
            Good=I;
        }
        if(Good==At)return false;
        while(Bad>Good+1){
            const auto Mid=Good+(Bad-Good)/2;
            if(Clear(Raw[At],Raw[Mid]))Good=Mid;
            else Bad=Mid;
        }
        Path.push_back(Raw[Good]);At=Good;
    }
    return At==End&&!Path.empty();
}
struct Visit {double Cost=0.;U From=0,Stamp=0;bool Closed=false;};
struct Search {std::vector<Visit> Visits;U Stamp=0;};
inline bool FindRoute(const Network& G,Queue& Orders,Point Current,Point Target,Pace Travel,bool Append,
                  Bounds Area,const Sweep& Clear,bool March,bool& Overflow){
    if(Orders.Count>Queue::RoutedCapacity)return false;
    const auto Keep=Append?Orders.Count:0;
    const Point Start=Keep?Orders.Items[Keep-1].Pos:Current;
    if(!Fits(Start,Area)||!Fits(Target,Area)||Keep>=Queue::RoutedCapacity)return false;
    const auto Direct=Length(Sub(Target,Start));
    if(Direct<.1||std::count_if(Orders.Items.begin(),Orders.Items.begin()+Keep,
        [](auto W){return W.IsCommandEnd;})>=int(Queue::Capacity))return false;
    const bool Straight=Clear(Start,Target);
    if(Straight&&(!March||Direct<140.))return false;
    const auto Starts=Approaches(G,Start,true,Area,Clear),Goals=Approaches(G,Target,false,Area,Clear);
    if(Starts.empty()||Goals.empty())return false;
    bool Shared=false;
    for(const auto& A:Starts)for(const auto& B:Goals)
        if(bool(G.Nodes[A.second].Landmarks[0])==bool(G.Nodes[B.second].Landmarks[0]))Shared=true;
    if(!Shared)return false;
    static thread_local Search Scratch;
    if(++Scratch.Stamp==0){Scratch.Visits.clear();++Scratch.Stamp;}
    if(Scratch.Visits.size()<G.Nodes.size())Scratch.Visits.resize(G.Nodes.size());
    const U Tag=Scratch.Stamp;
    auto& Seen=Scratch.Visits;
    using Entry=std::pair<double,U>;
    std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> Open;
    const double Penalty=March?1.18:.04;
    // Quantized distance bounds to far-apart anchors avoid expanding entire
    // riverbanks. All valid goal approaches participate, including side streets.
    std::array<double,8> Low,High;
    Low.fill(1.e20);High.fill(-1.e20);
    for(auto [D,I]:Goals)for(int K=0;K<8;++K){
        const double L=G.Nodes[I].Landmarks[K],Span=D*(1.+Penalty)+1.;
        Low[K]=std::min(Low[K],L-Span);
        High[K]=std::max(High[K],L+Span);
    }
    const auto H=[&](U I){
        const auto& V=G.Nodes[I];
        double Estimate=std::sqrt(DistanceSq(V.P,Target));
        if(V.Landmarks[0])for(int K=0;K<8;++K){
            const double L=V.Landmarks[K];
            if(!L||Low[K]<1.)continue;
            double Bound=std::max(L-High[K],Low[K]-L);
            Estimate=std::max(Estimate,March?Bound:Bound/2.18);
        }
        return Estimate*(March?1.12:1.04);
    };
    const U End=U(G.Nodes.size()-1);
    auto Offer=[&](U I,U Prev,double Cost){
        auto& V=Seen[I];
        if(V.Stamp==Tag&&(V.Closed||V.Cost<=Cost+1.e-6))return;
        V={Cost,Prev,Tag};Open.emplace(Cost+H(I),I);
    };
    for(auto [D,I]:Starts)Offer(I,End,D*(1.+Penalty));
    double Best=std::numeric_limits<double>::infinity();U Last=End;
    int Work=0;
    while(!Open.empty()&&Work++<180000){
        auto [F,I]=Open.top();Open.pop();
        if(F>=Best)break;
        const double Cost=Seen[I].Cost;
        if(Seen[I].Closed||F>Cost+H(I)+1.e-6)continue;
        Seen[I].Closed=true;
        for(auto [D,J]:Goals)if(I==J&&Cost+D*(1.+Penalty)<Best){Best=Cost+D*(1.+Penalty);Last=I;}
        for(U J=G.Nodes[I].First;J<G.Nodes[I+1].First;++J){
            const auto& L=G.Links[J];
            const double NewCost=Cost+L.Distance*(1.+Penalty*L.OffRoad);
            if(NewCost>=Best||(Seen[L.To].Stamp==Tag&&(Seen[L.To].Closed||Seen[L.To].Cost<=NewCost+1.e-6)))continue;
            if(Fits(G.Nodes[L.To].P,Area))Offer(L.To,I,NewCost);
        }
    }
    if(Last==End)return false;
    std::vector<Point> Raw{Target};
    for(U I=Last;I!=End;I=Seen[I].From){
        if(Raw.size()>2048)return false;
        if(DistanceSq(G.Nodes[I].P,Raw.back())>.000001)Raw.push_back(G.Nodes[I].P);
    }
    if(DistanceSq(Start,Raw.back())>.000001)Raw.push_back(Start);else Raw.back()=Start;std::reverse(Raw.begin(),Raw.end());
    std::vector<Point> Path;
    const auto Budget=Queue::RoutedCapacity-Keep;
    for(double T:{March?4.:42.,9.,18.,48.,120.,40000.,-1.}){
        if(!March&&T>0.&&T<42.)continue;
        if(T<0.){
            if(!FitLongRoute(Raw,Budget,Clear,Path))continue;
        }else if(!Compact(Raw,Budget,T,Clear,Path))continue;
        Point P=Start;double Total=0.;
        for(auto Q:Path){Total+=Length(Sub(Q,P));P=Q;}
        if(Straight&&(Total>Direct*1.48||Best>Direct*(1.+Penalty)))return false;
        Orders.Count=Keep;
        for(auto Q:Path)Orders.Items[Orders.Count++]={Q,Travel,false};
        Orders.Items[Orders.Count-1].IsCommandEnd=true;return true;
    }
    Overflow=true;
    return false;
}
inline bool Route(const Network& G,Queue& Orders,Point Current,Point Target,Pace Travel,bool Append,
                  Bounds Area,const Sweep& Clear){
    // Long, twisting road routes may need more than the remaining slots.
    // Retry once with ordinary distance weights while retaining March pace.
    bool Overflow=false;
    const bool March=Travel==Pace::March;
    if(FindRoute(G,Orders,Current,Target,Travel,Append,Area,Clear,March,Overflow))return true;
    return March&&Overflow&&FindRoute(G,Orders,Current,Target,Travel,Append,Area,Clear,false,Overflow);
}
}
