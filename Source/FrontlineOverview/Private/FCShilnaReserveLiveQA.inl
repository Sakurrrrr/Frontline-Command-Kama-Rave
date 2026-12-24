#pragma once
#if !UE_BUILD_SHIPPING
#include "FCOverview.h"
#include "FCFullPortUnits.h"
#include "FCObjectiveLoopComponent.h"
#include "FCShilnaObjectiveAreas.h"
#include "FCShilnaReserve.h"
#include "FCShilnaReserveSpawnData.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace FCShilnaReserveLiveQA {
inline void Tick(AFCOverviewGameMode* Game)
{
    static int Phase=0,Entry=INDEX_NONE,Card=INDEX_NONE,SecAtContact=-1,ElapsedToOwner=-1;
    static double Deadline=0.;
    static FString Side;
    static TWeakObjectPtr<AFCFullPortUnit> HQ;
    static FVector2D Opening,Egress;
    const auto Fail=[](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("FRONTLINE_SHILNA_RESERVE_QA FAIL side=%s phase=%d reason=%s"),*Side,Phase,Why);
        Phase=-1;FPlatformMisc::RequestExitWithStatus(false,63);
    };
    if(Phase<0||!FParse::Param(FCommandLine::Get(),TEXT("FCShilnaReserveLiveQA")))return;
    if(Deadline==0.)
    {
        FString User;
        if(!FParse::Param(FCommandLine::Get(),TEXT("RenderOffScreen"))||
           !FParse::Value(FCommandLine::Get(),TEXT("UserDir="),User)||User.IsEmpty())return;
        if(!FParse::Value(FCommandLine::Get(),TEXT("FCShilnaReserveAuditSide="),Side)||
           (!Side.Equals(TEXT("amber"),ESearchCase::IgnoreCase)&&!Side.Equals(TEXT("teal"),ESearchCase::IgnoreCase)))
        {Fail(TEXT("specify_disposable_run_side"));return;}
        Deadline=FPlatformTime::Seconds()+165.;
    }
    if(FPlatformTime::Seconds()>Deadline){Fail(TEXT("timeout"));return;}
    auto* R=Game?Game->GetFullPortRoster():nullptr;
    auto* Rules=Game?Game->FindComponentByClass<UFCObjectiveLoopComponent>():nullptr;
    if(!Game||!Game->UsesShilnaAuthoredObjectiveAreas()||!R||!Rules||!R->IsScenarioActive())return;
    const auto Player=EFCFullPortSide::Player;
    const auto AreaFor=[](int Slot){return FCShilnaReserve::AreaFor(Slot);};
    const auto XY=[](const FVector& P){return FVector2D(P.X,P.Y);};
    const auto Contains=[&](FVector2D P){return FCShilnaObjectiveAreas::Contains(AreaFor(Entry),{P.X,P.Y});};
    const auto ShelfUnchanged=[&](){
        const auto Before=Game->GetSoloShopTile(Card);
        const int N=R->GetSideUnits(Player).Num(),Balance=Game->GetSoloShopBalance();
        if(!Before||Game->PurchaseSoloShopCard(Card))return false;
        const auto After=Game->GetSoloShopTile(Card);
        return After&&After->Stock==Before->Stock&&Game->GetSoloShopBalance()==Balance&&R->GetSideUnits(Player).Num()==N;
    };
    if(Phase==0)
    {
        if(!Game->CanConfirmSoloReady()||!Game->IsSoloDeploymentPhase())return;
        const auto Home=R->SoloHomePoint();
        if(!Home.IsSet()||(Home->X>0.)!=(Side.Equals(TEXT("teal"),ESearchCase::IgnoreCase)))
        {Fail(TEXT("native_hq_selected_wrong_side"));return;}
        if(Game->GetSoloReserveEntryCount()!=3){Fail(TEXT("pre_ready_lanes_not_preserved"));return;}
        for(int I=0;I<4;++I)if(Game->CanUseShilnaReinforcementEntry(Player,I)){Fail(TEXT("captured_path_open_before_ready"));return;}
        // West: Forest. East: Ilbukhtino. Same public board order as an in-game click.
        Entry=Home->X>0.?3:0;
        for(auto* U:R->GetSideUnits(Player))if(IsValid(U)&&U->GetBoardCardId()==48){HQ=U;break;}
        const auto Menu=Game->GetSoloShopView();
        if(Menu)for(const auto& C:Menu->Categories)for(const auto& T:C)
            if(Card==INDEX_NONE&&T.BuyEnabled&&T.Stock>0)Card=T.Card;
        if(!HQ.IsValid()||Card==INDEX_NONE){Fail(TEXT("no_command_or_affordable_card"));return;}
        Opening=XY(HQ->GetActorLocation());
        // East HQ starts inside Ilbukhtino. This verified dry site is outside the polygon.
        Egress=Contains(Opening)?FVector2D(8500.,4255.):Opening;
        if(Contains(Egress)){Fail(TEXT("egress_fixture_inside_zone"));return;}
        if(!Game->ConfirmSelectedReady()||Game->GetSoloReserveEntryCount()!=4){Fail(TEXT("normal_ready_transition"));return;}
        if(Game->GetRegisteredFullPortObjectiveCount()!=11||Game->CanUseShilnaReinforcementEntry(Player,Entry)||
            Game->SetSoloReserveEntry(Entry)||!ShelfUnchanged()){Fail(TEXT("neutral_purchase_or_stock"));return;}
        const auto& A=FCShilnaReserveSpawn::Entrances[Entry].Sites[0];
        const TArray<AFCFullPortUnit*> One{HQ.Get()};
        if(R->IssueSideMove(Player,One,{A.X,A.Y},false,false)!=1){Fail(TEXT("native_near_side_order_rejected"));return;}
        Phase=1;return;
    }
    if(!HQ.IsValid()){Fail(TEXT("opening_command_lost"));return;}
    if(Phase==1)
    {
        if(Contains(XY(HQ->GetActorLocation()))&&SecAtContact<0)SecAtContact=Rules->GetSecondsRemaining();
        if(!Game->CanUseShilnaReinforcementEntry(Player,Entry))return;
        ElapsedToOwner=SecAtContact-Rules->GetSecondsRemaining();
        if(SecAtContact<0||ElapsedToOwner<5||!Game->SetSoloReserveEntry(Entry))
        {Fail(TEXT("owned_open_time_or_selection"));return;}
        const auto Before=Game->GetSoloShopTile(Card);
        const int Cash=Game->GetSoloShopBalance();
        const auto Prior=R->GetSideUnits(Player);
        if(!Before||!Before->BuyEnabled||!Game->PurchaseSoloShopCard(Card))
        {Fail(TEXT("owned_entrance_purchase_rejected"));return;}
        const auto After=Game->GetSoloShopTile(Card);
        const auto Units=R->GetSideUnits(Player);
        if(!After||After->Stock!=Before->Stock-1||Cash-Game->GetSoloShopBalance()!=Before->Price||Units.Num()!=Prior.Num()+1)
        {Fail(TEXT("atomic_stock_cash_or_actor_mismatch"));return;}
        const auto* New=Units.Last();
        const auto P=XY(New->GetActorLocation());
        bool Exact=false;
        for(const auto A:FCShilnaReserveSpawn::Entrances[Entry].Sites)if(P.Equals({A.X,A.Y},.10)){Exact=true;break;}
        if(!Exact||!Contains(P)||New->GetBoardCardId()!=Card){Fail(TEXT("spawn_not_at_verified_anchor"));return;}
        UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SHILNA_RESERVE_QA USE side=%s area=%d card=%d x=%.3f y=%.3f before_cash=%d after_cash=%d before_stock=%d after_stock=%d"),
            *Side,AreaFor(Entry),Card,P.X,P.Y,Cash,Game->GetSoloShopBalance(),Before->Stock,After->Stock);
        const TArray<AFCFullPortUnit*> One{HQ.Get()};
        if(R->IssueSideMove(Player,One,Egress,false,false)!=1){Fail(TEXT("command_exit_order_rejected"));return;}
        Phase=2;return;
    }
    if(Phase==2&&!Contains(XY(HQ->GetActorLocation())))
    {
        if(Game->CanUseShilnaReinforcementEntry(Player,Entry)||Game->SetSoloReserveEntry(Entry)||!ShelfUnchanged())
        {Fail(TEXT("stale_owner_allowed_or_stock_debited"));return;}
        UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SHILNA_RESERVE_QA PASS side=%s area=%d pre_ready_three=1 neutral_atomic=1 owned_spawn_exact=1 lost_atomic=1 captured_elapsed_s=%d"),
            *Side,AreaFor(Entry),ElapsedToOwner);
        Phase=-1;FPlatformMisc::RequestExitWithStatus(false,0);
    }
}
}
#endif