#pragma once
#include "FCExpandedCards.h"

// Source-game card grouping only; not a real-world passenger/capacity table.
// Rust data.rs model_id(army, local) and game.rs Game::spawn (+12 on k()==1).
namespace FCInfantryTransportCatalog
{
constexpr int InvalidLocal=-1;
constexpr bool IsRiderLocal(int Local)
{
    return (FCExpanded::Known(Local)&&Local%24/3==1) || (Local>=3 && Local<=5) || (Local>=27 && Local<=29);
}
constexpr bool IsPairedCarrierLocal(int Local)
{
    return (FCExpanded::Known(Local)&&Local%24/3==5) || (Local>=15 && Local<=17) || (Local>=39 && Local<=41);
}
constexpr bool IsCarrierLocal(int Local)
{
    // Extra Local 63 can carry a squad manually but is not any infantry default.
    // HQ Local 48 may share carrier appearance, but never a seat.
    return IsPairedCarrierLocal(Local) || Local==63;
}
// Static class compatibility for manual Load only. Caller still checks live,
// same-side, open seat and valid unit provenance; no purchase authorization here.
constexpr bool IsCarrierAllowedForRider(int RiderLocal,int CarrierLocal)
{
    return IsRiderLocal(RiderLocal) && IsCarrierLocal(CarrierLocal);
}
// The Rust faction table has seven groups, each with these same Local slots.
// Compatibility is necessary, never sufficient to authorize a purchase or
// synthesize alternative pricing. The owner validates the transaction.
constexpr bool IsPermittedPair(int Group,int RiderLocal,int CarrierLocal)
{
    return Group>=0 && Group<7 && IsCarrierAllowedForRider(RiderLocal,CarrierLocal);
}
constexpr int DefaultCarrierLocal(int InfantryLocal)
{
    return IsRiderLocal(InfantryLocal)?InfantryLocal+12:InvalidLocal;
}
constexpr bool IsAuthoredDefaultPair(int RiderLocal,int CarrierLocal)
{
    return IsRiderLocal(RiderLocal) && DefaultCarrierLocal(RiderLocal)==CarrierLocal;
}
static_assert(IsPermittedPair(0,3,15) && IsPermittedPair(6,29,63) && !IsPermittedPair(7,3,15));
static_assert(IsCarrierAllowedForRider(3,63) && !IsAuthoredDefaultPair(3,63));
static_assert(IsAuthoredDefaultPair(3,15) && !IsAuthoredDefaultPair(-1,-1));
static_assert(DefaultCarrierLocal(3)==15 && DefaultCarrierLocal(4)==16 && DefaultCarrierLocal(5)==17);
static_assert(DefaultCarrierLocal(27)==39 && DefaultCarrierLocal(28)==40 && DefaultCarrierLocal(29)==41);
static_assert(!IsCarrierLocal(48) && !IsCarrierLocal(49) && !IsCarrierLocal(60));
static_assert(IsCarrierLocal(63) && !IsPairedCarrierLocal(63) && DefaultCarrierLocal(63)==InvalidLocal);
static_assert(DefaultCarrierLocal(-1)==InvalidLocal && DefaultCarrierLocal(64)==InvalidLocal);
constexpr bool ExpandedTransportComplete(){
    int Riders=0,Carriers=0;
    for(const int L:FCExpanded::Locals){
        if(IsRiderLocal(L)){
            ++Riders;const int C=DefaultCarrierLocal(L);
            if(!FCExpanded::Known(C)||!IsPairedCarrierLocal(C)||!IsAuthoredDefaultPair(L,C))return false;
        }
        if(IsPairedCarrierLocal(L))++Carriers;
    }
    return Riders==5&&Carriers==5;
}
static_assert(ExpandedTransportComplete());
}
