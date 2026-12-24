#pragma once
#include <algorithm>
#include <cmath>
// For an already split, real wheel ONLY. All lengths are centimetres.
// Calculate the contact-direction radius of the actual transformed circular/elliptical rim.
// The original axle direction and rotation sign come from the verified wheel manifest.
namespace FCShilnaWheelMotion {
struct V {double X,Y,Z;};
inline double Dot(V a,V b){return a.X*b.X+a.Y*b.Y+a.Z*b.Z;}
inline double Radius(V axle,V radialU,V radialV){
 const double s=std::sqrt(Dot(axle,axle));
 if(!std::isfinite(s)||s<1.e-8)return 0.;
 const V n{axle.X/s,axle.Y/s,axle.Z/s};
 // Ground up projected into the wheel plane (unit). Do not use tyre width along the axle.
 const V up{-n.X*n.Z,-n.Y*n.Z,1.-n.Z*n.Z};
 const double mag=std::sqrt(Dot(up,up));if(!std::isfinite(mag)||mag<1.e-5)return 0.;
 const V dir{up.X/mag,up.Y/mag,up.Z/mag};
 const double r=std::hypot(Dot(radialU,dir),Dot(radialV,dir));
 return std::isfinite(r)&&r>=1.e-4?r:0.;
}
inline double TravelStep(double cm,double& previous){
 if(!std::isfinite(cm)||cm<0.)return 0.;
 const double delta=std::max(0.,cm-previous);previous=cm;return delta;
}
inline double Spin(double sweptCm,double worldRadius,int sign){
 if(!std::isfinite(sweptCm)||sweptCm<=0.||!std::isfinite(worldRadius)||worldRadius<1.e-4||(sign!=1&&sign!=-1))return 0.;
 return std::remainder((sign*sweptCm)/worldRadius,6.2831853071795864769);
}
}
