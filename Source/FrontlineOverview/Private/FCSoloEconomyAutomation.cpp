#include "FCSoloTreasury.h"
#include "FCObjectiveRules.h"
#include "FCMatchContract.h"
#include "FCSoloShopView.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCSoloReserveContract, "Frontline.Solo.ReserveContract",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFCSoloReserveContract::RunTest(const FString&)
{
    using namespace FCSoloTreasury;
    const std::vector<Card> Catalog{{0,40,4},{1,45,3},{2,50,5},{3,65,6},{4,70,7},{5,75,8}};
    const std::array<int,6> Order{0,1,2,3,4,5};
    State Treasury;
    TestTrue(TEXT("Each side gets a valid shelf"),Treasury.SetUp(450,Catalog,Catalog));
    TestFalse(TEXT("Rejected opening placement preserves stock"),Treasury.Opening(Order,Order,[]{return false;}));
    TestEqual(TEXT("No stock lost"),Treasury.Get(Side::First,0).Stock,4);
    TestTrue(TEXT("Confirmed opening placement"),Treasury.Opening(Order,Order,[]{return true;}));
    TestEqual(TEXT("Opening actor consumes stock only"),Treasury.Get(Side::First,0).Stock,3);
    TestEqual(TEXT("No cash cost for opening actors"),Treasury.BalanceMilli(Side::First),450000);
    TestFalse(TEXT("No fractional income before ready"),Treasury.Advance(250,{}));
    TestFalse(TEXT("Failed placement cannot debit setup"),Treasury.Purchase(Side::First,0,[]{return false;}));
    TestEqual(TEXT("Setup cash survived a failed placement"),Treasury.BalanceMilli(Side::First),450000);
    TestTrue(TEXT("A real placement is allowed during setup"),Treasury.Purchase(Side::First,0,[]{return true;}));
    TestEqual(TEXT("Price charged exactly once"),Treasury.BalanceMilli(Side::First),410000);
    TestEqual(TEXT("Opponent cash not touched"),Treasury.BalanceMilli(Side::Second),450000);
    TestTrue(TEXT("Ready starts income"),Treasury.Begin());
    TestTrue(TEXT("Fractional tick"),Treasury.Advance(250,{{2,0,false},{3,1,true}}));
    TestEqual(TEXT("Uncontested sector rate"),Treasury.IncomePerSecond(Side::First),6);
    TestEqual(TEXT("Contested sector does not pay"),Treasury.IncomePerSecond(Side::Second),3);
    TestEqual(TEXT("250 milliseconds at 6 points/sec"),Treasury.BalanceMilli(Side::First),411500);
    TestTrue(TEXT("Pause"),Treasury.Pause());
    TestFalse(TEXT("Paused purchase"),Treasury.CanBuy(Side::First,0));
    TestFalse(TEXT("Paused income"),Treasury.Advance(1000,{}));
    TestTrue(TEXT("Resume"),Treasury.Resume());
    const auto View=FCSoloShop::Make(Treasury,Side::First,FCMenu::Items{0,1,2,3,4,5});
    TestTrue(TEXT("Actual selected cards can be displayed"),View.has_value());
    if(View)TestEqual(TEXT("Card in original category and order"),View->Categories[0][0].Card,0);

    FCSoloShop::View ShelfUI;
    ShelfUI.Categories[1].push_back({3,55,0,false});
    ShelfUI.Categories[4].push_back({12,65,2,true});
    TestEqual(TEXT("Fresh shop skips empty and depleted tabs"),FCSoloShop::StartingCategory(ShelfUI),4);
    TestEqual(TEXT("Explicit previous non-empty tab is preserved"),FCSoloShop::StartingCategory(ShelfUI,1),1);
    TestEqual(TEXT("Stored category absent from a different deck is ignored"),FCSoloShop::StartingCategory(ShelfUI,7),4);
    ShelfUI.Categories[4].clear();
    TestEqual(TEXT("Depleted rows remain browseable"),FCSoloShop::StartingCategory(ShelfUI),1);
    const auto Observed=FCSoloShop::Observe(Treasury,Side::First,0);
    TestEqual(TEXT("Shop emits current stock"),Observed.Stock,2);
    TestEqual(TEXT("Original opening capacity is retained"),Observed.InitialStock,4);
    TestTrue(TEXT("Available row reports an available state"),Observed.Reason==FCSoloShop::Block::None);
    State Limited;
    const std::vector<Card> Costly{{0,550,2},{1,45,1},{2,50,5},{3,65,6},{4,70,7},{5,75,8}};
    TestTrue(TEXT("Costly table installed"),Limited.SetUp(450,Costly,Costly));
    const auto Unaffordable=FCSoloShop::Observe(Limited,Side::First,0);
    TestTrue(TEXT("Insufficient funds distinct from depleted stock"),Unaffordable.Reason==FCSoloShop::Block::Insufficient);
    TestEqual(TEXT("Displayed shortfall exact"),Unaffordable.Shortfall,100);
    TestTrue(TEXT("Last copy purchase succeeds"),Limited.Purchase(Side::First,1,[]{return true;}));
    const auto Depleted=FCSoloShop::Observe(Limited,Side::First,1);
    TestTrue(TEXT("Depleted row reports sold out"),Depleted.Reason==FCSoloShop::Block::SoldOut);
    TestEqual(TEXT("Depletion does not rewrite stock capacity"),Depleted.InitialStock,1);

    fc_rules::Match Board;
    TestTrue(TEXT("Solo board hold rule validates"),Board.start({1,6,180,100,true}));
    Board.presence(0,true,false);
    for(int I=0;I<5;++I)Board.second();
    TestTrue(TEXT("Five seconds does not capture"),Board.point(0)->owner==fc_rules::Team::None);
    Board.presence(0,true,true);
    Board.second();
    TestEqual(TEXT("Contested marker preserves partial progress"),Board.point(0)->captureElapsed,5);
    Board.presence(0,true,false);
    Board.second();
    TestTrue(TEXT("Six uncontested seconds capture"),Board.point(0)->owner==fc_rules::Team::Amber);
    Board.presence(0,false,false);
    Board.second();
    TestTrue(TEXT("Ownership ends when control figure leaves"),Board.point(0)->owner==fc_rules::Team::None);

    FCMatch::Config Match;
    Match.Rival=6;Match.StartingReserve=2000;
    const auto Options=FCMatch::Encode(Match);
    const auto Parsed=FCMatch::Parse(Options,FCMatch::Worlds[0].Package);
    TestTrue(TEXT("Rival group and budget survive travel"),Parsed&&*Parsed==Match);
    TestFalse(TEXT("Duplicate rival field is rejected"),FCMatch::Parse(Options+"?FCRivalGroup=1",FCMatch::Worlds[0].Package).has_value());
    return !HasAnyErrors();
}
#endif
