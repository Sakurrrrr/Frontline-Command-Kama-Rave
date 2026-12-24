#pragma once
#if !UE_BUILD_SHIPPING
#include "FCOverview.h"
#include "FCFullPortUnits.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "FCRevisionLowHerb.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

CSV_DEFINE_CATEGORY(ShilnaPerfABBA,true);

// A single QA-only launch. Real game/world and actors; no content or save writes.
namespace FCShilnaPerfTour
{
    namespace
    {
        constexpr int Warm=144, Measure=192, Leg=Warm+Measure, PassLength=2*Leg, Count=4*PassLength;
        static_assert(Count==2688);
        constexpr int Modes[]={0,1,1,0};
        TWeakObjectPtr<UWorld> Owner;
        TWeakObjectPtr<ACameraActor> Camera;
        TWeakObjectPtr<AFCFullPortUnit> Infantry,Vehicle;
        FDelegateHandle TickHandle;
        int Frame=0, VisualPhase=0, VisualFrame=0;
        bool bHerbExperiment=false, bGpuExperiment=false, ChangedQuality=false;
        FString GpuProfile;
        IConsoleVariable* QualityPin=nullptr;
        double QualityBaseline=0.,QualityCandidate=0.;
        FString ProofDir;
        FCRevisionLowHerb::FScopedTest Herbs;
        bool Armed=false,Finished=false,ChangedCache=false;
        double VillageZ=0.;
        constexpr double VX=-6024.230576,VY=-3038.871574;
        int ViewW=0,ViewH=0,ShadowRes=0;
        float ShadowDistance=0.f;
        IConsoleVariable* Cache=nullptr;
        const IConsoleVariable *VSM=nullptr,*Nanite=nullptr,*Res=nullptr,*Distance=nullptr;
        void Fail(const TCHAR* Why)
        {
            UE_LOG(LogTemp,Error,TEXT("FC_SHILNA_PERF_ABBA_FAIL reason=%s frame=%d"),Why,Frame);
            Finished=true; FPlatformMisc::RequestExitWithStatus(false,73);
        }
        void Stage(AFCFullPortUnit* U,double X,double Y,double Yaw)
        {
            U->Halt(); U->SetSimulationPaused(true); U->SetHidden(false);
            U->SetActorLocation(FVector(X,Y,U->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);
            if(auto* Pivot=Cast<USceneComponent>(U->GetDefaultSubobjectByName(TEXT("ArtPivot"))))
                Pivot->SetWorldRotation(FRotator(0,Yaw,0));
            U->RefreshShilnaPresentation();
        }
        bool InViewport(APlayerController* PC,const AFCFullPortUnit* Unit)
        {
            if(!IsValid(Unit)||Unit->IsHidden())return false;
            FVector2D P;
            return PC->ProjectWorldLocationToScreen(Unit->GetSelectionAnchor(),P,false)
                &&P.X>.02*ViewW&&P.X<.98*ViewW&&P.Y>.02*ViewH&&P.Y<.98*ViewH;
        }
        void Tick(UWorld* W,ELevelTick,float)
        {
            if(Finished||!W||W!=Owner.Get())return;
            auto* PC=W->GetFirstPlayerController();
            auto* GM=W->GetAuthGameMode<AFCOverviewGameMode>();
            auto* R=GM?GM->GetFullPortRoster():nullptr;
            if(!PC||!PC->IsLocalController()||!PC->GetPawn()||!PC->PlayerCameraManager||!R||!R->IsScenarioActive())return;
            ACameraActor* C=Camera.Get();
            if(!Armed)
            {
                const auto Team=R->GetSideUnits(EFCFullPortSide::Player);
                if(Team.Num()!=7)return;
                for(auto* U:Team)if(IsValid(U))
                {
                    const FString P=U->GetRustVisualPath();
                    if(P.EndsWith(TEXT("SM_SR_V004.SM_SR_V004"))&&U->HasNativeFootParts())Infantry=U;
                    else if(P.EndsWith(TEXT("SM_SR_V007.SM_SR_V007")))Vehicle=U;
                }
                if(!Infantry.IsValid()||!Vehicle.IsValid()||!GM->SampleShilnaTerrain(VX,VY,VillageZ)){Fail(TEXT("authored_village_units_missing"));return;}
                PC->GetViewportSize(ViewW,ViewH);
                if(ViewW<=0||ViewH<=0)return;
                if(bGpuExperiment ? (ViewW!=1920||ViewH!=1080) : (ViewW!=1280||ViewH!=800))
                {Fail(TEXT("viewport_not_exact_for_requested_profile"));return;}
                IConsoleManager& M=IConsoleManager::Get();
                Cache=M.FindConsoleVariable(TEXT("r.Shadow.CSMCaching"));
                VSM=M.FindConsoleVariable(TEXT("r.Shadow.Virtual.Enable"));
                Nanite=M.FindConsoleVariable(TEXT("r.Nanite"));
                Res=M.FindConsoleVariable(TEXT("r.Shadow.MaxCSMResolution"));
                Distance=M.FindConsoleVariable(TEXT("r.Shadow.DistanceScale"));
                if(!Cache||!VSM||!Nanite||!Res||!Distance||VSM->GetInt()!=0||Nanite->GetInt()!=1){Fail(TEXT("requires_CSM_nonVSM_plus_Nanite"));return;}
                if((Cache->GetFlags()&ECVF_SetByMask)>ECVF_SetByPluginLowPriority){Fail(TEXT("explicit_CSM_setting_present"));return;}
                ShadowRes=Res->GetInt(); ShadowDistance=Distance->GetFloat();
                if(bGpuExperiment)
                {
                    if(Cache->GetInt()!=0){Fail(TEXT("GPU_experiment_requires_stock_CSM_cache_off"));return;}
                    const bool bShadow=GpuProfile==TEXT("ShadowMap"),bScale=GpuProfile==TEXT("Resolution");
                    QualityPin=M.FindConsoleVariable(bShadow?TEXT("r.Shadow.MaxCSMResolution"):
                        bScale?TEXT("r.ScreenPercentage"):TEXT("r.Nanite.MaxPixelsPerEdge"));
                    if(!QualityPin){Fail(TEXT("missing_quality_CVar"));return;}
                    if((QualityPin->GetFlags()&ECVF_SetByMask)>ECVF_SetByPluginLowPriority)
                    {Fail(TEXT("explicit_quality_override_present"));return;}
                    QualityBaseline=bShadow?2048.:bScale?100.:1.;
                    QualityCandidate=bShadow?1024.:bScale?85.:1.25;
                    if(bShadow&&ShadowRes!=2048){Fail(TEXT("not_stock_2048_shadow_atlas"));return;}
                    UE_LOG(LogTemp,Display,TEXT("FC_SHILNA_GRAPHICS_ABBA_BEGIN profile=%s width=%d height=%d A=%.4f B=%.4f CSMCache=0 Nanite=1 VSM=0"),
                        *GpuProfile,ViewW,ViewH,QualityBaseline,QualityCandidate);
                }
                Stage(Infantry.Get(),VX+24.,VY+18.,137.);
                Stage(Vehicle.Get(),VX-31.,VY+33.,29.);
                FActorSpawnParameters S; S.ObjectFlags|=RF_Transient;
                S.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                C=W->SpawnActor<ACameraActor>(ACameraActor::StaticClass(),FVector::ZeroVector,FRotator::ZeroRotator,S);
                if(!C){Fail(TEXT("camera_spawn"));return;}
                UCameraComponent* Lens=C->GetCameraComponent();
                Lens->FieldOfView=55.f; Lens->SetConstraintAspectRatio(false);
                Lens->PostProcessSettings.bOverride_MotionBlurAmount=true;
                Lens->PostProcessSettings.MotionBlurAmount=0.f;
                Lens->PostProcessBlendWeight=1.f;
                Camera=C; Armed=true;
                UE_LOG(LogTemp,Display,TEXT("FC_SHILNA_PERF_ABBA_START map=%s px=%dx%d VSM=0 Nanite=1 CSMres=%d distance=%.6f fov=55 foot=%d vehicle=%d frames=%d"),
                    *W->GetPackage()->GetName(),ViewW,ViewH,ShadowRes,ShadowDistance,Infantry->GetUnitId(),Vehicle->GetUnitId(),Count);
            }
            if(!IsValid(C)){Fail(TEXT("camera_lost"));return;}
            if(bHerbExperiment&&Frame>=Count)
            {
                // Out-of-band stills after all measured frames. The camera pose and waiting period match.
                const bool bVillage=VisualPhase>=2;
                const bool bOff=(VisualPhase%2)!=0;
                if(VisualFrame==0)
                {
                    if(!Herbs.SetOff(bOff)){Fail(TEXT("herb_visual_cohort_changed"));return;}
                    if(bVillage)
                    {
                        const FRotator StillRotation(-32.,-90.,0.);
                        C->SetActorLocationAndRotation(FVector(VX,VY+21.5,VillageZ+7.)-StillRotation.Vector()*272.,StillRotation);
                    }
                    else
                    {
                        const FRotator StillRotation(-47.5,-76.5,0.);
                        C->SetActorLocationAndRotation(FVector(-8528.649139,-6823.084259,92.447215)-StillRotation.Vector()*2050.,StillRotation);
                    }
                }
                const TCHAR* Label=bVillage?(bOff?TEXT("Village-LowHerbNoShadow.png"):TEXT("Village-Baseline.png")):
                    (bOff?TEXT("Forest-LowHerbNoShadow.png"):TEXT("Forest-Baseline.png"));
                const FString File=FPaths::Combine(ProofDir,Label);
                if(VisualFrame==24)FScreenshotRequest::RequestScreenshot(File,false,false);
                ++VisualFrame;
                if(VisualFrame>30&&IFileManager::Get().FileSize(*File)>4096)
                {
                    if(++VisualPhase==4)
                    {
                        Herbs.Restore(); Finished=true;
                        UE_LOG(LogTemp,Display,TEXT("FC_SHILNA_LOW_HERB_VISUAL_COMPLETE stills=4 baseline_restored=1"));
                    }
                    VisualFrame=0;
                }
                return;
            }
            const int Pass=Frame/PassLength,Local=Frame%PassLength,Scene=Local/Leg,L=Local%Leg;
            const bool Measuring=L>=Warm;
            const int Seq=Measuring?L-Warm:L;
            const double T=double(Seq)/(Measuring?Measure-1:Warm-1);
            const double Blend=T*T*(3.-2.*T);
            if(Local==0)
            {
                if(bHerbExperiment)
                {
                    if((Pass==0&&!Herbs.Gather(*W))||!Herbs.SetOff(Modes[Pass]!=0)){Fail(TEXT("exact_source_herb_cohort_not_found"));return;}
                    UE_LOG(LogTemp,Display,TEXT("FC_SHILNA_LOW_HERB_PASS pass=%d no_shadow=%d CSM=%d"),Pass,Modes[Pass],Cache->GetInt());
                }
                else if(bGpuExperiment)
                {
                    const double Value=Modes[Pass]?QualityCandidate:QualityBaseline;
                    if(GpuProfile==TEXT("ShadowMap"))QualityPin->Set(int(Value),ECVF_SetByConsole);
                    else QualityPin->Set(float(Value),ECVF_SetByConsole);
                    ChangedQuality=true;
                    UE_LOG(LogTemp,Display,TEXT("FC_SHILNA_GRAPHICS_ABBA_PASS pass=%d mode=%d applied=%.4f"),
                         Pass,Modes[Pass],QualityPin->GetFloat());
                }
                else
                {
                    Cache->Set(Modes[Pass],ECVF_SetByConsole); ChangedCache=true;
                    UE_LOG(LogTemp,Display,TEXT("FC_SHILNA_PERF_ABBA_PASS pass=%d CSM=%d"),Pass,Cache->GetInt());
                }
            }
            int Wd=0,Ht=0;PC->GetViewportSize(Wd,Ht);
            const double TargetQuality=bGpuExperiment?(Modes[Pass]?QualityCandidate:QualityBaseline):0.;
            const int ExpectedShadow=(bGpuExperiment&&GpuProfile==TEXT("ShadowMap"))?int(TargetQuality):ShadowRes;
            if(Cache->GetInt()!=((bHerbExperiment||bGpuExperiment)?0:Modes[Pass])||VSM->GetInt()!=0||Nanite->GetInt()!=1||Res->GetInt()!=ExpectedShadow||
               Distance->GetFloat()!=ShadowDistance||Wd!=ViewW||Ht!=ViewH||
               (bGpuExperiment&&!FMath::IsNearlyEqual(double(QualityPin->GetFloat()),TargetQuality,0.001)))
               {Fail(TEXT("render_setting_drift"));return;}
            FVector Aim;
            FRotator Rotation;
            double D;
            if(Scene==0)
            {
                // Source-proven dense forest witness, 12m lateral and 7m depth pan.
                Aim=FVector(-9128.649139+1200.*Blend,-7173.084259+700.*Blend,92.447215);
                Rotation=FRotator(-56.+17.*Blend,-96.+39.*Blend,0.);
                D=1750.+600.*Blend;
            }
            else
            {
                // Same authentic house/infantry/vehicle arrangement as the art QA witness.
                Aim=FVector(VX-38.+76.*Blend,VY+14.+15.*Blend,VillageZ+7.);
                Rotation=FRotator(-24.-18.*Blend,-110.+40.*Blend,0.);
                D=222.+100.*Blend;
            }
            if(Scene==1&&Measuring&&(Seq==32||Seq==96||Seq==160))
            {
                if(!InViewport(PC,Infantry.Get())||!InViewport(PC,Vehicle.Get())){Fail(TEXT("village_units_not_in_frame"));return;}
                UE_LOG(LogTemp,Display,TEXT("FC_SHILNA_PERF_ABBA_VILLAGE pass=%d seq=%d frame_valid=1 infantry=%d vehicle=%d"),
                    Pass,Seq,Infantry->GetUnitId(),Vehicle->GetUnitId());
            }
            const FVector P=Aim-Rotation.Vector()*D;
            C->SetActorLocationAndRotation(P,Rotation);
            if(PC->GetViewTarget()!=C) PC->SetViewTarget(C);
            CSV_CUSTOM_STAT(ShilnaPerfABBA,Frame,Frame+1,ECsvCustomStatOp::Set);
            CSV_CUSTOM_STAT(ShilnaPerfABBA,Pass,Pass,ECsvCustomStatOp::Set);
            CSV_CUSTOM_STAT(ShilnaPerfABBA,Scene,Scene,ECsvCustomStatOp::Set);
            CSV_CUSTOM_STAT(ShilnaPerfABBA,CSM,Cache->GetInt(),ECsvCustomStatOp::Set);
            if(bGpuExperiment)
            {
                CSV_CUSTOM_STAT(ShilnaPerfABBA,QualityMode,Modes[Pass],ECsvCustomStatOp::Set);
                CSV_CUSTOM_STAT(ShilnaPerfABBA,QualityTimes1000,FMath::RoundToInt(QualityPin->GetFloat()*1000.f),ECsvCustomStatOp::Set);
            }
            CSV_CUSTOM_STAT(ShilnaPerfABBA,LowHerbNoShadow,bHerbExperiment?Modes[Pass]:0,ECsvCustomStatOp::Set);
            CSV_CUSTOM_STAT(ShilnaPerfABBA,VSM,VSM->GetInt(),ECsvCustomStatOp::Set);
            CSV_CUSTOM_STAT(ShilnaPerfABBA,Measuring,Measuring?1:0,ECsvCustomStatOp::Set);
            CSV_CUSTOM_STAT(ShilnaPerfABBA,Seq,Seq,ECsvCustomStatOp::Set);
            CSV_CUSTOM_STAT(ShilnaPerfABBA,CameraXmm,int(P.X*10.),ECsvCustomStatOp::Set);
            CSV_CUSTOM_STAT(ShilnaPerfABBA,CameraYmm,int(P.Y*10.),ECsvCustomStatOp::Set);
            CSV_CUSTOM_STAT(ShilnaPerfABBA,CameraZmm,int(P.Z*10.),ECsvCustomStatOp::Set);
            CSV_CUSTOM_STAT(ShilnaPerfABBA,YawCdeg,int(Rotation.Yaw*100.),ECsvCustomStatOp::Set);
            CSV_CUSTOM_STAT(ShilnaPerfABBA,PitchCdeg,int(Rotation.Pitch*100.),ECsvCustomStatOp::Set);
            ++Frame;
            if(Frame==Count)
            {
                if(bHerbExperiment)
                {
                    UE_LOG(LogTemp,Display,TEXT("FC_SHILNA_LOW_HERB_MEASURE_COMPLETE frames=%d grass=0110 CSM=0 VSM=0 camera=%d"),Count,PC->GetViewTarget()==C?1:0);
                }
                else if(bGpuExperiment)
                {
                    UE_LOG(LogTemp,Display,TEXT("FC_SHILNA_GRAPHICS_ABBA_COMPLETE profile=%s frames=%d ABBA=0110 CSMCache=0 VSM=0 camera=%d"),
                           *GpuProfile,Count,PC->GetViewTarget()==C?1:0);
                    Finished=true;
                }
                else
                {
                    UE_LOG(LogTemp,Display,TEXT("FC_SHILNA_PERF_ABBA_COMPLETE frames=%d CSM=0110 VSM=0 camera=%d"),Count,PC->GetViewTarget()==C?1:0);
                    Finished=true;
                }
            }
        }
    }
    void Start(UWorld& W)
    {
        bHerbExperiment=FParse::Param(FCommandLine::Get(),TEXT("FCRevisionLowHerbABBA"));
        GpuProfile.Reset();
        bGpuExperiment=FParse::Value(FCommandLine::Get(),TEXT("FCShilnaGraphicsABBA="),GpuProfile);
        if(bGpuExperiment&&(bHerbExperiment||FParse::Param(FCommandLine::Get(),TEXT("FCRevisionPerfABBA"))||
           (GpuProfile!=TEXT("ShadowMap")&&GpuProfile!=TEXT("Resolution")&&GpuProfile!=TEXT("NaniteDetail"))))return;
        if((!bGpuExperiment&&!bHerbExperiment&&!FParse::Param(FCommandLine::Get(),TEXT("FCRevisionPerfABBA")))||
           !FParse::Param(FCommandLine::Get(),TEXT("RenderOffScreen"))||
           !FParse::Param(FCommandLine::Get(),TEXT("ExitAfterCsvProfiling"))||
           W.WorldType!=EWorldType::Game||W.GetNetMode()!=NM_Standalone||
           W.GetPackage()->GetName()!=TEXT("/Game/Frontline/Maps/FullPort/ShilnaMatchPlus")||TickHandle.IsValid())return;
        if(bHerbExperiment)
        {
            ProofDir.Reset();
            if(!FParse::Value(FCommandLine::Get(),TEXT("FCRevisionLowHerbProofDir="),ProofDir)||ProofDir.IsEmpty()||
                FPaths::IsRelative(ProofDir)||!IFileManager::Get().DirectoryExists(*ProofDir))return;
            for(const TCHAR* Leaf:{TEXT("Village-LowHerbNoShadow.png"),TEXT("Village-Baseline.png"),TEXT("Forest-LowHerbNoShadow.png"),TEXT("Forest-Baseline.png")})
                if(IFileManager::Get().FileExists(*FPaths::Combine(ProofDir,Leaf)))return;
        }
        Owner=&W; Frame=VisualPhase=VisualFrame=0;
        Armed=Finished=ChangedCache=ChangedQuality=false;
        QualityPin=nullptr;
        TickHandle=FWorldDelegates::OnWorldPostActorTick.AddStatic(&Tick);
    }
    void End(UWorld* W)
    {
        if(!TickHandle.IsValid()||(Owner.IsValid()&&Owner.Get()!=W))return;
        FWorldDelegates::OnWorldPostActorTick.Remove(TickHandle);TickHandle.Reset();
        if(ChangedCache&&Cache)Cache->Unset(ECVF_SetByConsole);
        if(ChangedQuality&&QualityPin)QualityPin->Unset(ECVF_SetByConsole);
        if(bHerbExperiment)Herbs.Restore();
        Camera.Reset();Infantry.Reset();Vehicle.Reset();Owner.Reset();
    }
}
#endif

