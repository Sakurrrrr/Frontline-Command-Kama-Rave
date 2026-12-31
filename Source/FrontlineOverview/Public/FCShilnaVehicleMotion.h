#pragma once
#include <algorithm>
#include <cmath>

namespace FCShilnaVehicleMotion
{
// Entirely decorative: board movement/targets/collision stay with the existing game code.
inline constexpr double Pi=3.14159265358979323846;
inline double Angle(double Rad){return std::atan2(std::sin(Rad),std::cos(Rad));}
inline double Frame(double Dt){return std::isfinite(Dt)?std::clamp(Dt,0.,.125):0.;}
inline double Blend(double Rate,double Dt){return -std::expm1(-Rate*Dt);}
inline double StepAngle(double From,double To,double Limit)
{
    return Angle(From+std::clamp(Angle(To-From),-Limit,Limit));
}
struct Swivel
{
    double WorldYaw=0.;
    bool Active=false;
    void Reset(double Heading){WorldYaw=Angle(Heading);Active=false;}
    double Step(double WantedWorldYaw,double ChassisYaw,double Dt)
    {
        if(!std::isfinite(ChassisYaw))return 0.;
        if(!std::isfinite(WantedWorldYaw))WantedWorldYaw=ChassisYaw;
        WorldYaw=StepAngle(WorldYaw,WantedWorldYaw,2.7*Frame(Dt));
        Active=std::abs(Angle(WantedWorldYaw-WorldYaw))>.006;
        return Angle(WorldYaw-ChassisYaw);
    }
};
struct Pose
{
    double Travel=0.,ChassisTurn=0.,Steering=0.,LiftCm=0.,Pitch=0.,Roll=0.;
    double FrontAngle(double Side,double Length)const{
        // +Y forward. Turning left shortens the path of the left front wheel.
        if(Length<.001||std::abs(Steering)<.0001)return Steering;
        const double T=std::tan(Steering);
        return std::atan(T/std::clamp(1.+Side*T/(.59*Length),.68,1.32));
    }
};
struct Drive
{
    double LastTravel=0.,LastHeading=0.,Speed=0.,Steer=0.,Tilt=0.,BodyWeight=0.;
    void Reset(double TravelCm,double Heading){*this={};LastTravel=TravelCm;LastHeading=Angle(Heading);}
    bool Active() const {return BodyWeight>.005||std::abs(Tilt)>.002||std::abs(Steer)>.002;}
    Pose Step(double TravelCm,double Heading,double Dt,double ChassisLengthCm,bool Rolling)
    {
        Pose P;
        const double T=Frame(Dt);
        if(T<=0.||!std::isfinite(Heading)||!std::isfinite(TravelCm)||!std::isfinite(ChassisLengthCm)||ChassisLengthCm<=0.)return P;
        const double StepCm=TravelCm-LastTravel;
        const double HeadStep=Angle(Heading-LastHeading);
        LastTravel=TravelCm;LastHeading=Angle(Heading);
        // Actual travel monotonically accumulates only from swept board motion, not time.
        P.Travel=StepCm>=0.&&StepCm<=650.*T?StepCm:0.;
        P.ChassisTurn=HeadStep;
        const double TargetSpeed=Rolling?P.Travel/T:0.;
        const double PastSpeed=Speed;
        Speed+=(TargetSpeed-Speed)*Blend(9.,T);
        const double Accel=std::clamp((Speed-PastSpeed)/(T*1800.),-1.,1.);
        const double Turn=std::clamp(HeadStep/T/4.,-1.,1.);
        const double Weight=Rolling?std::clamp(Speed/60.,0.,1.):0.;
        BodyWeight+=(Weight-BodyWeight)*Blend(13.,T);
        Steer+=(.43*Turn*BodyWeight-Steer)*Blend(12.,T);
        Tilt+=(.029*Turn*BodyWeight-Tilt)*Blend(9.,T);
        // Bound the highest suspension frequency at the board's compressed vehicle scale.
        const double Phase=TravelCm/std::max(.96*ChassisLengthCm,27.)*2.*Pi;
        P.Steering=Steer;
        P.LiftCm=std::min(.011*ChassisLengthCm,.42)*BodyWeight*(.50-.32*std::cos(Phase)-.18*std::cos(.61*Phase));
        P.Pitch=BodyWeight*(.013*std::sin(Phase)+.004*std::sin(.6*Phase)-.021*Accel);
        P.Roll=Tilt+.009*BodyWeight*std::sin(.38*Phase);
        return P;
    }
};
inline double WheelAngle(double Old,const Pose& P,double RadiusCm,double SideCm,bool Tracked)
{
    if(!std::isfinite(RadiusCm)||RadiusCm<.05||!std::isfinite(SideCm))return Old;
    // Left/right visual tracks travel different distances along a bend.
    const double Distance=P.Travel+std::clamp(SideCm*P.ChassisTurn,-(Tracked?RadiusCm:std::abs(P.Travel)*.46),Tracked?RadiusCm:std::abs(P.Travel)*.46);
    return Angle(Old-Distance/RadiusCm);
}
}
