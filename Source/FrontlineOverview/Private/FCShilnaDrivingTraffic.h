#pragma once
#include "FCFullPortOrders.h"
#include "FCShilnaDrivingRecovery.h"
#include <cstdint>
#include <unordered_map>
#include <vector>

// Lightweight traffic for fictional miniature board pieces. No per-unit scan of the roster.
namespace FCShilnaDrivingTraffic {
using FCFullPortOrder::Point;
using FCFullPortOrder::Sub;
using FCFullPortOrder::Length;
inline constexpr double Gap=8.; // Shilna two 4 cm virtual ground piece footprints
inline double Spacing(){return 2.*FCShilnaDrivingRecovery::Clearance();}
inline bool Blocks(Point A,Point B,Point Other){
    const double LocalGap=Spacing();
    const Point D=Sub(B,A),C=Sub(Other,A);
    const double L2=D.X*D.X+D.Y*D.Y;
    if(!(L2>1.e-10))return false;
    const double Before=C.X*C.X+C.Y*C.Y;
    // Previously neighbouring pieces can always separate, even in a legacy overlapping save.
    const double Projection=C.X*D.X+C.Y*D.Y;
    if(Before<LocalGap*LocalGap&&Projection<=0.)return false;
    const double T=std::clamp(Projection/L2,0.,1.);
    const double X=C.X-T*D.X,Y=C.Y-T*D.Y;
    return X*X+Y*Y<LocalGap*LocalGap;
}
// Short local look-ahead only for approaching pieces, never ask a following convoy to pass itself.
inline bool Opposing(Point Travel,Point Other,const FCFullPortOrder::Queue& Orders){
    for(std::size_t I=0;I<Orders.Count;++I){
        if(Orders.Items[I].IsTrafficVia)continue;
        const Point D=Sub(Orders.Items[I].Pos,Other);const double L=Length(D);
        if(L>1.e-6)return D.X*Travel.X+D.Y*Travel.Y<-.4*L*Length(Travel);
    }
    return false;
}
inline bool Following(Point Travel,Point Other,const FCFullPortOrder::Queue& Orders){
    for(std::size_t I=0;I<Orders.Count;++I){
        if(Orders.Items[I].IsTrafficVia)continue;
        const Point D=Sub(Orders.Items[I].Pos,Other);const double L=Length(D);
        if(L>1.e-6)return D.X*Travel.X+D.Y*Travel.Y>.75*L*Length(Travel);
    }
    return false;
}
inline Point LeadProbe(Point At,Point End){
    const auto D=Sub(End,At);const double L=Length(D);
    return L>1e-6?FCFullPortOrder::Add(At,FCFullPortOrder::Scale(D,std::min(1.,16.*FCAuthoredMap::Scale()/L))):At;
}
inline bool LookAhead(double Dt,double& Timer,Point A,const FCFullPortOrder::Queue& Orders,Point& End){
    Timer=std::max(0.,Timer-Dt);
    if(Timer>0.||!Orders.Count||Orders.Items[0].IsTrafficVia)return false;
    Timer=.18;
    const auto F=Sub(Orders.Items[0].Pos,A);const double L=Length(F);
    if(L<32.*FCAuthoredMap::Scale())return false;
    End=FCFullPortOrder::Add(A,FCFullPortOrder::Scale(F,std::min(1.,120.*FCAuthoredMap::Scale()/L)));return true;
}
struct Grid {
    static constexpr double Cell=64.;
    std::unordered_map<int,Point> Items;
    std::unordered_map<std::uint64_t,std::vector<int>> Cells;
    static int Idx(double X){return static_cast<int>(std::floor(X/Cell));}
    static std::uint64_t Key(int X,int Y){return (std::uint64_t(std::uint32_t(X))<<32)|std::uint32_t(Y);}
    static std::uint64_t Key(Point P){return Key(Idx(P.X),Idx(P.Y));}
    void Put(int Id,Point P){
        const auto It=Items.find(Id);const auto K=Key(P);
        if(It!=Items.end()){
            const auto OldK=Key(It->second);
            if(OldK==K){It->second=P;return;}
            auto& List=Cells[OldK];List.erase(std::remove(List.begin(),List.end(),Id),List.end());
            It->second=P;
        }else Items.emplace(Id,P);
        Cells[K].push_back(Id);
    }
    template<class Include>bool FreeIf(int Id,Point A,Point B,const Include& Consider)const{
        if(!FCFullPortOrder::Finite(A)||!FCFullPortOrder::Finite(B)||Length(Sub(B,A))>128.)return false;
        const double LocalGap=Spacing();
        int X0=Idx(std::min(A.X,B.X)-LocalGap),X1=Idx(std::max(A.X,B.X)+LocalGap);
        int Y0=Idx(std::min(A.Y,B.Y)-LocalGap),Y1=Idx(std::max(A.Y,B.Y)+LocalGap);
        for(int Y=Y0;Y<=Y1;++Y)for(int X=X0;X<=X1;++X){
            const auto It=Cells.find(Key(X,Y));if(It==Cells.end())continue;
            for(int Other:It->second)if(Other!=Id&&Blocks(A,B,Items.at(Other))&&Consider(Other))return false;
        }
        return true;
    }
    bool Free(int Id,Point A,Point B)const{return FreeIf(Id,A,B,[](int){return true;});}
};
}
