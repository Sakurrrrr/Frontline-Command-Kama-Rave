#pragma once
#include "FCFullPortOrders.h"

// One authority (solo or host) owns XY. Rendering adds unscaled clearance above
// the sampled surface; combat, map icons and command coordinates stay in XY.
namespace FCFlight {
using Point=FCFullPortOrder::Point;
using Bounds=FCFullPortOrder::Bounds;
inline constexpr int Heli=6,Jet=7;
inline constexpr double Clearance(int Role){return Role==Jet?260.:Role==Heli?110.:0.;}
inline constexpr double Radians=3.14159265358979323846/180.;
struct Orbit {
    Point Center{};
    double Radius=0.,Turn=1.;
    void Reset(){Radius=0.;}

    // Choose a tangent circle on arrival. Prefer the side with room to turn.
    // At a corner no full tangent circle fits: join the inset circle from the edge.
    void Begin(Point P,double Yaw,Bounds Board,int Id){
        const double Width=Board.Max.X-Board.Min.X,Height=Board.Max.Y-Board.Min.Y;
        Radius=std::min(610.+double(unsigned(Id)%5)*42.,.20*std::min(Width,Height));
        if(!(Radius>0.))return;
        const double Pad=Radius*1.04;
        const Point N{-std::sin(Yaw)*Radius,std::cos(Yaw)*Radius};
        auto Fit=[&](double Sign){
            return Point{std::clamp(P.X+Sign*N.X,Board.Min.X+Pad,Board.Max.X-Pad),
                         std::clamp(P.Y+Sign*N.Y,Board.Min.Y+Pad,Board.Max.Y-Pad)};
        };
        auto Error=[&](Point C,double Sign){
            return std::hypot(C.X-P.X-Sign*N.X,C.Y-P.Y-Sign*N.Y);
        };
        Turn=(Id&1)?1.:-1.;
        Center=Fit(Turn);
        const Point Other=Fit(-Turn);
        if(Error(Other,-Turn)+1.e-6<Error(Center,Turn)){Center=Other;Turn=-Turn;}
    }

    // No generated move commands: an appended waypoint has priority immediately.
    bool Step(int Role,int Id,bool HasOrders,Bounds Board,double Seconds,double Cruise,Point& P,double& Heading){
        if(Role!=Jet||HasOrders){Reset();return false;}
        if(!std::isfinite(Seconds)||Seconds<=0.||!std::isfinite(Cruise)||Cruise<=0.||
           !std::isfinite(Heading)||!FCFullPortOrder::Fits(P,Board))return false;
        if(Radius<=0.)Begin(P,Heading,Board,Id);
        if(Radius<=0.)return false;
        const double Travel=Cruise*Seconds;
        double A=std::atan2(P.Y-Center.Y,P.X-Center.X);
        const double Distance=std::hypot(P.X-Center.X,P.Y-Center.Y);
        const double Offset=Distance-Radius;
        if(std::abs(Offset)>1.e-6){
            // Aim ahead to join progressively instead of snapping to the ideal radius.
            const double Lead=Turn*std::min(.60,std::sqrt(std::abs(Offset)/Radius));
            const double DX=Center.X+Radius*std::cos(A+Lead)-P.X;
            const double DY=Center.Y+Radius*std::sin(A+Lead)-P.Y;
            const double Leg=std::hypot(DX,DY);
            if(Leg>=Travel){
                Heading=std::atan2(DY,DX);
                P={P.X+DX*(Travel/Leg),P.Y+DY*(Travel/Leg)};
                return true;
            }
            A+=Lead+Turn*(Travel-Leg)/Radius;
        }else A+=Turn*Travel/Radius;
        P={Center.X+Radius*std::cos(A),Center.Y+Radius*std::sin(A)};
        Heading=std::atan2(Turn*std::cos(A),-Turn*std::sin(A));
        return true;
    }
};
}
