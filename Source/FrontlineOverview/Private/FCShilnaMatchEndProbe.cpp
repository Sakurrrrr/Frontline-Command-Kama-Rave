// Development-only, explicit HQ/standalone sealed-profile regression for the real result overlay.
// A core (real-time) ticker can still inspect the viewport after ShowLocalResult pauses the world.
#include "CoreMinimal.h"
#if !UE_BUILD_SHIPPING
#include "FCOverview.h"
#include "FCObjectiveLoopComponent.h"
#include "FCLocalSession.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "UObject/Package.h"
#include "Widgets/SWidget.h"
#include "Containers/Ticker.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
class FFCShilnaMatchEndProbe
{
    static bool Fail(const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("FRONTLINE_MATCH_END_AUDIT FAIL %s"),Why);
        FPlatformMisc::RequestExitWithStatus(false,41);return false;
    }
    static bool Tick(float)
    {
        static double Deadline=FPlatformTime::Seconds()+360.,EndedAt=-1.;
        static bool Ready=false;static int32 StartSeconds=0,ScoreCap=0,Steps=0;
        static TWeakObjectPtr<UFCObjectiveLoopComponent> Expected;
        static TWeakObjectPtr<AFCLocalNavigationController> Nav;
        if(FPlatformTime::Seconds()>Deadline)return Fail(TEXT("timeout"));
        if(!GEngine)return true;
        if(EndedAt>=0.)
        {
            if(FPlatformTime::Seconds()-EndedAt<.6)return true;
            auto* C=Nav.Get();auto* Rules=Expected.Get();
            if(!C||!Rules||!C->bFinished||!C->Overlay.IsValid()||!C->Overlay->GetVisibility().IsVisible()||
               Rules->IsMatchRunning()||Rules->FinishedSeconds()<=0)return Fail(TEXT("real_result_overlay_disappeared"));
            const auto& S=Rules->ParityScore.snapshot();
            int32 W=0,Reason=0;
            switch(S.outcome){
                case fc::scoring_parity::Outcome::Amber:W=1;break;
                case fc::scoring_parity::Outcome::Teal:W=2;break;
                case fc::scoring_parity::Outcome::Draw:W=0;break;
                default:return Fail(TEXT("not_an_actual_final_outcome"));
            }
            if(S.reason==fc::scoring_parity::EndReason::TimeLimit){
                Reason=2;if(S.remaining!=0||int32(S.elapsed)!=StartSeconds)return Fail(TEXT("time_limit_not_met"));
            }else if(S.reason==fc::scoring_parity::EndReason::ScoreLimit){
                Reason=1;if(FMath::Max(S.amberScore,S.tealScore)<(uint32)ScoreCap)return Fail(TEXT("score_goal_not_met"));
            }else return Fail(TEXT("no_genuine_end_condition"));
            UE_LOG(LogTemp,Display,TEXT("FRONTLINE_MATCH_END_AUDIT PASS winner=%d reason=%d elapsed=%u remaining=%u amber=%u teal=%u advances=%d overlay_frames_settled=1"),
                W,Reason,(uint32)S.elapsed,(uint32)S.remaining,(uint32)S.amberScore,(uint32)S.tealScore,Steps);
            FPlatformMisc::RequestExitWithStatus(false,0);return false;
        }
        for(const FWorldContext& Context:GEngine->GetWorldContexts())
        {
            UWorld* W=Context.World();if(!W||Context.WorldType!=EWorldType::Game||W->GetNetMode()!=NM_Standalone||
                !W->GetGameViewport()||W->GetOutermost()->GetName()!=TEXT("/Game/Frontline/Maps/FullPort/ShilnaMatchPlus"))continue;
            auto* Game=W->GetAuthGameMode<AFCOverviewGameMode>();
            auto* C=Cast<AFCLocalNavigationController>(W->GetFirstPlayerController());
            if(!Game||!C||!C->IsLocalController())continue;
            auto* Rules=Game->FindComponentByClass<UFCObjectiveLoopComponent>();
            if(!Rules||!Rules->GetParityOptions())continue;
            if(!Ready){
                if(!Game->CanConfirmSoloReady())continue;
                if(!Rules->IsParityReady()||Rules->IsMatchRunning())return Fail(TEXT("did_not_start_at_deployment"));
                StartSeconds=int32(Rules->GetParityOptions()->minutes)*60;ScoreCap=int32(Rules->GetParityOptions()->scoreLimit);
                if(Rules->GetSecondsRemaining()!=StartSeconds||!Game->ConfirmSelectedReady()||!Rules->IsMatchRunning())return Fail(TEXT("normally_confirmed_ready_failed"));
                Ready=true;Expected=Rules;Nav=C;
                UE_LOG(LogTemp,Display,TEXT("FRONTLINE_MATCH_END_AUDIT READY start_seconds=%d score_limit=%d"),StartSeconds,ScoreCap);
                return true; // Allow normal runtime systems to settle.
            }
            if(Rules!=Expected.Get()||Nav.Get()!=C)return Fail(TEXT("changed_match_session"));
            if(Rules->IsMatchRunning()){
                // The exact production one-second method updates capture, presence, economy,
                // scores, normal end delegates and overlay; never set/fake score or call the overlay.
                for(int32 I=0;I<12&&Rules->IsMatchRunning();++I){Rules->ConsumeGameTime(1.0);++Steps;}
            }
            if(!Rules->IsMatchRunning()){
                if(!C->bFinished||!C->Overlay.IsValid()||Steps<1)return Fail(TEXT("real_end_did_not_present_overlay"));
                EndedAt=FPlatformTime::Seconds();
            }
            return true;
        }
        return true;
    }
public:
    static void Register(){
        const TCHAR* Cmd=FCommandLine::Get();
        if(!FParse::Param(Cmd,TEXT("FCShilnaMatchEndAudit")))return;
        FString Map,Profile;
        if(!FParse::Param(Cmd,TEXT("FrontlineHQSmoke"))||!FParse::Param(Cmd,TEXT("unattended"))||!FParse::Param(Cmd,TEXT("SaveToUserDir"))||
           !FParse::Value(Cmd,TEXT("FrontlineHQSmokeMap="),Map)||Map!=TEXT("shilna")||!FParse::Value(Cmd,TEXT("UserDir="),Profile)||
           Profile.IsEmpty()||FPaths::IsRelative(Profile)){
            UE_LOG(LogTemp,Warning,TEXT("FRONTLINE_MATCH_END_AUDIT DISABLED: isolated profile and explicit unattended HQ route required"));return;
        }
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&FFCShilnaMatchEndProbe::Tick),.10f);
    }
};
static FDelayedAutoRegisterHelper GFCShilnaEndAuditRegister(EDelayedRegisterRunPhase::EndOfEngineInit,[]{FFCShilnaMatchEndProbe::Register();});
#endif
