#pragma once
#include <algorithm>
#include <cmath>

namespace FCMotionFX {
constexpr int TextureSide=64;
inline unsigned char Puff(int I,int J){
    const double X=(I+.5)*2./TextureSide-1.,Y=(J+.5)*2./TextureSide-1.;
    const double R=X*X+Y*Y;
    const double Grain=.90+.07*std::sin(13.*X+5.*Y)*std::sin(11.*Y-3.*X)+.03*std::sin(23.*Y+17.*X);
    const double F=std::max(0.,1.-R);
    return static_cast<unsigned char>(std::round(255.*F*F*Grain));
}
inline bool CanTrace(int Role,double Distance,double BodyLength,double Weight,bool Visible){
    return Visible&&Role>=0&&Role<=7&&Role!=6&&Weight>.23&&Distance>0.&&BodyLength>.01
        &&Distance<BodyLength*(Role==7?112.:Role==1?28.:48.);
}
struct Wake {
    double Expansion,Opacity,Rise,Drift;
};
inline Wake Shape(double T,int Role){
    T=std::clamp(T,0.,1.);
    const bool Jet=Role==7;
    return {Jet?.072+.12*T:.095+.28*T,
            (1.-T)*(1.-T)*(Jet?.47:Role==1?.14:Role==2?.38:.25),
            Jet?0.:.135*T,.064*T*T};
}
inline double Lifetime(int Role){return Role==7?.38:Role==1?.27:.62;}
inline double Interval(int Role){return Role==7?.036:Role==1?.16:.075;}
}