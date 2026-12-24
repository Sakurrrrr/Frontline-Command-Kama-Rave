#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "FCObjectiveLoopComponent.h"
#include "FCOverview.h"
#include "UObject/Package.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCObjectiveRulesAdapterSmoke,"Frontline.Objectives.Adapter",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCObjectiveRulesAdapterSmoke::RunTest(const FString& Parameters){
    (void)Parameters;
    auto* CDO=GetMutableDefault<AFCOverviewGameMode>();
    if (!TestNotNull(TEXT("GameMode has the native ObjectiveLoop default component"),
             Cast<UFCObjectiveLoopComponent>(CDO->GetDefaultSubobjectByName(TEXT("ObjectiveLoop"))))) return false;
    auto* C=NewObject<UFCObjectiveLoopComponent>(GetTransientPackage());
    C->ObjectiveCount=1; C->CaptureSeconds=2; C->ScoreGoal=2; C->TimeLimit=8;
    TestTrue(TEXT("explicit start"),C->StartMatch());
    TestTrue(TEXT("start only once"),!C->StartMatch());
    TestTrue(TEXT("presence for valid objective"), C->SetObjectivePresence(0,true,false));
    C->ConsumeGameTime(0.25);
    TestEqual(TEXT("fraction stays in accumulator"),C->GetSecondsRemaining(),8);
    C->ConsumeGameTime(0.75); TestEqual(TEXT("one capture tick"),C->GetCaptureProgressSeconds(0),1);
    C->ConsumeGameTime(1.0); TestTrue(TEXT("ownership changed"),C->GetOwnerOfObjective(0)==EFCObjectiveSide::Amber);
    TestEqual(TEXT("capture instant pays no points"),C->GetAmberScore(),0);
    C->ConsumeGameTime(2.0); TestEqual(TEXT("held two seconds"),C->GetAmberScore(),2);
    TestTrue(TEXT("finished"),!C->IsMatchRunning());
    C->ConsumeGameTime(10.0); TestEqual(TEXT("finished clock frozen"),C->GetSecondsRemaining(),4);
    TestEqual(TEXT("Legacy elapsed"),C->FinishedSeconds(),4);
    C->ResetMatch(); TestEqual(TEXT("reset score"),C->GetAmberScore(),0);
    TestTrue(TEXT("restart"),C->StartMatch());

    TestEqual(TEXT("Restart hides previous clock"),C->FinishedSeconds(),INDEX_NONE);
    int32 A=INDEX_NONE, T=INDEX_NONE;
    TestFalse(TEXT("No ownership while running"),C->TryFinalOwnership(A,T));

    // The first two fictional markers pay 2+3 after the capture tick.
    auto* ShortMatch=NewObject<UFCObjectiveLoopComponent>(GetTransientPackage());
    ShortMatch->ObjectiveCount=3;
    using FMode=fc::scoring_parity::Mode;
    if(!TestTrue(TEXT("Short capture setup"),ShortMatch->PrepareParityMatch({FMode::Capture,15,1500},1) && ShortMatch->StartMatch()))return false;
    ShortMatch->SetObjectivePresence(0,true,false);
    ShortMatch->SetObjectivePresence(1,true,false);
    for(int32 I=0;I<301;++I) ShortMatch->ConsumeGameTime(1.0);
    TestEqual(TEXT("Early finish elapsed"),ShortMatch->FinishedSeconds(),301);
    TestEqual(TEXT("Remaining is distinct"),ShortMatch->GetSecondsRemaining(),599);
    TestEqual(TEXT("Goal reached"),ShortMatch->GetAmberScore(),1500);
    TestTrue(TEXT("Final ownership available"),ShortMatch->TryFinalOwnership(A,T));
    TestEqual(TEXT("Two amber markers"),A,2);
    TestEqual(TEXT("Neutral marker excluded"),T,0);

    auto* DrawMatch=NewObject<UFCObjectiveLoopComponent>(GetTransientPackage());
    DrawMatch->ObjectiveCount=3;
    if(!TestTrue(TEXT("Timed capture setup"),DrawMatch->PrepareParityMatch({FMode::Capture,15,5000},1) && DrawMatch->StartMatch()))return false;
    DrawMatch->SetObjectivePresence(1,true,false);
    DrawMatch->SetObjectivePresence(2,false,true);
    for(int32 I=0;I<900;++I) DrawMatch->ConsumeGameTime(1.0);
    TestEqual(TEXT("Time limit elapsed"),DrawMatch->FinishedSeconds(),900);
    TestEqual(TEXT("Draw"),DrawMatch->GetAmberScore(),DrawMatch->GetTealScore());
    TestEqual(TEXT("Both paid 3 for 899 seconds"),DrawMatch->GetTealScore(),2697);
    TestTrue(TEXT("Draw ownership available"),DrawMatch->TryFinalOwnership(A,T));
    TestEqual(TEXT("Draw amber"),A,1);
    TestEqual(TEXT("Draw teal"),T,1);

    DrawMatch->ResetMatch();
    if(!TestTrue(TEXT("Full match restart"),DrawMatch->StartMatch()))return false;
    DrawMatch->SetObjectivePresence(0,false,true);
    for(int32 I=0;I<900;++I) DrawMatch->ConsumeGameTime(1.0);
    TestEqual(TEXT("Timed victory elapsed"),DrawMatch->FinishedSeconds(),900);
    TestEqual(TEXT("Timed victory teal score"),DrawMatch->GetTealScore(),1798);
    TestEqual(TEXT("No score retained"),DrawMatch->GetAmberScore(),0);
    TestTrue(TEXT("Final zone ownership after restart"),DrawMatch->TryFinalOwnership(A,T));
    TestEqual(TEXT("No retained amber zones"),A,0);
    TestEqual(TEXT("Single teal zone"),T,1);

    auto* BoardOnly=NewObject<UFCObjectiveLoopComponent>(GetTransientPackage());
    if(!TestTrue(TEXT("Destruction HUD control timing fixture"),BoardOnly->PrepareParityMatch({FMode::Destruction,15,1500},6)&&BoardOnly->StartMatch()))return false;
    BoardOnly->SetObjectivePresence(0,true,false);
    BoardOnly->ConsumeGameTime(2.0);
    TestEqual(TEXT("Income control progress may be shown in Destruction"),BoardOnly->GetBoardControlProgress(0),2);
    TestEqual(TEXT("Capture-score progress is still excluded"),BoardOnly->GetCaptureProgressSeconds(0),0);
    TestEqual(TEXT("Caption progress awards no positional score"),BoardOnly->GetAmberScore(),0);

    auto* NoZones=NewObject<UFCObjectiveLoopComponent>(GetTransientPackage());
    if(!TestTrue(TEXT("Destruction setup"),NoZones->PrepareParityMatch({FMode::Destruction,15,1500},1) && NoZones->StartMatch()))return false;
    NoZones->SetObjectivePresence(0,true,false);
    NoZones->ConsumeGameTime(1.0);
    TestTrue(TEXT("Destruction still tracks board control for income"),NoZones->GetBoardControlOwner(0)==EFCObjectiveSide::Amber);
    TestTrue(TEXT("Destruction does not expose a scoring zone owner"),NoZones->GetOwnerOfObjective(0)==EFCObjectiveSide::None);
    for(int32 I=1;I<900;++I) NoZones->ConsumeGameTime(1.0);
    TestEqual(TEXT("Destruction elapsed"),NoZones->FinishedSeconds(),900);
    TestFalse(TEXT("Destruction hides zones"),NoZones->TryFinalOwnership(A,T));
    auto* Authored=NewObject<UFCObjectiveLoopComponent>(GetTransientPackage());
    TArray<int32> Rates{1,2,1,1,3,4,3,1,3,1,1};
    if(!TestTrue(TEXT("All eleven authored rates install before start"),
        Authored->ConfigureObjectiveIncome(Rates)&&Authored->ObjectiveCount==11
        &&Authored->PrepareParityMatch({FMode::Capture,15,1500},6)&&Authored->StartMatch()))return false;
    TestFalse(TEXT("Live match cannot rewrite objective rates"),Authored->ConfigureObjectiveIncome(Rates));
    for(int32 I=0;I<11;++I){Authored->SetObjectivePresence(I,true,false);TestEqual(TEXT("Exact weight"),Authored->GetObjectiveIncome(I),Rates[I]);}
    Authored->ConsumeGameTime(5.0);
    TestTrue(TEXT("Boundary index 10 still has capture progress"),Authored->GetCaptureProgressSeconds(10)==5);
    TestEqual(TEXT("No points in the first five uncontested seconds"),Authored->GetAmberScore(),0);
    Authored->ConsumeGameTime(1.0);
    TestTrue(TEXT("Boundary objective captured on sixth second"),Authored->GetOwnerOfObjective(10)==EFCObjectiveSide::Amber);
    TestEqual(TEXT("Fresh capture awards no score immediately"),Authored->GetAmberScore(),0);
    Authored->ConsumeGameTime(1.0);
    TestEqual(TEXT("All eleven authored values pay +21"),Authored->GetAmberScore(),21);
    Authored->SetObjectivePresence(5,true,true);
    Authored->ConsumeGameTime(1.0);
    TestEqual(TEXT("Contested oil site removes +4 that second"),Authored->GetAmberScore(),38);
    Authored->SetObjectivePresence(5,false,true);
    Authored->ConsumeGameTime(6.0);
    TestTrue(TEXT("The opposing side can flip oil site"),Authored->GetOwnerOfObjective(5)==EFCObjectiveSide::Teal);
    TestEqual(TEXT("A new owner does not earn on the flip"),Authored->GetTealScore(),0);
    Authored->ConsumeGameTime(1.0);
    TestEqual(TEXT("New uncontested owner earns the authored +4"),Authored->GetTealScore(),4);
    Authored->SetObjectivePresence(5,true,false);
    Authored->ConsumeGameTime(6.0);
    for(int32 I=0;I<150&&Authored->IsMatchRunning();++I)Authored->ConsumeGameTime(1.0);
    TestTrue(TEXT("Final result contains all 11 authored areas"),Authored->TryFinalOwnership(A,T));
    TestEqual(TEXT("No first-three clamp in result"),A,11);
    TestEqual(TEXT("Other side has zero final areas"),T,0);
    return true;
}
#endif

