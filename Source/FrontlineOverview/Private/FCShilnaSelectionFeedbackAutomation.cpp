#include "FCFullPortUnits.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCShilnaSelectionFeedback,"Frontline.Shilna.Selection.NoGroundDisc",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FFCShilnaSelectionFeedback::RunTest(const FString&)
{
    auto* W=UWorld::CreateWorld(EWorldType::Game,false,FName(TEXT("ShilnaSelectionAudit")));
    if(!TestNotNull(TEXT("Transient game world"),W))return false;
    ON_SCOPE_EXIT { W->DestroyWorld(false); };
    auto* U=W->SpawnActor<AFCFullPortUnit>(AFCFullPortUnit::StaticClass(),FVector(0,0,50),FRotator::ZeroRotator);
    if(!TestNotNull(TEXT("Fixture unit"),U))return false;
    U->Configure(1,EFCFullPortSide::Player,EFCFullPortRole::Scout,nullptr);
    auto* Disc=Cast<UStaticMeshComponent>(U->GetDefaultSubobjectByName(TEXT("UnitSelection")));
    auto* Model=Cast<UStaticMeshComponent>(U->GetDefaultSubobjectByName(TEXT("UnitModel")));
    if(!TestNotNull(TEXT("Legacy marker"),Disc)||!TestNotNull(TEXT("Model"),Model))return false;
    U->SetSelected(true);
    TestTrue(TEXT("Normal-sized boards retain their marker"),Disc->IsVisible());
    U->ConfigureShilnaPresentation(0.);
    TestFalse(TEXT("Selecting before terrain configuration cannot leave a floor"),Disc->IsVisible());
    U->SetSelected(false);
    U->SetSelected(true);
    TestTrue(TEXT("Selection state remains active"),U->IsSelected());
    TestFalse(TEXT("Selecting in miniature Shilna never displays the solid surface"),Disc->IsVisible());
    TestTrue(TEXT("Anchor sits at the rendered model center"),U->GetSelectionAnchor().Equals(Model->Bounds.Origin,.01));
    U->SetSelected(false);
    TestFalse(TEXT("Deselecting clears state and leaves geometry hidden"),U->IsSelected()||Disc->IsVisible());
    return !HasAnyErrors();
}
#endif
