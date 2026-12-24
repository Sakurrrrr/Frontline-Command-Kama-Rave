#pragma once
// Centimetres above the authored terrain top; independent of camera tilt, FOV
// and output resolution. Hysteresis prevents repeated switches near a threshold.
namespace FCOverviewFoliageZoom
{
inline constexpr double EnterCm=3600.;
inline constexpr double ExitCm=2700.;
inline constexpr bool ShouldUseProxy(double HeightCm,bool Far)
{
    return Far ? HeightCm>ExitCm : HeightCm>=EnterCm;
}
static_assert(!ShouldUseProxy(-83.,false) && !ShouldUseProxy(2699.,true));
static_assert(!ShouldUseProxy(3599.,false) && ShouldUseProxy(3600.,false));
static_assert(ShouldUseProxy(3000.,true) && !ShouldUseProxy(2700.,true));
}
