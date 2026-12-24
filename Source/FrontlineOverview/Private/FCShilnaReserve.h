#pragma once
#include <array>
#include "FCShilnaObjectiveAreas.h"

// Board-game reinforcement policy; no actor, route or currency side effects.
// Slot is the shop row, which maps to the stable area ID rather than an entry side.
namespace FCShilnaReserve {
inline constexpr std::array<int,4> EntranceAreas{0,3,7,10};
enum class Team { None, Amber, Teal };
enum class State { Disabled, Neutral, Enemy, Contested, Abandoned, Open };
struct Facts { bool Running, ValidEntrance, Contested, OwnCommandPresent; Team Owner, Requester; };
inline constexpr State Evaluate(Facts F) {
    if(!F.Running||!F.ValidEntrance||F.Requester==Team::None)return State::Disabled;
    if(F.Contested)return State::Contested;
    if(F.Owner==Team::None)return State::Neutral;
    if(F.Owner!=F.Requester)return State::Enemy;
    return F.OwnCommandPresent?State::Open:State::Abandoned;
}
inline constexpr int MaximumSlots=6;
inline int SlotCount(){return FCShilnaObjectiveAreas::MapEntryCount();}
inline int AreaFor(int Slot) {
    if(Slot<0)return -1;
    for(int I=0;I<FCShilnaObjectiveAreas::MapCount();++I)
        if(FCShilnaObjectiveAreas::MapAreas()[I].IsEntrance&&Slot--==0)return I;
    return -1;
}
template<class Allowed>
int Choose(int ExplicitSlot,Allowed&& Open) {
    if(ExplicitSlot>=0) // Never silently redirect a deliberately chosen but since-lost entrance.
        return AreaFor(ExplicitSlot)>=0&&Open(ExplicitSlot)?ExplicitSlot:-1;
    for(int I=0;I<SlotCount();++I)if(Open(I))return I;
    return -1;
}
}