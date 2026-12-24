#pragma once
#if !UE_BUILD_SHIPPING
#include "Engine/StaticMeshActor.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
#include "SceneInterface.h"
#include "Materials/MaterialInterface.h"
#include "MaterialShared.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "ShaderCompiler.h"
#endif
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/Paths.h"
namespace FCRevisionUnitPhoto
{
constexpr double X=-6024.230576, Y=-3038.871574;
inline FBox RealHouse(UWorld* W)
{
    const FVector Origin(X,Y,-67.376626);
    constexpr double Radius2=1.;
    for(TActorIterator<AActor> I(W);I;++I)
    {
        TInlineComponentArray<UStaticMeshComponent*> Pieces(*I);
        for(auto* Piece:Pieces)
        {
            if(!Piece||!Piece->GetStaticMesh()||Piece->GetStaticMesh()->GetFName()!=FName(TEXT("SM_SP_1367")))continue;
            const FBox Local=Piece->GetStaticMesh()->GetBoundingBox();
            if(const auto* ISM=Cast<UInstancedStaticMeshComponent>(Piece))
            {
                auto Instances=ISM->GetInstancesOverlappingSphere(Origin,40.f,true);
                for(const int32 N:Instances)
                {
                    FTransform T;
                    if(ISM->GetInstanceTransform(N,T,true)&&FVector::DistSquared(T.GetLocation(),Origin)<Radius2)
                        return Local.TransformBy(T);
                }
            }
            else if(FVector::DistSquared(Piece->GetComponentLocation(),Origin)<Radius2)return Local.TransformBy(Piece->GetComponentTransform());
        }
    }
    return FBox(ForceInit);
}
inline FBox LeadBox(AFCFullPortUnit* U)
{
    FBox Out(ForceInit);
    for(const TCHAR* Name:{TEXT("UnitModel"),TEXT("RustFootLeftArt"),TEXT("RustFootRightArt")})
        if(auto* C=Cast<UStaticMeshComponent>(U->GetDefaultSubobjectByName(Name));C&&C->IsVisible()&&C->GetStaticMesh())
            Out+=C->GetStaticMesh()->GetBoundingBox().TransformBy(C->GetComponentTransform());
    return Out;
}
inline bool FrameBounds(APlayerController* PC,const FBox& Box,FVector2D& Min,FVector2D& Max)
{
    if(!Box.IsValid)return false;
    Min=FVector2D(1.e12,1.e12);Max=FVector2D(-1.e12,-1.e12);
    for(int I=0;I<8;++I)
    {
        FVector2D P;
        if(!PC->ProjectWorldLocationToScreen(FVector((I&1)?Box.Min.X:Box.Max.X,(I&2)?Box.Min.Y:Box.Max.Y,(I&4)?Box.Min.Z:Box.Max.Z),P,false))return false;
        Min.X=FMath::Min(Min.X,P.X);Min.Y=FMath::Min(Min.Y,P.Y);Max.X=FMath::Max(Max.X,P.X);Max.Y=FMath::Max(Max.Y,P.Y);
    }
    return true;
}
struct FWarmPhotoState
{
    int32 Phase=INDEX_NONE,StableFrames=0;
    double StableSince=0.,LastProgress=0.;
    int32 LastOptionalMaterialPending=0;
    TArray<TWeakObjectPtr<UMaterialInterface>> WitnessMaterials;

