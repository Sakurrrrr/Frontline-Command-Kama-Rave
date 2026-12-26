// Compile-only regression test; neither Unreal nor the packaged game has to be launched.
#include "FCShilnaBoardPace.h"
namespace {
namespace Pace=FCShilnaBoardPace;
constexpr bool EveryCardMovesAtHalfOfItsPreviousSpeed(){
    unsigned classes=0;
    for(int id=0;id<FCCombatCatalog::CardCount;++id){
        const auto& c=FCCombatCatalog::Cards[id];const int r=c.Role;
        const double previous=(FCShilnaForestRules::UEWidth/Pace::CrossingSeconds[r])*
            (1.+.50*(static_cast<double>(Pace::Authored[id])/Pace::Median[r]-1.));
        if(Pace::CruiseById(id)!=.5*previous)return false;
        classes|=1u<<r;
    }
    for(int g=0;g<7;++g)for(int local=0;local<FCExpanded::Capacity;++local){
        const int id=FCCombatCatalog::StableCardId(g,local);
        if(id>=0&&Pace::Cruise(g,local)!=Pace::CruiseById(id))return false;
    }
    return classes==0xff;
}
static_assert(FCCombatCatalog::CardCount==568);
static_assert(EveryCardMovesAtHalfOfItsPreviousSpeed());
static_assert(Pace::LegacyCruise==215.);
static_assert(Pace::CruiseById(-1)==.5*(FCShilnaForestRules::UEWidth/Pace::CrossingSeconds[5]));
}
