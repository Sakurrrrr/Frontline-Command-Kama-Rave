#pragma once
#include <array>
#include <vector>
#include "FCShilnaReserve.h"
#include "FCShilnaWater.h"

// Source-authenticated tested roads; immutable JSON SHA256 1ef2b3ff01ff081fbf3af21f7fd48c122ca78abbd28601bfcf0605aa0010185d.
// Game-space centimetres and UE yaw degrees; never rescale or leave these bounds.
namespace FCShilnaReserveSpawn {
struct Site { double X,Y,Z,Yaw; };
struct Entrance { int Area; std::array<Site,5> Sites; };
inline constexpr std::array<Entrance,4> Entrances{{
    Entrance{0, {{
        Site{-10854.00000,-4054.00000,82.27350,69.00000},
        Site{-10870.00000,-4126.00000,86.37780,72.00000},
        Site{-10886.00000,-4198.00000,85.09870,75.00000},
        Site{-10902.00000,-4270.00000,84.32240,75.00000},
        Site{-10806.00000,-3910.00000,57.25110,75.00000},
    }}},
    Entrance{3, {{
        Site{11106.00000,-6431.00000,87.65740,168.00000},
        Site{11450.00000,-5335.00000,108.53780,-177.00000},
        Site{11178.00000,-6447.00000,88.39040,168.00000},
        Site{11258.00000,-6463.00000,88.70390,168.00000},
        Site{11586.00000,-5335.00000,111.09870,-177.00000},
    }}},
    Entrance{7, {{
        Site{-11246.00000,5912.00000,45.28730,-3.00000},
        Site{-11222.00000,5400.00000,33.87870,-42.00000},
        Site{-11166.00000,5344.00000,31.41760,-42.00000},
        Site{-11278.00000,5448.00000,34.53810,-42.00000},
        Site{-11110.00000,5288.00000,29.34820,-42.00000},
    }}},
    Entrance{10, {{
        Site{9833.00000,3704.00000,29.41290,147.00000},
        Site{9769.00000,3744.00000,29.56890,147.00000},
        Site{10033.00000,3936.00000,32.11310,-123.00000},
        Site{10465.00000,3904.00000,35.90830,147.00000},
        Site{10081.00000,4008.00000,32.68710,-123.00000},
    }}},
}};
// Atnya spawn anchors: sample geometric points inside each owner-marked
// game area, avoiding game terrain/house overlap. Z is sampled in the renderer.
inline const std::vector<Entrance>& ForMap(){
    if(FCAuthoredMap::Active()==FCAuthoredMap::Id::Shilna){
        static const std::vector<Entrance> Old(Entrances.begin(),Entrances.end());return Old;
    }
    static const std::vector<Entrance> New=[](){
        FCAuthoredMap::Scoped Scope(FCAuthoredMap::Id::Atnya);
        std::vector<Entrance> Out;
        for(int Slot=0;Slot<FCShilnaReserve::SlotCount();++Slot){
            const int I=FCShilnaReserve::AreaFor(Slot);const auto& A=FCShilnaObjectiveAreas::MapAreas()[I];
            const double NaN=std::numeric_limits<double>::quiet_NaN();
            Entrance E;E.Area=I;E.Sites.fill({NaN,NaN,0.,0.});int Count=0;
            for(double R=0.;R<A.Radius&&Count<5;R+=56.){
                for(int K=0;K<(R>0.?24:1)&&Count<5;++K){
                    const double Theta=K*6.283185307179586/24.;
                    const FCFullPortOrder::Point P{A.Center.X+R*std::cos(Theta),A.Center.Y+R*std::sin(Theta)};
                    if(!FCShilnaObjectiveAreas::Contains(I,{P.X,P.Y})||!FCShilnaWater::CanStand(P,8.))continue;
                    bool Clear=true;for(int J=0;J<Count;++J)if(std::hypot(P.X-E.Sites[J].X,P.Y-E.Sites[J].Y)<56.)Clear=false;
                    if(Clear)E.Sites[Count++]={P.X,P.Y,0.,0.};
                }
            }
            Out.push_back(E);
        }
        return Out;
    }();
    return New;
}
}
