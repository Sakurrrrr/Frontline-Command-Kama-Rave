#include "FCCascadeRig.h"
#include "FCFullPortUnits.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "UObject/Package.h"
#include "Async/Async.h"
#include "Misc/Compression.h"
#include "Misc/Crc.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Serialization/Archive.h"

namespace FCCascade {
struct FPrepared {
    TArray<TUniquePtr<FMeshDescription>> Geometry;
    TArray<Part> Info;
    FBox Bounds{ForceInit};
};
using FBatch=TSharedPtr<FPrepared,ESPMode::ThreadSafe>;
static FVector3f ReadPoint(const float* P){return FVector3f(P[0],P[1],P[2]);}
static void Describe(FMeshDescription& D,const Piece& Src)
{
    FStaticMeshAttributes Attr(D);Attr.Register();
    auto Position=Attr.GetVertexPositions();
    auto Normal=Attr.GetVertexInstanceNormals();
    auto Tangent=Attr.GetVertexInstanceTangents();
    auto Sign=Attr.GetVertexInstanceBinormalSigns();
    auto Color=Attr.GetVertexInstanceColors();
    auto UV=Attr.GetVertexInstanceUVs();UV.SetNumChannels(1);
    const auto Group=D.CreatePolygonGroup();
    const FVector3f Center=ReadPoint(Src.Info.Pivot);
    D.ReserveNewVertices(3*Src.Info.Count);
    D.ReserveNewVertexInstances(3*Src.Info.Count);
    D.ReserveNewEdges(3*Src.Info.Count);
    D.ReserveNewTriangles(Src.Info.Count);
    for(int32 I=0;I<Src.Info.Count;++I){
        const Face F=Src.Triangle(I);
        const auto X=ReadPoint(F.P[0]),Y=ReadPoint(F.P[1]),Z=ReadPoint(F.P[2]);
        // The Y/Z permutation reverses handedness. Keep Interchange's triangle order.
        const auto N=FVector3f::CrossProduct(Z-X,Y-X).GetSafeNormal(1.e-12f,FVector3f::UpVector);
        const auto T=(Y-X).GetSafeNormal(1.e-12f,FVector3f::ForwardVector);
        const FVector4f C(F.Color[0]/255.f,F.Color[1]/255.f,F.Color[2]/255.f,1.f);
        FVertexInstanceID V[3];
        for(int K=0;K<3;++K){
            const auto Id=D.CreateVertex();
            Position[Id]=ReadPoint(F.P[K])-Center;
            const auto VI=D.CreateVertexInstance(Id);V[K]=VI;
            Normal[VI]=N;Tangent[VI]=T;Sign[VI]=-1.f;Color[VI]=C;
            UV.Set(VI,0,FVector2f(K==1?1.f:0.f,K==2?1.f:0.f));
        }
        D.CreateTriangle(Group,MakeArrayView(V));
    }
}
// Workers own plain data only. Never touch actors, materials or the world here.
static FBatch Prepare(const Index Row,const FString& File)
{
    TUniquePtr<FArchive> Ar(IFileManager::Get().CreateFileReader(*File,FILEREAD_Silent));
    if(!Ar||Ar->TotalSize()<int64(Row.Offset)+Row.Packed)return {};
    TArray<uint8> Compressed,Raw;
    Compressed.SetNumUninitialized(Row.Packed);Raw.SetNumUninitialized(Row.Raw);
    Ar->Seek(Row.Offset);Ar->Serialize(Compressed.GetData(),Row.Packed);
    if(Ar->IsError()||!FCompression::UncompressMemory(NAME_Zlib,Raw.GetData(),Row.Raw,Compressed.GetData(),Row.Packed)
       ||FCrc::MemCrc32(Raw.GetData(),Row.Raw)!=Row.Check)return {};
    Layout L;
    if(!L.Parse(Raw.GetData(),Row.Raw,Row.Slot))return {};
    auto Batch=MakeShared<FPrepared,ESPMode::ThreadSafe>();
    Batch->Bounds=FBox(FVector(ReadPoint(L.Head.Bounds)),FVector(ReadPoint(L.Head.Bounds+3)));
    for(int32 I=0;I<L.Head.Count;++I){
        Batch->Info.Add(L.Parts[I].Info);
        auto D=MakeUnique<FMeshDescription>();
        Describe(*D,L.Parts[I]);
        Batch->Geometry.Add(MoveTemp(D));
    }
    return Batch;
}
struct FRig {
    TArray<TWeakObjectPtr<UStaticMesh>> Meshes;
    TArray<Part> Info;
    FBox Bounds{ForceInit};
    bool bFailed=false;
    bool Complete()const{
        if(Meshes.IsEmpty()||Meshes.Num()!=Info.Num())return false;
        for(const auto& M:Meshes)if(!M.IsValid())return false;
        return true;
    }
    bool Install(FPrepared& Batch,UMaterialInterface* Material) {
        Meshes.Reset();Info=Batch.Info;Bounds=Batch.Bounds;
        for(auto& D:Batch.Geometry){
            auto* M=NewObject<UStaticMesh>(GetTransientPackage(),NAME_None,RF_Transient);
            const auto Name=M->AddMaterial(Material);
            FStaticMeshAttributes Attr(*D);
            Attr.GetPolygonGroupMaterialSlotNames()[FPolygonGroupID(0)]=Name;
            UStaticMesh::FBuildMeshDescriptionsParams Params;
            Params.bFastBuild=true;Params.bBuildSimpleCollision=false;
            Params.bMarkPackageDirty=false;Params.bCommitMeshDescription=false;
            const TArray<const FMeshDescription*> Descriptions={D.Get()};
            if(!M->BuildFromMeshDescriptions(Descriptions,Params)||M->GetNumLODs()!=1)return false;
            Meshes.Add(M);
        }
        return Complete();
    }
};
struct FJob {int32 Slot=INDEX_NONE;uint64 Last=0;TFuture<FBatch> Pending;};
// On-demand, at most two worker batches. Do not pin a match in memory after leaving it.
static FRig* Request(int32 Slot,UMaterialInterface* Material,bool& Failed)
{
    static TMap<int32,FRig> Pool;
    static FJob Jobs[2];
    static uint64 Built=MAX_uint64;
    check(IsInGameThread());
    const auto* Row=Find(Slot);
    if(!Row||!Material){Failed=true;return nullptr;}
    auto& Rig=Pool.FindOrAdd(Slot);
    if(Rig.bFailed){Failed=true;return nullptr;}
    if(Rig.Complete())return &Rig;
    FJob* Free=nullptr;
    for(auto& Job:Jobs){
        if(Job.Slot==Slot){
            Job.Last=GFrameCounter;
            if(!Job.Pending.IsReady()||Built==GFrameCounter)return nullptr;
            auto Data=Job.Pending.Get();
            Job.Slot=INDEX_NONE;
            Built=GFrameCounter;
            if(Data&&Rig.Install(*Data,Material))return &Rig;
            Rig.bFailed=Failed=true;
            UE_LOG(LogTemp,Warning,TEXT("FC_CASCADE slot=%d original retained (missing or invalid rig)"),Slot);
            return nullptr;
        }
        if(Job.Slot<0||(GFrameCounter-Job.Last>90&&Job.Pending.IsReady()))Free=&Job;
    }
    if(Free){
        Free->Last=GFrameCounter;Free->Slot=Slot;
        const FString File=FPaths::ProjectContentDir()/TEXT("UnitMotion/Cascade.fcrig");
        Free->Pending=Async(EAsyncExecution::ThreadPool,[File,Row](){return Prepare(*Row,File);});
    }
    return nullptr;
}
}
void AFCFullPortUnit::TryCascadeArt(double Distance,bool bReduced)
{
    const bool Heli=CascadeSlot>=3000;
    if(CascadeSlot<0||bCascadeReady||bFieldDepot||IsHidden()||!Model||!Art||!ModelScalePivot||
       !Model->GetStaticMesh()||GetNetMode()==NM_DedicatedServer||
       !FCRustCosmeticMotion::KeepDetailedWheelArt(Heli?MotionSize*ModelScalePivot->GetComponentScale().Z*1.5:.5*ShilnaDriveLength,Distance,false,bReduced))return;
    bool Failed=false;
    auto* Material=Model->GetMaterial(0);
    const auto* Rig=FCCascade::Request(CascadeSlot,Material,Failed);
    if(Failed){CascadeSlot=INDEX_NONE;return;}
    if(!Rig)return;
    const FBox Full=Heli&&ShilnaFarChassis?ShilnaFarChassis->GetBoundingBox():Model->GetStaticMesh()->GetBoundingBox();
    if(!Full.IsValid||(Full.Min-Rig->Bounds.Min).GetAbsMax()>1.||(Full.Max-Rig->Bounds.Max).GetAbsMax()>1.){
        UE_LOG(LogTemp,Warning,TEXT("FC_CASCADE bounds differ slot=%d retaining original"),CascadeSlot);
        CascadeSlot=INDEX_NONE;return;
    }
    const auto Pivot=[&](int32 I){return FVector(FCCascade::ReadPoint(Rig->Info[I].Pivot));};
    const double S=SplitVisualScale*ModelScalePivot->GetComponentScale().Z;
    if(Heli){
        // Commit the complete rotor and matching body together. Existing flight and selection roots stay fixed.
        Model->SetMaterial(0,Material);Model->SetStaticMesh(Rig->Meshes[0].Get());
        RotorArt->SetMaterial(0,Material);RotorArt->SetStaticMesh(Rig->Meshes[1].Get());
        RotorHub=Pivot(1)*SplitVisualScale;
        RotorArt->SetRelativeLocation(SplitVisualOffset+RotorHub);
        if(Rig->Info.Num()==3){
            auto* Upper=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
            Upper->SetupAttachment(RotorArt);
            Upper->SetMobility(EComponentMobility::Movable);
            Upper->SetCanEverAffectNavigation(false);Upper->SetGenerateOverlapEvents(false);
            Upper->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Upper->SetStaticMesh(Rig->Meshes[2].Get());Upper->SetMaterial(0,Material);
            Upper->SetRelativeLocation(Pivot(2)-Pivot(1));
            Upper->ComponentTags.Add(TEXT("Frontline.CounterRotor"));
            AddInstanceComponent(Upper);Upper->RegisterComponent();
        }
        bCascadeReady=true;
        UE_LOG(LogTemp,Verbose,TEXT("FC_CASCADE air slot=%d discs=%d"),CascadeSlot,Rig->Info.Num()-1);
        return;
    }
    ShilnaFarChassis=Model->GetStaticMesh().Get();
    ShilnaDriveBody=Rig->Meshes[0].Get();
    // Explicitly retain the current board paint even when another map warmed the same slot.
    Model->SetMaterial(0,Material);
    ShilnaSwivel.Reset(VisualMotion.YawRadians);
    for(int32 I=1;I<Rig->Info.Num();++I){
        const auto& Part=Rig->Info[I];
        const bool Tube=Part.Kind==2;
        auto* C=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
        C->SetupAttachment(Tube?static_cast<USceneComponent*>(ShilnaSwivelArt.Get()):Art.Get());
        C->SetMobility(EComponentMobility::Movable);
        C->SetCanEverAffectNavigation(false);
        C->SetGenerateOverlapEvents(false);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetStaticMesh(Rig->Meshes[I].Get());C->SetMaterial(0,Material);
        C->SetRelativeScale3D(FVector(Tube?1.:SplitVisualScale));
        C->SetRelativeLocation(Tube?Pivot(I)-Pivot(1):SplitVisualOffset+Pivot(I)*SplitVisualScale);
        C->SetVisibility(false);
        if(Part.Kind==1){
            ShilnaSwivelArt=C;SwivelRest=C->GetRelativeLocation();
            C->ComponentTags.Add(TEXT("Frontline.VehicleSwivel"));
        }else if(Tube){
            CascadeBarrel=C;BarrelRest=C->GetRelativeLocation();
            const FBox B=C->GetStaticMesh()->GetBoundingBox();
            ShilnaSocket=FVector(0.,B.Max.Y,0.);
            C->ComponentTags.Add(TEXT("Frontline.Barrel"));
        }else{
            ShilnaDriveWheels.Add(C);
            ShilnaWheelMotion.Add({S*Part.Pivot[0],S*Part.Radius,0.,Part.Flags==1});
            bShilnaTracked=Part.Flags==2;
            C->ComponentTags.Add(TEXT("Frontline.FieldDriveWheel"));
        }
        AddInstanceComponent(C);C->RegisterComponent();
    }
    bCascadeReady=true;
    UE_LOG(LogTemp,Verbose,TEXT("FC_CASCADE ready slot=%d wheels=%d tube=%d"),CascadeSlot,ShilnaDriveWheels.Num(),CascadeBarrel?1:0);
}