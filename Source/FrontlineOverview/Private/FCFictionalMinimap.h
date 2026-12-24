#pragma once
#include "FCShilnaObjectiveAreas.h"
#include <cstddef>
#include <string_view>

namespace FCFictionalMinimap {
struct Edge { int ax, ay, bx, by; };
struct Mark { int x,y,ordinal; };
struct Area { int x,y,width,height; };
struct Sketch { const Edge* Edges; std::size_t EdgeCount; const Mark* Marks; std::size_t MarkCount; const Area* Water; std::size_t WaterCount; };
inline constexpr Edge Edges0[]={{-5100,2250,-3200,2250},{-3200,2250,0,2250},{0,2250,3200,2250},{-3200,2250,-3200,-2250},{3200,2250,3200,-2250},{-3200,-2250,0,-2250},{0,-2250,3200,-2250},{3200,-2250,5100,-2250},{0,-2250,0,-1250}};
inline constexpr Mark Marks0[]={{0,2250,1},{-3200,-2250,2},{0,-1250,3}};
inline constexpr Area Water0[]={{0,0,11680,2098}};
inline constexpr Edge Edges1[]={{-5100,0,-3150,0},{-3150,0,0,0},{0,0,3150,0},{3150,0,5100,0},{-3150,0,-3150,2720},{-3150,2720,0,2720},{0,2720,3150,2720},{3150,2720,3150,0},{-3150,0,-3150,-2720},{-3150,-2720,0,-2720},{0,-2720,3150,-2720},{3150,-2720,3150,0},{0,2720,0,0},{0,0,0,-2720}};
inline constexpr Mark Marks1[]={{0,2720,1},{0,0,2},{0,-2720,3}};
inline constexpr Edge Edges2[]={{0,4050,0,2420},{0,2420,0,0},{0,0,0,-2420},{0,-2420,0,-4050},{-3340,0,0,0},{0,0,3340,0},{-3340,2420,0,2420},{0,2420,3340,2420},{-3340,2420,-3340,0},{3340,2420,3340,0},{-3340,0,-3340,-2420},{3340,0,3340,-2420},{-3340,-2420,0,-2420},{0,-2420,3340,-2420}};
inline constexpr Mark Marks2[]={{-3340,0,1},{0,0,2},{3340,0,3}};
inline constexpr Edge ShilnaEdges[]={{-5900,-4650,5900,-4650},{5900,-4650,5900,4650},{5900,4650,-5900,4650},{-5900,4650,-5900,-4650},{-4200,0,4200,0},{0,-2200,0,2200}};
inline constexpr Mark ShilnaMarks[]={{0,-2200,1},{0,0,2},{0,2200,3}};
inline constexpr Edge ShilnaCompactOutline[]={{-11800,-8850,11800,-8850},{11800,-8850,11800,8850},{11800,8850,-11800,8850},{-11800,8850,-11800,-8850}};
inline constexpr Mark ShilnaCompactMarks[]={{-6500,-2300,1},{0,1600,2},{6500,2300,3}};
inline constexpr auto ShilnaAuthoredMarks=[]{
 std::array<Mark,FCShilnaObjectiveAreas::Count> M{};
 for(int I=0;I<FCShilnaObjectiveAreas::Count;++I){const auto& A=FCShilnaObjectiveAreas::Areas[I];
  M[I]={static_cast<int>(A.Center.X),static_cast<int>(A.Center.Y),I+1};}
 return M;
}();
inline constexpr Edge AtnyaOutline[]={{-11800,-5900,11800,-5900},{11800,-5900,11800,5900},{11800,5900,-11800,5900},{-11800,5900,-11800,-5900}};
inline constexpr auto AtnyaMarks=[]{
 std::array<Mark,FCShilnaObjectiveAreas::AtnyaCount> M{};
 for(int I=0;I<FCShilnaObjectiveAreas::AtnyaCount;++I){const auto& A=FCShilnaObjectiveAreas::AtnyaAreas[I];M[I]={static_cast<int>(A.Center.X),static_cast<int>(A.Center.Y),I+1};}
 return M;
}();
inline constexpr Sketch For(std::string_view WorldId,bool bCompactShilna=true,bool bShilnaAuthoredAreas=false) {
 if(WorldId=="alder_quay")return {Edges0,9,Marks0,3,Water0,1};
 if(WorldId=="orchard_rise")return {Edges1,14,Marks1,3,nullptr,0};
 if(WorldId=="kiln_fields")return {Edges2,14,Marks2,3,nullptr,0};
 if(WorldId=="atnya")return {AtnyaOutline,4,AtnyaMarks.data(),AtnyaMarks.size(),nullptr,0};
 if(WorldId=="shilna"&&bShilnaAuthoredAreas)return {ShilnaCompactOutline,4,ShilnaAuthoredMarks.data(),ShilnaAuthoredMarks.size(),nullptr,0};
 if(WorldId=="shilna")return bCompactShilna?Sketch{ShilnaCompactOutline,4,ShilnaCompactMarks,3,nullptr,0}:
     Sketch{ShilnaEdges,6,ShilnaMarks,3,nullptr,0};
 return {};
}
}
