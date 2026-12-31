#pragma once
#include "FCOverviewMap.h"
#include <array>
#include <algorithm>
#include <cstdint>
#include "FCFieldOrders.h"

namespace FCWing {
using Rect=FCOverviewMap::Rect;
constexpr int Capacity=FCExpanded::Capacity;
constexpr int Base=Capacity;
struct Type {
    int N=0,HP=0,Max=0,Low=-1,LowHP=0,LowMax=0;
    void Add(int Id,int Value,int Limit){
        ++N;
        if(Limit<=0)return;
        Value=std::clamp(Value,0,Limit);
        HP+=Value;Max+=Limit;
        const auto A=int64_t(Value)*LowMax,B=int64_t(LowHP)*Limit;
        if(Low<0||A<B||(A==B&&Id<Low)){Low=Id;LowHP=Value;LowMax=Limit;}
    }
};
struct Summary {
    std::array<Type,Capacity+1> Types{};
    std::array<int,Capacity> Ready{};
    int Units=0,Kinds=0,Aircraft=0,Wings=0;
    void Unit(int Id,int Local,bool Depot,int HP,int Max){
        if(Local<0||Local>=Capacity||Id<=0)return;
        auto& T=Types[Depot?Base:Local];if(!T.N)++Kinds;
        ++Units;T.Add(Id,HP,Max);
    }
    void Stock(int Local,int N){
        if(Local<0||Local>=Capacity||N<=0||!FCFieldOrders::Plane(Local)||Ready[Local])return;
        ++Wings;Aircraft+=N;Ready[Local]=N;
    }
};
inline bool Keep(int Id,int Local,bool Depot,int Key,int Lowest,bool Shift,bool Ctrl){
    bool Same=(Depot?Base:Local)==Key;
    return Ctrl?Same&&Id==Lowest:Shift?!Same:Same;
}
struct Panel {
    Rect Bounds{};
    int Page=0,Pages=0,Slots=0;
    Rect Tile(int I)const{
        if(I<0||I>=Slots)return {};
        const double W=(Bounds.w-8.)/Slots;
        return {Bounds.x+4.+I*W,Bounds.y+24.,W-3.,55.};
    }
    Rect Arrow(bool Next)const{return Pages>1?Rect{Bounds.x+Bounds.w-(Next?29.:57.),Bounds.y+1.,26.,22.}:Rect{};}
};
struct Layout {Panel Air,Team;};
inline Layout Arrange(int W,int H,const Summary& S,int AirPage,int TeamPage){
    Layout L;
    if(W<800||H<480||(!S.Kinds&&!S.Wings))return L;
    const int Budget=std::clamp((W-220)/150,2,10);
    int Air=std::min(S.Wings,S.Kinds?std::max(1,Budget/2):Budget);
    int Team=std::min(S.Kinds,Budget-Air);
    Air=std::min(S.Wings,Budget-Team);
    const double Width=std::min(172.,double(W-220)/Budget);
    double X=12;
    auto Make=[&](int N,int Count,int Page){
        if(!N)return Panel{};
        const int Pages=(Count+N-1)/N;
        Panel P{{X,H-145.,N*Width,83.},std::clamp(Page,0,Pages-1),Pages,N};
        X+=P.Bounds.w+7.;return P;
    };
    L.Air=Make(Air,S.Wings,AirPage);L.Team=Make(Team,S.Kinds,TeamPage);return L;
}
enum class Action { None,Consume,Launch,Filter,Page };
struct Hit { Action What=Action::None;int Key=-1,Low=-1; };
inline int KeyAt(const Summary& S,bool Air,const Panel& P,int Slot){
    int At=P.Page*P.Slots+Slot;
    for(int K=0;K<(Air?Capacity:Capacity+1);++K)
        if((Air?S.Ready[K]:S.Types[K].N)&&At--==0)return K;
    return -1;
}
// Keep the keys from the displayed frame. Changes in stock must never retarget a click.
struct State {
    Summary Data{};
    Layout View{};
    int W=0,H=0,AirPage=0,TeamPage=0;
    void Show(int Width,int Height,const Summary& S){
        W=Width;H=Height;Data=S;
        View=Arrange(W,H,S,AirPage,TeamPage);
        AirPage=View.Air.Page;TeamPage=View.Team.Page;
    }
    Hit Pick(int Width,int Height,double X,double Y,bool Click,bool Running){
        if(Width!=W||Height!=H)return {};
        auto In=[&](Rect B){return B.w>0&&FCOverviewMap::Contains(B,X,Y);};
        for(bool Air:{true,false}){
            auto& P=Air?View.Air:View.Team;
            if(!In(P.Bounds))continue;
            if(Click){
                for(bool Next:{false,true})if(In(P.Arrow(Next))){
                    (Air?AirPage:TeamPage)=(P.Page+(Next?1:P.Pages-1))%P.Pages;
                    return {Action::Page};
                }
                for(int I=0;I<P.Slots;++I)if(In(P.Tile(I))){
                    const int Key=KeyAt(Data,Air,P,I);
                    if(Key<0||(Air&&!Running))break;
                    return {Air?Action::Launch:Action::Filter,Key,Air?-1:Data.Types[Key].Low};
                }
            }
            return {Action::Consume};
        }
        return {};
    }
};
}
