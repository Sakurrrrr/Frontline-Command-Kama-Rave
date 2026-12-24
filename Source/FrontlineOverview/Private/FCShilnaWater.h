#pragma once
#include "FCExpandedCards.h"
#include "FCFullPortOrders.h"
#include <functional>

// Board movement only. Coordinates are UE world XY centimetres on the 236 x 177 m Shilna Plus board.
namespace FCShilnaWater
{
using FCFullPortOrder::Point;
bool OnDryLand(Point P);
bool CanStand(Point P,double Clearance=1.); // Dry and outside all physical building footprints.
// Same ground/air distinction for per-unit and group commands.
inline constexpr bool IsGroundMovementCard(int Local){return !(Local>=0 && (Local<48||FCExpanded::Known(Local)) && ((Local%24)/3)>=6);}
inline bool CanLeaveHomeAtOrderCenter(Point P,FCFullPortOrder::Bounds Bounds){
    return FCFullPortOrder::Fits(P,Bounds) && CanStand(P);
}
bool ClearSegment(Point From, Point To);
bool NearestDry(Point Origin, Point& Result);
// Route the order across land and real bridge decks; never replace the existing queue on rejection.
bool Issue(FCFullPortOrder::Queue& Orders, Point Current, Point Target, FCFullPortOrder::Pace Pace, bool Append, FCFullPortOrder::Bounds Bounds,double Clearance=1.);
// Atomically rebuild only uncompleted commands; never replace the queue on failure.
bool Repair(FCFullPortOrder::Queue& Orders,Point Current,FCFullPortOrder::Bounds Bounds,double Clearance=1.,const std::function<bool(Point,Point)>& FirstLeg={});
// Bounded fallback for a formation slot; requires a valid nominal centre and never changes it.
bool IssueFormation(FCFullPortOrder::Queue& Orders,Point Current,Point Slot,Point Center,FCFullPortOrder::Pace Pace,bool Append,FCFullPortOrder::Bounds Bounds,double Clearance=1.,const std::function<bool(Point)>& Free={});
// Begin a right-hand passing lane before oncoming traffic reaches the same spot.
bool Lane(FCFullPortOrder::Queue& Orders,Point Current,FCFullPortOrder::Bounds Bounds,double Clearance,const std::function<bool(Point,Point)>& Free);
// Yield slightly within an already legal route; no command end is changed.
bool Yield(FCFullPortOrder::Queue& Orders,Point Current,FCFullPortOrder::Bounds Bounds,double Clearance,const std::function<bool(Point,Point)>& Free);
// Strict per-frame chord guard, including the frame that passes a queue corner.
bool Advance(FCFullPortOrder::Queue& Orders, Point Current, double Seconds, double Speed, Point& Next,double Clearance=1.);
}
