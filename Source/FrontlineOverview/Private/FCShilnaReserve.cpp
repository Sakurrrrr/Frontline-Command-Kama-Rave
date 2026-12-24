#include "FCOverview.h"
#include "FCFullPortUnits.h"
#include "FCObjectiveLoopComponent.h"
#include "FCShilnaObjectiveAreas.h"
#include "FCShilnaReserve.h"
#include "Engine/World.h"

#define LOCTEXT_NAMESPACE "FrontlineShilnaReserve"
namespace {
namespace Reserve=FCShilnaReserve;
namespace Goals=FCShilnaObjectiveAreas;
constexpr int EntryCount = int(Reserve::EntranceAreas.size());
static_assert(Goals::Count==11);
static_assert(Goals::Areas[0].IsEntrance && Goals::Areas[3].IsEntrance &&
    Goals::Areas[7].IsEntrance && Goals::Areas[10].IsEntrance);
Reserve::Team ToReserveTeam(EFCObjectiveSide Side) {
    return Side==EFCObjectiveSide::Amber ? Reserve::Team::Amber :
        Side==EFCObjectiveSide::Teal ? Reserve::Team::Teal : Reserve::Team::None;
}
bool RecognizedSide(EFCFullPortSide Side) {
    return Side==EFCFullPortSide::Player||Side==EFCFullPortSide::Opponent;
}
FText StateText(Reserve::State State) {
    switch(State) {
    case Reserve::State::Open:return LOCTEXT("Own","наш");
    case Reserve::State::Contested:return LOCTEXT("Contested","спорный");
    case Reserve::State::Enemy:return LOCTEXT("Enemy","чужой");
    case Reserve::State::Abandoned:return LOCTEXT("Abandoned","без штаба");
    case Reserve::State::Neutral:return LOCTEXT("Neutral","свободен");
    default:return LOCTEXT("Disabled","закрыт");
    }
}
}
bool AFCOverviewGameMode::UsesCapturedShilnaEntrances() const {
    // Includes both game variants; placement before Ready and non-Plus maps
    // deliberately keep their source three-line deployment behavior.
    return GetNetMode()==NM_Standalone && UsesShilnaAuthoredObjectiveAreas() && Rules && !Rules->IsParityReady();
}
int32 AFCOverviewGameMode::GetSoloReserveEntryCount() const {
    return UsesCapturedShilnaEntrances()?Reserve::SlotCount():3;
}
FCShilnaReserve::State AFCOverviewGameMode::GetShilnaReserveStatus(EFCFullPortSide Side,int32 Entry,bool bCheckLive) const {
    using namespace FCShilnaReserve;
    const int32 I=AreaFor(Entry);
    if(!UsesCapturedShilnaEntrances()||!RecognizedSide(Side)||!FullPortRoster||!GetWorld()||
       GetWorld()->IsPaused()||bFullPortPaused||!Rules->IsMatchRunning()||I<0||I>=Goals::MapCount()||!Goals::MapAreas()[I].IsEntrance)
        return State::Disabled;
    const bool bAmber=(ParityConfig->Human==FCMatch::Side::Amber)==(Side==EFCFullPortSide::Player);
    const auto Requester=bAmber?Team::Amber:Team::Teal;
    const auto ZoneOwner=ToReserveTeam(GetSoloMapMarkerOwner(I));
    // For lightweight Slate reads use the same published presence bits as the marker.
    // On purchase re-read both sides' exact polygon even before the next objective tick.
    bool Contested=IsSoloMapMarkerContested(I), Own=(DemoPresence[I]&(bAmber?1u:2u))!=0;
    if(bCheckLive && !Contested && ZoneOwner==Requester){
        bool Player=false,Opponent=false;
        for(const auto TeamSide:{EFCFullPortSide::Player,EFCFullPortSide::Opponent}){
            for(const auto* U:FullPortRoster->GetSideUnits(TeamSide)){
                if(!IsValid(U)||U->GetBoardCardId()!=48)continue;
                const auto P=U->GetActorLocation();
                if(!Goals::Contains(I,{P.X,P.Y}))continue;
                if(TeamSide==EFCFullPortSide::Player)Player=true;else Opponent=true;
                break;
            }
        }
        Own=Side==EFCFullPortSide::Player?Player:Opponent;Contested=Player&&Opponent;
    }
    return Evaluate({true,true,Contested,Own,ZoneOwner,Requester});
}
bool AFCOverviewGameMode::CanUseShilnaReinforcementEntry(EFCFullPortSide Side,int32 Entry) const {
    return GetShilnaReserveStatus(Side,Entry,true)==FCShilnaReserve::State::Open;
}
int32 AFCOverviewGameMode::GetChosenShilnaReinforcementEntry(bool bCheckLive) const {
    return FCShilnaReserve::Choose(SoloCapturedReserveEntry,[&](int32 E){
        return GetShilnaReserveStatus(EFCFullPortSide::Player,E,bCheckLive)==FCShilnaReserve::State::Open;
    });
}
bool AFCOverviewGameMode::CanSetSoloReserveEntry(int32 Entry) const {
    if(!IsSoloShopAvailable())return false;
    return UsesCapturedShilnaEntrances() ?
        GetShilnaReserveStatus(EFCFullPortSide::Player,Entry,false)==FCShilnaReserve::State::Open:
        Entry>=0&&Entry<3;
}
int32 AFCOverviewGameMode::GetSoloReserveEntry() const {
    if(!UsesCapturedShilnaEntrances())return SoloReserveEntry;
    return SoloCapturedReserveEntry>=0?SoloCapturedReserveEntry:GetChosenShilnaReinforcementEntry(false);
}
FText AFCOverviewGameMode::GetSoloReserveEntryLabel(int32 Entry) const {
    if(!UsesCapturedShilnaEntrances())return FText::GetEmpty();
    const int32 Area=FCShilnaReserve::AreaFor(Entry);
    if(Area<0||Area>=Goals::MapCount())return FText::GetEmpty();
    return FText::Format(LOCTEXT("WithState","{0}: {1}"),
        FText::FromString(Goals::MapAreas()[Area].Name),
        StateText(GetShilnaReserveStatus(EFCFullPortSide::Player,Entry,false)));
}
#undef LOCTEXT_NAMESPACE
