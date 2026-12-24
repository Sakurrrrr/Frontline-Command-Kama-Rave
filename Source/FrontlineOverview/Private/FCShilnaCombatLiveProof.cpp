// Opt-in production-runtime exercise of the fictional board. Never linked into Shipping.
#include "CoreMinimal.h"
#if !UE_BUILD_SHIPPING
#include "FCOverview.h"
#include "FCFullPortUnits.h"
#include "FCObjectiveLoopComponent.h"
#include "FCCombatCatalog.h"
#include "FCShilnaForestRules.h"
#include "FCShilnaHome.h"
#include "FCShilnaWater.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "UObject/Package.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

class FFCShilnaCombatLiveProof
{
    enum class EPhase : uint8 { Setup,BeforeReady,Forest,Open,Paused,Cadence,Removal,ApproachHouse,HouseCover,Ended };
    struct FState
    {
        EPhase Phase=EPhase::Setup;
        double Deadline=0.,Since=0.,ResumeWorld=0.,Cooldown=0.;
        TWeakObjectPtr<AFCOverviewGameMode> OwningGame;
        TWeakObjectPtr<AFCFullPortUnit> Player,Opponent,SecondOpponent;
        FVector2D Forest,Exposed,Observer,FrontDoor,Exterior;
        int32 ForestHP=0,FirstHP=0,SecondHP=0,RivalId=INDEX_NONE,PlayerId=INDEX_NONE,House=INDEX_NONE,Armor=0;
        int32 AmberBefore=0,TealBefore=0,ExpectedAward=0,ShelterBefore=0;
        uint32 Pulse=0,EnemyPulse=0;
        bool HumanAmber=true,ExercisedFocus=false;
    };
    static FState& State(){static FState S;return S;}
    static bool Fail(const TCHAR* What)
    {
        UE_LOG(LogTemp,Error,TEXT("FRONTLINE_COMBAT_LIVE FAIL phase=%d reason=%s"),int(State().Phase),What);
        FPlatformMisc::RequestExitWithStatus(false,77);return false;
    }
    static void Phase(EPhase P){auto& S=State();S.Phase=P;S.Since=FPlatformTime::Seconds();}
    static bool Dry(FVector2D P){return FCShilnaWater::OnDryLand({P.X,P.Y});}
    static bool Woods(FVector2D P){return FCShilnaForestRules::ForestAt(P.X,P.Y);}
    static FVector2D XY(const AFCFullPortUnit& U){auto T=U.GetActorLocation();return {T.X,T.Y};}
    static bool Away(UFCFullPortRosterComponent& R,FVector2D H,double Cm)
    {
        for(const AFCFullPortUnit* U:R.Units)if(IsValid(U)&&FVector2D::DistSquared(XY(*U),H)<Cm*Cm)return false;
        return true;
    }
    static bool OpenAndSupported(AFCOverviewGameMode& G,FVector2D P)
    {
        double Z=0.;return !Woods(P)&&Dry(P)&&G.SampleShilnaTerrain(P.X,P.Y,Z);
    }
    static bool NativePosition(AFCFullPortUnit& U,FVector2D P)
    {
        U.CancelBoardCombatFocus(true);U.Halt();
        if(!U.SetActorLocation(FVector(P.X,P.Y,U.GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics))return false;
        U.RefreshShilnaPresentation();
        return FVector2D::DistSquared(XY(U),P)<.0025;
    }
    static bool FindWoodlandWitness(AFCOverviewGameMode& G,UFCFullPortRosterComponent& R,FVector2D& Target,FVector2D& Observer,FVector2D& Open)
    {
        // Find an authored forest cell in the center of the map, well away from every real starting piece.
        constexpr double Offset=77.*23600./8740.;
        for(double X=-4600.;X<=4600.;X+=68.)for(double Y=-3900.;Y<=3900.;Y+=63.)
        {
            const FVector2D P(X,Y);
            if(!Woods(P)||!Dry(P)||!Away(R,P,1600.))continue;
            for(double Side:{1.,-1.})
            {
                const FVector2D A=P+FVector2D(Offset*Side,0),B=A+FVector2D(0,77.*17700./5400.);
                if(Dry(A)&&OpenAndSupported(G,B)&&Away(R,A,1620.)&&Away(R,B,1620.))
                {Target=P;Observer=A;Open=B;return true;}
            }
        }
        return false;
    }
    static bool FindGarrisonWitness(AFCOverviewGameMode& G,UFCFullPortRosterComponent& R,const AFCFullPortUnit& Figure,
                    int32& House,FVector2D& From,FVector2D& Opponent)
    {
        const auto P=XY(Figure);double Best=1.e30;
        for(int32 I=0;I<FCShilnaHome::Count();++I)
        {
            const auto& F=FCShilnaHome::At(I);
            const FVector2D C(F.X,F.Y);
            if(FVector2D::DistSquared(C,P)>3500.*3500.||!Away(R,C,550.))continue;
            const auto Dist=FVector2D::DistSquared(C,P);
            if(Dist>=Best)continue;
            for(FVector2D V:{FVector2D(1.,0.),FVector2D(-1.,0.),FVector2D(0.,1.),FVector2D(0.,-1.)})
            {
                const FVector2D Door=FCShilnaHome::Door(I,C+V*65.);
                const auto Outside=Door+(Door-C).GetSafeNormal()*17.;
                const double ReachBoard=77.;
                const auto A=Door+FVector2D(V.X*(ReachBoard*23600./8740.),V.Y*(ReachBoard*17700./5400.));
                if(!OpenAndSupported(G,Door)||!OpenAndSupported(G,Outside)||!OpenAndSupported(G,A)||!Away(R,A,500.)||
                   !FCShilnaWater::ClearSegment({Outside.X,Outside.Y},{Door.X,Door.Y}))continue;
                House=I;From=Outside;Opponent=A;Best=Dist;break;
            }
        }
        return House!=INDEX_NONE;
    }
    static AFCFullPortUnit* NewFigure(UFCFullPortRosterComponent& R,EFCFullPortSide Side,int32 Local,int32 Group,FVector2D XY)
    {
        auto* U=R.SpawnToken(Side,EFCFullPortRole::Guard,XY);
        if(!IsValid(U))return nullptr;
        U->BindBoardCard(Local,Group);
        if(!U->HasCombatStats()||!U->ApplyRustUnitAppearance(Group,Local))return nullptr;
        return U;
    }
    static int32 GameDamage100(int32 Armor,bool bCover)
    {
        const auto* C=FCCombatCatalog::Find(FCCombatCatalog::StableCardId(0,3));
        if(!C||C->SlotCount<1)return -1;
        return FMath::RoundToInt(double(C->Slots[0].Power)*(100.-Armor)*(bCover?.5:1.));
    }
    static bool Tick(float)
    {
        auto& S=State();const double Now=FPlatformTime::Seconds();
        if(S.Deadline==0.)S.Deadline=Now+330.;
        if(Now>S.Deadline)return Fail(TEXT("native_audit_timeout"));
        if(!GEngine)return true;
        AFCOverviewGameMode* G=S.OwningGame.Get();
        if(!G)
        {
            if(S.Phase!=EPhase::Setup)return Fail(TEXT("changed_fixture_world"));
            for(const auto& C:GEngine->GetWorldContexts())
            {
                UWorld* W=C.World();
                if(!W||C.WorldType!=EWorldType::Game||W->GetNetMode()!=NM_Standalone||!W->GetGameViewport()||
                    W->GetOutermost()->GetName()!=TEXT("/Game/Frontline/Maps/FullPort/ShilnaMatchPlus"))continue;
                G=W->GetAuthGameMode<AFCOverviewGameMode>();if(G)break;
            }
        }
        auto* R=G?G->GetFullPortRoster():nullptr;auto* Rules=G?G->Rules.Get():nullptr;
        if(!G||!R||!Rules||!R->IsScenarioActive())return true;
        if(!Rules->IsParityDestruction())return Fail(TEXT("requires_normal_destruction_match"));
        auto* A=S.Player.Get();auto* V=S.Opponent.Get();
        if(S.Phase==EPhase::Setup)
        {
            if(!G->CanConfirmSoloReady())return true;
            if(G->CanRunShilnaCombat()||!G->IsSoloDeploymentPhase()||!FindWoodlandWitness(*G,*R,S.Forest,S.Observer,S.Exposed))
                return Fail(TEXT("no_verified_authored_cover_fixture"));
            A=NewFigure(*R,EFCFullPortSide::Player,3,0,S.Observer);
            V=NewFigure(*R,EFCFullPortSide::Opponent,12,0,S.Forest);
            if(!A||!V||V->GetCombatArmor()<=0)return Fail(TEXT("real_card_spawn"));
            S.OwningGame=G;S.Player=A;S.Opponent=V;S.PlayerId=A->GetUnitId();S.RivalId=V->GetUnitId();
            S.ForestHP=V->BoardHealth.Current100;S.Armor=V->GetCombatArmor();S.Pulse=A->GetCombatPresentationPulse();
            S.HumanAmber=G->ParityConfig->Human==FCMatch::Side::Amber;
            // QA fixtures remain at the measured positions; normal match and combat ticks continue.
            A->SetSimulationPaused(true);V->SetSimulationPaused(true);
            R->Selected.Reset();R->Selected.Add(S.PlayerId);R->RefreshSelection();
            Phase(EPhase::BeforeReady);return true;
        }
        if(!A)return Fail(TEXT("fixture_attacker_missing"));
        if(S.Phase==EPhase::BeforeReady)
        {
            if(Now-S.Since<.30)return true;
            if(!V||G->CanRunShilnaCombat()||R->TryIssueSelectedAttack(V)||A->GetCombatPresentationPulse()!=S.Pulse||V->BoardHealth.Current100!=S.ForestHP)
                return Fail(TEXT("combat_not_ready_gate"));
            if(!G->ConfirmSelectedReady()||!G->CanRunShilnaCombat()||!Rules->IsMatchRunning())
                return Fail(TEXT("confirmed_ready_failed"));
            S.AmberBefore=Rules->GetAmberScore();S.TealBefore=Rules->GetTealScore();
            if(!G->BoardCardAwards.IsValidIndex(12)||G->BoardCardAwards[12]<=0)return Fail(TEXT("actual_board_price_missing"));
            S.ExpectedAward=G->BoardCardAwards[12];
            UE_LOG(LogTemp,Display,TEXT("FRONTLINE_COMBAT_LIVE READY pre_ready_unchanged=1 attacker=%d target=%d"),S.PlayerId,S.RivalId);
            Phase(EPhase::Forest);return true;
        }
        if(S.Phase==EPhase::Forest)
        {
            if(Now-S.Since<.42)return true;
            if(!V||R->BoardUnitKnownTo(*V,EFCFullPortSide::Player)||R->IsVisibleOnBoard(V)||
               R->TryIssueSelectedAttack(V)||V->BoardHealth.Current100!=S.ForestHP||A->GetCombatPresentationPulse()!=S.Pulse)
                return Fail(TEXT("forest_leak_or_strike"));
            if(!NativePosition(*V,S.Exposed))return Fail(TEXT("exposed_fixture_position"));
            UE_LOG(LogTemp,Display,TEXT("FRONTLINE_COMBAT_LIVE VISIBILITY forest_hidden=1 hidden_focus_rejected=1 hidden_hp_unchanged=1"));
            Phase(EPhase::Open);return true;
        }
        if(S.Phase==EPhase::Open)
        {
            if(!V)return Fail(TEXT("vanished_before_first_strike"));
            if(V->BoardHealth.Current100==S.ForestHP)return true;
            S.FirstHP=V->BoardHealth.Current100;S.Pulse=A->GetCombatPresentationPulse();
            S.Cooldown=A->BoardCombatCooldown[0];
            S.ExercisedFocus=R->IsVisibleOnBoard(V)&&R->TryIssueSelectedAttack(V);
            if(!R->BoardUnitKnownTo(*V,EFCFullPortSide::Player)||S.ForestHP-S.FirstHP!=GameDamage100(S.Armor,false)||
               S.Cooldown<=.4||S.Pulse==0||!A->GetCombatPresentationDirection().IsSet())
                return Fail(TEXT("armored_hp_or_presentation_state"));
            G->ToggleFullPortPause();if(G->CanRunShilnaCombat())return Fail(TEXT("pause_gate"));
            UE_LOG(LogTemp,Display,TEXT("FRONTLINE_COMBAT_LIVE HP first100=%d before100=%d after100=%d armor_pct=%d focus_accepted=%d visual_pulse=%u"),
                S.ForestHP-S.FirstHP,S.ForestHP,S.FirstHP,S.Armor,S.ExercisedFocus,S.Pulse);
            Phase(EPhase::Paused);return true;
        }
        if(S.Phase==EPhase::Paused)
        {
            if(Now-S.Since<.38)return true;
            if(!V||G->CanRunShilnaCombat()||V->BoardHealth.Current100!=S.FirstHP||
               A->GetCombatPresentationPulse()!=S.Pulse||FMath::Abs(A->BoardCombatCooldown[0]-S.Cooldown)>.001||
               A->GetCombatPresentationDirection().IsSet())
                return Fail(TEXT("effect_or_cadence_advanced_while_paused"));
            G->ToggleFullPortPause();if(!G->CanRunShilnaCombat())return Fail(TEXT("resume_gate"));
            A->SetSimulationPaused(true);V->SetSimulationPaused(true);
            S.ResumeWorld=G->GetWorld()->GetTimeSeconds();
            UE_LOG(LogTemp,Display,TEXT("FRONTLINE_COMBAT_LIVE PAUSE hp_unchanged=1 cooldown_unchanged=1 pulse_unchanged=1"));
            Phase(EPhase::Cadence);return true;
        }
        if(S.Phase==EPhase::Cadence)
        {
            if(!V)return Fail(TEXT("vanished_before_second_strike"));
            if(!S.ExercisedFocus&&R->IsVisibleOnBoard(V))S.ExercisedFocus=R->TryIssueSelectedAttack(V);
            if(V->BoardHealth.Current100==S.FirstHP)return true;
            const double Gap=G->GetWorld()->GetTimeSeconds()-S.ResumeWorld;
            S.SecondHP=V->BoardHealth.Current100;
            if(!S.ExercisedFocus||Gap+0.135<S.Cooldown||A->GetCombatPresentationPulse()!=S.Pulse+1||S.FirstHP-S.SecondHP!=GameDamage100(S.Armor,false))
                return Fail(TEXT("cadence_or_second_hp"));
            UE_LOG(LogTemp,Display,TEXT("FRONTLINE_COMBAT_LIVE CADENCE elapsed_ms=%d original_wait_ms=%d exact_second_hit100=%d visible_focus_accepted=1"),
                FMath::RoundToInt32(Gap*1000.),FMath::RoundToInt32(S.Cooldown*1000.),S.FirstHP-S.SecondHP);
            Phase(EPhase::Removal);return true;
        }
        if(S.Phase==EPhase::Removal)
        {
            if(V)return true;
            const int32 DA=Rules->GetAmberScore()-S.AmberBefore,DT=Rules->GetTealScore()-S.TealBefore;
            if((S.HumanAmber?DA:DT)==0)return true; // Actual queued score consumed by the ordinary objective tick.
            if((S.HumanAmber?DA:DT)!=S.ExpectedAward||(S.HumanAmber?DT:DA)!=0||
               R->Selected.Contains(S.RivalId)||R->HomeOccupied.Contains(S.RivalId)||R->HomePending.Contains(S.RivalId)||R->SoloSeatActors.Contains(S.RivalId))
                return Fail(TEXT("removal_cleanup_or_single_award"));
            for(AFCFullPortUnit* U:R->Units)if(IsValid(U)&&U->GetUnitId()==S.RivalId)return Fail(TEXT("removed_actor_still_registered"));
            if(!FindGarrisonWitness(*G,*R,*A,S.House,S.FrontDoor,S.Exterior)||!NativePosition(*A,S.FrontDoor))
                return Fail(TEXT("no_real_dry_garrison_path"));
            A->SetSimulationPaused(false);
            R->Selected.Reset();R->Selected.Add(S.PlayerId);R->RefreshSelection();
            if(!R->OrderHome(S.House)||!R->HomePending.Contains(S.PlayerId))
                return Fail(TEXT("normal_garrison_order_rejected"));
            UE_LOG(LogTemp,Display,TEXT("FRONTLINE_COMBAT_LIVE DEATH target=%d active_registry=0 normal_score_delta=%d other_score_delta=0 indexed_award=%d"),
                S.RivalId,S.ExpectedAward,S.ExpectedAward);
            Phase(EPhase::ApproachHouse);return true;
        }
        if(S.Phase==EPhase::ApproachHouse)
        {
            const auto* H=R->HomeOccupied.Find(S.PlayerId);
            if(!H)return true;
            if(*H!=S.House||!A->IsHidden()||A->HasMoveOrder())return Fail(TEXT("normal_house_entry_not_settled"));
            auto* Other=NewFigure(*R,EFCFullPortSide::Opponent,3,0,S.Exterior);
            if(!Other||!G->RegisterBoardToken(Other,S.HumanAmber?EFCObjectiveSide::Teal:EFCObjectiveSide::Amber))
                return Fail(TEXT("normal_reserve_attacker_registration"));
            Other->SetSimulationPaused(true);S.SecondOpponent=Other;S.ShelterBefore=A->BoardHealth.Current100;S.EnemyPulse=Other->GetCombatPresentationPulse();
            Phase(EPhase::HouseCover);return true;
        }
        if(S.Phase==EPhase::HouseCover)
        {
            if(!S.SecondOpponent.IsValid())return Fail(TEXT("second_native_fixture_missing"));
            if(A->BoardHealth.Current100==S.ShelterBefore)return true;
            const int32 Face=S.ShelterBefore-A->BoardHealth.Current100;
            const auto* Still=R->HomeOccupied.Find(S.PlayerId);
            if(!Still||*Still!=S.House||Face!=GameDamage100(A->GetCombatArmor(),true)||
               S.SecondOpponent->GetCombatPresentationPulse()<=S.EnemyPulse)
                return Fail(TEXT("garrison_hp_or_visual_event"));
            UE_LOG(LogTemp,Display,TEXT("FRONTLINE_COMBAT_LIVE COVER garrison=1 retained_house=%d applied100=%d exposed_equivalent100=%d"),
                S.House,Face,GameDamage100(A->GetCombatArmor(),false));
            // Exercise the real scoring clock to its end in this disposable audit only; no direct phase setter.
            for(int32 I=0;I<7210&&Rules->IsMatchRunning();++I)Rules->ConsumeGameTime(1.);
            if(Rules->IsMatchRunning()||G->CanRunShilnaCombat())return Fail(TEXT("true_match_end_failed"));
            S.SecondHP=A->BoardHealth.Current100;S.Pulse=A->GetCombatPresentationPulse();
            Phase(EPhase::Ended);return true;
        }
        if(S.Phase==EPhase::Ended)
        {
            if(Now-S.Since<.35)return true;
            if(Rules->IsMatchRunning()||G->CanRunShilnaCombat()||A->BoardHealth.Current100!=S.SecondHP||
               A->GetCombatPresentationPulse()!=S.Pulse||A->GetCombatPresentationDirection().IsSet())return Fail(TEXT("finished_match_combat_leak"));
            UE_LOG(LogTemp,Display,TEXT("FRONTLINE_COMBAT_LIVE PASS ready=1 forest=1 armor=1 cooldown=1 pause=1 garrison=1 retirement=1 destruction=1 real_finish=1"));
            FPlatformMisc::RequestExitWithStatus(false,0);return false;
        }
        return true;
    }
public:
    static void Register()
    {
        const TCHAR* Cmd=FCommandLine::Get();
        if(!FParse::Param(Cmd,TEXT("FCShilnaCombatAudit")))return;
        FString Map,Profile;
        if(!FParse::Param(Cmd,TEXT("FCBoardCombatAudit"))||!FParse::Param(Cmd,TEXT("FrontlineHQSmoke"))||
           !FParse::Param(Cmd,TEXT("RenderOffScreen"))||!FParse::Param(Cmd,TEXT("unattended"))||!FParse::Param(Cmd,TEXT("SaveToUserDir"))||
           !FParse::Value(Cmd,TEXT("FrontlineHQSmokeMap="),Map)||Map!=TEXT("shilna")||!FParse::Value(Cmd,TEXT("UserDir="),Profile)||
           Profile.IsEmpty()||FPaths::IsRelative(Profile))
        {
            UE_LOG(LogTemp,Warning,TEXT("FRONTLINE_COMBAT_LIVE DISABLED: isolated unattended Shilna HQ profile and combat opt-ins required"));return;
        }
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&FFCShilnaCombatLiveProof::Tick),.035f);
    }
};
static FDelayedAutoRegisterHelper GCombatLiveProofRegister(EDelayedRegisterRunPhase::EndOfEngineInit,[]{FFCShilnaCombatLiveProof::Register();});
#endif
