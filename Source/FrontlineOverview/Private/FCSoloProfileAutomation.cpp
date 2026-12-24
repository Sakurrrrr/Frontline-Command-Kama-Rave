#include "FCRustDeckImport.h"
#include "FCRustSoloDefaults.h"
#include "Misc/AutomationTest.h"
#include <string>

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCSoloRustDeckImport, "Frontline.Solo.RustDeckImport",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFCSoloRustDeckImport::RunTest(const FString&)
{
    auto Expected=FCRustSoloDefaults::Make();
    Expected.Selected[2]=1;
    Expected.Selected[6]=0;
    auto Record=[&](int G,int S)
    {
        std::string Row=std::to_string(G)+" "+std::to_string(S)+" "+std::to_string(Expected.Selected[G]==S?1:0);
        for(const int Id:Expected.Rows[G][S])Row+=" "+std::to_string(Id);
        return Row+"\r\n";
    };
    std::string Data="\xEF\xBB\xBF";
    for(int G=0;G<FCMenu::Groups;++G)
        for(int S=0;S<FCMenu::Slots;++S)
            Data+=Record(G,S);
    const auto Parsed=FCRustDeckImport::Parse(Data);
    const auto Exported=FCRustDeckImport::Encode(Expected);
    if(!TestTrue(TEXT("Valid profile produces portable export text"),Exported.has_value()))return false;
    const auto ImportAgain=FCRustDeckImport::Parse(*Exported);
    TestTrue(TEXT("Exported game deck keeps all locations, selected slots and card order"),ImportAgain.Profile&&*ImportAgain.Profile==Expected);
    auto Bad=Expected;Bad.Selected[0]=-1;
    TestFalse(TEXT("Invalid selection cannot be exported"),FCRustDeckImport::Encode(Bad).has_value());
    TestTrue(TEXT("All 21 Rust slots and selections round-trip"),Parsed.Profile&&*Parsed.Profile==Expected);
    const auto Missing=FCRustDeckImport::Parse(Data.substr(0,Data.size()-Record(6,2).size()));
    TestTrue(TEXT("Incomplete file is not applied"),!Missing.Profile&&Missing.Problem.Code==FCRustDeckImport::Error::MissingSlot);
    const auto Duplicate=FCRustDeckImport::Parse(Data+Record(0,0));
    TestTrue(TEXT("Duplicate row is not applied"),!Duplicate.Profile&&Duplicate.Problem.Code==FCRustDeckImport::Error::RepeatedSlot);
    auto Invalid=Data;
    Invalid.insert(3,1,static_cast<char>(0xff));
    const auto Broken=FCRustDeckImport::Parse(Invalid);
    TestTrue(TEXT("Invalid UTF-8 rejected before profile construction"),!Broken.Profile&&Broken.Problem.Code==FCRustDeckImport::Error::InvalidUtf8);
    TestTrue(TEXT("Rejected parses never mutate the original fixture"),Parsed.Profile&&*Parsed.Profile==Expected);
    FCMenu::Editor Editor;
    Editor.Draft={0,1,2,3,4,5,6};
    const auto Before=FCMenu::DescribeDraftRow(Editor.Draft,6);
    TestTrue(TEXT("A filtered seventh row is numbered seven and outside the opening even if first visible"),
        Before.LocalId==6&&Before.Number==7&&!Before.InStandardOpening&&Before.Points==1);
    TestTrue(TEXT("Move across the opening boundary"),Editor.Move(6,-1));
    const auto In=FCMenu::DescribeDraftRow(Editor.Draft,5),Out=FCMenu::DescribeDraftRow(Editor.Draft,6);
    TestTrue(TEXT("Opening follows absolute order; card points follow identity"),
        In.LocalId==6&&In.Number==6&&In.InStandardOpening&&In.Points==1&&
        Out.LocalId==5&&Out.Number==7&&!Out.InStandardOpening&&Out.Points==3);
    FCMenu::Items Boundary;
    for(int Id=0;Id<30;++Id)Boundary.push_back(Id);
    TestTrue(TEXT("Displayed deck points and accepted budget agree at exact limit"),
        FCMenu::GetDeckPoints(Boundary)==FCMenu::DeckPointLimit&&FCMenu::Validate(Boundary)==FCMenu::Reject::None);
    Boundary.push_back(30);
    TestTrue(TEXT("One excess point is reported without modifying the draft"),
        FCMenu::GetDeckPoints(Boundary)==FCMenu::DeckPointLimit+1&&FCMenu::Validate(Boundary)==FCMenu::Reject::Budget&&Boundary.back()==30);
    return !HasAnyErrors();
}
#endif
