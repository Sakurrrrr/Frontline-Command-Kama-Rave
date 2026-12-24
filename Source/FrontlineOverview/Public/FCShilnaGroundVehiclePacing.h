#pragma once
#include <algorithm>
#include <cmath>

namespace FCShilnaGroundVehiclePacing
{
// Fictional board movement only. The existing discrete map cell is the canopy authority.
inline constexpr double ForestScale=.84;
inline constexpr double StartSeconds=.24;
inline constexpr double SliceSeconds=.025;
inline constexpr double MaximumHeadingRadiansPerSecond=4.8;
constexpr bool VehicleRole(int Role) { return Role==0 || (Role>=2 && Role<=5); }
constexpr double Surface(bool Wooded) { return Wooded?ForestScale:1.; }
inline double Angle(double Rad) { return std::atan2(std::sin(Rad),std::cos(Rad)); }
inline double LimitHeading(double Old,double Desired,double Dt)
{
    if(!(Dt>0.)||!std::isfinite(Dt))return Old;
    const double MaxTurn=MaximumHeadingRadiansPerSecond*Dt;
    return Old+std::clamp(Angle(Desired-Old),-MaxTurn,MaxTurn);
}
inline double CornerScale(double Old,double Desired)
{
    const double Ratio=std::min(1.,std::abs(Angle(Desired-Old))/3.14159265358979323846);
    return 1.-.30*Ratio; // Modest response, no cancelled/stalled orders and no off-route turning arc.
}
struct Ramp
{
    double Progress=0.;
    void Reset(){Progress=0.;}
    double Average(double Dt)
    {
        if(!(Dt>0.)||!std::isfinite(Dt))return Progress;
        // Exact mean of the linear game ramp within the supplied substep, including a saturated tail.
        const double Begin=Progress;
        const double Rise=std::min(Dt,(1.-Begin)*StartSeconds);
        Progress=std::min(1.,Begin+Rise/StartSeconds);
        return (Rise*.5*(Begin+Progress)+(Dt-Rise)*Progress)/Dt;
    }
};
}
