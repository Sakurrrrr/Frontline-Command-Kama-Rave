// Compile-only regression: stable old catalog identity and all new fictional cards.
#include "FCExpandedCards.h"
#include "FCCombatCatalog.h"
#include "FCShilnaUnitPlates.h"
#include "FCShilnaBoardPace.h"
#include "FCInfantryTransportCatalog.h"
#include "FCShilnaWater.h"
#include "FCCatalogData.h"
#include "FCMenuModel.h"
namespace {
namespace R=FCExpanded;
constexpr bool OldMappingUnchanged(){
    for(int G=0;G<7;++G){
        for(int L=0;L<48;++L)if(R::Stable(G,L)!=G*48+L)return false;
        if(R::Stable(G,48)!=336||R::Stable(G,49)!=337+3*G||
           R::Stable(G,60)!=338+3*G||R::Stable(G,63)!=339+3*G)return false;
    }
    return true;
}
constexpr bool AllIdentities(){
    for(int Id=0;Id<R::Total;++Id){
        const int L=R::ExpectedLocal(Id);
        const int G=Id==R::HQGlobal?0:R::ExpectedGroup(Id);
        const auto* C=FCCombatCatalog::Find(Id);
        const auto* Plate=FCShilnaUnitPlates::FindCard(G,L);
        if(!C||!Plate||Plate->Name.empty()||C->LocalId!=L||
           FCCombatCatalog::StableCardId(G,L)!=Id||
           FCShilnaUnitPlates::StableCardID(G,L)!=Id||
           FCShilnaWater::IsGroundMovementCard(L)==C->bAir||
           FCShilnaBoardPace::Cruise(G,L)<=0.)return false;
        if(R::Added(Id)){
            const auto* Old=FCCombatCatalog::Find(R::Stable(G,R::Art(L)));
            if(!Old||Old->Role!=C->Role||Old->CardId==Id||!FCMenu::Known(L))return false;
            if(FCInfantryTransportCatalog::IsRiderLocal(L)!=(C->Role==1))return false;
        }
    }
    return true;
}
static_assert(R::Complete()&&OldMappingUnchanged()&&AllIdentities());
static_assert(!FCMenu::Known(64)&&!FCMenu::Known(98)&&FCMenu::Known(100)&&FCMenu::Known(112));
static_assert(R::ExpectedLocal(568)==-1&&R::ExpectedGroup(336)==-1);
}
