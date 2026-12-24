#include "FCFullPortUnits.h"
#include "FCRustVisualResolver.h"
#include "FCDeckSpawnBridge.h"
#include "FCMatchRuntimeDeck.h"
#include "FCMenuModel.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCRustOriginalVisuals, "Frontline.Units.RustOriginalVisuals",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFCRustOriginalVisuals::RunTest(const FString&)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,FName(TEXT("FCRustVisualAudit")));
    if(!TestNotNull(TEXT("Local transient runtime world"),World))return false;
    bool bOk=true;
    auto* CatalogProbe=World->SpawnActor<AFCFullPortUnit>();
    if(!TestNotNull(TEXT("UE unit actor"),CatalogProbe)){World->DestroyWorld(false);return false;}
    int32 AllCards=0;
    int32 HQ=0;
    int32 NativeFoot=0;
    int32 NativeRotor=0;
    for(int32 Group=0;Group<FCMenu::Groups;++Group)
    {
        for(int32 Id=0;Id<FCExpanded::Capacity;++Id)
        {
            if(!FCMenu::Known(Id))continue;
            const bool bLoaded=CatalogProbe->ApplyRustUnitAppearance(Group,Id);
            bOk&=TestTrue(FString::Printf(TEXT("native appearance group=%d local=%d"),Group,Id),bLoaded);
            if(bLoaded)++AllCards;
            if(CatalogProbe->HasNativeFootParts())++NativeFoot;
            if(CatalogProbe->HasNativeRotorParts())++NativeRotor;
            bOk&=TestEqual(TEXT("Rotor graphics family"),CatalogProbe->HasNativeRotorParts(),FCExpanded::Art(Id)<48&&FCExpanded::Art(Id)%24/3==6);
            bOk&=TestEqual(TEXT("Split appearance family"),CatalogProbe->HasNativeFootParts(),FCExpanded::Art(Id)<48&&FCExpanded::Art(Id)%24/3==1);
        }
        const bool bHQ=CatalogProbe->ApplyRustUnitAppearance(Group,48);
        bOk&=TestTrue(TEXT("HQ has a native passive appearance"),bHQ);
        if(bHQ)++HQ;
    }
    const auto Profile=FCMenu::Synthetic();
    int32 ActiveDeployments=0;
    for(int32 Group=0;Group<FCMenu::Groups;++Group)
    {
        auto* Owner=World->SpawnActor<AActor>();
        if(!Owner){bOk=false;break;}
        auto* Roster=NewObject<UFCFullPortRosterComponent>(Owner);
        Owner->AddInstanceComponent(Roster);
        Roster->RegisterComponent();
        FCMatch::Config Config;
        Config.DeckGroup=Group;Config.DeckSlot=1;
        FCMatch::RuntimeDeck Deck;
        FCMatch::DeckSnapshot Selected{Group,1,Profile.Rows[Group][1]};
        if(!TestTrue(TEXT("Bind committed selected cards"),Deck.Load(Config,Selected))){bOk=false;break;}
        for(const auto Id:Selected.Items)
        {
            auto* Spawned=FCMatch::TrySpawnSelectedToken(Deck,Roster,FVector2D(0.0,0.0),0.f);
            const bool bPassed=IsValid(Spawned)&&Spawned->GetBoardCardId()==Id&&!Spawned->GetRustVisualPath().IsEmpty();
            bOk&=TestTrue(FString::Printf(TEXT("actual roster deployment group=%d card=%d"),Group,Id),bPassed);
            if(bPassed)++ActiveDeployments;
            if(IsValid(Spawned))Spawned->Destroy();
        }
    }
    bOk&=TestEqual(TEXT("All card variants"),AllCards,567);
    bOk&=TestEqual(TEXT("Actual native three-part figures"),NativeFoot,77);
    bOk&=TestEqual(TEXT("Actual native rotating part figures"),NativeRotor,63);
    bOk&=TestEqual(TEXT("All HQ appearance selections"),HQ,7);
    bOk&=TestEqual(TEXT("Committed deck deployed in native game world"),ActiveDeployments,42);
    UE_LOG(LogTemp, Display, TEXT("RUST_UNIT_VISUAL_RUNTIME_CASES pass=%d cards=%d hq=%d actual_starts=%d split=%d rotor=%d"),
        bOk?1:0,AllCards,HQ,ActiveDeployments,NativeFoot,NativeRotor);
    World->DestroyWorld(false);
    return bOk;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCExpandedNativeReferences,"Frontline.Units.ExpandedNativeReferences",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCExpandedNativeReferences::RunTest(const FString&)
{
    int32 Found=0, FieldCount=0;
    TSet<FString> UniquePaths;
    for(int32 Card=FCExpanded::First;Card<FCExpanded::Total;++Card)
    {
        const int32 G=FCExpanded::Group(Card),L=FCExpanded::Local(Card);
        const auto R=FCRustVisualResolver::Describe(G,L);
        const auto Source=FCRustVisualResolver::Describe(G,FCExpanded::Art(L));
        const auto Field=FCRustVisualResolver::Load(G,L,true);
        const auto Base=FCRustVisualResolver::Load(G,L,false);
        const bool Known=R.IsKnown()&&Field.Mesh&&Base.Mesh&&R.NativePath==Source.NativePath&&
            Field.Path==Source.ExpectedPath(true)&&Base.Path==Source.ExpectedPath(false)&&
            R.NativePath==Base.Mesh->GetPathName()&&Field.Path==Field.Mesh->GetPathName();
        if(TestTrue(FString::Printf(TEXT("Exact shared native assets for appended card %d"),Card),Known))
        {
            ++Found;UniquePaths.Add(Field.Path);if(Field.bFieldRemesh)++FieldCount;
        }
    }
    TestEqual(TEXT("All 210 appended references load"),Found,210);
    TestEqual(TEXT("They share 207 pre-existing model paths"),UniquePaths.Num(),207);
    TestEqual(TEXT("Authored Shilna remesh references"),FieldCount,15);
    TestNull(TEXT("Unknown sparse local never gets a neighboring model"),FCRustVisualResolver::Load(0,70,true).Mesh);
    UE_LOG(LogTemp,Display,TEXT("FC_EXPANDED_NATIVE_REFERENCES found=%d unique=%d field=%d"),Found,UniquePaths.Num(),FieldCount);
    return !HasAnyErrors();
}
#endif
