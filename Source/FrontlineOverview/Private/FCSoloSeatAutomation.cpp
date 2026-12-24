#include "FCOverview.h"
#include "FCFullPortUnits.h"
#include "FCObjectiveLoopComponent.h"
#include "FCRustSoloDefaults.h"
#include "Engine/StaticMeshActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCSoloSeatRuntimeAudit,"Frontline.Solo.TokenSeats",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCSoloSeatRuntimeAudit::RunTest(const FString&)
{
    auto* W=UWorld::CreateWorld(EWorldType::Game,false,FName(TEXT("FCSoloSeatAudit")));
    if(!TestNotNull(TEXT("Transient solo board"),W))return false;
    ON_SCOPE_EXIT { W->DestroyWorld(false); };
    auto* L=W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(),FVector(-1300,0,0),FRotator::ZeroRotator);
    auto* R=W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(),FVector(1300,0,0),FRotator(0,180,0));
    auto* G=W->SpawnActor<AFCOverviewGameMode>();
    if(!G || !R || !L)return false;
    L->Tags={FName(TEXT("Frontline.Spawn")),FName(TEXT("Frontline.Side.Player"))};
    R->Tags={FName(TEXT("Frontline.Spawn")),FName(TEXT("Frontline.Side.Opponent"))};
    FCMatch::Config C; C.DeckGroup=0;C.DeckSlot=2;C.Rival=6; G->ParityConfig=C;
    const auto Def=FCRustSoloDefaults::Make();
    const FCMatch::DeckSnapshot Selected{0,2,Def.Rows[0][2]};
    auto* B=G->GetFullPortRoster(); FCMatch::RuntimeDeck D;
    if(!B||!D.Load(C,Selected)||!B->StartSelectedRoster(D,false,C.Rival))return false;
    if(!G->Rules->PrepareParityMatch({fc::scoring_parity::Mode::Capture,15,1500},6)||!G->Rules->StartMatch())return false;
    auto* P=B->SpawnToken(EFCFullPortSide::Player,EFCFullPortRole::Scout,{2100,1800},0.f);
    auto* Bus=B->SpawnToken(EFCFullPortSide::Player,EFCFullPortRole::Carrier,{2100,1800},0.f);
    if(!P||!Bus)return false;
    P->BindBoardCard(3);Bus->BindBoardCard(15);
    if(!TestTrue(TEXT("Seat fixture uses an original foot squad"),P->ApplyRustUnitAppearance(0,3)&&P->HasNativeFootParts()))return false;
    const auto CountRenderedMembers=[](AFCFullPortUnit* Unit){
        if(!IsValid(Unit)||Unit->IsHidden())return 0;
        int32 People=1;
        TArray<UInstancedStaticMeshComponent*> Batches;Unit->GetComponents<UInstancedStaticMeshComponent>(Batches);
        for(auto* Component:Batches)if(Component->ShouldRender()&&
            (Component->ComponentHasTag(TEXT("Frontline.SquadCombined"))||Component->ComponentHasTag(TEXT("Frontline.SquadBodies"))))
            People+=Component->GetInstanceCount();
        return People;
    };
    const int32 Rendered=10;
    TestEqual(TEXT("Near seat fixture shows 10 original infantry figures"),CountRenderedMembers(P),Rendered);
    P->ApplyDecorativeDetailFromView(100000.,true);
    TestEqual(TEXT("Far seat fixture retains all people"),CountRenderedMembers(P),Rendered);
    B->ClearSelection();B->Selected.Add(P->GetUnitId());B->RefreshSelection();B->StoreControlGroup(2);
    B->SelectAllPlayerUnits();B->StoreControlGroup(0);
    const int32 Count=B->GetSideUnits(EFCFullPortSide::Player).Num();
    // Exercise the same provisional/publication seam used by purchases, with no ledger writes.
    const int32 BeforeId=B->NextUnitId;
    AFCFullPortUnit* PaidRider=nullptr;
    AFCFullPortUnit* PaidCarrier=nullptr;
    bool SawProvisional=false;
    const auto ObserveProvisional=[&](AFCFullPortUnit* Rider,AFCFullPortUnit* Carrier)
    {
        const auto Live=B->GetSideUnits(EFCFullPortSide::Player);
        SawProvisional=IsValid(Rider)&&IsValid(Carrier)&&Rider->IsHidden()&&Carrier->IsHidden()&&
            !Rider->GetActorEnableCollision()&&!Carrier->GetActorEnableCollision()&&
            Rider->GetUnitId()==BeforeId&&Carrier->GetUnitId()==BeforeId+1&&
            !Live.Contains(Rider)&&!Live.Contains(Carrier)&&
            !B->SoloSeats.Find(BeforeId)&&!B->SoloSeats.Find(BeforeId+1);
        return SawProvisional;
    };
    TestFalse(TEXT("Pair ledger veto publishes neither actor"),B->SpawnSelectedReinforcementPair(
        3,15,0,EFCFullPortSide::Player,1,false,[&](AFCFullPortUnit* Rider,AFCFullPortUnit* Carrier)
        { ObserveProvisional(Rider,Carrier);return false; },PaidRider,PaidCarrier));
    TestTrue(TEXT("Veto sees real hidden provisional actors, no ID allocated and no roster/seat mutation"),
        SawProvisional&&!PaidRider&&!PaidCarrier&&B->NextUnitId==BeforeId&&
        B->GetSideUnits(EFCFullPortSide::Player).Num()==Count&&!B->SoloSeats.Find(BeforeId));
    SawProvisional=false;
    TestFalse(TEXT("Supplemental manual-only card cannot enter the included-pair transaction"),B->SpawnSelectedReinforcementPair(
        3,63,0,EFCFullPortSide::Player,1,false,ObserveProvisional,PaidRider,PaidCarrier));
    TestFalse(TEXT("Incompatible pair never invokes the callback"),SawProvisional);
    if(!TestTrue(TEXT("Approved pair publishes real rider and carrier"),B->SpawnSelectedReinforcementPair(
        3,15,0,EFCFullPortSide::Player,1,false,ObserveProvisional,PaidRider,PaidCarrier)))return false;
    TestTrue(TEXT("One visible, selectable board figure; all squad art remains hidden inside"),
        SawProvisional&&PaidRider&&PaidCarrier&&!PaidRider->IsIncludedTransportCompanion()&&
        PaidCarrier->IsIncludedTransportCompanion()&&B->IsSeatedFigure(PaidRider)&&
        !B->IsVisibleOnBoard(PaidRider)&&B->IsVisibleOnBoard(PaidCarrier)&&
        !PaidRider->IsActorTickEnabled()&&PaidCarrier->GetActorEnableCollision()&&
        !PaidRider->GetActorEnableCollision()&&CountRenderedMembers(PaidRider)==0&&
        B->CountSideInRadius(EFCFullPortSide::Player,PaidCarrier->GetActorLocation(),5.f)==1);
    B->SelectAllPlayerUnits();
    TestTrue(TEXT("Existing selection includes the real carrier, never its passenger"),
        B->GetSelectedUnits().Contains(PaidCarrier)&&!B->GetSelectedUnits().Contains(PaidRider));
    B->ClearSelection();B->Selected.Add(PaidCarrier->GetUnitId());B->RefreshSelection();B->UnloadSelectedSeats();
    TestTrue(TEXT("Normal player unload presents the rider once without selecting it"),
        B->IsVisibleOnBoard(PaidRider)&&PaidRider->GetActorEnableCollision()&&!PaidRider->IsSelected()&&
        FVector::DistSquared2D(PaidRider->GetActorLocation(),PaidCarrier->GetActorLocation())>25.);
    PaidRider->Destroy();PaidCarrier->Destroy();B->AdvanceSoloSeats();
    B->RecallControlGroup(0);

    AFCFullPortUnit* RivalRider=nullptr;
    AFCFullPortUnit* RivalCarrier=nullptr;
    const auto AcceptPair=[](AFCFullPortUnit*,AFCFullPortUnit*){return true;};
    if(!TestTrue(TEXT("Opponent gets an actual automatic included seat pair"),B->SpawnSelectedReinforcementPair(
        3,15,0,EFCFullPortSide::Opponent,1,false,AcceptPair,RivalRider,RivalCarrier)))return false;
    RivalCarrier->SetActorLocation(FVector(B->RivalDeckSpawnXY.X,B->RivalDeckSpawnXY.Y,RivalCarrier->GetActorLocation().Z));
    B->AdvanceSoloSeats();
    TestTrue(TEXT("Rival remains aboard in its rear strip, with neither collision nor visible ghost"),
        B->IsSeatedFigure(RivalRider)&&!B->IsVisibleOnBoard(RivalRider)&&!RivalRider->GetActorEnableCollision());
    RivalCarrier->SetActorLocation(FVector(0,0,RivalCarrier->GetActorLocation().Z));
    B->NextOpponentSeatReleaseAt=-1.;
    B->AdvanceSoloSeats();
    const auto RivalRelease=RivalRider->GetActorLocation();
    TestTrue(TEXT("Crossing rear edge dismounts on a separate tile without bypassing fog"),
        !B->IsSeatedFigure(RivalRider)&&RivalRider->GetActorEnableCollision()&&RivalRider->IsHidden()&&
        FVector::DistSquared2D(RivalRelease,RivalCarrier->GetActorLocation())>25.);
    TestFalse(TEXT("Carrier cannot auto-release the same passenger twice"),B->TryReleaseOpponentCompanion(RivalCarrier));
    RivalCarrier->Destroy();B->AdvanceSoloSeats();
    TestTrue(TEXT("Retiring an empty companion does not relocate the released rider"),
        IsValid(RivalRider)&&RivalRider->GetActorLocation().Equals(RivalRelease,.01));
    RivalRider->Destroy();B->AdvanceSoloSeats();

    if(!TestTrue(TEXT("Second rival pair for occupied carrier teardown"),B->SpawnSelectedReinforcementPair(
        3,15,0,EFCFullPortSide::Opponent,1,false,AcceptPair,RivalRider,RivalCarrier)))return false;
    const auto DeathCarrierId=static_cast<unsigned>(RivalCarrier->GetUnitId());
    RivalCarrier->Destroy();B->AdvanceSoloSeats();
    TestTrue(TEXT("Retiring an occupied companion clears seat state and safely hides its released enemy figure until fog refresh"),
        IsValid(RivalRider)&&!B->IsSeatedFigure(RivalRider)&&RivalRider->GetActorEnableCollision()&&RivalRider->IsHidden()&&
        !B->SoloSeats.Find(DeathCarrierId)&&!B->SoloSeats.SeatTakenBy(DeathCarrierId));
    RivalRider->Destroy();B->AdvanceSoloSeats();

    TestTrue(TEXT("Local input action accepts this pair"),B->RequestSoloBoarding(P,Bus));
    TestTrue(TEXT("Figure stays owned but hides and loses collision"),B->IsSeatedFigure(P)&&P->IsHidden()&&!P->GetActorEnableCollision());
    TestEqual(TEXT("Boarding is not removal"),B->GetSideUnits(EFCFullPortSide::Player).Num(),Count);
    TestEqual(TEXT("Boarding hides all original squad figures"),CountRenderedMembers(P),0);
    TestTrue(TEXT("Boarding keeps selection intent"),B->Selected.Contains(P->GetUnitId()));
    B->RecallControlGroup(0);
    TestTrue(TEXT("Recall remembers the rider and enables only free figures"),
        B->Selected.Contains(P->GetUnitId())&&!B->GetSelectedUnits().Contains(P)&&!P->IsSelected());
    B->StoreControlGroup(1);
    TestEqual(TEXT("Only one piece occupies the tile"),B->CountSideInRadius(EFCFullPortSide::Player,Bus->GetActorLocation(),5.f),1);
    Bus->SetActorLocation(FVector(2300,1900,Bus->GetActorLocation().Z));B->AdvanceSoloSeats();
    TestTrue(TEXT("Hidden rider follows carrier"),P->GetActorLocation().Equals(Bus->GetActorLocation(),.01f));
    B->UnloadSelectedSeats();
    TestTrue(TEXT("Release restores collision, visibility and coordinates"),!B->IsSeatedFigure(P)&&!P->IsHidden()&&P->GetActorEnableCollision()&&!P->GetActorLocation().Equals(Bus->GetActorLocation(),.01f));
    TestTrue(TEXT("The current group reactivates the released rider immediately"),B->GetSelectedUnits().Contains(P)&&P->IsSelected());
    TestEqual(TEXT("Release restores full far-view squad visibility"),CountRenderedMembers(P),Rendered);
    P->ApplyDecorativeDetailFromView(1.,false);
    TestEqual(TEXT("Release restores full near-view squad visibility"),CountRenderedMembers(P),Rendered);
    P->SetActorLocation(Bus->GetActorLocation());TestTrue(TEXT("Can board again"),B->RequestSoloBoarding(P,Bus));
    B->ClearSelection();B->Selected.Add(Bus->GetUnitId());B->RefreshSelection();B->UnloadSelectedSeats();
    TestFalse(TEXT("An explicit selection replacement stays in effect after release"),B->GetSelectedUnits().Contains(P)||P->IsSelected());
    B->RecallControlGroup(1);
    TestTrue(TEXT("A group stored while the rider was hidden retains the same rider"),B->GetSelectedUnits().Contains(P)&&P->IsSelected());
    P->SetActorLocation(Bus->GetActorLocation());TestTrue(TEXT("Can board for a rider-only active group"),B->RequestSoloBoarding(P,Bus));
    B->RecallControlGroup(2);
    TestEqual(TEXT("An all-hidden group has no active figure"),B->GetSelectedCount(),0);
    Bus->Destroy();B->AdvanceSoloSeats();
    TestTrue(TEXT("Retired carrier releases the still-requested rider"),
        IsValid(P)&&!B->IsSeatedFigure(P)&&!P->IsHidden()&&P->IsSelected()&&B->GetSelectedCount()==1);
    return !HasAnyErrors();
}
#endif
