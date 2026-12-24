#pragma once
#include "FCOverviewMap.h"
#include "FCAuthoredMap.h"
#include <cstdint>
namespace FCShilnaAtlas
{
    inline constexpr int Width=168, Height=126, AtnyaHeight=84;
    inline constexpr std::uint8_t Atlas[]={
#include "FCShilnaAtlasData.inl"
    };
    inline constexpr std::uint8_t AtnyaAtlas[]={
#include "FCAtnyaAtlasData.inl"
    };
    static_assert(Width*Height/4==sizeof(Atlas));
    static_assert(Width*AtnyaHeight/4==sizeof(AtnyaAtlas));
    enum Palette : unsigned char { Land=0, Woods=1, Water=2, Bridge=3 };
    struct Pixel { int X,Y; };
    inline constexpr Pixel Dimensions(FCAuthoredMap::Id Map){return {Width,Map==FCAuthoredMap::Id::Atnya?AtnyaHeight:Height};}
    inline Pixel AtWorld(double X,double Y,FCAuthoredMap::Id Map=FCAuthoredMap::Active())
    {
        const auto D=Dimensions(Map);const auto& B=FCAuthoredMap::Desc(Map);
        const auto P=FCOverviewMap::ToPanel({0.,0.,double(D.X),double(D.Y)},X,Y,{B.X,B.Y});
        return {std::clamp(static_cast<int>(P.x),0,D.X-1),std::clamp(static_cast<int>(P.y),0,D.Y-1)};
    }
    inline constexpr Palette Sample(Pixel P,FCAuthoredMap::Id Map=FCAuthoredMap::Id::Shilna)
    {
        const auto D=Dimensions(Map);if(P.X<0||P.X>=D.X||P.Y<0||P.Y>=D.Y)return Land;
        const int I=P.Y*D.X+P.X;const auto* Bytes=Map==FCAuthoredMap::Id::Atnya?AtnyaAtlas:Atlas;
        return static_cast<Palette>((Bytes[I/4]>>(2*(I%4)))&3);
    }
}
