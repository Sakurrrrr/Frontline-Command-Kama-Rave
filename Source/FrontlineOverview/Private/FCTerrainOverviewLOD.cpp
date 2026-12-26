#include "FCTerrainOverviewLOD.h"
#include "FCAtnyaEarthCut.h"
#include "Engine/GameViewportClient.h"
#include "SceneView.h"
#include "Engine/LocalPlayer.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "FCBoardEnvironmentWorld.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"

static TAutoConsoleVariable<int32> CVarTerrainOverviewLOD(TEXT("fc.TerrainOverviewLOD"),1,
    TEXT("0=full source terrain; 1=use authored render-only LOD on distant overview. Does not affect collision."));
bool UFCTerrainOverviewLOD::DoesSupportWorldType(EWorldType::Type T) const { return T==EWorldType::Game || T==EWorldType::PIE; }
void UFCTerrainOverviewLOD::OnWorldBeginPlay(UWorld& W)
{
    Super::OnWorldBeginPlay(W);
    bTargetWorld=W.GetNetMode()!=NM_DedicatedServer && FCBoardEnvironment::ForWorld(&W)!=nullptr;
}
TStatId UFCTerrainOverviewLOD::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UFCTerrainOverviewLOD,STATGROUP_Tickables); }
void UFCTerrainOverviewLOD::Tick(float DeltaSeconds)
{
    if(!bTargetWorld) return;
    const double T=FPlatformTime::Seconds();
    if(T<NextPollSeconds) return;
    NextPollSeconds=T+.12;
    auto* W=GetWorld(); if(!W) return;
    auto* PC=W->GetFirstPlayerController();
    if(!PC || !PC->IsLocalController() || !PC->GetLocalPlayer()) return;
    if(!Terrain.IsValid())
    {
        NextPollSeconds=T+1.;
        const auto* Env=FCBoardEnvironment::ForWorld(W);if(!Env)return;
        const FName TerrainMesh(Env->TerrainMesh);
        for(TActorIterator<AStaticMeshActor> It(W);It;++It)
        {
            auto* C=It->GetStaticMeshComponent();
            if(!C || !It->ActorHasTag(FName(TEXT("Frontline.Shilna.ScaledGround"))) || !C->GetStaticMesh()) continue;
            const auto Name=C->GetStaticMesh()->GetFName();
            if(Name!=TerrainMesh)continue;
            if(C->GetStaticMesh()->GetNumLODs()<2) { bTargetWorld=false; return; }
            Terrain=C; bFoundTerrain=false;
            if(Env->Board==FCBoardEnvironment::Id::Atnya)EarthCut=FCAtnyaEarthCut::Create(*W,*C);
            break;
        }
    }
    auto* C=Terrain.Get(); if(!C) return;
    // Use top of *actual terrain* not world 0 or the centre of its bounding sphere.
    auto* LP=PC->GetLocalPlayer();
    FSceneViewProjectionData V;
    if(!LP->ViewportClient || !LP->ViewportClient->Viewport || !LP->GetProjectionData(LP->ViewportClient->Viewport,V)) return;
    const double H=V.ViewOrigin.Z-(C->Bounds.Origin.Z+C->Bounds.BoxExtent.Z);
    const bool Next=bFar ? H>5500. : H>6400.;
    bFar=Next && CVarTerrainOverviewLOD.GetValueOnGameThread()!=0;
    const int32 Forced=bFar?2:1;
    if(!bFoundTerrain || C->GetForcedLodModel()!=Forced)
    {
        C->SetForcedLodModel(Forced);
        if(auto* Rim=EarthCut.Get())Rim->SetForcedLodModel(Forced);
        UE_LOG(LogTemp,Display,TEXT("FC_TERRAIN_OVERVIEW map=%s mesh=%s render_lod=%d height_cm=%.1f"),*W->GetMapName(),*C->GetStaticMesh()->GetName(),Forced-1,H);
        bFoundTerrain=true;
    }
}

