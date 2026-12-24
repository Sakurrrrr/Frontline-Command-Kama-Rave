#include "FCFullPortUnits.h"
#include "FCSoloSquadArt.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCSoloSquadInstanceTest,"Frontline.Solo.InfantrySquadArt",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FFCSoloSquadInstanceTest::RunTest(const FString&)
{
    auto* W=UWorld::CreateWorld(EWorldType::Game,false,FName(TEXT("FCCosmeticSquadWorld")));
    if(!TestNotNull(TEXT("Transient game world"),W))return false;
    auto* U=W->SpawnActor<AFCFullPortUnit>();
    if(!U){W->DestroyWorld(false);AddError(TEXT("Missing visual actor"));return false;}
    U->Configure(9,EFCFullPortSide::Player,EFCFullPortRole::Scout,nullptr);
    auto* Root=U->GetRootComponent();
    auto Check=[&](int32 Count,bool Near){
        int32 Actors=0;
        for(TActorIterator<AFCFullPortUnit> T(W);T;++T)++Actors;
        TestEqual(TEXT("One logical actor in the fixture"),Actors,1);
        TArray<UInstancedStaticMeshComponent*> Batch;U->GetComponents<UInstancedStaticMeshComponent>(Batch);
        int32 Total=0,Visible=0,People=Count>0?1:0;
        for(auto* C:Batch)if(IsValid(C)&&C->ComponentHasTag(TEXT("Frontline.CosmeticSquad"))){
            ++Total;
            TestEqual(TEXT("Only duplicate bodies/legs, no off-by-one"),C->GetInstanceCount(),Count-1);
            TestTrue(TEXT("Render instance collision/nav disabled"),C->GetCollisionEnabled()==ECollisionEnabled::NoCollision&&!C->CanEverAffectNavigation());
            TestTrue(TEXT("Same actor owns attached render parts"),C->GetOwner()==U&&C->GetAttachParent()!=nullptr);
            if(C->ShouldRender()){
                ++Visible;
                if(C->ComponentHasTag(TEXT("Frontline.SquadCombined"))||C->ComponentHasTag(TEXT("Frontline.SquadBodies")))People+=C->GetInstanceCount();
            }
        }
        TestEqual(TEXT("Visible full figures including lead"),People,Count);
        TestEqual(TEXT("Expected combined/three split batches, not separate actors"),Total,Count?4:0);
        TestEqual(TEXT("One combined or three split visible batches"),Visible,Count?(Near?3:1):0);
        TestEqual(TEXT("Reported actual figure count"),U->GetCosmeticInfantryCount(),Count);
        TestTrue(TEXT("Same root and logical token"),U->GetRootComponent()==Root&&U->GetUnitId()==9);
    };
    for(int32 Local:{3,4,5,27,28,29}){
        if(!TestTrue(TEXT("Original foot art bound"),U->ApplyRustUnitAppearance(0,Local)))break;
        const int32 Count=FCSoloSquadArt::Count(0,Local);
        Check(Count,true);
        U->ApplyDecorativeDetailFromView(100000.,true);Check(Count,false);
        U->ApplyDecorativeDetailFromView(1.,false);Check(Count,true);
        U->SetActorHiddenInGame(true);U->Tick(.1f);
        TestTrue(TEXT("Seat/visibility flag covers all actor-owned batches"),U->IsHidden());
        TArray<UInstancedStaticMeshComponent*> Hidden;U->GetComponents<UInstancedStaticMeshComponent>(Hidden);
        for(auto* Component:Hidden)if(Component->ComponentHasTag(TEXT("Frontline.CosmeticSquad")))
            TestFalse(TEXT("Owner hidden flag suppresses each render batch"),Component->ShouldRender());
        U->SetActorHiddenInGame(false);U->Tick(.1f);Check(Count,true);
    }
    TestTrue(TEXT("Switch back to a different known non-foot appearance"),U->ApplyRustUnitAppearance(0,18));
    Check(0,false);
    TestTrue(TEXT("No duplicate logical actor or orders introduced"),!U->HasMoveOrder());
    W->DestroyWorld(false);return !HasAnyErrors();
}
#endif
