#pragma once
#include <algorithm>
#include <cmath>

// Presentation only. Coordinates are observed board positions; never predict a future
// position or feed this state back to collision, navigation, orders or replication.
namespace FCBoardTravelArt
{
inline bool HasTravel(double DistanceCm) { return std::isfinite(DistanceCm) && DistanceCm > 1.e-6; }
struct Point { double X=0., Y=0.; };
struct SnapshotTrack
{
    Point From{}, To{};
    double Elapsed=0.;
    bool Initialized=false;
    // The existing board publishes at 10 Hz. Blend across one interval at a constant
    // rate instead of accelerating and stopping ten times a second on a straight road.
    static constexpr double Span=.1;
    Point Update(Point Old,Point New,double DeltaSeconds,bool Snap)
    {
        if(!Initialized || Snap) { From=To=New; Elapsed=Span; Initialized=true; return New; }
        if(New.X!=To.X || New.Y!=To.Y) { From=Old; To=New; Elapsed=0.; }
        const double Dt=std::isfinite(DeltaSeconds)?std::max(0.,DeltaSeconds):0.;
        Elapsed=std::min(Span,Elapsed+Dt);
        if(Elapsed>=Span) return To;
        const double T=Elapsed/Span;
        return {From.X+(To.X-From.X)*T,From.Y+(To.Y-From.Y)*T};
    }
};
}
