#pragma once
#include "FCExpandedCards.h"
#include <array>
#include <cstddef>
#include <cstdint>

// Fictional Frontline Command balance copied from Rust Data::load.
// These are game points and abstract board units, not equipment or real-life specifications.
namespace FCCombatCatalog
{
    inline constexpr int CardCount=FCExpanded::Total, HQCardId=336, HQSlot=48, GroupCount=7;
    inline constexpr std::size_t MaxSlots=3;
    enum class EAction : std::uint8_t {None,Attack,Repair};
    struct FSlot {float Power,BoardRange,DelaySeconds;EAction Action;};
    struct FCard
    {
        int CardId,LocalId,Role;
        double MaxHP,ArmorPct;
        bool bAir;
        std::size_t SlotCount;
        std::array<FSlot,MaxSlots> Slots;
    };
    inline constexpr FCard Cards[]={
#include "FCCombatCatalogData.inl"
    };
    inline constexpr int StableCardId(int Group,int Local)
    {
        return FCExpanded::Stable(Group,Local);
    }
    inline constexpr const FCard* Find(int GlobalCardId)
    {
        return GlobalCardId>=0&&GlobalCardId<CardCount?&Cards[GlobalCardId]:nullptr;
    }
    inline constexpr int ExpectedLocal(int Id)
    {
        return FCExpanded::ExpectedLocal(Id);
    }
    inline constexpr int ExpectedRole(int Id)
    {
        return Id<0||Id>=CardCount?-1:Id<HQCardId?(Id%24)/3:Id==HQCardId?5:(ExpectedLocal(Id)%24)/3;
    }
    inline constexpr bool Valid()
    {
        if constexpr(sizeof(Cards)/sizeof(Cards[0])!=CardCount)return false;
        int Repairs=0;
        for(int I=0;I<CardCount;++I)
        {
            const auto& C=Cards[I];
            if(C.CardId!=I||C.LocalId!=ExpectedLocal(I)||C.Role!=ExpectedRole(I)||
               C.bAir!=(C.Role>=6)||!(C.MaxHP>0.&&C.MaxHP<10000.)||
               !(C.ArmorPct>=0.&&C.ArmorPct<=100.)||
               !C.SlotCount||C.SlotCount>MaxSlots)return false;
            Repairs+=C.Role==4?1:0;
            for(std::size_t S=0;S<MaxSlots;++S)
            {
                const auto& K=C.Slots[S];
                if(S>=C.SlotCount)
                {
                    if(K.Action!=EAction::None||K.Power!=0||K.BoardRange!=0||K.DelaySeconds!=0)return false;
                }
                else if(K.Action!=(C.Role==4?EAction::Repair:EAction::Attack)||!(K.Power>0&&K.Power<500.)||
                        !(K.BoardRange>0&&K.BoardRange<4800.)||!(K.DelaySeconds>0&&K.DelaySeconds<60.))return false;
            }
        }
        return Repairs==63;
    }
    static_assert(Valid());
    static_assert(StableCardId(1,0)==48&&StableCardId(6,63)==357&&StableCardId(6,48)==336);
    static_assert(StableCardId(0,50)==-1&&StableCardId(7,0)==-1&&!Find(-1)&&Find(358)&&!Find(CardCount));
}
