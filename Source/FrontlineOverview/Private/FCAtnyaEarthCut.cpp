#include "FCAtnyaEarthCut.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FCBoardEnvironmentWorld.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "UObject/Package.h"

namespace FCAtnyaEarthCut
{
namespace {
struct FEarthSample { float Along; float Height; };
#include "FCAtnyaEarthCutData.inl"

void BuildDescription(FMeshDescription& D,int32 LOD,const FName Slot)
{
    FStaticMeshAttributes A(D);
    A.Register();
    auto Position=A.GetVertexPositions(); auto UV=A.GetVertexInstanceUVs(); UV.SetNumChannels(1);
    auto Normal=A.GetVertexInstanceNormals(); auto Tangent=A.GetVertexInstanceTangents();
    auto Bi=A.GetVertexInstanceBinormalSigns(); auto Color=A.GetVertexInstanceColors();
    const auto Group=D.CreatePolygonGroup(); A.GetPolygonGroupMaterialSlotNames()[Group]=Slot;
    const TArrayView<const FEarthSample> Sides0[]={MakeArrayView(Rim0_0),MakeArrayView(Rim0_1),MakeArrayView(Rim0_2),MakeArrayView(Rim0_3)};
    const TArrayView<const FEarthSample> Sides1[]={MakeArrayView(Rim1_0),MakeArrayView(Rim1_1),MakeArrayView(Rim1_2),MakeArrayView(Rim1_3)};
    const auto* Sides=LOD==0?Sides0:Sides1;
    const FVector3f Start[]={{-11800,-5900,0},{11800,-5900,0},{11800,5900,0},{-11800,5900,0}};
    const FVector3f Travel[]={{1,0,0},{0,1,0},{-1,0,0},{0,-1,0}};
    const FVector3f Out[]={{0,-1,0},{1,0,0},{0,1,0},{-1,0,0}};
    for(int32 S=0;S<4;++S)
    {
        const auto Samples=Sides[S];
        FVertexInstanceID LastTop,LastBase;
        for(int32 K=0;K<Samples.Num();++K)
        {
            FVertexInstanceID Vert[2];
            for(int32 B=0;B<2;++B)
            {
                const auto V=D.CreateVertex();
                FVector3f P=Start[S]+Travel[S]*Samples[K].Along; P.Z=B?BottomCM:Samples[K].Height;
                Position[V]=P;
                const auto VI=D.CreateVertexInstance(V); Vert[B]=VI;
                Normal[VI]=Out[S]; Tangent[VI]=Travel[S]; Bi[VI]=-1.f;
                Color[VI]=FVector4f(1,1,1,1);
                UV.Set(VI,0,FVector2f(Samples[K].Along/980.f,B?.996f:.004f));
            }
            if(K)
            {
                const FVertexInstanceID T1[]={LastTop,Vert[0],Vert[1]};
                const FVertexInstanceID T2[]={LastTop,Vert[1],LastBase};
                D.CreateTriangle(Group,MakeArrayView(T1));
                D.CreateTriangle(Group,MakeArrayView(T2));
            }
            LastTop=Vert[0]; LastBase=Vert[1];
        }
    }
}
}
UStaticMeshComponent* Create(UWorld& W,UStaticMeshComponent& Terrain)
{
    const auto* Env=FCBoardEnvironment::ForWorld(&W);
    if(W.GetNetMode()==NM_DedicatedServer || !Env || Env->Board!=FCBoardEnvironment::Id::Atnya ||
       !Terrain.GetStaticMesh() || Terrain.GetStaticMesh()->GetFName()!=FName(Env->TerrainMesh) ||
       !Terrain.GetComponentTransform().Equals(FTransform::Identity,.005) || !Terrain.GetOwner())return nullptr;
    auto* Soil=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontline/RevisionArt/EarthCut/M_SH_SoilCut.M_SH_SoilCut"));
    if(!Soil){UE_LOG(LogTemp,Warning,TEXT("FC_ATNYA_EARTHCUT missing cooked Shilna material"));return nullptr;}
    auto* Mesh=NewObject<UStaticMesh>(GetTransientPackage(),NAME_None,RF_Transient);
    const auto Slot=Mesh->AddMaterial(Soil);
    FMeshDescription Near,Far; BuildDescription(Near,0,Slot); BuildDescription(Far,1,Slot);
    UStaticMesh::FBuildMeshDescriptionsParams Params; Params.bFastBuild=true; Params.bBuildSimpleCollision=false;
    Params.bMarkPackageDirty=false; Params.bCommitMeshDescription=false;
    const TArray<const FMeshDescription*> Descriptions={&Near,&Far};
    if(!Mesh->BuildFromMeshDescriptions(Descriptions,Params) || Mesh->GetNumLODs()!=2)
    {UE_LOG(LogTemp,Warning,TEXT("FC_ATNYA_EARTHCUT runtime mesh build failed"));return nullptr;}
    // A standalone transient component on the existing terrain owner: no extra
    // map actor, replication, navigation, traces, shadows or game-world scanning.
    auto* Owner=Terrain.GetOwner();
    auto* C=NewObject<UStaticMeshComponent>(Owner,NAME_None,RF_Transient);
    C->SetupAttachment(&Terrain);
    C->SetCanEverAffectNavigation(false); C->SetGenerateOverlapEvents(false);
    C->SetCollisionProfileName(TEXT("NoCollision")); C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->SetCastShadow(false); C->SetMobility(Terrain.Mobility);
    C->SetStaticMesh(Mesh); C->SetForcedLodModel(FMath::Clamp(Terrain.GetForcedLodModel(),1,2));
    Owner->AddInstanceComponent(C); C->RegisterComponent();
    UE_LOG(LogTemp,Display,TEXT("FC_ATNYA_EARTHCUT ready terrain=%s sections=1 lod0_triangles=%d lod1_triangles=%d base_cm=%.1f"),
        *Terrain.GetStaticMesh()->GetName(),Near.Triangles().Num(),Far.Triangles().Num(),BottomCM);
    return C;
}
}
