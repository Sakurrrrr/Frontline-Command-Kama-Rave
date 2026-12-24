#include "FCVehicleWreckArt.h"
#include "FCCombatCatalog.h"
#include "FCRustVisualResolver.h"
#include "FCShilnaFigureScale.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

bool FCVehicleWreckArt::Eligible(int32 G,int32 L) {
    const auto* C=FCCombatCatalog::Find(FCCombatCatalog::StableCardId(G,L));
    return C&&C->Role!=1; // infantry never leave vehicle artwork
}
bool FCVehicleWreckArt::Add(AActor& Owner,const FCWreckStamp& S) {
    UWorld* W=Owner.GetWorld();
    if(!W||W->GetNetMode()==NM_DedicatedServer||S.Id<=0||S.Floor.ContainsNaN()||!FMath::IsFinite(S.ArtYaw)||!Eligible(S.Group,S.Local))return false;
    if(Drawn.Contains(S.Id))return true;
    const auto R=FCRustVisualResolver::Load(S.Group,S.Local,true);
    UStaticMesh* Mesh=R.Mesh;if(!Mesh)return false;
    AActor* A=Canvas.Get();
    if(!A){
        FActorSpawnParameters P; P.Owner=&Owner; P.ObjectFlags|=RF_Transient;
        P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        A=W->SpawnActor<AActor>(AActor::StaticClass(),FVector::ZeroVector,FRotator::ZeroRotator,P);
        if(!A)return false;
        Canvas=A;A->SetActorEnableCollision(false);A->SetActorTickEnabled(false);A->SetReplicates(false);
        A->SetActorHiddenInGame(false);A->Tags.Add(TEXT("Frontline.WreckScenery"));
        auto* Root=NewObject<USceneComponent>(A,NAME_None,RF_Transient);
        A->SetRootComponent(Root);A->AddInstanceComponent(Root);Root->RegisterComponent();
        if(auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"))){
            auto* M=UMaterialInstanceDynamic::Create(Base,A);
            if(M){M->SetVectorParameterValue(TEXT("Color"),FLinearColor(.075f,.058f,.044f));Charred=M;}
        }
    }
    const TWeakObjectPtr<UStaticMesh> Key(Mesh);
    auto* Batch=Buckets.FindRef(Key).Get();
    if(!Batch){
        Batch=NewObject<UInstancedStaticMeshComponent>(A,NAME_None,RF_Transient);
        Batch->SetupAttachment(A->GetRootComponent());Batch->SetMobility(EComponentMobility::Movable);
        Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);Batch->SetCollisionResponseToAllChannels(ECR_Ignore);
        Batch->SetGenerateOverlapEvents(false);Batch->SetCanEverAffectNavigation(false);Batch->SetCastShadow(false);
        Batch->SetStaticMesh(Mesh);Batch->PrimaryComponentTick.bCanEverTick=false;
        if(auto* M=Charred.Get())for(int32 I=0;I<FMath::Max(1,Batch->GetNumMaterials());++I)Batch->SetMaterial(I,M);
        A->AddInstanceComponent(Batch);Batch->RegisterComponent();Buckets.Add(Key,Batch);
    }
    const double K=FCShilnaFigureScale::VisualForMap(S.Group,S.Local);
    const FQuat Q(FRotator(-4.,S.ArtYaw,(S.Id&1)?9.:-9.));
    const FBox BB=Mesh->GetBoundingBox().TransformBy(FTransform(Q,FVector::ZeroVector,FVector(K)).ToMatrixWithScale());
    const FVector Mid=BB.GetCenter();
    const FVector Anchor=S.Floor-FVector(Mid.X,Mid.Y,BB.Min.Z+.10*BB.GetSize().Z);
    if(Batch->AddInstance(FTransform(Q,Anchor,FVector(K)),true)==INDEX_NONE)return false;
    Drawn.Add(S.Id);return true;
}
void FCVehicleWreckArt::Clear(){
    if(AActor* A=Canvas.Get())A->Destroy();
    Canvas.Reset();Charred.Reset();Buckets.Reset();Drawn.Reset();Undiscovered.Reset();NextSurvey=0.;
}
