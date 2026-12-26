#include "FCPlayerRoutePreview.h"
#include "FCShilnaFormationTravel.h"
#include "FCBoardEnvironment.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace FCFullPortOrder;
    using FCShilnaFormationTravel::SlotFree;
    const std::vector<Point> Claimed{{0,0},{80.,80.}};
    for(const auto* Env:FCBoardEnvironment::Boards)
    {
        const double S=Env->MiniatureScale;
        assert(!SlotFree({11.99*S,0.},Claimed,S));
        assert(SlotFree({12.*S,0.},Claimed,S));
        assert(!SlotFree({80.,80.},Claimed,S));
    }
    assert(SlotFree({6.,0.},Claimed,FCBoardEnvironment::Atnya.MiniatureScale));
    assert(!SlotFree({6.,0.},Claimed,FCBoardEnvironment::Shilna.MiniatureScale));
    assert(!SlotFree({0.,0.},{},0.));
    Queue Q{}; unsigned Calls=0,Markers=0,First=0,Links=0;
    auto Read=[&](){Calls=Markers=First=Links=0;
        FCPlayerRoutePreview::Visit(Q,[&](std::size_t I,bool Link,bool Mark,bool FirstMark){
            assert(I<Q.Items.size());
            if(I==0)assert(Link);
            if(I==11)assert(!Link);
            if(I==12)assert(Link);
            if(FirstMark)assert(Mark&&Markers==0);
            ++Calls; Links+=Link; Markers+=Mark; First+=FirstMark;
        });
    };
    Read(); assert(Calls==0);
    Q.Count=64;
    for(std::size_t I=0;I<Q.Count;++I)Q.Items[I]={{double(I),0.},Pace::March,false,false};
    // First commands are far down a routed path; no projected shortcut across discarded detail.
    for(const auto I:{11,12,22,32,42,52,62,63})Q.Items[I].IsCommandEnd=true;
    Q.Items[1].IsTrafficVia=true;
    Read(); assert(Calls==16&&Markers==8&&First==1&&Links==10);
    Q.Count=3;Q.Items[0].IsCommandEnd=true;Q.Items[2].IsCommandEnd=true;
    Read(); assert(Calls==3&&Markers==2&&First==1&&Links==3);
    std::puts("PASS: scaled non-overlap, two board sizes, bounded polyline, 8 queued endpoints, no false line or detour marker");
}