    static int32 NaniteValue(bool bProject=false)
    {
        static const auto* Runtime=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Nanite"));
        static const auto* Project=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Nanite.ProjectEnabled"));
        const auto* V=bProject?Project:Runtime;
        return V?V->GetInt():INDEX_NONE;
    }
    bool Collect(UWorld* W, AActor* Foot, AActor* Vehicle)
    {
        const FName Terrain(TEXT("SM_SP_3066")),House(TEXT("SM_SP_1367")),Town(TEXT("SM_TH_0541")),Pitch(TEXT("SM_SH_FootballPitch"));
        bool bTerrain=false,bHouse=false,bTown=false,bPitch=false,bPaint=false;
        for(TActorIterator<AActor> I(W);I;++I)
        {
            TInlineComponentArray<UStaticMeshComponent*> Pieces(*I);
            for(auto* C:Pieces)
            {
                if(!C||!C->GetStaticMesh())continue;
                const FName Name=C->GetStaticMesh()->GetFName();
                const bool bUnit=(*I==Foot||*I==Vehicle)&&Name.ToString().StartsWith(TEXT("SM_SR_"));
                if(Name!=Terrain&&Name!=House&&Name!=Town&&Name!=Pitch&&!bUnit)continue;
                bTerrain|=Name==Terrain;bHouse|=Name==House;bTown|=Name==Town;bPitch|=Name==Pitch;
                for(int32 Slot=0;Slot<C->GetNumMaterials();++Slot)
                    if(auto* M=C->GetMaterial(Slot))
                    {
                        WitnessMaterials.AddUnique(TWeakObjectPtr<UMaterialInterface>(M));
                        bPaint|=bUnit&&M->GetFName()==FName(TEXT("M_SR_FieldPaint"));
                    }
            }
        }
        return bTerrain&&bHouse&&bTown&&bPitch&&bPaint&&WitnessMaterials.Num()>=5;
    }
    bool Settled(UWorld* W,int32 ForPhase,double Now)
    {
        if(Phase!=ForPhase){Phase=ForPhase;StableFrames=0;StableSince=0.;LastProgress=0.;}
        int32 ShaderJobs=0,AssetJobs=0,PendingMaterials=0;
#if WITH_EDITOR
        if(GShaderCompilingManager)ShaderJobs=GShaderCompilingManager->GetNumRemainingJobs();
        AssetJobs=FAssetCompilingManager::Get().GetNumRemainingAssets();
#endif
        FString FirstPending;
        const auto Platform=W->Scene->GetShaderPlatform();
        for(const auto& Item:WitnessMaterials)
        {
            const auto* M=Item.Get();
            const auto* Res=M?M->GetMaterialResource(Platform):nullptr;
            if(!M||!Res||!Res->GetGameThreadShaderMap()||!Res->IsGameThreadShaderMapComplete())
            {
                ++PendingMaterials;
                if(FirstPending.IsEmpty())FirstPending=M?M->GetPathName():TEXT("unloaded_witness_material");
            }
        }
        const int32 Nanite=NaniteValue();
        const int32 NaniteProject=NaniteValue(true);
        // Full shader-map completeness includes inactive permutations, not only the present view.
        // Keep it in the log; actual required colour is proved from this viewport below.
        LastOptionalMaterialPending=PendingMaterials;
        if(ShaderJobs||AssetJobs||Nanite!=1||NaniteProject!=1)
        {
            StableFrames=0;StableSince=0.;
            if(Now-LastProgress>=15.)
            {
                UE_LOG(LogTemp,Display,TEXT("FC_REVISION_ART_PHOTO_SHADER_WAIT phase=%d shader_jobs=%d asset_jobs=%d material_pending=%d nanite=%d nanite_project=%d first=%s"),Phase,ShaderJobs,AssetJobs,PendingMaterials,Nanite,NaniteProject,*FirstPending);
                LastProgress=Now;
            }
            return false;
        }
        if(!StableFrames)StableSince=Now;
        return ++StableFrames>=60&&Now-StableSince>=10.;
    }
    void QueueStandardPNG(const FString& Path, double Now) const
    {
        // Queue the normal renderer action; do not read an offscreen swap-chain from game Tick.
        // GameViewportClient processes this after drawing the frame. An independent PNG checker tests the actual scene colors.
        UE_LOG(LogTemp,Display,TEXT("FC_REVISION_ART_PHOTO_STANDARD phase=%d shader_jobs=0 asset_jobs=0 optional_material_pending=%d nanite=1 nanite_project=1 stable_frames=%d material_count=%d stable_seconds=%.3f"),Phase,LastOptionalMaterialPending,StableFrames,WitnessMaterials.Num(),Now-StableSince);
        FScreenshotRequest::RequestScreenshot(Path,false,false);
    }
};
template <typename Camera> void Tick(APlayerController* PC,AFCOverviewGameMode* Game,Camera&& SetCamera)
{
    static int Phase=0;static double Deadline=0.,Wait=0.;
    static FString File,TownFile,PitchFile;static TWeakObjectPtr<AFCFullPortUnit> Foot,Vehicle;static FBox House(ForceInit);static double Z=0.;
    static FWarmPhotoState Warm;
    const auto Fail=[](const TCHAR* Why){UE_LOG(LogTemp,Error,TEXT("FC_REVISION_UNIT_PHOTO_FAIL reason=%s"),Why);Phase=-1;FPlatformMisc::RequestExitWithStatus(false,58);};
    if(Phase<0)return;
    const double Now=FPlatformTime::Seconds();if(Deadline==0.)Deadline=Now+540.;
    if(Now>Deadline){Fail(TEXT("timeout"));return;}
    auto* W=PC?PC->GetWorld():nullptr;auto* R=Game?Game->GetFullPortRoster():nullptr;
    if(!W||W->GetNetMode()!=NM_Standalone||!W->GetMapName().EndsWith(TEXT("ShilnaMatchPlus"))||!R||!R->IsScenarioActive())return;
    if(Phase==0)
    {
        FString Out;
        if(!FParse::Value(FCommandLine::Get(),TEXT("FCRevisionShotDir="),Out)||Out.IsEmpty()){Fail(TEXT("shot_directory_missing"));return;}
        FPaths::NormalizeDirectoryName(Out);
        if(FPaths::IsRelative(Out)||!IFileManager::Get().DirectoryExists(*Out)){Fail(TEXT("shot_directory_invalid"));return;}
        File=FPaths::Combine(Out,TEXT("Shilna-Unit-Proportions.png"));
        TownFile=FPaths::Combine(Out,TEXT("Shilna-Townhouses.png"));
        PitchFile=FPaths::Combine(Out,TEXT("Shilna-Football-Pitch.png"));
        for(const FString* F:{&File,&TownFile,&PitchFile})if(IFileManager::Get().FileExists(**F)){Fail(TEXT("would_replace_witness"));return;}
        bool bFoot=false,bVehicle=false;
        for(auto* U:R->GetSideUnits(EFCFullPortSide::Player))
            if(IsValid(U))
            {
                const FString Path=U->GetRustVisualPath();
                if(Path.EndsWith(TEXT("SM_SR_V004.SM_SR_V004"))&&U->HasNativeFootParts()){Foot=U;bFoot=true;}
                if(Path.EndsWith(TEXT("SM_SR_V007.SM_SR_V007"))){Vehicle=U;bVehicle=true;}
            }
        if(!bFoot||!bVehicle)return;
        House=RealHouse(W);
        if(!House.IsValid||FMath::Abs(House.GetSize().Z-18.1741)>1.0||!Game->SampleShilnaTerrain(X,Y,Z))
        {Fail(TEXT("authored_house_not_confirmed"));return;}
        const auto Stage=[](AFCFullPortUnit* U,double X0,double Y0,double Yaw)
        {
            U->Halt();U->SetSimulationPaused(true);U->SetHidden(false);
            U->SetActorLocation(FVector(X0,Y0,U->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);
            if(auto* Pivot=Cast<USceneComponent>(U->GetDefaultSubobjectByName(TEXT("ArtPivot"))))
                Pivot->SetWorldRotation(FRotator(0,Yaw,0));
            U->RefreshShilnaPresentation();
        };
        R->ClearSelection();if(auto* HUD=PC->GetHUD())HUD->bShowHUD=false;
        // Verified open foreground just left of center; far from the neighboring roof.
        Stage(Foot.Get(),X-12.,Y+43.,137.);
        Stage(Vehicle.Get(),X-31.,Y+33.,29.);
        if(!FApp::CanEverRender()||!W->Scene||W->Scene->GetShaderPlatform()!=SP_PCD3D_SM6||!Warm.Collect(W,Foot.Get(),Vehicle.Get()))
        {Fail(TEXT("sm6_or_witness_material_inventory_missing"));return;}
        UE_LOG(LogTemp,Display,TEXT("FC_REVISION_UNIT_PHOTO_STAGE source_house=SM_SP_1367 foot=%d vehicle=%d terrain=%.4f"),Foot->GetUnitId(),Vehicle->GetUnitId(),Z);
        Phase=1;Wait=Now+6.;
    }
    if(Phase<=2)SetCamera(FVector(X,Y+14.,Z+7.),-90.,20.5,131.);
    else if(Phase<=4)SetCamera(FVector(4462.924194,-5992.986679,18.817259),-113.,61.,410.);
    else SetCamera(FVector(3073.75,-5650.,-1.897119),-114.,62.,465.);
    if(Now<Wait)return;
    if(!Foot.IsValid()||!Vehicle.IsValid()){Fail(TEXT("units_lost"));return;}
    if((Phase==1||Phase==3||Phase==5)&&!Warm.Settled(W,Phase,Now))return;
    if(Phase==1)
    {
        int32 Wd=0,Ht=0;PC->GetViewportSize(Wd,Ht);
        if(Wd<960||Ht<540){Fail(TEXT("viewport_too_small"));return;}
        const FBox Fo=LeadBox(Foot.Get()),Ve=LeadBox(Vehicle.Get());
        double Fz=0.,Vz=0.;const FVector Fp=Foot->GetActorLocation(),Vp=Vehicle->GetActorLocation();
        const bool bGround=Game->SampleShilnaTerrain(Fp.X,Fp.Y,Fz)&&Game->SampleShilnaTerrain(Vp.X,Vp.Y,Vz);
        if(!Fo.IsValid||!Ve.IsValid||!bGround||FMath::Abs(Fo.Min.Z-Fz)>.7||FMath::Abs(Ve.Min.Z-Vz)>.7||
           FMath::Abs(Fo.GetSize().Z-5.238)>.25||FMath::Abs(Ve.GetSize().Z-7.598)>.25)
        {Fail(TEXT("world_bounds_or_grounding"));return;}
        const FBox Bounds[]={House,Fo,Ve};FVector2D Mins[3],Maxs[3];
        for(int32 I=0;I<3;++I)
        {
            const auto& B=Bounds[I];auto& Min=Mins[I];auto& Max=Maxs[I];
            if(!FrameBounds(PC,B,Min,Max)||Min.X<.04*Wd||Max.X>.96*Wd||Min.Y<.10*Ht||Max.Y>.94*Ht||
                Max.X-Min.X<10.||Max.Y-Min.Y<12.){Fail(TEXT("object_not_big_enough_or_clipped"));return;}
        }
        if(Mins[1].Y<Maxs[0].Y+14.||Mins[1].X<Maxs[2].X+4.)
        {Fail(TEXT("infantry_not_clear_of_hero_house_or_vehicle"));return;}
        for(int32 I=0;I<3;++I)
        {
            const auto& Min=Mins[I];const auto& Max=Maxs[I];
            UE_LOG(LogTemp,Display,TEXT("FC_REVISION_UNIT_PHOTO_BOUNDS min_px=(%.2f,%.2f) max_px=(%.2f,%.2f) height_cm=%.4f"),Min.X,Min.Y,Max.X,Max.Y,Bounds[I].GetSize().Z);
        }
        Warm.QueueStandardPNG(File,Now);
        Phase=2;Wait=Now+.5;return;
    }
    if(Phase==2&&IFileManager::Get().FileSize(*File)>4096){Phase=3;Wait=Now+5.;return;}
    if(Phase==3||Phase==5)
    {
        const bool bTown=Phase==3;
        const FName Wanted(bTown?TEXT("SM_TH_0541"):TEXT("SM_SH_FootballPitch"));
        UStaticMeshComponent* Model=nullptr;int Homes=0;
        for(TActorIterator<AStaticMeshActor> It(W);It;++It)
        {
            auto* C=It->GetStaticMeshComponent();
            if(!C||!C->GetStaticMesh())continue;
            const FName Name=C->GetStaticMesh()->GetFName();
            if(Name==Wanted)Model=C;
            if(Name.ToString().StartsWith(TEXT("SM_TH_")))++Homes;
        }
        if(!Model||(bTown?Homes!=20:Model->GetCollisionEnabled()!=ECollisionEnabled::NoCollision))
        {Fail(bTown?TEXT("townhouse_meshes_missing"):TEXT("football_mesh_missing_or_colliding"));return;}
        const FBox B=Model->GetStaticMesh()->GetBoundingBox().TransformBy(Model->GetComponentTransform());
        FVector2D Min,Max;int32 Wd,Ht;PC->GetViewportSize(Wd,Ht);
        if(!FrameBounds(PC,B,Min,Max)||Min.X<0.||Min.Y<0.||Max.X>Wd||Max.Y>Ht||Max.X-Min.X<50.||Max.Y-Min.Y<20.)
        {Fail(bTown?TEXT("townhouse_not_framed"):TEXT("football_not_framed"));return;}
        UE_LOG(LogTemp,Display,TEXT("FC_REVISION_ART_PHOTO_MESH name=%s world_actors=%d visible_box=(%.2f,%.2f,%.2f,%.2f)"),
            *Wanted.ToString(),bTown?Homes:1,Min.X,Min.Y,Max.X,Max.Y);
        Warm.QueueStandardPNG(bTown?TownFile:PitchFile,Now);
        ++Phase;Wait=Now+.5;return;
    }
    if(Phase==4&&IFileManager::Get().FileSize(*TownFile)>4096){Phase=5;Wait=Now+5.;return;}
    if(Phase==6&&IFileManager::Get().FileSize(*PitchFile)>4096)
    {
        UE_LOG(LogTemp,Display,TEXT("FC_REVISION_ART_PHOTO_PASS renditions=3 unit_png=%s town_png=%s pitch_png=%s"),
            *File,*TownFile,*PitchFile);
        Phase=-1;FPlatformMisc::RequestExitWithStatus(false,0);
    }
}
}
#endif