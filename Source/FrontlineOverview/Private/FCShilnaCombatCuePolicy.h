#pragma once
#include <cstddef>
#include <cstdint>

namespace FCShilnaCombatCuePolicy
{
    constexpr std::size_t Capacity=96;
    constexpr std::uint8_t Origin=1,Impact=2;
    constexpr std::uint8_t Normalize(std::uint8_t Flags)
    {
        return Flags&(Origin|Impact);
    }
    struct Plan { bool Start=false,Path=false,End=false; };
    constexpr Plan VisibleParts(std::uint8_t Mask)
    {
        Mask=Normalize(Mask);
        return {(Mask&Origin)!=0,Mask==(Origin|Impact),(Mask&Impact)!=0};
    }
    constexpr bool CanPlayAudio(std::uint8_t Mask)
    {
        return VisibleParts(Mask).Start;
    }
    constexpr std::size_t NextSlot(std::size_t Slot) { return (Slot+1)%Capacity; }
}
