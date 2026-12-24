#pragma once
#include "FCShilnaForestRules.h"
#include "FCAuthoredMap.h"

namespace FCVehicleWreckKnowledge {
// A missing live replica can be caused by fog/boarding: never use that as death.
// Only the host can report a retired vehicle, and only to a team that can see its site.
template<class Game,class Unit>
bool CanSend(const Game& G,int Viewer,const Unit& U){
    const FCAuthoredMap::Scoped MapScope(G.options.Map);
    if(!G.occupied(Viewer)||!G.running||U.id<=0||U.seat<0||U.seat>=G.slots||
       !U.hp.Exists()||U.hp.Active()||U.riderOf||U.house>=0||U.card().Role==1)return false;
    if(G.team(Viewer)==G.team(U.seat))return true;
    const bool Woods=FCShilnaForestRules::ForestAt(U.pos.X,U.pos.Y);
    for(const auto& O:G.units)if(O.active()&&G.team(Viewer)==G.team(O.seat)&&
        FCShilnaForestRules::VisibleFrom(U.pos.X,U.pos.Y,O.pos.X,O.pos.Y,O.card().LocalId,Woods))return true;
    return false;
}
}
