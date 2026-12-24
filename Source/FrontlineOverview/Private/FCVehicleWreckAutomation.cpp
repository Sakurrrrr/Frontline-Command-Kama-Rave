#if WITH_DEV_AUTOMATION_TESTS
#include "FCVehicleWreckArt.h"
#include "FCShilnaLan.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Components/InstancedStaticMeshComponent.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCShilnaPersistentWreck,"Frontline.Shilna.Presentation.PersistentVehicleWrecks",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FFCShilnaPersistentWreck::RunTest(const FString&){
    auto* Pkg=CreatePackage(*FString::Printf(TEXT("/Temp/FCWreck_%s/ShilnaMatchPlus"),*FGuid::NewGuid().ToString(EGuidFormats::Digits)));
    UWorld* W=UWorld::CreateWorld(EWorldType::Game,false,FName(TEXT("ShilnaMatchPlus")),Pkg);
    if(!TestNotNull(TEXT("transient match world"),W))return false;
    ON_SCOPE_EXIT { W->DestroyWorld(false); };
    auto* PC=W->SpawnActor<AFCLanController>();if(!TestNotNull(TEXT("local view"),PC))return false;PC->SetAsLocalPlayerController();
    FFCLanWreck D;D.Id=12;D.Group=0;D.Kind=1;D.X=9;D.Y=11;D.Yaw=45;
    FFCLanWreck E=D;E.Id=13;E.X=60;FFCLanWreck Foot=D;Foot.Id=14;Foot.Kind=3;
    PC->BoardView.Round=1;
    PC->ClientWreckBatch_Implementation(1,{D,E,Foot,D});PC->UpdateWreckScenery();
    auto S=PC->WreckScenery;
    if(!S.IsValid()||!TestEqual(TEXT("same-id duplicate and infantry filtered"),S->Count(),2))return false;
    TestEqual(TEXT("two wrecks share single draw component"),S->Groups(),1);
    auto* Display=S->DisplayActor();if(!TestNotNull(TEXT("separate cosmetic canvas"),Display))return false;
    auto* Mesh=Display->FindComponentByClass<UInstancedStaticMeshComponent>();if(!TestNotNull(TEXT("registered wreck mesh"),Mesh))return false;
    TestTrue(TEXT("no actor tick, collision, nav or networking"),!Display->IsActorTickEnabled()&&!Display->GetActorEnableCollision()&&!Display->GetIsReplicated()&&Mesh->GetCollisionEnabled()==ECollisionEnabled::NoCollision&&!Mesh->CanEverAffectNavigation());
    TestEqual(TEXT("two static instances"),Mesh->GetInstanceCount(),2);
    TestTrue(TEXT("no addition to live models, selection or board pieces"),PC->Models.IsEmpty()&&PC->Selected.IsEmpty()&&PC->BoardView.Pieces.IsEmpty());
    const auto Grounded=[&](UInstancedStaticMeshComponent* C,int32 I,double X,double Y,double GroundZ){
        FTransform T;if(!IsValid(C)||!C->GetStaticMesh()||!C->GetInstanceTransform(I,T,true)||!T.IsValid())return false;
        const FBox BB=C->GetStaticMesh()->GetBoundingBox().TransformBy(T.ToMatrixWithScale());
        const auto Center=BB.GetCenter();
        return FMath::Abs(Center.X-X)<.01&&FMath::Abs(Center.Y-Y)<.01&&
               FMath::Abs(BB.Min.Z+.10*BB.GetSize().Z-GroundZ)<.01;
    };
    TestTrue(TEXT("ground vehicle visual rests at original XY and terrain Z"),Grounded(Mesh,0,D.X,D.Y,0.));
    FCVehicleWreckArt Air;
    TestTrue(TEXT("aircraft produces grounded wreck"),Air.Add(*PC,{21,0,18,FVector(23.,31.,17.),42.}));
    if(auto* A=Air.DisplayActor())TestTrue(TEXT("aircraft, not at flying height"),Grounded(A->FindComponentByClass<UInstancedStaticMeshComponent>(),0,23.,31.,17.));
    Air.Clear();
    PC->UpdateModels(.1f);TestEqual(TEXT("empty live list does not remove scenery"),S->Count(),2);
    PC->ClientWreckBatch_Implementation(2,{D});PC->UpdateWreckScenery();TestEqual(TEXT("future round received before view not shown yet"),S->Count(),2);
    PC->BoardView.Round=2;PC->UpdateWreckScenery();TestTrue(TEXT("rematch frees previous scene and accepts reused id"),S->Count()==0&&PC->WreckScenery&&PC->WreckScenery->Count()==1);
    PC->ClientWreckBatch_Implementation(1,{E});PC->UpdateWreckScenery();TestEqual(TEXT("delayed old round rejected"),PC->WreckScenery->Count(),1);
    auto* Next=PC->WreckScenery->DisplayActor();PC->WreckScenery->Clear();TestTrue(TEXT("explicit teardown removes actor"),!IsValid(Next)||Next->IsActorBeingDestroyed());
    return !HasAnyErrors();
}
#endif
