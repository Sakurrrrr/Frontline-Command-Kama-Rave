#include "FCSoloSpeed.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "FCFullPortOrders.h"
#include "FCShilnaBoardPace.h"
#include "FCSoloTreasury.h"
#include "scoring_parity.hpp"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCSoloSpeedAudit,"Frontline.Solo.SpeedClock",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCSoloSpeedAudit::RunTest(const FString&)
{
    namespace Score=fc::scoring_parity;
    FCSoloSpeed::Clock Clock;
    const auto Check=[this,&Clock](int ExpectedSeconds,bool Paused)
    {
        Score::Match Board;
        if(!TestTrue(TEXT("Start clock"),Board.start({Score::Mode::Capture,15,1500})))return;
        FCSoloTreasury::State Cash;
        const std::vector<FCSoloTreasury::Card> Cards{{0,40,4},{1,45,3},{2,50,5},{3,65,6},{4,70,7},{5,75,8}};
        if(!TestTrue(TEXT("Treasury ready"),Cash.SetUp(450,Cards,Cards)&&Cash.Begin()))return;
        FCFullPortOrder::Queue Queue;
        Queue.Items[0]={{5000.,0.},FCFullPortOrder::Pace::Move};
        Queue.Count=1;
        FCFullPortOrder::Point Position{};
        double Carry=0.,Millis=0.;
        // Exactly two wall seconds. 125 ms exercises the legacy movement cap at x2.
        for(int I=0;I<16;++I)
        {
            const double Dt=Clock.Seconds(0.125,Paused,100+I);
            FCSoloSpeed::MovementSteps(Dt,[&](float Slice){
                TestTrue(TEXT("Bounded step"),Slice>0.f && Slice<=1.f/60.f);
                Position=FCFullPortOrder::Advance(Queue,Position,Slice,FCShilnaBoardPace::LegacyCruise);
            });
            Millis+=Dt*1000.;
            const int Whole=static_cast<int>(Millis);
            Millis-=Whole;
            if(Whole)TestTrue(TEXT("Income step"),Cash.Advance(Whole,{}));
            Carry+=Dt;
            while(Carry>=1.)
            {
                Carry-=1.;
                Score::SecondInput Input;
                Input.ordinal=Board.snapshot().elapsed+1;
                Input.markers.push_back({1,Score::Team::Amber,2,false,true});
                TestTrue(TEXT("Score step"),Board.advance(Input).status==Score::StepStatus::Applied);
            }
        }
        TestEqual(TEXT("Timer"),static_cast<int>(Board.snapshot().remaining),900-ExpectedSeconds);
        TestEqual(TEXT("Held marker"),static_cast<int>(Board.snapshot().amberScore),2*ExpectedSeconds);
        TestEqual(TEXT("Income"),Cash.BalanceMilli(FCSoloTreasury::Side::First),450000+3000*ExpectedSeconds);
        TestTrue(TEXT("Movement"),std::abs(Position.X-215.*ExpectedSeconds)<0.001);
    };
    Check(2,false);
    Clock.Cycle(1);
    TestTrue(TEXT("No mixed rate within one frame"),Clock.Seconds(0.125,false,1)==0.125);
    Check(4,false);
    TestTrue(TEXT("No negative time"),Clock.Seconds(-0.1,false,2)==0.);
    Check(0,true);
    Check(4,false);
    TestTrue(TEXT("Clamp before scaling"),Clock.Seconds(0.8,false,2)==0.4);
    Clock.Cycle(3);
    Check(0,true);
    Check(1,false);
    Clock.Cycle(4);
    Check(2,false);
    Clock.Cycle(5);
    Clock.Reset();
    Check(2,false);
    return !HasAnyErrors();
}
#endif
