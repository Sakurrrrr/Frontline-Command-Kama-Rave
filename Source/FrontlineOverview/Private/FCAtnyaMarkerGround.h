#pragma once
#include "FCShilnaObjectiveAreas.h"
#include <iterator>
// Marker-only heights are sourced from the authored full-detail terrain, never a flat fallback or HLOD.
namespace FCAtnyaMarkerGround {
struct Node {double X,Y,Z;};
#include "FCAtnyaMarkerGroundData.inl"
constexpr bool MatchesAuthoredData(){
    using namespace FCShilnaObjectiveAreas;
    if(std::size(Centers)!=AtnyaCount||std::size(Offsets)!=AtnyaCount+1||Offsets[0]!=0||Offsets[AtnyaCount]!=int(std::size(Boundary)))return false;
    for(int i=0;i<AtnyaCount;++i){
        const auto& a=AtnyaAreas[i]; if(a.Center.X!=Centers[i].X||a.Center.Y!=Centers[i].Y||Offsets[i+1]<=Offsets[i])return false;
        int n=Offsets[i];
        for(std::size_t k=0;k<a.VertexCount;++k){
            const auto v=a.Outline[k];while(n<Offsets[i+1]&&(Boundary[n].X!=v.X||Boundary[n].Y!=v.Y))++n;
            if(n>=Offsets[i+1])return false;++n;
        }
    }
    return true;
}
// Near zoom uses all relief samples; the full view only needs the original polygon corners.
inline constexpr auto Corners=[](){
    std::array<std::array<int,FCShilnaObjectiveAreas::MaxVertices>,FCShilnaObjectiveAreas::AtnyaCount> table{};
    for(int i=0;i<FCShilnaObjectiveAreas::AtnyaCount;++i){
        const auto& a=FCShilnaObjectiveAreas::AtnyaAreas[i];int n=Offsets[i];
        for(std::size_t k=0;k<a.VertexCount;++k){
            const auto v=a.Outline[k];while(n<Offsets[i+1]&&(Boundary[n].X!=v.X||Boundary[n].Y!=v.Y))++n;
            table[i][k]=n++;
        }
    }
    return table;
}();
static_assert(MatchesAuthoredData(),"Rebake Atnya marker ground when changing objective artwork");
}

