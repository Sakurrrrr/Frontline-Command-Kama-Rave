#pragma once
#include "FCExpandedCards.h"
#include "FCViewMath.h"

// Display-only measurements for the standalone board camera. All distances are UE board units.
namespace FCSoloFocus
{
inline constexpr double Radians = .01745329251994329577;
inline constexpr double PitchRadians = .46;
inline constexpr double PitchDegrees = PitchRadians / Radians;
inline constexpr double Inset = .90;

// Rust ui.rs prefers 68 / 140 for the two display classes. Anchor the nearer
// one to the existing minimum UE arm length, keeping the Rust distance ratio.
inline double PreferredDistance(int LocalCard)
{
    return LocalCard >= 0 && (LocalCard < 48 || FCExpanded::Known(LocalCard)) && (LocalCard % 24) / 3 > 5
        ? 320. * (140. / 68.) : 320.;
}

struct Lens
{
    double C, S, H, V, Cp, Sp;
    Lens(double YawDegrees, double Aspect)
    {
        const double A = std::isfinite(Aspect) && Aspect > 0. ? Aspect : 16./9.;
        C = std::cos(YawDegrees * Radians);
        S = std::sin(YawDegrees * Radians);
        Cp = std::cos(PitchRadians);
        Sp = std::sin(PitchRadians);
        const double T = std::tan(FCView::BoardFov * .5 * Radians);
        // Keep the tighter of maintaining horizontal FOV and maintaining vertical FOV.
        H = T * std::fmin(1., A / (16./9.)) * Inset;
        V = T / std::fmax(A, 16./9.) * Inset;
    }
    // X/Y are relative to the anchor centroid. Z is relative to the board pivot
    // (AFCOverviewPawn::ApplyPose anchors at Z=0, not the actor/mesh center).
    double Required(double X, double Y, double Z) const
    {
        const double Along = C*X + S*Y, Side = -S*X + C*Y;
        const double Up = Sp*Along + Cp*Z, DepthOffset = Cp*Along - Sp*Z;
        return std::fmax(32., std::fmax(std::abs(Side)/H, std::abs(Up)/V)) - DepthOffset;
    }
};
}
