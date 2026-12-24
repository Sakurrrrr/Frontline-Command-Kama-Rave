#include "FCShilnaFormationTravel.h"
#if WITH_DEV_AUTOMATION_TESTS || defined(FC_SHILNA_FORMATION_STANDALONE_TEST)
#include <cstdio>

namespace FCShilnaFormationTest
{
using namespace FCShilnaFormationTravel;
inline const char* Run()
{
    using namespace FCFullPortOrder;
    const Bounds Board{{-40,-40},{40,40}};
    const std::vector<Point> From{{15,-30},{5,-30},{-5,-30},{-15,-30}};
    std::vector<Point> Slots;
    for(std::size_t I=0;I<From.size();++I)Slots.push_back(Target(I,From.size(),{0,30},Board,Pattern::Row,10));
    auto A=Assign(From,Slots);
    if(A!=Indices({3,2,1,0})) return "Four reversed units should keep their lanes";
    Queue Q; Issue(Q,{17,18},Pace::Move,false,Board); Issue(Q,{-21,22},Pace::March,true,Board);
    if(ApproachOrigin({1,2},Q,false).X!=1||ApproachOrigin({1,2},Q,true).X!=-21) return "Queued and replacement origins";
    for(auto N:{1,5,16,64,65,257}){
        std::vector<Point> End;
        for(int I=0;I<N;++I)End.push_back(Target(I,N,{40,40},Board,Pattern::Grid,10));
        auto Start=End; std::reverse(Start.begin(),Start.end()); auto M=Assign(Start,End);
        auto Sorted=M; std::sort(Sorted.begin(),Sorted.end());
        for(int I=0;I<N;++I)if(Sorted[I]!=static_cast<std::size_t>(I)||Length(Sub(Start[I],End[M[I]]))>.00001||!Fits(End[M[I]],Board))
            return "Edge, uneven grid, cap, large groups, unique destinations";
    }
    std::vector<Point> Mixed{{0,1},{5,3},{-4,9},{12,8},{-4,-2}},Dest{{1,4},{-5,-4},{7,11},{12,-4},{-2,3}};
    auto Opt=Assign(Mixed,Dest);
    auto Total=[&](const Indices& Id){double Sum=0;for(std::size_t I=0;I<Id.size();++I)Sum+=Length(Sub(Mixed[I],Dest[Id[I]]));return Sum;};
    Indices All{0,1,2,3,4}; double Best=Total(All);
    do{Best=std::min(Best,Total(All));}while(std::next_permutation(All.begin(),All.end()));
    if(std::abs(Total(Opt)-Best)>1.e-7) return "Small-group global minimum";
    auto D=Assign({{0,0},{0,0},{0,0}},{{0,0},{0,0},{0,0}});
    if(D!=Assign({{0,0},{0,0},{0,0}},{{0,0},{0,0},{0,0}})) return "Stable equal costs";
    return nullptr;
}
}
#ifdef FC_SHILNA_FORMATION_STANDALONE_TEST
int main(){if(const auto* Error=FCShilnaFormationTest::Run()){std::puts(Error);return 1;}std::puts("PASS: formation lanes, append origins, permutations, exact optimum, bounds, 1..257 units");return 0;}
#else
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCShilnaFormationTravelAudit,"Frontline.Solo.FormationTravel",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FFCShilnaFormationTravelAudit::RunTest(const FString&){if(const auto* E=FCShilnaFormationTest::Run()){AddError(UTF8_TO_TCHAR(E));return false;}return true;}
#endif
#endif
