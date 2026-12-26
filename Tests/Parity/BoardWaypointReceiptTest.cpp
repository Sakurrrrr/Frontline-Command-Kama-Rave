#include "FCBoardWaypointReceipt.h"
#include "FCFullPortOrders.h"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace FCFullPortOrder;
using namespace FCBoardWaypointReceipt;
static void TestPartialReceipt(double Origin,double Distance,double Gap)
{
    // Propose a normal queue step without committing it first.
    Queue Pending;
    Pending.Items[0]={{Origin+Distance,0.},Pace::Move,true,false};
    Pending.Count=1;
    Queue Proposal=Pending;
    Point Requested=Advance(Proposal,{Origin,0.},1.,Distance);
    assert(Proposal.Count==0);
    // Stand-in for the engine's actual post-sweep position.
    Point Actual={Requested.X-Gap,Requested.Y};
    double DX=Requested.X-Actual.X;
    if(Arrived(DX*DX))Pending=Proposal;
    assert(Pending.Count==1); // This waypoint must remain pending.
    assert(Pending.Items[0].Pos.X==Origin+Distance);
    Actual=Requested;
    DX=Requested.X-Actual.X;
    if(Arrived(DX*DX))Pending=Proposal;
    assert(Pending.Count==0); // Actual arrival permits consuming it.
}
int main()
{
    for(double Origin:{0.,-11800.,11790.})
        for(double Gap:{.01,.1,.5,.99}) TestPartialReceipt(Origin,10.,Gap);
    // Tiny coordinate discrepancies do not trigger recovery; the threshold
    // remains well below the previous one-centimetre missed-endpoint check.
    for(double Residual:{0.,.0009,.0015,.0049})assert(Arrived(Residual*Residual));
    assert(!Arrived(.006*.006)&&!Arrived(-1.));
    assert(!Arrived(std::numeric_limits<double>::quiet_NaN()));
    assert(!Arrived(std::numeric_limits<double>::infinity()));
    std::puts("PASS: 12 partial-then-complete queue receipts, 4 numerical tolerance cases, invalid input rejected");
}
