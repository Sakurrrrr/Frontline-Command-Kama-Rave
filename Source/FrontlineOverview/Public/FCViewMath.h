#pragma once
#include <cmath>
namespace FCView {
inline double Clamp(double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline constexpr double RustPanMultiplier(bool Fast){return Fast?(1.5/.65):1.;}
inline constexpr double LegacyMaxZoom=12500.,SoloMaxZoom=26000.;
inline constexpr double SoloBoardTilt=79.,SoloBoardYaw=90.,BoardFov=55.;
inline constexpr double AuthoredMinZoom=80.;
inline double AuthoredBoardFit(double HalfX,double HalfY,double Aspect,double Tilt=SoloBoardTilt,double Fov=BoardFov)
{
    if(!std::isfinite(HalfX)||!std::isfinite(HalfY)||HalfX<=0.||HalfY<=0.)return 9000.;
    constexpr double Radians=.01745329251994329577, Reference=16./9.;
    const double A=std::isfinite(Aspect)?Clamp(Aspect,.25,4.):Reference;
    const double Ang=Clamp(std::isfinite(Tilt)?Tilt:SoloBoardTilt,0.,90.)*Radians;
    const double Tan=std::tan(Clamp(std::isfinite(Fov)?Fov:BoardFov,1.,179.)*.5*Radians);
    const double Horizontal=HalfX/(Tan*(A<Reference?A/Reference:1.));
    const double Vertical=HalfY*std::sin(Ang)*(A>Reference?A:Reference)/Tan;
    return ((Horizontal>Vertical?Horizontal:Vertical)+HalfY*std::cos(Ang))*1.12;
}
inline double SoloBoardDistance(double Lateral,double Longitudinal,double Aspect)
{
    if(!std::isfinite(Lateral)||!std::isfinite(Longitudinal)||Lateral<=0.||Longitudinal<=0.)return 9000.;
    const double A=std::isfinite(Aspect)?Clamp(Aspect,.65,3.):16./9.;
    constexpr double Rad=.01745329251994329577;
    const double HalfHorizontal=std::tan(BoardFov*.5*Rad);
    const double Horizontal=Lateral*(A<16./9.?(16./9.)/A:1.)/HalfHorizontal;
    const double Vertical=Longitudinal*std::sin(SoloBoardTilt*Rad)*(A>16./9.?A:16./9.)/HalfHorizontal;
    const double NearDepth=Longitudinal*std::cos(SoloBoardTilt*Rad);
    // Allow room for the authored board border at the near corners; account for both common FOV axis constraints.
    return Clamp((NearDepth+(Horizontal>Vertical?Horizontal:Vertical))*1.06,320.,SoloMaxZoom);
}
struct Pose {
    double x=0, y=0, distance=2300, target=2300, yaw=40, tilt=52;
    // Rust solo camera zoom: 0.81 per notch, optional board anchor.
    void SoloWheel(double Notches,bool Anchored,double GroundX,double GroundY,double BoundX,double BoundY,double MaxZoom=SoloMaxZoom,double MinZoom=320.){
        if(!std::isfinite(Notches)||Notches==0.||!std::isfinite(distance)||distance<=0.||
            !std::isfinite(BoundX)||!std::isfinite(BoundY)||BoundX<=0.||BoundY<=0.)return;
        const double NewDist=Clamp(distance*std::pow(.81,Clamp(Notches,-4.,4.)),MinZoom,MaxZoom);
        if(Anchored&&std::isfinite(GroundX)&&std::isfinite(GroundY)&&std::abs(GroundX)<=BoundX&&std::abs(GroundY)<=BoundY){
            const double Mix=1.-NewDist/distance;
            x=Clamp(x+(GroundX-x)*Mix,-BoundX,BoundX);
            y=Clamp(y+(GroundY-y)*Mix,-BoundY,BoundY);
        }
        target=distance=NewDist;
    }
    void Step(double dt, double forward, double right, double turn, double tiltInput, double zoomSteps, double mouseX=0, double mouseY=0, double panScale=1., double maxZoom=LegacyMaxZoom,double minZoom=320.) {
        dt=Clamp(dt,0.,0.1);
        target=Clamp(target*std::exp(-0.15*Clamp(zoomSteps,-8,8)),minZoom,maxZoom);
        distance += (target-distance)*(1.0-std::exp(-12.0*dt));
        yaw=std::remainder(yaw+turn*95.0*dt+Clamp(mouseX,-100.,100.)*0.24,360.);
        tilt=Clamp(tilt+tiltInput*42.0*dt+Clamp(mouseY,-100.,100.)*0.2,22.,79.);
        double len=std::sqrt(forward*forward+right*right);
        if(len>1.) { forward/=len; right/=len; }
        double a=yaw*0.01745329251994329577, speed=distance*0.95*dt*(std::isfinite(panScale)?Clamp(panScale,0.,3.):1.);
        x=Clamp(x+(std::cos(a)*forward-std::sin(a)*right)*speed,-65000.,65000.);
        y=Clamp(y+(std::sin(a)*forward+std::cos(a)*right)*speed,-65000.,65000.);
    }
};
// Ray vs local box, preserved parameter even under non-uniform component scale.
inline bool Slab(const double o[3], const double d[3], const double mn[3], const double mx[3], double &t) {
    double enter=0.,leave=1e12;
    bool nonzero=false;
    for(int k=0;k<3;++k) {
        if(std::abs(d[k])<1e-12){ if(o[k]<mn[k]||o[k]>mx[k]) return false; continue; }
        nonzero=true;
        double a=(mn[k]-o[k])/d[k],b=(mx[k]-o[k])/d[k]; if(a>b){double tmp=a;a=b;b=tmp;}
        enter=enter>a?enter:a;leave=leave<b?leave:b; if(enter>leave)return false;
    }
    t=enter;return nonzero;
}
}
