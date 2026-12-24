#pragma once
#if !UE_BUILD_SHIPPING
#include "Engine/PostProcessVolume.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif

namespace FCShilnaSingleSessionVisual
{
class FTrial
{
    static constexpr int32 Before=2048,After=1024,First=0,Num=6;
    static constexpr double Wait=2.6;
    TWeakObjectPtr<APostProcessVolume> Grade;
    IConsoleVariable* CSM=nullptr;
    const IConsoleVariable *Cache=nullptr,*VSM=nullptr,*Nanite=nullptr,*Dist=nullptr,*Scale=nullptr;
    float OldScale=0.,OldDistance=0.;
    EConsoleVariableFlags PrevFlags=ECVF_Default;
    int32 Previous=0,Stage=First,Counter=0;
    bool PrevEnabled=false,Started=false,Primed=false,Requested=false,HasConsoleOverride=false,Done=false;
    double StartTime=0.,Due=0.,ShotAt=0.,VillageZ=0.;
    struct FMode {const TCHAR* Name;bool Enable;int32 Resolution;};
    FMode Trial(int32 I) const
    {
        switch(I%3)
        {
        case 0:return {TEXT("Grade-2048"),true,Before};
        case 1:return {TEXT("Original-Highlights-2048"),false,Before};
        default:return {TEXT("Grade-1024"),true,After};
        }
    }
    bool ReturnOwnedInputs()
    {
        if(auto* V=Grade.Get())V->bEnabled=PrevEnabled;
        if(HasConsoleOverride&&CSM)CSM->Unset(ECVF_SetByConsole);
        HasConsoleOverride=false;
        return Grade.IsValid()&&Grade->bEnabled==PrevEnabled&&CSM&&CSM->GetInt()==Previous&&
               static_cast<EConsoleVariableFlags>(CSM->GetFlags()&ECVF_SetByMask)==PrevFlags;
    }
    bool Bind(AFCOverviewGameMode& GM)
    {
        if(!GM.GetWorld()||!FParse::Param(FCommandLine::Get(),TEXT("RenderOffScreen"))||
           !FParse::Param(FCommandLine::Get(),TEXT("unattended"))||!GM.UsesShilnaAuthoredObjectiveAreas())return false;
        int Found=0;
        for(TActorIterator<APostProcessVolume> I(GM.GetWorld());I;++I)
            if(I->GetOwner()==&GM&&I->GetFName()==FName(TEXT("ShilnaSoftHighlights"))&&I->HasAnyFlags(RF_Transient))
            {Grade=*I;++Found;}
        if(Found!=1||!Grade.IsValid()||!Grade->bUnbound||!Grade->bEnabled||
            !Grade->Settings.bOverride_ColorGainHighlights||!GM.SampleShilnaTerrain(-6024.230576,-3038.871574,VillageZ))return false;
        const auto* G=Grade.Get();
        if(!FMath::IsNearlyEqual(G->Settings.ColorGainHighlights.W,.83,1.e-4)||
           !FMath::IsNearlyEqual(G->Settings.ColorCorrectionHighlightsMin,.44f,1.e-4f)||
           !FMath::IsNearlyEqual(G->Settings.ColorCorrectionHighlightsMax,1.10f,1.e-4f))return false;
        auto& M=IConsoleManager::Get();
        CSM=M.FindConsoleVariable(TEXT("r.Shadow.MaxCSMResolution"));
        Cache=M.FindConsoleVariable(TEXT("r.Shadow.CSMCaching"));
        VSM=M.FindConsoleVariable(TEXT("r.Shadow.Virtual.Enable"));
        Nanite=M.FindConsoleVariable(TEXT("r.Nanite"));
        Dist=M.FindConsoleVariable(TEXT("r.Shadow.DistanceScale"));
        Scale=M.FindConsoleVariable(TEXT("r.ScreenPercentage"));
        if(!CSM||!Cache||!VSM||!Nanite||!Dist||!Scale||Cache->GetInt()!=0||VSM->GetInt()!=0||Nanite->GetInt()!=1)return false;
        PrevFlags=static_cast<EConsoleVariableFlags>(CSM->GetFlags()&ECVF_SetByMask);
        if(PrevFlags>=ECVF_SetByConsole)return false; // Never steal an existing console override.
        Previous=CSM->GetInt();if(Previous!=Before&&Previous!=After)return false;
        PrevEnabled=G->bEnabled;OldDistance=Dist->GetFloat();OldScale=Scale->GetFloat();
        return true;
    }
    bool Correct(const FMode& M,APlayerController& PC) const
    {
        int32 W=0,H=0;PC.GetViewportSize(W,H);
        return Grade.IsValid()&&Grade->bEnabled==M.Enable&&CSM->GetInt()==M.Resolution&&
               Cache->GetInt()==0&&VSM->GetInt()==0&&Nanite->GetInt()==1&&W==1920&&H==1080&&
               FMath::IsNearlyEqual(Dist->GetFloat(),OldDistance,.001f)&&FMath::IsNearlyEqual(Scale->GetFloat(),OldScale,.001f);
    }

public:
    enum class EResult {Working,Passed,Failed};
    template <typename Pose> EResult Step(APlayerController& PC,AFCOverviewGameMode& GM,const FString& Dir,double Now,Pose&& SetPose)
    {
        if(Done)return EResult::Passed;
        const auto Fail=[&](const TCHAR* Why)
        {
            const bool Restored=Started&&ReturnOwnedInputs();
            UE_LOG(LogTemp,Error,TEXT("FC_SHILNA_SINGLE_VISUAL_FAIL phase=%d restored=%d reason=%s"),Stage,Restored?1:0,Why);
            return EResult::Failed;
        };
        if(!Started)
        {
            if(!Bind(GM))return Fail(TEXT("expected_owned_highlight_volume_and_shadow_source"));
            Started=true;StartTime=Now;
            for(int32 I=0;I<Num;++I)
                if(IFileManager::Get().FileExists(*FPaths::Combine(Dir,FString::Printf(TEXT("Single-%s-%s.png"),I<3?TEXT("Forest"):TEXT("Village"),Trial(I).Name))))
                    return Fail(TEXT("will_not_replace_still"));
            UE_LOG(LogTemp,Display,TEXT("FC_SHILNA_SINGLE_VISUAL_BEGIN original_csm=%d original_grade=%d screen_percentage=%.4f real_px=1920x1080"),Previous,PrevEnabled?1:0,OldScale);
        }
        if(Now-StartTime>84.)return Fail(TEXT("comparison_timed_out"));
        if(auto* HUD=PC.GetHUD())HUD->bShowHUD=false;
        const bool Forest=Stage<3;
        const auto M=Trial(Stage);
        const FVector Aim=Forest?FVector(-8528.649139,-6823.084259,92.447215):FVector(-6024.230576,-3017.371574,VillageZ+7.);
        const double Yaw=Forest?-76.5:-90.,Pitch=Forest?47.5:32.,Distance=Forest?2050.:272.;
        SetPose(Aim,Yaw,Pitch,Distance);
        const FString File=FPaths::Combine(Dir,FString::Printf(TEXT("Single-%s-%s.png"),Forest?TEXT("Forest"):TEXT("Village"),M.Name));
        if(!Primed)
        {
            if(!Grade.IsValid())return Fail(TEXT("highlight_volume_lost"));
            Grade->bEnabled=M.Enable;
            if(CSM->GetInt()!=M.Resolution)
            {
                CSM->Set(M.Resolution,ECVF_SetByConsole);HasConsoleOverride=true;
            }
            Due=Now+Wait;Counter=0;Primed=true;
        }
        if(!Correct(M,PC))return Fail(TEXT("active_scene_or_cvar_drift"));
        if(Requested)
        {
            if(IFileManager::Get().FileSize(*File)>4096&&!FScreenshotRequest::IsScreenshotRequested())
            {
                Requested=false;Primed=false;
                if(++Stage==Num)
                {
                    if(!ReturnOwnedInputs())return Fail(TEXT("restore_readback_mismatch"));
                    Done=true;UE_LOG(LogTemp,Display,TEXT("FC_SHILNA_SINGLE_VISUAL_PASS stills=6 csm_restored=1 highlight_restored=1 stock_vsm_cache=0 nanite=1"));
                    return EResult::Passed;
                }
            }
            else if(Now-ShotAt>9.)return Fail(TEXT("still_write_timeout"));
            return EResult::Working;
        }
        if(++Counter<34||Now<Due)return EResult::Working;
#if WITH_EDITOR
        if((GShaderCompilingManager&&GShaderCompilingManager->GetNumRemainingJobs()>0)||FAssetCompilingManager::Get().GetNumRemainingAssets()>0)
            return EResult::Working;
#endif
        UE_LOG(LogTemp,Display,TEXT("FC_SHILNA_SINGLE_VISUAL_FRAME scene=%s alternative=%s csm=%d grade=%d exact_target=%s yaw=%.1f pitch=%.1f distance=%.1f"),
            Forest?TEXT("Forest"):TEXT("Village"),M.Name,CSM->GetInt(),Grade->bEnabled?1:0,*Aim.ToString(),Yaw,Pitch,Distance);
        FScreenshotRequest::RequestScreenshot(File,false,false);
        ShotAt=Now;Requested=true;
        return EResult::Working;
    }
};
}
#endif
