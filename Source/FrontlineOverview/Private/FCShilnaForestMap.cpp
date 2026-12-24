#include "FCShilnaForestRules.h"
#include "FCAuthoredMap.h"
#include <cstdint>
namespace
{
    constexpr unsigned Width=944,ShilnaHeight=708,AtnyaHeight=472;
    constexpr std::uint8_t ShilnaCanopy[]={
#include "FCShilnaCanopyBits.inl"
    };
    constexpr std::uint8_t AtnyaCanopy[]={
#include "FCAtnyaCanopyBits.inl"
    };
    static_assert(sizeof(ShilnaCanopy)==Width*ShilnaHeight/8);
    static_assert(sizeof(AtnyaCanopy)==Width*AtnyaHeight/8);
}
bool FCShilnaForestRules::ForestAt(double X,double Y)
{
    const bool bAtnya=FCAuthoredMap::Active()==FCAuthoredMap::Id::Atnya;
    const auto& D=FCAuthoredMap::Desc();
    const unsigned Height=bAtnya?AtnyaHeight:ShilnaHeight;
    if(!(X>=-D.X && X<D.X && Y>=-D.Y && Y<D.Y))return false;
    const unsigned IX=static_cast<unsigned>((X+D.X)/25.),IY=static_cast<unsigned>((Y+D.Y)/25.);
    if(IX>=Width||IY>=Height)return false;
    const unsigned Bit=IY*Width+IX;
    const auto* Canopy=bAtnya?AtnyaCanopy:ShilnaCanopy;
    return (Canopy[Bit>>3]&(1u<<(Bit&7)))!=0;
}
