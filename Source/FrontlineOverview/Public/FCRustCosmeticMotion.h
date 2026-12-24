#pragma once
#include <algorithm>
#include <cmath>

namespace FCRustCosmeticMotion {
struct BlendState {
    double YawRadians=0.0, Weight=0.0;
    void Step(double DesiredYaw,bool Moving,double DeltaSeconds) {
        if(!std::isfinite(DesiredYaw)||!std::isfinite(DeltaSeconds)||DeltaSeconds<=0.0)return;
        const double Delta=DesiredYaw-YawRadians;
        const double Turn=std::atan2(std::sin(Delta),std::cos(Delta));
        YawRadians+=Turn*(-std::expm1(-13.0*DeltaSeconds));
        const double Target=Moving?1.0:0.0;
        const double Rate=Moving?9.0:12.0;
        Weight+=(Target-Weight)*(-std::expm1(-Rate*DeltaSeconds));
    }
};

struct Pose {
    double LiftMeters=0.0, PitchRadians=0.0, RollRadians=0.0;
};

// Presentation-only vehicle motion ported from rust/src/render.rs.
// No simulation movement, collision, steering, or gameplay data depends on this pose.
inline Pose GroundBody(double TravelMeters,double Motion,int AppearanceIndex) {
    if(!std::isfinite(TravelMeters)||!std::isfinite(Motion)||TravelMeters<0.0||AppearanceIndex<0)
        return {};
    Motion=std::clamp(Motion,0.0,1.0);
    const double Road=TravelMeters*(0.87+static_cast<double>(AppearanceIndex%3)*0.06);
    const double Bounce=(std::sin(Road)+0.22*std::sin(Road*1.83))*Motion;
    return {0.024*Motion*(1.0-std::cos(2.0*Road)),0.009*Bounce,0.0};
}
// Cosmetic pose of the rendered model only, copied from the original scenery-view rhythm.
inline double DisplayFloat(double ClockSeconds,double ArtScale,int VisualKind) {
    if(!std::isfinite(ClockSeconds)||!std::isfinite(ArtScale)||ClockSeconds<0.||ArtScale<=0.||
       (VisualKind!=6&&VisualKind!=7))return 0.;
    const double Strength=VisualKind==6?.52:.18;
    return Strength*ArtScale*(1.+std::sin(ClockSeconds*1.72));
}
// Render budget only: keep the complete original shape, replace split art with its combined mesh when small on screen.
inline bool KeepDetailedWheelArt(double ModelRadius,double ViewDistance,bool PreviouslyDetailed,bool ReducedDetail){
    if(!std::isfinite(ModelRadius)||!std::isfinite(ViewDistance)||ModelRadius<=0.||ViewDistance<=0.)return true;
    const double threshold=(ReducedDetail?.043:.024)*(PreviouslyDetailed?.88:1.12);
    return ModelRadius/ViewDistance>=threshold;
}
struct StridePose { double AngleRadians=0.0,LiftFactor=0.0; };
inline StridePose FootStride(double TravelMeters,double Motion,int FigureIndex) {
    if(!std::isfinite(TravelMeters)||!std::isfinite(Motion)||TravelMeters<0.0||FigureIndex<0)return {};
    const double Phase=TravelMeters*2.7+static_cast<double>(FigureIndex)*2.43;
    Motion=std::clamp(Motion,0.0,1.0);
    return {.55*Motion*std::sin(Phase),.16*Motion*std::cos(Phase)};
}
inline Pose FootTorso(double TravelMeters,double ClockSeconds,double Motion,int FigureIndex) {
    if(!std::isfinite(TravelMeters)||!std::isfinite(ClockSeconds)||!std::isfinite(Motion)||
       TravelMeters<0.0||ClockSeconds<0.0||FigureIndex<0)
        return {};
    Motion=std::clamp(Motion,0.0,1.0);
    const double Phase=TravelMeters*2.7+static_cast<double>(FigureIndex)*2.43;
    const double Swing=std::sin(Phase);
    const double Breath=std::sin(ClockSeconds*2.1+static_cast<double>(FigureIndex)*3.71)*(1.0-Motion);
    return {0.075*Motion*Swing*Swing+0.016*Breath,-0.09*Motion+0.008*Breath,0.045*Motion*Swing};
}
}
