#include "FCBoardTravelArt.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace FCBoardTravelArt;
static void Timeline(int Fps,double Step)
{
    SnapshotTrack Track; Point P=Track.Update({}, {}, 0.,true);
    constexpr int Frames=10;
    const int Per=Fps/10;
    for(int K=1;K<=Frames;++K) for(int I=1;I<=Per;++I) {
        const Point Old=P;
        P=Track.Update(P,{K*Step,0.},1./Fps,false);
        assert(std::abs((P.X-Old.X)-Step/Per)<1.e-9);
        assert(HasTravel(P.X-Old.X));
        assert(P.X<=K*Step+1.e-9 && P.X>=Old.X && P.Y==0.);
    }
    const double End=Frames*Step;
    for(int I=0;I<Fps;++I) { P=Track.Update(P,{End,0.},1./Fps,false); assert(std::abs(P.X-End)<1.e-9); }
    // Hidden/new, deployment and large corrections rebase rather than animate across the map.
    P=Track.Update(P,{-500.,100.},.01,true);assert(P.X==-500.&&P.Y==100.);
    P=Track.Update(P,{-498.,99.},0.,false);assert(P.X==-500.&&P.Y==100.);
    P=Track.Update(P,{-498.,99.},.5,false);assert(P.X==-498.&&P.Y==99.);
}
int main()
{
    for(int Hz:{30,60,120,240}) for(double Step:{.05,2.,20.}) Timeline(Hz,Step);
    assert(!HasTravel(0.)&&!HasTravel(NAN)&&!HasTravel(-.1));
    std::puts("PASS: 12 constant-speed/stop/snap timelines, including submillimetre steps at 240 Hz");
}
