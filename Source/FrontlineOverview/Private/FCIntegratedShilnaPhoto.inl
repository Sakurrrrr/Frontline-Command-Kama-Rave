#pragma once
#if !UE_BUILD_SHIPPING
#include "FCShilnaObjectiveAreas.h"
#include "FCShilnaSingleSessionVisual.inl"
#include "Engine/StaticMeshActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
#include "SceneInterface.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/FileManager.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif

namespace FCIntegratedShilnaPhoto
{
struct FWitness
{
    const TCHAR* File;
    FVector Target;
    double Yaw,Pitch,Distance;
    bool HUD;
};
// Existing camera pawn uses perspective horizontal FOV=55 degrees.
static const FWitness Shots[]={
    {TEXT("01-Unfinished-East-Two.png"),{7930.,5900.,36.},-90.,65.,460.,false},
    {TEXT("02-Unfinished-Lower-Centre.png"),{1530.,5470.,31.},-100.,40.,162.,false},
    {TEXT("03-Rear-Garage-Current.png"),{1490.,-712.,7.},34.,57.,295.,false},
    {TEXT("04-Rear-Original-Reconstruction.png"),{1490.,-712.,7.},34.,57.,295.,false},
    {TEXT("05-East-Cut-Water-And-Soil.png"),{11800.,2795.,-155.},180.,24.,1240.,false},
    {TEXT("06-Landmarks-Wide.png"),{0.,-250.,30.},-90.,79.,25500.,true},
    {TEXT("07-Landmarks-Near-Hidden.png"),{-2449.55349,541.418648,10.},-90.,61.,2700.,true},
};

struct FRear
{
    TWeakObjectPtr<UInstancedStaticMeshComponent> Component;
    int32 Index=INDEX_NONE;
    FTransform Saved;
    TWeakObjectPtr<AStaticMeshActor> Original;
};
FORCEINLINE bool Restore(FRear& R)
{
    if(R.Original.IsValid())R.Original->Destroy();
    R.Original.Reset();
    if(R.Component.IsValid()&&R.Index!=INDEX_NONE)
    {
        FTransform Verified;
        const bool Ok=R.Component->UpdateInstanceTransform(R.Index,R.Saved,true,true,true)&&
            R.Component->GetInstanceTransform(R.Index,Verified,true)&&Verified.Equals(R.Saved,.001);
        R.Index=INDEX_NONE;return Ok;
    }
    return true;
}

inline bool FindWitnesses(UWorld& W,FRear& Rear)
{
    const FVector Lots[]={{7970.,5800.,39.5199},{7890.,6000.,40.9344},{1530.,5470.,30.2566}};
    const FName MeshIds[]={TEXT("SM_SH_Site01_SteppedFoundation"),TEXT("SM_SH_Site02_OpenMasonry"),TEXT("SM_SH_Site03_ExposedRafters")};
    const FVector RearXY(1523.76,-700.74,-1.62);
    bool Ready[3]={};bool Edge=false;
    for(TActorIterator<AActor> I(&W);I;++I)
    {
        TInlineComponentArray<UStaticMeshComponent*> Pieces(*I);
        for(auto* C:Pieces)
        {
            if(!C||!C->GetStaticMesh())continue;
            const auto Name=C->GetStaticMesh()->GetFName();
            if(Name==FName(TEXT("SM_SH_EarthCut")))
            {
                const FBox B=C->GetStaticMesh()->GetBoundingBox().TransformBy(C->GetComponentTransform());
                Edge|=B.Min.Z < -445.&&FMath::Abs(B.Max.X-11800.)<2.;
            }
            if(Name==FName(TEXT("SM_SP_0226"))&&I->ActorHasTag(FName(TEXT("Frontline.Shilna.Revision.RearAnnex.garage"))))
                if(auto* ISM=Cast<UInstancedStaticMeshComponent>(C);ISM)
                    for(const auto Id:ISM->GetInstancesOverlappingSphere(RearXY,30.,true))
                    {
                        FTransform T;
                        if(ISM->GetInstanceTransform(Id,T,true)&&FVector::DistSquared2D(T.GetLocation(),RearXY)<9.)
                        {
                            if(Rear.Component.IsValid())return false;
                            Rear={ISM,Id,T,nullptr};
                        }
                    }
            for(int32 J=0;J<3;++J)
                if(Name==MeshIds[J])
                {
                    if(FVector::DistSquared(C->GetComponentLocation(),Lots[J])<9.)Ready[J]=true;
                    if(auto* ISM=Cast<UInstancedStaticMeshComponent>(C);ISM)
                        for(const auto Id:ISM->GetInstancesOverlappingSphere(Lots[J],30.,true))
                        {FTransform T;if(ISM->GetInstanceTransform(Id,T,true)&&FVector::DistSquared(T.GetLocation(),Lots[J])<9.)Ready[J]=true;}
                }
        }
    }
    return Ready[0]&&Ready[1]&&Ready[2]&&Edge&&Rear.Component.IsValid();
}

inline bool ReconstructRear(UWorld& W,FRear& Rear)
{
    if(!Rear.Component.IsValid()||Rear.Index==INDEX_NONE)return false;
    auto* Old=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/Frontline/ShilnaPlusArt/SM_SP_0373.SM_SP_0373"));
    if(!Old)return false;
    const FTransform Original(FQuat(0.,0.,-.714813281,-.69931536),FVector(1523.756886,-700.736237,-1.257696));
    FActorSpawnParameters Params;Params.ObjectFlags|=RF_Transient;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* A=W.SpawnActor<AStaticMeshActor>(Original.GetLocation(),Original.Rotator(),Params);
    if(!A)return false;
    Rear.Original=A;
    auto* Mesh=A->GetStaticMeshComponent();Mesh->SetMobility(EComponentMobility::Movable);Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetStaticMesh(Old);A->SetActorTransform(Original);
    FTransform Hidden=Rear.Saved;Hidden.SetLocation(FVector(0,0,-30000.));
    return Rear.Component->UpdateInstanceTransform(Rear.Index,Hidden,true,true,true);
}

template <typename Camera> void Tick(APlayerController* PC,AFCOverviewGameMode* Game,Camera&& Pose)
{
    static int32 Phase=INDEX_NONE;static bool Once=false,bRequested=false;
    static double Deadline=0.,Due=0.,RequestedAt=0.;static FRear Rear; static FString Directory;
    constexpr int32 N=FCShilnaObjectiveAreas::Count;
    static FVector Targets[N];static float Radii[N]={};static int32 OutlineCounts[N]={};static int32 Frames=0;
    const auto Fail=[&](const TCHAR* Why)
    {
        if(Rear.Original.IsValid())Restore(Rear);
        UE_LOG(LogTemp,Error,TEXT("FC_INTEGRATED_SHILNA_PHOTO_FAIL phase=%d reason=%s"),Phase,Why);
        Phase=-2;FPlatformMisc::RequestExitWithStatus(false,77);
    };
    if(Phase==-2)return;
    const double Now=FPlatformTime::Seconds();
    static const bool bSingleVisual=FParse::Param(FCommandLine::Get(),TEXT("FCShilnaSingleSessionVisual"));
    if(!Once){Once=true;Deadline=Now+(bSingleVisual?195.:105.);}
    if(Now>Deadline){Fail(TEXT("deadline"));return;}
    auto* W=PC?PC->GetWorld():nullptr;
    auto* R=Game?Game->GetFullPortRoster():nullptr;
    if(!W||W->GetNetMode()!=NM_Standalone||!Game||!Game->UsesShilnaSourceCover()||!R||!R->IsScenarioActive())return;
    if(Phase==INDEX_NONE)
    {
        const auto* Nanite=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Nanite"));
        if(!FApp::CanEverRender()||!W->Scene||W->Scene->GetShaderPlatform()!=SP_PCD3D_SM6||!Nanite||Nanite->GetInt()!=1){Fail(TEXT("requires_real_sm6_nanite"));return;}
        if(!FParse::Value(FCommandLine::Get(),TEXT("FCIntegratedShilnaShotDir="),Directory)||FPaths::IsRelative(Directory)||
           !IFileManager::Get().DirectoryExists(*Directory)){Fail(TEXT("isolated_output_directory_required"));return;}
        for(const auto& S:Shots)if(IFileManager::Get().FileExists(*FPaths::Combine(Directory,S.File))){Fail(TEXT("will_not_replace_photo"));return;}
        if(!FindWitnesses(*W,Rear)){Fail(TEXT("site_earth_or_rear_witness_missing"));return;}
        if(!Game->UsesShilnaAuthoredObjectiveAreas()||Game->GetExpectedFullPortObjectiveCount()!=N||Game->GetRegisteredFullPortObjectiveCount()!=N)
        {Fail(TEXT("authored_zone_count"));return;}
        const FVector2D Legacy[]={{-6500.,-2300.},{0.,1600.},{6500.,2300.}};
        for(int32 I=0;I<N;++I)
        {
            const auto& A=FCShilnaObjectiveAreas::Areas[I];
            const FString Title=FString::Printf(TEXT("%s  +%d"),A.Name,A.Income);
            const auto Outline=Game->GetSoloMapMarkerOutline(I);
            OutlineCounts[I]=Outline.Num();
            if(!Game->GetSoloMapMarkerGeometry(I,Targets[I],Radii[I])||
               FVector2D::DistSquared(FVector2D(Targets[I].X,Targets[I].Y),FVector2D(A.Center.X,A.Center.Y))>.04||
               FMath::Abs(Radii[I]-A.Radius)>.1||Outline.Num()<static_cast<int>(A.VertexCount)||
               !Game->GetSoloMapMarkerCaption(I).StartsWith(Title,ESearchCase::CaseSensitive))
            {Fail(TEXT("authored_geometry_caption_or_outline_mismatch"));return;}
            for(const auto& White:Legacy)
                if(FVector2D::DistSquared(FVector2D(Targets[I].X,Targets[I].Y),White)<100.)
                {Fail(TEXT("unapproved_legacy_white_ring_registered"));return;}
            UE_LOG(LogTemp,Display,TEXT("FC_INTEGRATED_SHILNA_OBJECTIVE index=%d xyz=%s radius=%.3f outline_points=%d income=%d entrance=%d caption=%s"),
                I,*Targets[I].ToString(),Radii[I],Outline.Num(),A.Income,A.IsEntrance?1:0,*Title);
        }
        FVector NotRegistered;float NoRadius=0.f;
        if(Game->GetSoloMapMarkerGeometry(N,NotRegistered,NoRadius)){Fail(TEXT("extra_capture_geometry"));return;}
        UE_LOG(LogTemp,Display,TEXT("FC_INTEGRATED_SHILNA_AUTHORED_ONLY objective_geometry=%d legacy_white_rings=0 entry_flags=%d income=%d"),
            N,FCShilnaObjectiveAreas::EntryCount,FCShilnaObjectiveAreas::TotalIncome);
        // No simulation commands or actor movement in this audit, apart from the one scoped photo-only art comparison.
        R->ClearSelection();Phase=0;Due=Now+8.;
        UE_LOG(LogTemp,Display,TEXT("FC_INTEGRATED_SHILNA_PHOTO_START backend=PCD3D_SM6 witness_count=7 deadline=105 settle_first=8 settle_each=2"));
    }
    if(Phase>=static_cast<int32>(UE_ARRAY_COUNT(Shots)))
    {
        for(int32 I=0;I<N;++I)
        {
            FVector P;float Radius;
            if(!Game->GetSoloMapMarkerGeometry(I,P,Radius)||!P.Equals(Targets[I],.001)||!FMath::IsNearlyEqual(Radius,Radii[I],.001f)||
                Game->GetSoloMapMarkerOutline(I).Num()!=OutlineCounts[I])
            {Fail(TEXT("objective_changed_during_photos"));return;}
        }
        if(bSingleVisual)
        {
            static FCShilnaSingleSessionVisual::FTrial Visual;
            const auto Trial=Visual.Step(*PC,*Game,Directory,Now,Pose);
            if(Trial==FCShilnaSingleSessionVisual::FTrial::EResult::Working)return;
            if(Trial==FCShilnaSingleSessionVisual::FTrial::EResult::Failed){Fail(TEXT("single_visual_gate_failed"));return;}
        }
        UE_LOG(LogTemp,Display,TEXT("FC_INTEGRATED_SHILNA_PHOTO_PASS shots=%d unchanged_objectives=%d"),static_cast<int32>(UE_ARRAY_COUNT(Shots)),N);
        Phase=-2;FPlatformMisc::RequestExitWithStatus(false,0);return;
    }
    const auto& S=Shots[Phase];
    Pose(S.Target,S.Yaw,S.Pitch,S.Distance);
    if(auto* HUD=PC->GetHUD())HUD->bShowHUD=S.HUD;
    const FString File=FPaths::Combine(Directory,S.File);
    if(bRequested)
    {
        if(IFileManager::Get().FileSize(*File)>4096&&!FScreenshotRequest::IsScreenshotRequested())
        {
            if(Phase==3&&!Restore(Rear)){Fail(TEXT("could_not_restore_transient_comparison"));return;}
            bRequested=false;++Phase;Due=Now+2.;Frames=0;
            if(Phase==3&&!ReconstructRear(*W,Rear)){Fail(TEXT("original_reconstruction_missing"));return;}
        }
        else if(Now-RequestedAt>9.)Fail(TEXT("screenshot_write_timeout"));
        return;
    }
    ++Frames;
    if(Now<Due||Frames<15)return;
#if WITH_EDITOR
    if((GShaderCompilingManager&&GShaderCompilingManager->GetNumRemainingJobs()>0)||FAssetCompilingManager::Get().GetNumRemainingAssets()>0)return;
#endif
    UE_LOG(LogTemp,Display,TEXT("FC_INTEGRATED_SHILNA_PHOTO_SHOT name=%s target=%s yaw=%.1f tilt=%.1f distance=%.1f hud=%d original_reconstruction=%d"),
        S.File,*S.Target.ToString(),S.Yaw,S.Pitch,S.Distance,S.HUD?1:0,Phase==3?1:0);
    FScreenshotRequest::RequestScreenshot(File,false,false);
    RequestedAt=Now;bRequested=true;
}
} // namespace
#endif
