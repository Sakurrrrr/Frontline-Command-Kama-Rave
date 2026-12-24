#include "FCFarBuildingLOD.h"
#include "Async/Async.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Base64.h"
#include "Misc/Compression.h"
#include "Misc/Crc.h"
#include "SceneView.h"
#include "UnrealClient.h"
using namespace UE::Geometry;
namespace {
#include "FCFarBuildingsAtnya.inl"
#include "FCFarBuildingsShilna.inl"

TAutoConsoleVariable<int32> Enable(TEXT("fc.FarBuildings"),1,TEXT("Render source-coloured low-detail roofs and walls at strategic zoom; 0=full originals."));
constexpr int Grid=4,NT=Grid*Grid;
#pragma pack(push,1)
struct FGroup {uint16 Id,Mid;uint32 First,Count;uint8 Roof,Wall,Gable,Instanced;};
struct FPose {int16 X,Y;uint16 L,B;int16 Z0,Z1;uint16 Angle;};
#pragma pack(pop)
static_assert(sizeof(FGroup)==16&&sizeof(FPose)==14);
struct FCData {TArray<FGroup> Groups;TArray<FPose> Poses;};
bool Unpack(bool At,FCData& D) {
    const int32 NG=At?GAtnyaGroups:GShilnaGroups,NP=At?GAtnyaPoses:GShilnaPoses;
    const auto* Chunks=At?GAtnyaChunks:GShilnaChunks;
    const int NC=At?UE_ARRAY_COUNT(GAtnyaChunks):UE_ARRAY_COUNT(GShilnaChunks);
    FString B64;B64.Reserve(NC*2048);for(int I=0;I<NC;++I)B64.Append(ANSI_TO_TCHAR(Chunks[I]));
    TArray<uint8> Z,Raw;if(!FBase64::Decode(B64,Z))return false;
    Raw.SetNumUninitialized(NG*sizeof(FGroup)+NP*sizeof(FPose));
    if(!FCompression::UncompressMemory(NAME_Zlib,Raw.GetData(),Raw.Num(),Z.GetData(),Z.Num())||
       FCrc::MemCrc32(Raw.GetData(),Raw.Num())!=(At?GAtnyaCrc:GShilnaCrc))return false;
    D.Groups.SetNumUninitialized(NG);D.Poses.SetNumUninitialized(NP);
    FMemory::Memcpy(D.Groups.GetData(),Raw.GetData(),NG*sizeof(FGroup));
    FMemory::Memcpy(D.Poses.GetData(),Raw.GetData()+NG*sizeof(FGroup),NP*sizeof(FPose));
    for(auto& G:D.Groups)if(!G.Count||G.First+G.Count>uint32(NP)||G.Roof>=12||G.Wall>=12)return false;
    return true;
}
}
struct FCFarBuildWork {
    TAtomic<bool> Finished{false},Cancelled{false};
    TArray<TUniquePtr<FDynamicMesh3>> Meshes;
    int32 Buildings=0,Triangles=0;
    bool Valid=false;
};
namespace {
void Fill(const TSharedPtr<FCFarBuildWork,ESPMode::ThreadSafe>& Work,FCData& D,const TArray<uint8>& Valid,bool At) {
    Work->Meshes.SetNum(NT);
    auto Face=[](FDynamicMesh3& M,int A,int B,int C,int Dv,int Mat) {
        auto* Attr=M.Attributes();auto* NO=Attr->PrimaryNormals();
        const FVector3d N=FVector3d::CrossProduct(M.GetVertex(B)-M.GetVertex(A),M.GetVertex(C)-M.GetVertex(A)).GetSafeNormal();
        const FVector3f F(N);
        // Flat shading on each simple face. Vertices shared between adjacent triangles.
        const int Na=NO->AppendElement(F),Nb=NO->AppendElement(F),Nc=NO->AppendElement(F);
        // UE clockwise fronts: outward lighting normal above is Cross(B-A,C-A), while render indices and their normal-overlay corner IDs are reversed.
        int Tri=M.AppendTriangle(A,C,B); if(Tri<0)return false;
        Attr->GetMaterialID()->SetValue(Tri,Mat);NO->SetTriangle(Tri,FIndex3i(Na,Nc,Nb));
        if(Dv>=0){const int Nd=NO->AppendElement(F);Tri=M.AppendTriangle(A,Dv,C);if(Tri<0)return false;
            Attr->GetMaterialID()->SetValue(Tri,Mat);NO->SetTriangle(Tri,FIndex3i(Na,Nd,Nc));}
        return true;
    };
    int32 Count=0,Tris=0;
    for(int32 I=0;I<D.Groups.Num();++I) {
        if(Work->Cancelled.Load())return;
        if(!Valid[I])continue;const FGroup& G=D.Groups[I];
        for(uint32 J=0;J<G.Count;++J){
            const auto& P=D.Poses[G.First+J];const double X=P.X*.5,Y=P.Y*.5,L=P.L/16.,B=P.B/16.,Z0=P.Z0/16.,Z1=P.Z1/16.;
            const double YM=At?5900.:8850.;const int Tile=FMath::Clamp(int((X+11800.)*Grid/23600.),0,Grid-1)+Grid*FMath::Clamp(int((Y+YM)*Grid/(2.*YM)),0,Grid-1);
            auto& Slot=Work->Meshes[Tile];if(!Slot){Slot=MakeUnique<FDynamicMesh3>();Slot->EnableAttributes();Slot->Attributes()->EnableMaterialID();}
            FDynamicMesh3& M=*Slot;
            const double Angle=P.Angle*(2.*UE_DOUBLE_PI/65536.);
            const double C=FMath::Cos(Angle),S=FMath::Sin(Angle);int V[10];
            auto Add=[&](double A,double Bb,double Z){return M.AppendVertex(FVector3d(X+C*A-S*Bb,Y+S*A+C*Bb,Z));};
            const double ZE=G.Gable?Z1-.28*(Z1-Z0):Z1;
            for(int K=0;K<4;++K){double U=(K==0||K==3)?-L:L,W=K<2?-B:B;V[K]=Add(U,W,Z0);V[K+4]=Add(U,W,ZE);}
            for(int K=0;K<4;++K){int K2=(K+1)%4;if(!Face(M,V[K],V[K2],V[K2+4],V[K+4],G.Wall))return;}
            if(G.Gable) {
                V[8]=Add(-L,0,Z1);V[9]=Add(L,0,Z1);
                if(!Face(M,V[4],V[5],V[9],V[8],G.Roof)||!Face(M,V[8],V[9],V[6],V[7],G.Roof)||
                   !Face(M,V[5],V[6],V[9],-1,G.Wall)||!Face(M,V[7],V[4],V[8],-1,G.Wall))return;
                Tris+=14;
            }else{if(!Face(M,V[4],V[5],V[6],V[7],G.Roof))return;Tris+=10;}
            ++Count;
        }
    }
    Work->Buildings=Count;Work->Triangles=Tris;Work->Valid=Count>0;
}
}
bool UFCFarBuildingLOD::DoesSupportWorldType(EWorldType::Type T) const {return T==EWorldType::Game||T==EWorldType::PIE;}
TStatId UFCFarBuildingLOD::GetStatId() const {RETURN_QUICK_DECLARE_CYCLE_STAT(UFCFarBuildingLOD,STATGROUP_Tickables);}
void UFCFarBuildingLOD::OnWorldBeginPlay(UWorld& W) {
    Super::OnWorldBeginPlay(W);const FString Name=W.GetMapName();
    const bool At=Name.EndsWith(TEXT("AtnyaMatch"));if((!At&&!Name.EndsWith(TEXT("ShilnaMatchPlus")))||W.GetNetMode()==NM_DedicatedServer||IsRunningCommandlet())return;
    FCData D;if(!Unpack(At,D)){UE_LOG(LogTemp,Warning,TEXT("FC_BUILDING_LOD source payload invalid; originals retained"));return;}
    TMap<FName,int32> Groups;TMap<FName,UMaterialInterface*> Mats;
    for(int I=0;I<D.Groups.Num();++I)Groups.Add(FName(*(At?FString::Printf(TEXT("Frontline.Atnya.Group.%u"),uint32(D.Groups[I].Id)):FString::Printf(TEXT("Frontline.Shilna.Plus.Group.%04u"),uint32(D.Groups[I].Id)))),I);
    const FName Art(At?TEXT("Frontline.Atnya.SourceArt"):TEXT("Frontline.Shilna.Plus.SourceArt"));
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Matches;Matches.SetNum(D.Groups.Num());TArray<uint8> V;V.Init(0,D.Groups.Num());bool HasTerrain=false;
    for(TActorIterator<AActor> It(&W);It;++It){
        AActor* A=*It;
        if(A->ActorHasTag(FName(TEXT("Frontline.Shilna.ScaledGround")))){
            if(auto* C=A->FindComponentByClass<UStaticMeshComponent>()){UStaticMesh* SM=C->GetStaticMesh();
                if(SM && SM->GetFName()==FName(At?TEXT("SM_AT_02570"):TEXT("SM_SP_3066"))){TerrainTop=C->Bounds.Origin.Z+C->Bounds.BoxExtent.Z;HasTerrain=true;}}
        }
        if(!A->ActorHasTag(Art)||A->IsHidden())continue;
        for(FName T:A->Tags){const int32* Id=Groups.Find(T);if(!Id)continue;
            const int I=*Id;const auto& G=D.Groups[I];TInlineComponentArray<UStaticMeshComponent*> Pieces(A);
            if(Pieces.Num()!=1||V[I]!=0){V[I]=2;Matches[I]=nullptr;break;}
            auto* C=Pieces[0];UStaticMesh* SM=C->GetStaticMesh();if(!SM||!C->IsVisible()||C->bHiddenInGame)break;
            const FName Expected(*(At?FString::Printf(TEXT("SM_AT_%05u"),uint32(G.Mid)):FString::Printf(TEXT("SM_SP_%04u"),uint32(G.Mid))));
            const auto* Inst=Cast<UInstancedStaticMeshComponent>(C);if(SM->GetFName()!=Expected||bool(Inst)!=bool(G.Instanced)||(Inst&&Inst->GetInstanceCount()!=int32(G.Count)))break;
            V[I]=1;Matches[I]=C;
            for(int K=0;K<C->GetNumMaterials();++K)if(auto* Mat=C->GetMaterial(K)){Mats.FindOrAdd(Mat->GetFName())=Mat;
                if(SM->GetStaticMaterials().IsValidIndex(K))Mats.FindOrAdd(SM->GetStaticMaterials()[K].MaterialSlotName)=Mat;}
            break;
        }
    }
    if(!HasTerrain){UE_LOG(LogTemp,Warning,TEXT("FC_BUILDING_LOD no map terrain; originals retained"));return;}
    for(int I=0;I<V.Num();++I){V[I]=uint8(V[I]==1&&Matches[I].IsValid());if(V[I])Originals.Add(Matches[I]);}
    if(Originals.IsEmpty())return;
    const int NM=At?UE_ARRAY_COUNT(GAtnyaMaterials):UE_ARRAY_COUNT(GShilnaMaterials);const auto* Names=At?GAtnyaMaterials:GShilnaMaterials;
    Palette.Reserve(NM);
    for(int K=0;K<NM;++K){auto** Ptr=Mats.Find(FName(Names[K]));if(!Ptr){UE_LOG(LogTemp,Warning,TEXT("FC_BUILDING_LOD palette unavailable %s; originals retained"),Names[K]);Originals.Reset();Palette.Reset();return;}Palette.Add(*Ptr);}
    Build=MakeShared<FCFarBuildWork,ESPMode::ThreadSafe>();auto Task=Build;
    Async(EAsyncExecution::ThreadPool,[Task,Data=MoveTemp(D),Mask=MoveTemp(V),At]() mutable {Fill(Task,Data,Mask,At);Task->Finished.Store(true);});
}
void UFCFarBuildingLOD::Tick(float DeltaSeconds) {
    if(!bReady&&!Build.IsValid())return;
    auto* W=GetWorld();if(!W||W->bIsTearingDown)return;
    if(!bReady) {
        if(!Build->Finished.Load())return;
        if(!Build->Valid){UE_LOG(LogTemp,Warning,TEXT("FC_BUILDING_LOD mesh generation failed; originals retained"));Build.Reset();return;}
        if(!Holder.IsValid()){
            FActorSpawnParameters S;S.ObjectFlags|=RF_Transient;S.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            auto* A=W->SpawnActor<AActor>(AActor::StaticClass(),FTransform::Identity,S);if(!A){Build.Reset();return;}
            A->SetReplicates(false);A->SetActorEnableCollision(false);A->Tags.Add(FName(TEXT("Frontline.Performance.FarBuildings")));Holder=A;
            auto* Root=NewObject<USceneComponent>(A,NAME_None,RF_Transient);A->SetRootComponent(Root);A->AddInstanceComponent(Root);Root->RegisterComponent();
        }
        // One spatial batch per frame: no rebuilding while zooming.
        while(NextTile<NT&&!Build->Meshes[NextTile])++NextTile;
        if(NextTile<NT){auto* A=Holder.Get();auto& Shape=Build->Meshes[NextTile++];auto* C=NewObject<UDynamicMeshComponent>(A,NAME_None,RF_Transient);
            C->SetupAttachment(A->GetRootComponent());C->SetCanEverAffectNavigation(false);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetGenerateOverlapEvents(false);C->SetDeferredCollisionUpdatesEnabled(true,false);C->SetComplexAsSimpleCollisionEnabled(false,false);
            C->SetCastShadow(false);C->SetReceivesDecals(false);C->SetVisibleInRayTracing(false);C->SetTangentsType(EDynamicMeshComponentTangentsMode::NoTangents);
            C->SetVisibility(false);for(int I=0;I<Palette.Num();++I)C->SetMaterial(I,Palette[I]);
            C->SetMesh(MoveTemp(*Shape));Shape.Reset();A->AddInstanceComponent(C);C->RegisterComponent();Tiles.Add(C);return;}
        UE_LOG(LogTemp,Display,TEXT("FC_BUILDING_LOD ready map=%s groups=%d buildings=%d triangles=%d tiles=%d"),*W->GetMapName(),Originals.Num(),Build->Buildings,Build->Triangles,Tiles.Num());
        bReady=!Tiles.IsEmpty();Build.Reset();if(!bReady)return;
    }
    const double Now=FPlatformTime::Seconds();
    if(Now>=NextPoll){
        NextPoll=Now+.10;auto* PC=W->GetFirstPlayerController();auto* LP=PC&&PC->IsLocalController()?PC->GetLocalPlayer():nullptr;FSceneViewProjectionData V;
        if(LP&&LP->ViewportClient&&LP->ViewportClient->Viewport&&LP->GetProjectionData(LP->ViewportClient->Viewport,V)){
            const double H=V.ViewOrigin.Z-TerrainTop;const bool Next=Enable.GetValueOnGameThread()!=0&&H>(bWantFar?2700.:3600.);
            if(Next!=bWantFar){bWantFar=Next;UE_LOG(LogTemp,Display,TEXT("FC_BUILDING_LOD target=%d map=%s height_cm=%.1f"),int(Next),*W->GetMapName(),H);}
        }else bWantFar=false;
    }
    if(bWantFar){
        if(ShownTiles<Tiles.Num()){if(auto* C=Tiles[ShownTiles++].Get())C->SetVisibility(true);return;}
        const int Before=HiddenOriginals;for(int J=0;J<64&&HiddenOriginals<Originals.Num();++J)if(auto* C=Originals[HiddenOriginals++].Get())C->SetVisibility(false);
        if(Before!=HiddenOriginals&&HiddenOriginals==Originals.Num())UE_LOG(LogTemp,Display,TEXT("FC_BUILDING_LOD active=1 groups_hidden=%d tiles=%d"),HiddenOriginals,ShownTiles);
    }else{
        if(HiddenOriginals>0){for(int J=0;J<64&&HiddenOriginals>0;++J)if(auto* C=Originals[--HiddenOriginals].Get())C->SetVisibility(true);return;}
        if(ShownTiles>0){for(int J=0;J<4&&ShownTiles>0;++J)if(auto* C=Tiles[--ShownTiles].Get())C->SetVisibility(false);
            if(ShownTiles==0)UE_LOG(LogTemp,Display,TEXT("FC_BUILDING_LOD active=0 originals_restored=%d"),Originals.Num());}
    }
}
void UFCFarBuildingLOD::Deinitialize() {
    bReady=false;if(Build){Build->Cancelled.Store(true);Build.Reset();}
    for(int I=0;I<HiddenOriginals;++I)if(auto* C=Originals[I].Get())C->SetVisibility(true);
    if(auto* A=Holder.Get())if(GetWorld()&&!GetWorld()->bIsTearingDown)A->Destroy();
    Holder.Reset();Tiles.Reset();Originals.Reset();Palette.Reset();HiddenOriginals=ShownTiles=NextTile=0;Super::Deinitialize();
}
