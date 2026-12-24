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
        const double Phase=TravelCm/std::max(.28*ChassisLengthCm,5.)*2.*Pi;
        P.Steering=Steer;
        P.LiftCm=std::min(.012*ChassisLengthCm,.42)*BodyWeight*(1.-std::cos(Phase))*.5;
        P.Pitch=BodyWeight*(.017*std::sin(Phase)-.032*Accel);
        P.Roll=Tilt;
        return P;
    }
};
inline double WheelAngle(double Old,const Pose& P,double RadiusCm,double SideCm,bool Tracked)
{
    if(!std::isfinite(RadiusCm)||RadiusCm<.05||!std::isfinite(SideCm))return Old;
    // Left/right visual tracks travel different distances along a bend.
    const double Distance=P.Travel+(Tracked?std::clamp(SideCm*P.ChassisTurn,-RadiusCm,RadiusCm):0.);
    return Angle(Old-Distance/RadiusCm);
}
}
