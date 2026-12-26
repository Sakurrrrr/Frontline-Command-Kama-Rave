#pragma once
#include <cmath>

namespace FCBoardWaypointReceipt
{
// Unreal's swept movement may stop just before the requested coordinate.
// A visual/physical sweep that did not actually arrive cannot consume a
// queued waypoint in the game. Allow a tiny coordinate round-off margin
// (> float-coordinate rounding at the existing board's outer bounds).
inline constexpr double ArrivalToleranceCm=.005;
inline bool Arrived(double RemainingSquaredXY)
{
    return std::isfinite(RemainingSquaredXY) && RemainingSquaredXY>=0.
        && RemainingSquaredXY<=ArrivalToleranceCm*ArrivalToleranceCm;
}
}
