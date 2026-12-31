#pragma once
#include <algorithm>
#include <cmath>
// A cosmetic presentation clock for split infantry on each board.
// It does not own position, orders, collisions, speed, weapon logic, or the simulation clock.
namespace FCShilnaFootMotion {
constexpr double Tau=6.2831853071795864769, MaxHz=1.75;
struct Foot { double Rear=0.,Front=0.,SoleZ=0.; };   // Source mesh centimetres
struct Rig {
    double HipZ=0.,Height=0.,WorldHeight=0.;
    Foot Left,Right;
    bool Valid() const { return std::isfinite(HipZ)&&Height>0.&&WorldHeight>.001; }
};
struct Clock {
    double Phase=0.,RateHz=0.,LastDistanceCm=0.;
    void Reset(double TravelCm){ Phase=RateHz=0.;LastDistanceCm=std::isfinite(TravelCm)?TravelCm:0.; }
    void Step(double TravelCm,double WorldHeightCm,double Dt,bool Moving){
        if(!std::isfinite(Dt)||Dt<=0.||!std::isfinite(TravelCm)||!std::isfinite(WorldHeightCm)||WorldHeightCm<=.001)return;
        const double Delta=std::max(0.,TravelCm-LastDistanceCm);
        LastDistanceCm=TravelCm;
        // Exact integral of a one-pole transition preserves cadence under frame slicing.
        // Model-size proportional at low speed; cap deliberately prevents tactical-speed strobing.
        const double Target=Moving?std::min(MaxHz,Delta/(Dt*1.35*WorldHeightCm)):0.;
        const double Lambda=Moving?11.:15., OneMinus=-std::expm1(-Lambda*Dt);
        const double Cycles=Target*Dt+(RateHz-Target)*OneMinus/Lambda;
        Phase=std::fmod(Phase+Tau*std::max(0.,Cycles),Tau);
        RateHz+=(Target-RateHz)*OneMinus;
        if(!Moving&&RateHz<1.e-6)RateHz=0.;
    }
};
struct LegPose {double Angle=0.,Z=0.;};
struct Pose {LegPose Left,Right;double Z=0.,Pitch=0.,Roll=0.;};
inline Pose Sample(const Clock& C,const Rig& R,double Seconds,double Motion,int Figure){
    if(!R.Valid()||!std::isfinite(Seconds)||!std::isfinite(Motion))return {};
    const double W=std::clamp(Motion,0.,1.);
    const double P=C.Phase+double(Figure)*2.399963229728653; // independent squad feet
    const double S=std::sin(P),Co=std::cos(P);
    const double Run=std::clamp((C.RateHz-.72)/(MaxHz-.72),0.,1.);
    const double Amp=(.29+.17*Run)*W;
    Pose Out;
    auto Side=[&](const Foot& F,double Sign){
        // More even speed across the planted half-step, eased toe-off on the return.
        const double A=std::asin(.82*S)/.961411018*Sign*Amp,Sn=std::sin(A),Cs=std::cos(A);
        const double Advance=std::max(0.,Co*Sign);
        const double Clearance=(.05+.049*Run)*std::max(0.,R.HipZ-F.SoleZ)*W*Advance*Advance;
        // Rotate about the authored hip and subtract the rotated support envelope.
        // The stance sole keeps its rest height; only the passing foot receives lift.
        const double Lowest=(Sn>=0.?F.Rear:F.Front)*Sn+(F.SoleZ-R.HipZ)*(Cs-1.);
        return LegPose{A,Clearance-Lowest};
    };
    Out.Left=Side(R.Left,-1.);Out.Right=Side(R.Right,1.);
    const double Breath=std::sin(Seconds*2.08+Figure*1.31)*(1.-W);
    Out.Z=R.Height*((.009+.009*Run)*W*S*S+.003*Breath);
    Out.Pitch=-(.021+.046*Run)*W+.005*Breath-.011*std::sin(2.*P)*W;
    Out.Roll=.028*W*S+.004*std::cos(Seconds*1.21+Figure)*(1.-W);
    return Out;
}
}
