#include "FCOverviewFoliageLOD.h"
#include "FCOverviewFoliageZoom.h"
#include "SceneView.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "UObject/Package.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"

namespace
{
    struct FPart { const TCHAR* Tag; const TCHAR* Mesh; int32 Count; };
    static const FPart Atnya[] = {
#include "FCFoliageOverviewAtnya.inl"
    };
    static const FPart Shilna[] = {
#include "FCFoliageOverviewShilna.inl"
    };
    TAutoConsoleVariable<int32> EnableOverview(TEXT("fc.FoliageOverview"),1,
        TEXT("0=full authored vegetation, 1=use baked foliage only in elevated overview. Renderer only."));
}

bool UFCOverviewFoliageLOD::DoesSupportWorldType(EWorldType::Type T) const
{
    return T==EWorldType::Game || T==EWorldType::PIE;
}
TStatId UFCOverviewFoliageLOD::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFCOverviewFoliageLOD,STATGROUP_Tickables);
}
void UFCOverviewFoliageLOD::OnWorldBeginPlay(UWorld& W)
{
    Super::OnWorldBeginPlay(W);
    if(W.GetNetMode()==NM_DedicatedServer) return;
    const FString Map=W.GetOutermost()->GetName();
    if(!Map.StartsWith(TEXT("/Game/Frontline/Maps/FullPort/")))return;
    bAtnya=Map.EndsWith(TEXT("AtnyaMatch"));
    if(!bAtnya&&!Map.EndsWith(TEXT("ShilnaMatchPlus")))return;
    const FPart* Spec=bAtnya?Atnya:Shilna;
    const int32 Count=bAtnya?UE_ARRAY_COUNT(Atnya):UE_ARRAY_COUNT(Shilna);
    TMap<FName,int32> TagIndices;
    for(int32 I=0;I<Count;++I)TagIndices.Add(FName(Spec[I].Tag),I);
    Originals.SetNum(Count);
    const FName Source(bAtnya?TEXT("Frontline.Atnya.SourceArt"):TEXT("Frontline.Shilna.Plus.SourceArt"));
    const FName TerrainMesh(bAtnya?TEXT("SM_AT_02570"):TEXT("SM_SP_3066"));
    const FName TerrainTag(TEXT("Frontline.Shilna.ScaledGround"));
    int32 Found=0;
    for(TActorIterator<AActor> It(&W);It;++It)
    {
        if(It->ActorHasTag(TerrainTag))
        {
            if(const AStaticMeshActor* Ground=Cast<AStaticMeshActor>(*It))
            {
                const UStaticMeshComponent* GC=Ground->GetStaticMeshComponent();
                if(GC && GC->GetStaticMesh() && GC->GetStaticMesh()->GetFName()==TerrainMesh)
                {
                    GroundTopZ=GC->Bounds.Origin.Z+GC->Bounds.BoxExtent.Z;
                    bGroundTopFound=true;
                }
            }
        }
        if(!It->ActorHasTag(Source))continue;
        for(const FName Tag:It->Tags)if(const int32* Index=TagIndices.Find(Tag))
        {
            const int32 I=*Index;
            TInlineComponentArray<UHierarchicalInstancedStaticMeshComponent*> Pieces(*It);
            if(Originals[I].IsValid()||Pieces.Num()!=1||!Pieces[0]->GetStaticMesh()||
               Pieces[0]->GetStaticMesh()->GetFName()!=FName(Spec[I].Mesh)||
               Pieces[0]->GetInstanceCount()!=Spec[I].Count||!Pieces[0]->IsVisible()||
               Pieces[0]->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)
            {UE_LOG(LogTemp,Warning,TEXT("FC_FOLIAGE_OVERVIEW original_mismatch map=%s tag=%s: ORIGINALS RETAINED"),*Map,*Tag.ToString()); Originals.Reset();return;}
            Originals[I]=Pieces[0];++Found;
        }
    }
    if(Found!=Count)
    {UE_LOG(LogTemp,Warning,TEXT("FC_FOLIAGE_OVERVIEW incomplete map=%s found=%d expected=%d: ORIGINALS RETAINED"),*Map,Found,Count); Originals.Reset();return;}
    const FString MapToken=bAtnya?TEXT("Atnya"):TEXT("Shilna");
    const FString Asset=TEXT("SM_")+MapToken+TEXT("FoliageWide");
    ProxyPath=FSoftObjectPath(TEXT("/Game/Frontline/Profiles/OverviewFoliage/")+MapToken+TEXT("/")+Asset+TEXT(".")+Asset);
    Request=UAssetManager::GetStreamableManager().RequestAsyncLoad(ProxyPath,FStreamableDelegate::CreateUObject(this,&UFCOverviewFoliageLOD::OnMeshReady));
}
void UFCOverviewFoliageLOD::OnMeshReady()
{
    UWorld* W=GetWorld(); auto* Mesh=Cast<UStaticMesh>(ProxyPath.ResolveObject());
    if(!W||W->bIsTearingDown||!Mesh||Originals.IsEmpty())return;
    const FVector Ext=Mesh->GetBounds().BoxExtent;
    if(Ext.X>11801.||Ext.X<11000.||Ext.Y>(bAtnya?5901.:8851.)||Ext.Y<(bAtnya?5350.:8300.))
    {UE_LOG(LogTemp,Warning,TEXT("FC_FOLIAGE_OVERVIEW proxy_bounds_invalid %s %s"),*ProxyPath.ToString(),*Ext.ToString());return;}
    FActorSpawnParameters S; S.ObjectFlags|=RF_Transient; S.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AStaticMeshActor* P=W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(),FTransform::Identity,S);
    if(!P)return;
    P->SetActorEnableCollision(false); P->Tags.Add(TEXT("Frontline.Performance.OverviewFoliage")); P->SetReplicates(false);
    UStaticMeshComponent* C=P->GetStaticMeshComponent(); C->SetVisibility(false); C->SetMobility(EComponentMobility::Movable);
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetGenerateOverlapEvents(false); C->SetCanEverAffectNavigation(false); C->SetCastShadow(false);
    // Only the two masked, map-specific UV0 overview atlases use this primitive.
    // Ask the texture streamer for coarser mips; do not bias global content,
    // modify a UTexture resource, or touch the close-up tree components.
    C->StreamingDistanceMultiplier=0.25f;
    if(!C->SetStaticMesh(Mesh)){P->Destroy();return;}
    if(!bGroundTopFound)GroundTopZ=C->Bounds.Origin.Z+C->Bounds.BoxExtent.Z;
    ProxyActor=P;bValid=true;
    UE_LOG(LogTemp,Display,TEXT("FC_FOLIAGE_OVERVIEW ready map=%s validated_original_groups=%d"),*W->GetMapName(),Originals.Num());
}
void UFCOverviewFoliageLOD::Tick(float DeltaSeconds)
{
    if(!bValid||!ProxyActor.IsValid())return;
    const double Seconds=FPlatformTime::Seconds();
    if(Seconds>=NextPollTime)
    {
        NextPollTime=Seconds+.10; // samples the local render view; never scans the world or forest here
        APlayerController* PC=GetWorld()->GetFirstPlayerController();
        ULocalPlayer* LP=PC?PC->GetLocalPlayer():nullptr;
        // Preserve the last known state across transient viewport/projection loss.
        // The old gate required a pitch above 57 degrees, so normal 52-degree
        // gameplay kept the full forest even at maximum zoom-out.
        bool Want=bTargetFar;
        double HeightCm=0.;
        FSceneViewProjectionData View;
        if(EnableOverview.GetValueOnGameThread()==0) Want=false;
        else if(LP && LP->ViewportClient && LP->ViewportClient->Viewport
            && LP->GetProjectionData(LP->ViewportClient->Viewport,View)
            && View.GetConstrainedViewRect().Width()>0 && FMath::IsFinite(View.ViewOrigin.Z))
        {
            HeightCm=View.ViewOrigin.Z-GroundTopZ;
            Want=FCOverviewFoliageZoom::ShouldUseProxy(HeightCm,bTargetFar);
        }
        if(Want!=bTargetFar)
        {
            bTargetFar=Want;
            if(Want)ProxyActor->GetStaticMeshComponent()->SetVisibility(true);
            UE_LOG(LogTemp,Display,TEXT("FC_FOLIAGE_OVERVIEW target=%d world=%s height_cm=%.1f terrain_reference=%d"),int(Want),*GetWorld()->GetMapName(),HeightCm,int(bGroundTopFound));
        }
    }
    const int32 Prior=HiddenCount;
    if(bTargetFar)
    {
        for(int32 I=0;I<16&&HiddenCount<Originals.Num();++I)
        {if(auto* C=Originals[HiddenCount++].Get())C->SetVisibility(false);}
        if(Prior!=HiddenCount&&HiddenCount==Originals.Num())UE_LOG(LogTemp,Display,TEXT("FC_FOLIAGE_OVERVIEW active=1 originals_hidden=%d proxy_draw_sections=1"),HiddenCount);
    }
    else if(HiddenCount>0)
    {
        for(int32 I=0;I<24&&HiddenCount>0;++I)
        {if(auto* C=Originals[--HiddenCount].Get())C->SetVisibility(true);}
        if(HiddenCount==0){ProxyActor->GetStaticMeshComponent()->SetVisibility(false);UE_LOG(LogTemp,Display,TEXT("FC_FOLIAGE_OVERVIEW active=0 originals_restored=%d"),Originals.Num());}
    }
    else if(ProxyActor->GetStaticMeshComponent()->IsVisible()){ProxyActor->GetStaticMeshComponent()->SetVisibility(false);}
}
void UFCOverviewFoliageLOD::Deinitialize()
{
    bValid=false;
    if(Request.IsValid())Request->CancelHandle();Request.Reset();
    for(int32 I=0;I<HiddenCount;++I)if(auto* C=Originals[I].Get())C->SetVisibility(true);
    Originals.Reset();HiddenCount=0;if(auto* P=ProxyActor.Get())if(GetWorld()&&!GetWorld()->bIsTearingDown)P->Destroy();
    ProxyActor.Reset();Super::Deinitialize();
}

