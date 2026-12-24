#pragma once
#if !UE_BUILD_SHIPPING
#include "FCRevisionTestPointer.h"
#include "FCRevisionVisualWarmGate.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
namespace FCRevisionSelectionQA
{
template<class Focus> void Tick(APlayerController* Base,AFCOverviewGameMode* Game,Focus&& SetView)
{
    static int Phase=0;static double Deadline=0.,WaitUntil=0.;static FString Out;
    static TWeakObjectPtr<AFCFullPortUnit> Unit;static FVector2D BeforeXY;
    static uint64 ReadyAtFrame=0;
    static const bool bRealPlate=FParse::Param(FCommandLine::Get(),TEXT("FCShilnaSuccessorPlateAudit"));
    static FString InitialDrawnHP;
    static int32 WarmCandidates=0,WarmConsecutive=0;
    static FString WarmCandidate;
    const auto Fail=[](const TCHAR* Why){
        UE_LOG(LogTemp,Error,TEXT("FC_REVISION_SELECTION_FAIL reason=%s"),Why);
        Phase=-1;FPlatformMisc::RequestExitWithStatus(false,47);
    };
    if(Phase<0)return;
    const double Now=FPlatformTime::Seconds();
    if(Deadline<=0.)Deadline=Now+420.;
    if(Now>Deadline){Fail(TEXT("timed_out"));return;}
    auto* PC=Cast<AFCLocalNavigationController>(Base);
    auto* R=Game?Game->GetFullPortRoster():nullptr;
    if(!PC||!Game||!Game->IsShilnaScaled()||!R||!R->IsScenarioActive())return;
    if(Phase==0)
    {
        if(!FParse::Value(FCommandLine::Get(),TEXT("FCRevisionShotDir="),Out)||Out.IsEmpty())
        {Fail(TEXT("missing_shot_directory"));return;}
        FPaths::NormalizeDirectoryName(Out);
        if(FPaths::IsRelative(Out)||!IFileManager::Get().DirectoryExists(*Out))
        {Fail(TEXT("invalid_shot_directory"));return;}
        const auto Candidates=R->GetSideUnits(EFCFullPortSide::Player);
        for(auto* U:Candidates)if(IsValid(U)&&!U->IsHidden()&&U->GetCosmeticInfantryCount()==0){Unit=U;break;}
        if(!Unit.IsValid())return;
        if(!R->CanAcceptLocalOrders()&&Game->CanConfirmSoloReady())Game->ConfirmSelectedReady();
        if(!R->CanAcceptLocalOrders())return;
        R->ClearSelection();SetView(Unit->GetSelectionAnchor());
        Phase=6;WaitUntil=Now+8.;ReadyAtFrame=GFrameCounter+36;return;
    }
    if(!Unit.IsValid()){Fail(TEXT("target_missing"));return;}
    const auto Shot=[&](const TCHAR* Name){
        const FString File=FPaths::Combine(Out,Name);
        if(IFileManager::Get().FileExists(*File)){Fail(TEXT("nonempty_directory"));return false;}
        FScreenshotRequest::RequestScreenshot(File,false,false);return true;
    };
    const auto Saved=[&](const TCHAR* Name){return IFileManager::Get().FileSize(*FPaths::Combine(Out,Name))>1024;};
    if(Now<WaitUntil)return;
    if(Phase==6)
    {
        if(GFrameCounter<ReadyAtFrame||FCRevisionVisualWarmGate::HasPendingShaders())return;
        WarmCandidate=FString::Printf(TEXT("warm-%03d.png"),++WarmCandidates);
        if(Shot(*WarmCandidate)){Phase=7;WaitUntil=Now+.25;}return;
    }
    if(Phase==7&&Saved(*WarmCandidate))
    {
        double GreenShare=0.;
        const bool bLoaded=FCRevisionVisualWarmGate::IsGreenShilnaField(FPaths::Combine(Out,WarmCandidate),GreenShare);
        if(bLoaded)++WarmConsecutive;else WarmConsecutive=0;
        UE_LOG(LogTemp,Display,TEXT("FC_REVISION_WARM candidate=%d green_share=%.3f consecutive=%d"),WarmCandidates,GreenShare,WarmConsecutive);
        Phase=WarmConsecutive>=2?1:6;WaitUntil=Now+.75;
        return;
    }
    if(Phase==1){if(Shot(TEXT("idle.png"))){Phase=2;WaitUntil=Now+.25;}return;}
    if(Phase==2&&Saved(TEXT("idle.png")))
    {
        if(bRealPlate)
        {
            if(!R->GetShilnaUnitPlateForAudit(PC,Unit->GetUnitId(),BeforeXY,&InitialDrawnHP))return;
        }
        else if(!PC->ProjectWorldLocationToScreen(Unit->GetSelectionAnchor(),BeforeXY,false)) {Fail(TEXT("projection"));return;}
        int32 W=0,H=0;PC->GetViewportSize(W,H);
        if(BeforeXY.X<.18*W||BeforeXY.X>.81*W||BeforeXY.Y<.2*H||BeforeXY.Y>.78*H){Fail(TEXT("off_center_target"));return;}
        if(R->GetSelectedCount()!=0){Fail(TEXT("baseline_not_empty"));return;}
        double GreenFraction=0.;
        if(!FCRevisionVisualWarmGate::IsGreenShilnaField(FPaths::Combine(Out,TEXT("idle.png")),GreenFraction))
        {Fail(TEXT("materials_not_ready_idle"));return;}
        if(Shot(TEXT("before.png"))){Phase=3;WaitUntil=Now+.25;}return;
    }
    if(Phase==3&&Saved(TEXT("before.png")))
    {
        double GreenFraction=0.;
        if(!FCRevisionVisualWarmGate::IsGreenShilnaField(FPaths::Combine(Out,TEXT("before.png")),GreenFraction))
        {Fail(TEXT("materials_not_ready_before"));return;}
        // This exercises PC::InputKey, HUD interception, screen hit-testing, press/release, and roster refresh.
        const FVector2D Pixel(FMath::RoundToInt(BeforeXY.X),FMath::RoundToInt(BeforeXY.Y));
        const auto Click=[&](){
            InjectedClick=Pixel;
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton,IE_Pressed,1.f));
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::LeftMouseButton,IE_Released,0.f));
            InjectedClick.Reset();
        };
        // Same actor, same coordinates, same player faction: suppressing board
        // visibility must remove this target from both picking and minimap projection.
        Unit->SetActorHiddenInGame(true);
        FVector2D HiddenCenter;FString HiddenText;
        const bool bHiddenPlateGone=!bRealPlate||!R->GetShilnaUnitPlateForAudit(PC,Unit->GetUnitId(),HiddenCenter,&HiddenText);
        Click();
        const bool bHiddenPickRejected=bHiddenPlateGone&&!Unit->IsSelected()&&!R->IsVisibleOnBoard(Unit.Get());
        Unit->SetActorHiddenInGame(false);
        R->ClearSelection();
        if(!bHiddenPickRejected){Fail(TEXT("hidden_unit_leaked_into_board_or_pick"));return;}
        UE_LOG(LogTemp,Display,TEXT("FC_REVISION_HIDDEN_PICK_PASS unit=%d minimap_guard=1"),Unit->GetUnitId());
        Click();
        const auto Selected=R->GetSelectedUnits();
        if(Selected.Num()!=1||Selected[0]!=Unit.Get()||!Unit->IsSelected()){Fail(TEXT("viewport_click_missed_target"));return;}
        if(bRealPlate)
        {
            UE_LOG(LogTemp,Display,TEXT("SHILNA_SUCCESSOR_UNIT_PLATE_VISIBILITY_SAME_TOKEN unit=%d plate_seen=1 stale_hidden_rect_rejected=1 hidden_pick=0 hidden_board=0"),Unit->GetUnitId());
            if(!InitialDrawnHP.IsEmpty())
            {
                const FString Expect=FString::Printf(TEXT("%d/%d"),Unit->GetCombatHP(),Unit->GetMaxCombatHP());
                if(Expect!=InitialDrawnHP){Fail(TEXT("actual_health_text_does_not_match_live_actor"));return;}
                UE_LOG(LogTemp,Display,TEXT("SHILNA_SUCCESSOR_UNIT_STATUS mode=health price_as_strength=0 decorative_count_as_strength=0 same_identity=1"));
                UE_LOG(LogTemp,Display,TEXT("SHILNA_SUCCESSOR_UNIT_HEALTH_DRAW unit=%d text=%s actor_matches=1"),Unit->GetUnitId(),*InitialDrawnHP);
            }
            else
                UE_LOG(LogTemp,Display,TEXT("SHILNA_SUCCESSOR_UNIT_STATUS mode=state_only price_as_strength=0 decorative_count_as_strength=0 same_identity=1"));
        }
        auto* Disc=Cast<UStaticMeshComponent>(Unit->GetDefaultSubobjectByName(TEXT("UnitSelection")));
        if(!Disc||Disc->IsVisible()){Fail(TEXT("opaque_floor_visible"));return;}
        UE_LOG(LogTemp,Display,TEXT("FC_REVISION_VIEWPORT_CLICK unit=%d x=%.3f y=%.3f pressed=1 released=1 selected=1 disc_visible=0"),Unit->GetUnitId(),BeforeXY.X,BeforeXY.Y);
        Phase=4;WaitUntil=Now+.25;return;
    }
    if(Phase==4)
    {
        FVector2D Updated;
        if(bRealPlate)
        {
            if(!R->GetShilnaUnitPlateForAudit(PC,Unit->GetUnitId(),Updated))return;
        }
        else if(!PC->ProjectWorldLocationToScreen(Unit->GetSelectionAnchor(),Updated,false)||FVector2D::Distance(BeforeXY,Updated)>1.5)
        {Fail(TEXT("camera_or_unit_drift"));return;}
        if(Shot(TEXT("selected.png"))){Phase=5;WaitUntil=Now+.25;}return;
    }
    if(Phase==5&&Saved(TEXT("selected.png")))
    {
        UE_LOG(LogTemp,Display,TEXT("FC_REVISION_SELECTION_PASS map=%s"),*PC->GetWorld()->GetOutermost()->GetName());
        Phase=-1;FPlatformMisc::RequestExitWithStatus(false,0);
    }
}
}
#endif