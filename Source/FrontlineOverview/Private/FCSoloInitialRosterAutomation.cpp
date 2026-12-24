#include "FCFullPortUnits.h"
#include "FCRustSoloDefaults.h"
#include "FCMatchRuntimeDeck.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCSoloInitialRosterRuntime, "Frontline.Solo.InitialRoster",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFCSoloInitialRosterRuntime::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false,FName(TEXT("FCSoloInitialRosterAudit")));
    if(!TestNotNull(TEXT("Transient local world"),World))return false;
    auto* First=World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(),FVector(-1300,0,0),FRotator::ZeroRotator);
    auto* Second=World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(),FVector(1300,0,0),FRotator(0,180,0));
    auto* Host=World->SpawnActor<AActor>();
    if(!First||!Second||!Host)
    {
        AddError(TEXT("Unable to create fixture actors"));
        World->DestroyWorld(false);
        return false;
    }
    First->Tags={FName(TEXT("Frontline.Spawn")),FName(TEXT("Frontline.Side.Player"))};
    Second->Tags={FName(TEXT("Frontline.Spawn")),FName(TEXT("Frontline.Side.Opponent"))};
    auto* Roster=NewObject<UFCFullPortRosterComponent>(Host);
    Host->AddInstanceComponent(Roster);
    Roster->RegisterComponent();

    const auto Profile=FCRustSoloDefaults::Make();
    FCMatch::Config Options;
    Options.DeckGroup=0;Options.DeckSlot=2;Options.Rival=6;
    const FCMatch::DeckSnapshot Selected{0,2,Profile.Rows[0][2]};
    FCMatch::RuntimeDeck Deck;
    TestTrue(TEXT("Selected native deck installed"),Deck.Load(Options,Selected));
    TestTrue(TEXT("Both initial native rosters placed"),Roster->StartSelectedRoster(Deck,false,FCMatch::RivalGroup(Options)));
    TestEqual(TEXT("Six player draft cards consumed"),Deck.NumDeployed(),6);
    const auto Player=Roster->GetSideUnits(EFCFullPortSide::Player);
    const auto Rival=Roster->GetSideUnits(EFCFullPortSide::Opponent);
    TestEqual(TEXT("Seven local player figures"),Player.Num(),7);
    TestEqual(TEXT("Seven local AI figures"),Rival.Num(),7);

    const auto Measure=[this](const TArray<AFCFullPortUnit*>& Units,const FCMenu::Items& Expected)
    {
        FCMenu::Items Actual;
        int32 HQ=0;
        for(const auto* Unit:Units)
        {
            if(!TestNotNull(TEXT("Spawned actor exists"),Unit))continue;
            TestFalse(TEXT("Actor has a native appearance"),Unit->GetRustVisualPath().IsEmpty());
            const int32 Local=Unit->GetBoardCardId();
            if(Local==48)++HQ;else Actual.push_back(Local);
        }
        TestEqual(TEXT("One separate headquarters figure"),HQ,1);
        TestTrue(TEXT("Opening card order observed in native actors"),Actual==Expected);
    };
    Measure(Player,Profile.Rows[0][2]);
    Measure(Rival,Profile.Rows[6][1]);
    TestTrue(TEXT("Fixture player control marker present"),Roster->CountControlTokensInRadius(EFCFullPortSide::Player,FVector(-1300,0,0),600.f)==1);
    TestTrue(TEXT("Fixture rival control marker present"),Roster->CountControlTokensInRadius(EFCFullPortSide::Opponent,FVector(1300,0,0),600.f)==1);
    const bool bOk=!HasAnyErrors();
    World->DestroyWorld(false);
    return bOk;
}
#endif
