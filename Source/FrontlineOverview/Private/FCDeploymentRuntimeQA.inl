#pragma once
#if !UE_BUILD_SHIPPING
#include "FCDeploymentRules.h"
#include "FCRevisionTestPointer.h"
#include "FCObjectiveLoopComponent.h"
#include "FCShilnaWater.h"
#include "HAL/PlatformMisc.h"
namespace FCDeploymentRuntimeQA
{
template<class Focus> void Tick(APlayerController* Base,AFCOverviewGameMode* Game,Focus&& SetView)
{
    static int Phase=0,Try=0;
    static uint64 SettleUntil=0;
    static double Deadline=0.;
    static int32 BeforeClock=0;
    static TWeakObjectPtr<AFCFullPortUnit> Unit;
    static FVector2D Opening,Home,Wet,Dry,Placed,March,RemovedBandWitness;
    static FCFullPortOrder::Bounds OldZone,OwnZone;
    static FString Side;
    static UFCObjectiveLoopComponent* Rules=nullptr;
    auto* PC=Cast<AFCLocalNavigationController>(Base);
    auto* R=Game?Game->GetFullPortRoster():nullptr;
    const auto Fail=[](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("FRONTLINE_DEPLOYMENT_QA FAIL side=%s phase=%d reason=%s"),*Side,Phase,Why);
        Phase=-1;FPlatformMisc::RequestExitWithStatus(false,61);
    };
    if(Phase<0)return;
    const double Now=FPlatformTime::Seconds();
    if(Deadline==0.)
    {
        FString UserDir;
        if(!FParse::Param(FCommandLine::Get(),TEXT("RenderOffScreen"))
           ||!FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir)||UserDir.IsEmpty())return;
        if(!FParse::Value(FCommandLine::Get(),TEXT("FCDeploymentAuditSide="),Side)
           ||(!Side.Equals(TEXT("amber"),ESearchCase::IgnoreCase)&&!Side.Equals(TEXT("teal"),ESearchCase::IgnoreCase)))
        {Fail(TEXT("specify_disposable_run_side"));return;}
        Deadline=Now+195.;
    }
    if(Now>Deadline){Fail(TEXT("timeout"));return;}
    if(!PC||!Game||!Game->UsesShilnaSourceCover()||!R||!R->IsScenarioActive())return;
    if(GFrameCounter<SettleUntil)return;
    const auto XY=[](const FVector& P){return FVector2D(P.X,P.Y);};
    const auto ToPoint=[](FVector2D P){return FCFullPortOrder::Point{P.X,P.Y};};
    const auto FocusAt=[&](FVector2D P){
        double Z=0.;if(!Game->SampleShilnaTerrain(P.X,P.Y,Z))return false;
        SetView(FVector(P.X,P.Y,Z));SettleUntil=GFrameCounter+5;return true;
    };
    const auto Screen=[&](FVector P,FVector2D& Out){
        int32 W=0,H=0;PC->GetViewportSize(W,H);
        if(!PC->ProjectWorldLocationToScreen(P,Out,false))return false;
        return Out.X>=.2*W&&Out.X<=.8*W&&Out.Y>=.2*H&&Out.Y<=.8*H;
    };
    const auto Click=[&](FVector2D At,bool bCtrl){
        FCRevisionSelectionQA::InjectedClick=At;
        FCRevisionSelectionQA::InjectedDeploymentCtrl=bCtrl;
        const bool bHandled=PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton,IE_Pressed,1.f));
        PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton,IE_Released,0.f));
        FCRevisionSelectionQA::InjectedClick.Reset();FCRevisionSelectionQA::InjectedDeploymentCtrl.Reset();
        return bHandled;
    };
    const auto CtrlGround=[&](FVector2D P){
        double Z=0.;FVector2D Pixel;
        return Game->SampleShilnaTerrain(P.X,P.Y,Z)&&Screen(FVector(P.X,P.Y,Z),Pixel)&&Click(Pixel,true);
    };
    if(Phase==0)
    {
        if(!Game->CanConfirmSoloReady()||!Game->IsSoloDeploymentPhase())return;
        const auto Spawn=R->SoloHomePoint();
        if(!Spawn.IsSet()){Fail(TEXT("missing_spawn"));return;}
        Home=Spawn.GetValue();
        if((Home.X>0.)!=Side.Equals(TEXT("teal"),ESearchCase::IgnoreCase))
        {Fail(TEXT("wrong_initial_side"));return;}
        constexpr FCFullPortOrder::Bounds Board{{-11800.,-8850.},{11800.,8850.}};
        OldZone=FCDeployment::Zone(Board,ToPoint(Home),ToPoint(-Home));
        OwnZone=FCDeployment::Zone(Board,ToPoint(Home),ToPoint(-Home),FCDeployment::Depth::Half);
        const double ExpectedMin=Home.X>0.?8240.:-10020.,ExpectedMax=Home.X>0.?10020.:-8240.;
        if(OwnZone.Max.X-OwnZone.Min.X!=1780.||OldZone.Max.X-OldZone.Min.X!=3560.
            ||OwnZone.Min.Y!=-8850.||OwnZone.Max.Y!=8850.
            ||OwnZone.Min.X!=ExpectedMin||OwnZone.Max.X!=ExpectedMax)
        {Fail(TEXT("incorrect_deployment_width_or_frontage"));return;}
        Rules=Game->FindComponentByClass<UFCObjectiveLoopComponent>();
        if(!Rules){Fail(TEXT("missing_rule_clock"));return;}
        BeforeClock=Rules->GetSecondsRemaining();
        for(auto* U:R->GetSideUnits(EFCFullPortSide::Player))
            if(IsValid(U)&&U->GetBoardCardId()>=0&&U->GetBoardCardId()<48&&FCShilnaWater::IsGroundMovementCard(U->GetBoardCardId()))
            {Unit=U;break;}
        if(!Unit.IsValid()){Fail(TEXT("missing_ground_unit"));return;}
        R->ClearSelection();Opening=XY(Unit->GetActorLocation());
        if(!FocusAt(Opening)){Fail(TEXT("opening_terrain"));return;}
        Phase=1;return;
    }
    if(!Unit.IsValid()){Fail(TEXT("lost_unit"));return;}
    if(Phase<6&&(!Game->IsSoloDeploymentPhase()||!Rules->IsParityReady()||Rules->GetSecondsRemaining()!=BeforeClock))
    {Fail(TEXT("clock_or_phase_started_early"));return;}
    if(Phase==1)
    {
        FVector2D Pixel;
        if(!Screen(Unit->GetSelectionAnchor(),Pixel)){Fail(TEXT("opening_not_visible"));return;}
        Click(Pixel,false);
        if(!R->GetSelectedUnits().Contains(Unit.Get())||!PC->AllowsSoloBoardCamera()||!R->CanAcceptLocalOrders())
        {Fail(TEXT("pre_ready_plain_selection_or_camera"));return;}
        R->StoreControlGroup(3);R->ClearSelection();R->RecallControlGroup(3);
        if(!R->GetSelectedUnits().Contains(Unit.Get())){Fail(TEXT("pre_ready_group_recall"));return;}
        const TArray<AFCFullPortUnit*> One{Unit.Get()};
        const FVector2D Nearby=Opening+FVector2D(38.,0.);
        if(R->IssueSelectedMove(Nearby,false,false)||R->IssueSelectedMove(Nearby,true,false)
            ||R->IssueSelectedMove(Nearby,false,true)||R->IssueSideMove(EFCFullPortSide::Player,One,Nearby,true,true)
            ||Unit->IssueMove(Nearby,FCFullPortOrder::Pace::March,true,{})||Unit->HasMoveOrder())
        {Fail(TEXT("queued_gameplay_order_before_ready"));return;}
        PC->ToggleLocalPause();
        if(!Game->GetWorld()->IsPaused()||PC->AllowsSoloBoardCamera()){Fail(TEXT("pre_ready_pause"));return;}
        PC->ToggleLocalPause();
        if(Game->GetWorld()->IsPaused()||!PC->AllowsSoloBoardCamera()||!R->CanAcceptLocalOrders())
        {Fail(TEXT("pre_ready_resume"));return;}
        const auto Shop=Game->GetSoloShopView();int32 Card=INDEX_NONE;
        if(Shop)for(const auto& Cat:Shop->Categories)for(const auto& Tile:Cat)if(Card==INDEX_NONE&&Tile.BuyEnabled&&Tile.Stock>0)Card=Tile.Card;
        const auto Tile=Game->GetSoloShopTile(Card);
        if(!Tile){Fail(TEXT("no_affordable_card"));return;}
        const int32 Balance=Game->GetSoloShopBalance(),N=R->GetSideUnits(EFCFullPortSide::Player).Num();
        const int32 Lane=Home.X>0.?2:0;
        if(!Game->SetSoloReserveEntry(Lane)||!Game->PurchaseSoloShopCard(Card)){Fail(TEXT("valid_deployment_purchase_failed"));return;}
        const auto After=Game->GetSoloShopTile(Card);
        const auto Tokens=R->GetSideUnits(EFCFullPortSide::Player);
        if(!After||After->Stock!=Tile->Stock-1||Balance-Game->GetSoloShopBalance()!=Tile->Price||Tokens.Num()!=N+1
            ||!FCFullPortOrder::Fits(ToPoint(XY(Tokens.Last()->GetActorLocation())),OwnZone)
            ||!FCShilnaWater::OnDryLand(ToPoint(XY(Tokens.Last()->GetActorLocation()))))
        {Fail(TEXT("buy_not_atomic_or_wet"));return;}
        UE_LOG(LogTemp,Display,TEXT("FRONTLINE_DEPLOYMENT_QA PRE side=%s plain_pick=1 group=1 pause_resume=1 ordinary=0 march=0 appended=0 direct=0 bought=1"),*Side);
        double Closest=1.e30;
        const double S=Home.X>0.?1.:-1.;
        for(double D=10300.;D<=11400.;D+=100.)for(double Y=Home.Y-1700.;Y<=Home.Y+1700.;Y+=100.)
        {
            const FVector2D P(S*D,Y);
            const double Dist=FVector2D::DistSquared(P,Home);
            if(Dist>=Closest||!FCDeployment::FitsFootprint(OldZone,ToPoint(P),{60.,60.})
                ||FCFullPortOrder::Fits(ToPoint(P),OwnZone))continue;
            bool bDry=true;
            for(double Dy=-60.;Dy<=60.;Dy+=2.)
                if(!FCShilnaWater::ClearSegment({P.X-60.,P.Y+Dy},{P.X+60.,P.Y+Dy})){bDry=false;break;}
            if(bDry){RemovedBandWitness=P;Closest=Dist;}
        }
        if(Closest>1.e29||!FocusAt(RemovedBandWitness)){Fail(TEXT("removed_band_dry_witness_missing"));return;}
        Phase=2;return;
    }
    if(Phase==2)
    {
        if(!CtrlGround(RemovedBandWitness)||!XY(Unit->GetActorLocation()).Equals(Opening,.01)||Unit->HasMoveOrder())
        {Fail(TEXT("removed_band_ctrl_click_not_rejected"));return;}
        UE_LOG(LogTemp,Display,TEXT("FRONTLINE_DEPLOYMENT_QA WIDTH side=%s min_x=%.0f max_x=%.0f min_y=%.0f max_y=%.0f depth=%.0f old_depth=%.0f outside_rejected=1 outside_x=%.1f outside_y=%.1f"),
            *Side,OwnZone.Min.X,OwnZone.Max.X,OwnZone.Min.Y,OwnZone.Max.Y,OwnZone.Max.X-OwnZone.Min.X,
            OldZone.Max.X-OldZone.Min.X,RemovedBandWitness.X,RemovedBandWitness.Y);
        double Closest=1.e30;
        for(double X=OwnZone.Min.X+140.;X<OwnZone.Max.X-140.;X+=60.)
            for(double Y=-8400.;Y<8400.;Y+=60.)
            {
                const FVector2D P(X,Y);
                const double D=FVector2D::DistSquared(P,Home);
                if(D<Closest&&!FCShilnaWater::OnDryLand(ToPoint(P))){Closest=D;Wet=P;}
            }
        if(Closest>1.e29||!FocusAt(Wet)){Fail(TEXT("wet_witness_missing"));return;}
        Phase=3;return;
    }
    if(Phase==3)
    {
        if(FCShilnaWater::OnDryLand(ToPoint(Wet))||!CtrlGround(Wet)
           ||!XY(Unit->GetActorLocation()).Equals(Opening,.01)||Unit->HasMoveOrder())
        {Fail(TEXT("wet_ctrl_click_not_rejected"));return;}
        UE_LOG(LogTemp,Display,TEXT("FRONTLINE_DEPLOYMENT_QA WATER side=%s x=%.1f y=%.1f ctrl_consumed=1 unchanged=1"),*Side,Wet.X,Wet.Y);
        Phase=4;
    }
    if(Phase==4)
    {
        if(Try>=36){Fail(TEXT("no_placeable_dry_fixture"));return;}
        const int32 I=Try++;
        const double S=Home.X>0.?1.:-1.;
        Dry=Home+FVector2D(S*(450.+(I%3)*130.),((I/3)%6-3)*195.+62.);
        if(I>=18)Dry.X=2.*Home.X-Dry.X;
        if(!FCDeployment::FitsFootprint(OwnZone,ToPoint(Dry),{60.,60.})
            ||!FCShilnaWater::OnDryLand(ToPoint(Dry))||!FocusAt(Dry))return;
        Phase=5;return;
    }
    if(Phase==5)
    {
        if(!CtrlGround(Dry)){Phase=4;return;}
        Placed=XY(Unit->GetActorLocation());
        if(Placed.Equals(Opening,.01)){Phase=4;return;}
        if(!Placed.Equals(Dry,2.)||Unit->HasMoveOrder())
        {Fail(TEXT("instant_place_not_at_click_or_created_order"));return;}
        int32 W=0,H=0;PC->GetViewportSize(W,H);
        const auto* Pawn=Cast<AFCOverviewPawn>(PC->GetPawn());
        const auto Ready=FCOverviewMap::ReadyHud(W,Pawn&&!Pawn->GetInspection().IsEmpty());
        if(Ready.w<=0.||!Click({Ready.x+Ready.w*.5,Ready.y+Ready.h*.5},false)
           ||Game->IsSoloDeploymentPhase()||!Rules->IsMatchRunning())
        {Fail(TEXT("native_ready_button_failed"));return;}
        for(const auto* U:R->GetSideUnits(EFCFullPortSide::Player))
            if(U->HasMoveOrder()){Fail(TEXT("hidden_order_survived_ready"));return;}
        const TArray<AFCFullPortUnit*> One{Unit.Get()};
        bool Issued=false;
        for(FVector2D Off: {FVector2D(50.,0.),FVector2D(0.,50.),FVector2D(-50.,0.),FVector2D(0.,-50.)}){
            March=Placed+Off;if(!FCShilnaWater::ClearSegment(ToPoint(Placed),ToPoint(March)))continue;
            if(R->IssueSideMove(EFCFullPortSide::Player,One,March,false,false)==1){Issued=true;break;}
        }
        if(!Issued||!Unit->HasMoveOrder()){Fail(TEXT("post_ready_movement_rejected"));return;}
        UE_LOG(LogTemp,Display,TEXT("FRONTLINE_DEPLOYMENT_QA READY side=%s ctrl_placement=1 hidden_orders=0 ready_button=1 queued_after_ready=1"),*Side);
        Phase=6;return;
    }
    if(Phase==6)
    {
        const double Travel=FVector2D::Distance(Placed,XY(Unit->GetActorLocation()));
        if(Travel<14.)return;
        UE_LOG(LogTemp,Display,TEXT("FRONTLINE_DEPLOYMENT_QA PASS side=%s travel_cm=%.2f water_rejected=1 purchase_atomic=1"),*Side,Travel);
        Phase=-1;FPlatformMisc::RequestExitWithStatus(false,0);
    }
}
}
#endif
