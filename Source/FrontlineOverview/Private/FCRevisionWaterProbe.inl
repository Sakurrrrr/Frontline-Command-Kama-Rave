#pragma once
#if !UE_BUILD_SHIPPING
#include "FCShilnaWater.h"
#include "FCFullPortUnits.h"
#include "FCOverview.h"
#include "HAL/PlatformTime.h"
#include "HAL/PlatformMisc.h"
#include "Engine/World.h"
namespace FCRevisionWaterProbe {
inline void Tick(AFCOverviewGameMode* Game)
{
    using Point=FCFullPortOrder::Point;
    static int Phase=0,Ticks=0,Planned=0;static TWeakObjectPtr<AFCFullPortUnit> Unit;
    static Point Last{};static double Deadline=0.;
    const double Now=FPlatformTime::Seconds();
    if(Phase<0||!IsValid(Game)||!Game->UsesReadableShilnaUnits()||Game->IsShilnaRev2()||Game->GetNetMode()!=NM_Standalone)return;
    const auto Fail=[&](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("FC_REVISION_WATER_FAIL phase=%d reason=%s ticks=%d"),Phase,Why,Ticks);
        Phase=-1;FPlatformMisc::RequestExitWithStatus(false,23);};
    if(Deadline==0.)Deadline=Now+90.;
    if(Now>Deadline){Fail(TEXT("timeout"));return;}
    UFCFullPortRosterComponent* R=Game->GetFullPortRoster();if(!R||!R->IsScenarioActive())return;
    if(!R->CanAcceptLocalOrders()&&Game->CanConfirmSoloReady())Game->ConfirmSelectedReady();
    if(!R->CanAcceptLocalOrders())return;
    // Authenticated Bridge_Game_98098 projected deck, real source channel and two dry riverbanks.
    const Point BridgeA{-9918.86,3397.93},BridgeB{-9816.50,3329.80};
    const Point OffA{-9926.62,3386.28},OffB{-9824.26,3318.14};
    const Point BankA{-9115.,1.},BankB{-9063.,1.},Water{1748.148219,686.772474};
    const auto PositionsAgree=[](Point A,Point B){return std::hypot(A.X-B.X,A.Y-B.Y)<=1.;};
    if(Phase==0){
        for(AFCFullPortUnit* U:R->GetSideUnits(EFCFullPortSide::Player)){
            if(!IsValid(U)||U->IsHidden()||R->IsSeatedFigure(U))continue;
            const int32 Local=U->GetBoardCardId();
            if(Local>=0&&Local<48&&(Local%24)/3<6&&(Local%24)/3!=1){Unit=U;break;}
        }
        if(!Unit.IsValid()){Fail(TEXT("no_ground_vehicle"));return;}
    }
    if(!Unit.IsValid()){Fail(TEXT("lost_unit"));return;}
    const auto Move=[&](Point To){TArray<AFCFullPortUnit*> One;One.Add(Unit.Get());
        return R->IssueSideMove(EFCFullPortSide::Player,One,FVector2D(To.X,To.Y),true,false);};
    const auto StageAt=[&](Point At){Unit->Halt();const auto Current=Unit->GetActorLocation();
        const bool Ok=Unit->SetActorLocation(FVector(At.X,At.Y,Current.Z),false,nullptr,ETeleportType::TeleportPhysics);
        Unit->RefreshShilnaPresentation();Last=At;return Ok;};
    const auto SafeQueue=[&](Point From,Point End){
        const auto& Q=Unit->GetMoveQueue();if(!Q.Count)return false;
        for(std::size_t I=0;I<Q.Count;++I){Point To=Q.Items[I].Pos;if(!FCShilnaWater::ClearSegment(From,To))return false;From=To;}
        return PositionsAgree(From,End);};
    if(Phase==0){
        if(!FCShilnaWater::ClearSegment(BridgeA,BridgeB)||FCShilnaWater::ClearSegment(OffA,OffB)
            ||FCShilnaWater::ClearSegment(BankA,BankB)||FCShilnaWater::OnDryLand(Water)){Fail(TEXT("wrong_content_witness"));return;}
        if(!StageAt(BridgeA)||Move(BridgeB)!=1||Unit->GetMoveQueue().Count!=1||!SafeQueue(BridgeA,BridgeB)){Fail(TEXT("direct_bridge_order"));return;}
        if(Move(Water)!=0||!SafeQueue(BridgeA,BridgeB)){Fail(TEXT("wet_target_overwrote_order"));return;}
        UE_LOG(LogTemp,Display,TEXT("FC_REVISION_WATER_START unit=%d card=%d wet_order=0 direct_bridge_order=1 adjacent_off_deck_blocked=1"),Unit->GetUnitId(),Unit->GetBoardCardId());
        Phase=1;return;
    }
    const auto V=Unit->GetActorLocation();const Point Here{V.X,V.Y};
    if(!FCShilnaWater::OnDryLand(Here)||!FCShilnaWater::ClearSegment(Last,Here)){Fail(TEXT("vehicle_entered_open_water"));return;}
    Last=Here;++Ticks;
    if(Unit->IsMovementBlocked()){Fail(TEXT("vehicle_blocked_on_legal_route"));return;}
    if(Unit->HasMoveOrder())return;
    if(Phase==1){
        if(!PositionsAgree(Here,BridgeB)){Fail(TEXT("bridge_not_traversed"));return;}
        UE_LOG(LogTemp,Display,TEXT("FC_REVISION_BRIDGE_TRAVERSED x=%.3f y=%.3f"),V.X,V.Y);
        if(!StageAt(BankA)||Move(BankB)!=1||Unit->GetMoveQueue().Count<2||!SafeQueue(BankA,BankB)){Fail(TEXT("no_legal_detour"));return;}
        Planned=static_cast<int>(Unit->GetMoveQueue().Count);Phase=2;return;
    }
    if(Phase==2){
        if(!PositionsAgree(Here,BankB)){Fail(TEXT("detour_not_completed"));return;}
        UE_LOG(LogTemp,Display,TEXT("FC_REVISION_WATER_PASS unit=%d wet_order=0 open_water_steps=0 direct_bridge_arrival=1 detour_arrival=1 waypoints=%d ticks=%d map=%s"),Unit->GetUnitId(),Planned,Ticks,*Game->GetWorld()->GetOutermost()->GetName());
        Phase=-1;FPlatformMisc::RequestExitWithStatus(false,0);
    }
}
}
#endif
