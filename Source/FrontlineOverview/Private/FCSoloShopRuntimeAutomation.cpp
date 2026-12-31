#include "FCOverview.h"
#include "FCInfantryTransportCatalog.h"
#include "FCLocalSession.h"
#include "Engine/GameInstance.h"
#include "FCFullPortUnits.h"
#include "FCObjectiveLoopComponent.h"
#include "FCRustSoloDefaults.h"
#include "Components/BoxComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCSoloShopRuntimeAudit,"Frontline.Solo.NativeShopTransaction",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFCSoloShopRuntimeAudit::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false,FName(TEXT("FCSoloShopTransactionAudit")));
    if(!TestNotNull(TEXT("Transient board world"),World))return false;
    ON_SCOPE_EXIT {World->DestroyWorld(false);};
    auto* First=World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(),FVector(-1300,0,0),FRotator::ZeroRotator);
    auto* Second=World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(),FVector(1300,0,0),FRotator(0,180,0));
    auto* GM=World->SpawnActor<AFCOverviewGameMode>();
    if(!TestNotNull(TEXT("Native game mode"),GM)||!TestNotNull(TEXT("Player marker"),First)||!TestNotNull(TEXT("AI marker"),Second))return false;
    First->Tags={FName(TEXT("Frontline.Spawn")),FName(TEXT("Frontline.Side.Player"))};
    Second->Tags={FName(TEXT("Frontline.Spawn")),FName(TEXT("Frontline.Side.Opponent"))};
    const auto Defaults=FCRustSoloDefaults::Make();
    FCMatch::Config C;C.StartingReserve=2000;C.DeckSlot=2;C.Rival=6;
    const FCMatch::DeckSnapshot Selected{C.DeckGroup,C.DeckSlot,Defaults.Rows[C.DeckGroup][C.DeckSlot]};
    GM->ParityConfig=C;
    auto* Roster=GM->GetFullPortRoster();
    if(!TestNotNull(TEXT("Board owns native roster"),Roster))return false;
    if(!TestTrue(TEXT("Real ordered opening roster placed"),GM->SelectedDeck.Load(C,Selected)&&
        Roster->StartSelectedRoster(GM->SelectedDeck,false,C.Rival)))return false;
    if(!TestTrue(TEXT("Native scoring prepared but not started"),GM->Rules->PrepareParityMatch({fc::scoring_parity::Mode::Capture,15,1500},6)))return false;
    GM->bSoloTreasuryReady=GM->PrepareSoloTreasury(GM->SoloTreasury);
    if(!TestTrue(TEXT("Rules and actual opening establish shop"),GM->bSoloTreasuryReady&&GM->IsSoloShopAvailable()))return false;
    const auto Cards=GM->GetSoloShopView();
    if(!TestTrue(TEXT("Real catalog and selected deck produce reserve tiles"),Cards.has_value()))return false;
    int32 Id=INDEX_NONE;
    for(const auto& Tab:Cards->Categories)for(const auto& Tile:Tab)if(Tile.BuyEnabled&&Tile.Stock>=2&&!FCFieldOrders::Plane(Tile.Card)&&!FCInfantryTransportCatalog::IsRiderLocal(Tile.Card)){Id=Tile.Card;break;}
    if(!TestTrue(TEXT("An affordable available card exists"),Id!=INDEX_NONE))return false;
    const auto Before=GM->GetSoloShopTile(Id);
    if(!TestTrue(TEXT("Reserve tile lookup"),Before.has_value()))return false;
    const int32 Count=Roster->GetSideUnits(EFCFullPortSide::Player).Num();
    const int32 Budget=GM->GetSoloShopBalance();
    TestTrue(TEXT("Choose a valid entry"),GM->SetSoloReserveEntry(2));
    if(!TestTrue(TEXT("Real native purchase places a model"),GM->PurchaseSoloShopCard(Id)))return false;
    TestEqual(TEXT("One new native figure placed"),Roster->GetSideUnits(EFCFullPortSide::Player).Num(),Count+1);
    TestEqual(TEXT("Purchase charges exact native catalog price"),GM->GetSoloShopBalance(),Budget-Before->Price);
    const auto After=GM->GetSoloShopTile(Id);
    if(!TestTrue(TEXT("Purchased row remains observable"),After.has_value()))return false;
    TestEqual(TEXT("Only one unit of stock consumed"),After->Stock,Before->Stock-1);
    const int32 BudgetAfter=GM->GetSoloShopBalance();
    GM->bFullPortPaused=true;
    TestFalse(TEXT("Paused shop cannot create actors"),GM->PurchaseSoloShopCard(Id));
    TestFalse(TEXT("Paused match rejects a new reserve entry"),GM->SetSoloReserveEntry(0));
    TestEqual(TEXT("Missing, closed, or reconstructed shop need not clear selected entry"),GM->GetSoloReserveEntry(),2);
    GM->bFullPortPaused=false;
    auto* Obstruction=World->SpawnActor<AActor>();
    if(!TestNotNull(TEXT("Synthetic board placement blocker"),Obstruction))return false;
    auto* Block=NewObject<UBoxComponent>(Obstruction);
    Obstruction->SetRootComponent(Block);
    Obstruction->AddInstanceComponent(Block);
    Block->SetBoxExtent(FVector(2500,2500,250));
    Block->SetCollisionObjectType(ECC_WorldStatic);
    Block->SetCollisionResponseToAllChannels(ECR_Block);
    Block->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Block->RegisterComponent();
    Obstruction->SetActorLocation(First->GetActorLocation());
    TestFalse(TEXT("Fully obstructed fixture rejects new purchase"),GM->PurchaseSoloShopCard(Id));
    TestEqual(TEXT("Failed placement cannot debit balance"),GM->GetSoloShopBalance(),BudgetAfter);
    TestEqual(TEXT("Failed placement cannot increase roster"),Roster->GetSideUnits(EFCFullPortSide::Player).Num(),Count+1);
    const auto AfterFail=GM->GetSoloShopTile(Id);
    TestTrue(TEXT("Failed placement cannot consume availability"),AfterFail&&AfterFail->Stock==After->Stock);
    return !HasAnyErrors();
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCSoloMatchFlowAudit,"Frontline.Solo.ReadyToTimedResult",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCSoloMatchFlowAudit::RunTest(const FString&)
{
    auto* W=UWorld::CreateWorld(EWorldType::Game,false,FName(TEXT("FCSoloMatchFlowAudit")));
    if(!TestNotNull(TEXT("Transient board world"),W))return false;
    ON_SCOPE_EXIT {W->DestroyWorld(false);};
    auto* First=W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(),FVector(-1300,0,0),FRotator::ZeroRotator);
    auto* Second=W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(),FVector(1300,0,0),FRotator(0,180,0));
    auto* GM=W->SpawnActor<AFCOverviewGameMode>();
    if(!First||!Second||!GM){AddError(TEXT("Actor preparation failed"));return false;}
    First->Tags={FName(TEXT("Frontline.Spawn")),FName(TEXT("Frontline.Side.Player"))};
    Second->Tags={FName(TEXT("Frontline.Spawn")),FName(TEXT("Frontline.Side.Opponent"))};
    for(int32 I=0;I<3;++I){
        auto* Goal=W->SpawnActor<ATargetPoint>(ATargetPoint::StaticClass(),FVector(0,1200+I*500,0),FRotator::ZeroRotator);
        if(!TestNotNull(TEXT("Static fictional goal"),Goal))return false;
        Goal->Tags={FName(TEXT("Frontline.Objective")),FName(*FString::Printf(TEXT("Frontline.Objective.Index.%d"),I)),
                    FName(TEXT("Frontline.Objective.RadiusCm.300"))};
        GM->FullPortGoals[I]=Goal;
        GM->FullPortGoalRadii[I]=300.f;
    }
    const auto P=FCRustSoloDefaults::Make();
    FCMatch::Config C;C.StartingReserve=1500;C.Human=FCMatch::Side::Teal;C.DeckSlot=2;C.Rival=6;
    const FCMatch::DeckSnapshot Selected{C.DeckGroup,C.DeckSlot,P.Rows[C.DeckGroup][C.DeckSlot]};
    auto* Session=NewObject<UFCMatchSession>(NewObject<UGameInstance>());
    if(!TestTrue(TEXT("HQ receipt persisted into chosen map state"),Session->State.Queue(C,Selected)&&
        Session->State.Enter(FCMatch::Encode(C),FCMatch::Worlds[0].Package)))return false;
    GM->ParityConfig=C;
    if(!TestTrue(TEXT("Runtime uses the exact copied deck"),GM->SelectedDeck.Load(C,Selected)&&
        GM->GetFullPortRoster()->StartSelectedRoster(GM->SelectedDeck,true,C.Rival)))return false;
    auto* Rules=GM->Rules.Get();
    if(!TestTrue(TEXT("Scoring is ready before the player starts"),Rules->PrepareParityMatch({fc::scoring_parity::Mode::Capture,15,1500},6)))return false;
    GM->bSoloTreasuryReady=GM->PrepareSoloTreasury(GM->SoloTreasury);
    if(!TestTrue(TEXT("Actual native initial roster/readiness passed"),GM->bSoloTreasuryReady&&GM->CanConfirmSoloReady()))return false;
    GM->CycleSoloSpeed();
    TestTrue(TEXT("No speed change during deployment"),GM->SoloClock.Rate()==1.0);
    TestFalse(TEXT("Missing session receipt cannot start the match"),GM->ConfirmSelectedReadyWithSession(nullptr));
    TestTrue(TEXT("Bad start left the objective clock ready"),Rules->IsParityReady());
    TestEqual(TEXT("Setup clock displays full match time"),Rules->GetSecondsRemaining(),900);
    GM->AdvanceSoloTreasury(1.f);
    TestEqual(TEXT("Setup earns no income"),GM->GetSoloShopBalance(),1500);
    auto* Deployment=GM->GetFullPortRoster();
    Deployment->SelectAllPlayerUnits();
    const auto Opening=Deployment->GetSelectedUnits();
    TestTrue(TEXT("Selection remains live during preparation"),Deployment->CanAcceptLocalOrders()&&!Opening.IsEmpty());
    if(Opening.IsEmpty())return false;
    const FVector2D ValidPoint(2400.,-1800.);
    TestEqual(TEXT("No normal move in deployment"),Deployment->IssueSelectedMove(ValidPoint,false,false),0);
    TestEqual(TEXT("No march in deployment"),Deployment->IssueSelectedMove(ValidPoint,true,false),0);
    TestEqual(TEXT("No waypoint queue in deployment"),Deployment->IssueSelectedMove(ValidPoint,false,true),0);
    TestEqual(TEXT("Side API cannot bypass deployment"),Deployment->IssueSideMove(EFCFullPortSide::Player,Opening,ValidPoint,true,true),0);
    TestFalse(TEXT("Direct figure API cannot bypass deployment"),Opening[0]->IssueMove(ValidPoint,FCFullPortOrder::Pace::March,true,{}));
    const auto BeforeDeploy=Opening[0]->GetActorLocation();
    FVector PriorCenter;
    TestTrue(TEXT("Selected opening group has a native centroid"),Deployment->GetSelectionCentroid(PriorCenter));
    TArray<FVector> PriorPositions;
    for(const auto* U:Opening)PriorPositions.Add(U->GetActorLocation());
    TestFalse(TEXT("Cannot place in the rival strip"),Deployment->PlaceSelectedDeploymentAt({-2400.,-1800.}));
    TestTrue(TEXT("Rejected placement left the whole group untouched"),Opening[0]->GetActorLocation()==BeforeDeploy);
    TestTrue(TEXT("Teal's chosen side accepts instant placement of the whole friendly group"),Deployment->PlaceSelectedDeploymentAt(ValidPoint));
    FVector Center;
    TestTrue(TEXT("Placement moved the group centre exactly and left no queued orders"),
        Deployment->GetSelectionCentroid(Center)&&FVector2D(Center.X,Center.Y).Equals(ValidPoint,.02)
        &&!Opening.ContainsByPredicate([](const AFCFullPortUnit* U){return U->HasMoveOrder();}));
    for(int32 I=0;I<Opening.Num();++I)
        TestTrue(TEXT("Rigid placement preserves each opening member offset including wide legacy art"),
            (Opening[I]->GetActorLocation()-Center).Equals(PriorPositions[I]-PriorCenter,.02));
    const FVector Offset=Opening[0]->GetActorLocation()-Center;
    auto* Blocker=Deployment->SpawnToken(EFCFullPortSide::Opponent,EFCFullPortRole::Scout,
        {ValidPoint.X+220.+Offset.X,ValidPoint.Y+Offset.Y});
    TestTrue(TEXT("Occupied placement target rejected without moving the group"),
        Blocker&&!Deployment->PlaceSelectedDeploymentAt(ValidPoint+FVector2D(220.,0.))
        &&Deployment->GetSelectionCentroid(Center)&&FVector2D(Center.X,Center.Y).Equals(ValidPoint,.02));
    if(Blocker)Blocker->Destroy();
    if(!TestTrue(TEXT("Actual Ready path applies all choices and starts"),GM->ConfirmSelectedReadyWithSession(Session)))return false;
    TestFalse(TEXT("Instant deployment unavailable after Ready"),Deployment->PlaceSelectedDeploymentAt(ValidPoint));
    TestTrue(TEXT("Normal player movement queues after Ready"),
        Deployment->IssueSelectedMove(ValidPoint+FVector2D(300.,0.),false,false)>0);
    TestTrue(TEXT("Native objective clock is running"),Rules->IsMatchRunning());
    GM->CycleSoloSpeed();
    TestTrue(TEXT("Running match accepts double speed"),GM->SoloClock.Rate()==2.0);
    GM->bFullPortPaused=true;
    TestTrue(TEXT("Paused game mode consumes no time"),GM->SoloSeconds(0.125)==0.0);
    GM->bFullPortPaused=false;
    TestFalse(TEXT("Ready may not be accepted a second time"),GM->ConfirmSelectedReadyWithSession(Session));
    GM->SkirmishAI.AdvanceWithConfig(6.,GM->GetFullPortRoster(),Rules,true,&C);
    TestEqual(TEXT("Paused abstract AI accepts no board orders"),GM->SkirmishAI.GetLastReport().Accepted,0);
    GM->SkirmishAI.AdvanceWithConfig(6.,GM->GetFullPortRoster(),Rules,false,&C);
    const auto& Ai=GM->SkirmishAI.GetLastReport();
    TestTrue(TEXT("Local AI made orders for invented board markers"),Ai.Accepted>0&&Ai.bNativeQueuesMatch);
    TestTrue(TEXT("AI never altered player orders"),Ai.bHumanQueuesUnchanged);
    auto Opponents=GM->GetFullPortRoster()->GetSideUnits(EFCFullPortSide::Opponent);
    const auto Allies=GM->GetFullPortRoster()->GetSideUnits(EFCFullPortSide::Player);
    if(!Allies.IsEmpty()&&!Opponents.IsEmpty())
    {
        auto* Other=Opponents[0];
        const auto Far=Other->GetActorLocation();
        const FVector Near=Allies[0]->GetActorLocation()+FVector(325.,0.,0.);
        Other->SetActorLocation(Near);
        GM->RefreshSoloBoardPresentation();
        TestFalse(TEXT("Nearby fictional figure can be represented in both views"),Other->IsHidden());
        const FVector Away=(Far-Allies[0]->GetActorLocation()).GetSafeNormal2D();
        Other->SetActorLocation(Far+Away*2000.);
        GM->RefreshSoloBoardPresentation();
        TestTrue(TEXT("Distant fictional figure is hidden, including from the minimap"),Other->IsHidden());
        Other->SetActorLocation(Far);
        GM->RefreshSoloBoardPresentation();
    }
    const auto* Ordered=Opponents.FindByPredicate([](const AFCFullPortUnit* U){return IsValid(U)&&U->HasMoveOrder();});
    if(TestNotNull(TEXT("Opponent fixture actor received a board order"),Ordered)){
        auto* Moved=*Ordered;const auto Before=Moved->GetActorLocation();
        Moved->Tick(.05f);
        TestTrue(TEXT("Ordered opponent token moves in native fixture"),!Before.Equals(Moved->GetActorLocation(),.01));
    }
    GM->AdvanceSoloTreasury(1.f);
    TestEqual(TEXT("Actual shop income starts after Ready"),GM->GetSoloShopBalance(),1503);
    for(int32 I=0;I<900;++I)Rules->ConsumeGameTime(1.0);
    TestEqual(TEXT("Actual match clock reached timed result"),Rules->FinishedSeconds(),900);
    TestEqual(TEXT("No objective control remains a tie"),Rules->GetAmberScore(),Rules->GetTealScore());
    TestFalse(TEXT("Finished match cannot make reserve purchases"),GM->IsSoloShopAvailable());
    GM->CycleSoloSpeed();
    TestTrue(TEXT("Cannot cycle after result"),GM->SoloClock.Rate()==2.0);
    TestFalse(TEXT("Finished match cannot return to Ready"),GM->CanConfirmSoloReady());
    // The same native Ready routine and fictional marker rules must also reach both score outcomes.
    const auto FindHQ=[&](EFCFullPortSide Side)->AFCFullPortUnit*{
        for(auto* U:GM->GetFullPortRoster()->GetSideUnits(Side))if(IsValid(U)&&U->GetBoardCardId()==48)return U;
        return nullptr;
    };
    auto* Human=FindHQ(EFCFullPortSide::Player);auto* Rival=FindHQ(EFCFullPortSide::Opponent);
    if(!TestNotNull(TEXT("Separate player headquarters figure"),Human)||!TestNotNull(TEXT("Separate AI headquarters figure"),Rival))return false;
    const auto H=Human->GetActorLocation(),R=Rival->GetActorLocation(),Marker=GM->FullPortGoals[2]->GetActorLocation();
    for(bool bHumanOccupies:{true,false})
    {
        Rules->ResetMatch();
        FCSoloTreasury::State Fresh;
        if(!TestTrue(TEXT("Normal opening buys fresh stock for next match"),GM->PrepareSoloTreasury(Fresh)))return false;
        GM->SoloTreasury=MoveTemp(Fresh);
        GM->bSoloTreasuryReady=true;
        Human->SetActorLocation(bHumanOccupies?Marker:H);
        Rival->SetActorLocation(bHumanOccupies?R:Marker);
        if(!TestTrue(TEXT("Ready starts next synthetic match"),GM->ConfirmSelectedReadyWithSession(Session)))return false;
        TestTrue(TEXT("New Ready resets the previous rate"),GM->SoloClock.Rate()==1.0&&GM->SoloSeconds(0.125)==0.125);
        GM->CycleSoloSpeed();
        int32 Step=0;
        for(;Step<900&&Rules->IsMatchRunning();++Step)Rules->ConsumeGameTime(1.0);
        TestTrue(TEXT("Native score limit finishes before timeout"),Step<900&&Rules->FinishedSeconds()==Step&&Rules->GetSecondsRemaining()>0);
        const auto ExpectedTeam=bHumanOccupies?EFCObjectiveSide::Teal:EFCObjectiveSide::Amber;
        const auto ExpectedOutcome=bHumanOccupies?fc::scoring_parity::Outcome::Teal:fc::scoring_parity::Outcome::Amber;
        TestTrue(TEXT("Owning team at threshold is distinct from human role"),Rules->GetBoardControlOwner(2)==ExpectedTeam);
        TestTrue(TEXT("Native result team is correct on both sides"),Rules->ParityScore.snapshot().outcome==ExpectedOutcome);
        TestEqual(TEXT("Score goal reached on the proper scoreboard column"),
                  bHumanOccupies?Rules->GetTealScore():Rules->GetAmberScore(),1500);
        TestEqual(TEXT("Other side received no free score"),bHumanOccupies?Rules->GetAmberScore():Rules->GetTealScore(),0);
        TestFalse(TEXT("No purchases after either finished result"),GM->IsSoloShopAvailable());
    }
    return !HasAnyErrors();
}

#endif
