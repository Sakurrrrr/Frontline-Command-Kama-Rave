#include "FCShilnaDrivingRecovery.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
using namespace FCShilnaDrivingRecovery;
static void TestMap(FCAuthoredMap::Id Map)
{
    FCAuthoredMap::Scoped Board(Map);
    const double Progress=ProgressDistance();
    assert(std::abs(Progress/Clearance()-6.)<1.e-12);
    State S;
    S.Block();assert(S.Waiting()&&!S.Exhausted());
    assert(!S.Poll(.125));assert(S.Poll(.125));
    assert(S.Attempts==1);
    S.Progress(Progress*.49);
    S.Progress(-1.);S.Progress(std::numeric_limits<double>::quiet_NaN());
    assert(S.Attempts==1&&!S.Exhausted());
    S.Progress(Progress*.01);
    assert(S.Attempts==1);
    S.Progress(Progress*.500001);
    assert(S.Attempts==0&&!S.Waiting()&&!S.Exhausted()&&S.Distance==0.);
    // Small movements between failures must not grant an unbounded retry loop.
    for(int I=1;I<=MaxAttempts;++I){
        S.Block();assert(S.Waiting()&&!S.Exhausted());
        assert(S.Poll(.25*I));
        assert(S.Attempts==I&&!S.Waiting());
        S.Progress(Progress*.49);
    }
    S.Block();assert(S.Exhausted()&&!S.Waiting());
    for(int I=0;I<16;++I){S.Block();assert(S.Exhausted()&&!S.Poll(1.));}
    S.Reset();assert(!S.Exhausted()&&S.Attempts==0);
}
int main()
{
    using Id=FCAuthoredMap::Id;
    assert(ProgressDistance(Id::Shilna)==24.);
    assert(ProgressDistance(Id::Atnya)<24.&&ProgressDistance(Id::Atnya)>0.);
    const auto Before=FCAuthoredMap::Active();
    TestMap(Id::Shilna);TestMap(Id::Atnya);
    assert(FCAuthoredMap::Active()==Before);
    std::puts("PASS: common recovery distance/clearance ratio, bounded unsuccessful retries, successful progress reset, two map scopes");
}
