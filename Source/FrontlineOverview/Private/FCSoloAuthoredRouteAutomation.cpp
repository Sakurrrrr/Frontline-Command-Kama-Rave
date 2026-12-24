#include "FCLocalSession.h"
#include "FCRustSoloDefaults.h"
#include "Engine/GameInstance.h"
#include "Containers/StringConv.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCSoloAuthoredRouteAudit,"Frontline.Solo.AuthoredRouteReceipt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFCSoloAuthoredRouteAudit::RunTest(const FString&)
{
    // Load the authored map assets for inspection only; do not initialize or play them.
    const auto ReadMap=[](std::string_view Path)->UWorld*
    {
        const FUTF8ToTCHAR UEPath(Path.data(),static_cast<int32>(Path.size()));
        if(auto* Package=LoadPackage(nullptr,*FString(UEPath.Length(),UEPath.Get()),LOAD_None))
            return UWorld::FindWorldInPackage(Package);
        return nullptr;
    };
    auto* HQ=ReadMap(FCMatch::HQ);
    if(!TestNotNull(TEXT("HQ world asset exists"),HQ))return false;
    auto* Session=NewObject<UFCMatchSession>(NewObject<UGameInstance>());
    const auto Cards=FCRustSoloDefaults::Make();
    for(int32 I=0;I<3;++I)
    {
        auto* World=ReadMap(FCMatch::Worlds[I].Package);
        if(!TestNotNull(TEXT("Authored solo world loads"),World))return false;
        int32 Starts=0,Goals=0;
        if(!TestNotNull(TEXT("Persistent editor level exists"),World->PersistentLevel.Get()))return false;
        for(const auto& Entry:World->PersistentLevel->Actors)
        {
            const AActor* Actor=Entry;
            if(!IsValid(Actor))continue;
            Starts+=Actor->ActorHasTag(FName(TEXT("Frontline.Spawn")))?1:0;
            Goals+=Actor->ActorHasTag(FName(TEXT("Frontline.Objective")))?1:0;
        }
        TestTrue(TEXT("At least two fictional spawn anchors exist"),Starts>=2);
        TestEqual(TEXT("Three authored objective anchors exist"),Goals,3);
        FCMatch::Config C;
        C.Map=static_cast<FCMatch::World>(I);
        C.Human=I%2?FCMatch::Side::Amber:FCMatch::Side::Teal;
        C.AI=static_cast<FCMatch::Difficulty>(I);
        C.Rule=I%2?FCMatch::Mode::Destruction:FCMatch::Mode::Capture;
        C.Minutes=FCMatch::MinutesChoices[I]; C.Limit=FCMatch::LimitChoices[I];
        C.StartingReserve=FCMatch::ReserveChoices[I]; C.DeckGroup=I;C.DeckSlot=2-I;C.Rival=6-I;
        const FCMatch::DeckSnapshot Selected{C.DeckGroup,C.DeckSlot,Cards.Rows[C.DeckGroup][C.DeckSlot]};
        const auto SavedWire=FCMatch::Encode(C);
        if(!TestTrue(TEXT("Selected solo match and saved deck queue"),Session->State.Queue(C,Selected)))return false;
        const FString Wire=FString(TEXT("?Name=NativeAudit?"))+UTF8_TO_TCHAR(SavedWire.c_str());
        if(!TestTrue(TEXT("Exact editor world and engine-style options accepted"),Session->EnterWorld(World,Wire)))return false;
        TestTrue(TEXT("All runtime options and deck order validated"),Session->ConfirmMatchApplied(C,Selected));
        const auto Replay=Session->State.CopyForReplay();
        if(!TestTrue(TEXT("Fresh replay retains all original options and ordered deck"),Replay&&Replay->Options==C&&Replay->Deck==Selected))return false;
        TestTrue(TEXT("Replaying produces another one-shot match receipt"),Session->State.Queue(Replay->Options,Replay->Deck)&&Session->EnterWorld(World,Wire));
        auto Different=Selected;
        std::swap(Different.Items[0],Different.Items[1]);
        TestFalse(TEXT("Wrong order cannot pass runtime receipt"),Session->State.RuntimeMatches(C,Different));
        auto* Rules=NewObject<UFCObjectiveLoopComponent>();
        Session->ApplyActiveObjectivePreset(Rules);
        TestEqual(TEXT("Minutes applied to objective clock"),Rules->TimeLimit,C.Minutes*60);
        TestEqual(TEXT("Score limit applied to objective rules"),Rules->ScoreGoal,C.Limit);
        TestFalse(TEXT("An unconfigured HQ never contains an active match"),Session->EnterWorld(HQ,FString()));
        TestTrue(TEXT("Returning to HQ clears the one-shot deck shipment"),Session->IsOptionsStateCleared());
        TestFalse(TEXT("No replay receipt survives ordinary return"),Session->State.CopyForReplay().has_value());
        TestTrue(TEXT("Preferred next-match choices survive in memory"),Session->GetPreferred()==C);
        TestFalse(TEXT("World route cannot replay without a new launch"),Session->State.Enter(SavedWire,FCMatch::Worlds[I].Package));
    }
    return !HasAnyErrors();
}
#endif
