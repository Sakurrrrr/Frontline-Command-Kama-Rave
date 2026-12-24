#pragma once
#include <array>
#include <cstddef>
#include <cmath>
#include "FCAuthoredMap.h"

namespace FCShilnaObjectiveAreas
{
struct Point { double X,Y; };
inline constexpr std::size_t MaxVertices=24;
struct Area {
    const wchar_t* Name;
    int Income;
    bool IsEntrance;
    Point Center;
    double Radius;
    std::array<Point,MaxVertices> Outline;
    std::size_t VertexCount;
};
inline constexpr Area Areas[]={
#include "FCShilnaObjectiveAreasData.inl"
};
inline constexpr int Count=static_cast<int>(sizeof(Areas)/sizeof(Areas[0]));
inline constexpr int TotalIncome=[](){int Total=0;for(const auto& A:Areas)Total+=A.Income;return Total;}();
inline constexpr int EntryCount=[](){int Total=0;for(const auto& A:Areas)Total+=A.IsEntrance;return Total;}();
static_assert(Count==11&&EntryCount==4&&TotalIncome==21);
inline constexpr Area AtnyaAreas[]={
#include "FCAtnyaObjectiveAreasData.inl"
};
inline constexpr int AtnyaCount=int(std::size(AtnyaAreas)),MaximumCount=15;
static_assert(AtnyaCount==MaximumCount);
struct AreaView {
    const Area* Data;int N;
    const Area* begin()const{return Data;}
    const Area* end()const{return Data+N;}
    int size()const{return N;}
    const Area& operator[](int I)const{return Data[I];}
};
inline AreaView MapAreas(){return FCAuthoredMap::Active()==FCAuthoredMap::Id::Atnya?AreaView{AtnyaAreas,AtnyaCount}:AreaView{Areas,Count};}
inline int MapCount(){return MapAreas().size();}
inline int MapTotalIncome(){int Total=0;for(auto& A:MapAreas())Total+=A.Income;return Total;}
inline int MapEntryCount(){int Total=0;for(auto& A:MapAreas())Total+=A.IsEntrance;return Total;}
inline bool ValidIndex(int I){return I>=0&&I<MapCount();}
inline bool Contains(int I,Point P)
{
    if(!ValidIndex(I)||!std::isfinite(P.X)||!std::isfinite(P.Y))return false;
    const auto& A=MapAreas()[I];
    if(std::abs(P.X-A.Center.X)>A.Radius+.01||std::abs(P.Y-A.Center.Y)>A.Radius+.01)return false;
    constexpr double Epsilon=.00001;
    bool In=false;
    for(std::size_t V=0;V<A.VertexCount;++V)
    {
        const auto B=A.Outline[V],C=A.Outline[(V+1)%A.VertexCount];
        const double DX=C.X-B.X,DY=C.Y-B.Y,PX=P.X-B.X,PY=P.Y-B.Y;
        const double Len2=DX*DX+DY*DY, Along=PX*DX+PY*DY;
        if(Len2>Epsilon&&Along>=-Epsilon&&Along<=Len2+Epsilon&&std::abs(PX*DY-PY*DX)<=.001)return true;
        if((B.Y>P.Y)!=(C.Y>P.Y) && P.X<(C.X-B.X)*(P.Y-B.Y)/(C.Y-B.Y)+B.X)In=!In;
    }
    return In;
}
inline bool Valid()
{
    for(int I=0;I<MapCount();++I)
    {
        const auto& A=MapAreas()[I];
        if(!A.Name||!A.Name[0]||A.Income<1||A.Income>4||A.VertexCount<3||A.VertexCount>MaxVertices
           ||!std::isfinite(A.Radius)||A.Radius<20.||A.Radius>6000.||!Contains(I,A.Center))return false;
        for(std::size_t J=0;J<A.VertexCount;++J)
        {
            const auto P=A.Outline[J];
            if(!std::isfinite(P.X)||!std::isfinite(P.Y)||std::abs(P.X)>FCAuthoredMap::Desc().X+.01||std::abs(P.Y)>FCAuthoredMap::Desc().Y+.01
               ||std::hypot(P.X-A.Center.X,P.Y-A.Center.Y)>A.Radius+.02)return false;
        }
    }
    return true;
}
}
