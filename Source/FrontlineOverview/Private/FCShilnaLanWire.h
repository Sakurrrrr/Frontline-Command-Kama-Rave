#pragma once
#include "FCExpandedCards.h"
#include "FCFullPortOrders.h"
#include "FCShilnaObjectiveAreas.h"
#include "FCOverviewMap.h"
#include "FCAuthoredMap.h"

namespace ShilnaLan {
namespace Area = FCShilnaObjectiveAreas;
namespace Order = FCFullPortOrder;
using Order::Point;
constexpr auto BoardSize=FCOverviewMap::Compact;
constexpr Order::Bounds Board{{-BoardSize.X,-BoardSize.Y},{BoardSize.X,BoardSize.Y}};
inline Order::Bounds MapBoard(){return FCAuthoredMap::Bounds();}
inline FCOverviewMap::Extents MapExtent(){const auto& D=FCAuthoredMap::Desc();return {D.X,D.Y};}
enum Cmd { Ready,Start,Buy,Move,March,Stop,Focus,Fire,Slot1,Slot2,Slot3,Load,Unload,Enter,AttackMove,Reverse,ExitHome,SwitchTeam,ChooseSeat,SetDeck,Place,Rematch,LaunchPlane };
constexpr int LocalCapacity=FCExpanded::Capacity; // sparse local ids, not a shelf length
inline Point Base(int seat){
    if(FCAuthoredMap::Active()==FCAuthoredMap::Id::Atnya)return {(seat&1)?11000.:-11000.,0.};
    auto p=Area::Areas[(seat&1)?((seat&2)?10:3):((seat&2)?7:0)].Center;
    return {p.X,p.Y+((seat&4)?165.:-165.)};
}
inline constexpr int SeatCount=8;
inline constexpr int TeamSize(int mask,int side){
    int count=0;
    for(int i=side;i<SeatCount;i+=2)if(mask&(1<<i))++count;
    return count;
}
inline constexpr bool CanLaunch(int connected,int ready){
    return connected==ready && TeamSize(connected,0)>0 && TeamSize(connected,1)>0;
}
}
