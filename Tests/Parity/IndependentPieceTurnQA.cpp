// Source-level portable tests, artificial unitless actors only; no Unreal dependency.
#include "FCBoardPieceTurn.h"
#include "FCFullPortOrders.h"
#include <cassert>
#include <cmath>
#include <iostream>

namespace B = FCBoardPieceTurn;
namespace O = FCFullPortOrder;
constexpr double Pi = 3.14159265358979323846;
static double Dist(double a,double b){return std::abs(std::remainder(a-b,2*Pi));}
static bool Equal(double a,double b){return std::abs(a-b)<1.e-7;}

int main(){
    int cases=0;
    for(int hz:{30,60,120,240})for(double angle:{Pi,-Pi,Pi*.8,-Pi*.8,Pi/2,-Pi/2,.01,-.01,0.}){
        double h=.125,goal=h+angle,last=Dist(h,goal);
        for(int i=0;i<hz*2;++i){
            auto s=B::Solve(h,goal,1./hz);
            assert(std::isfinite(s.Heading)&&s.TravelScale>=0.&&s.TravelScale<=1.);
            assert(Dist(s.Heading,h)<=4.8/hz+1.e-7);
            assert(Dist(s.Heading,goal)<=last+1.e-7);
            h=s.Heading;last=Dist(h,goal);
            if(i==0 && std::abs(angle)>Pi*.9)assert(s.TravelScale<1.e-6);
            if(i==hz*2-1)assert(Equal(s.TravelScale,1.));
        }
        assert(last<1.e-6); ++cases;
    }
    for(double sign:{-1.,1.}){
        auto s=B::Solve(sign*(Pi-.001),-sign*(Pi-.001),1./60.);
        assert(Dist(s.Heading,-sign*(Pi-.001))<1.e-6);
        assert(Equal(s.TravelScale,1.)); ++cases;
    }
    for(bool reverse:{false,true}){
        O::Queue q;
        assert(Dist(B::Aim(q,0.,0.,.78,reverse),.78)<1.e-6);
        q.Items[0]={{3.,4.},O::Pace::Move,true,false}; q.Count=1;
        double expected=std::atan2(4.,3.)+(reverse?Pi:0.);
        assert(Dist(B::Aim(q,0.,0.,.2,reverse),expected)<1.e-6);
        assert(Dist(B::TravelYaw(3.,4.,.2,reverse),expected)<1.e-6);
        assert(Dist(B::TravelYaw(0.,0.,.78,reverse),.78)<1.e-6); ++cases;
    }
    // A replacement order should take effect on the next step, not finish the old turn first.
    double h1=B::Solve(0.,1.1,.025).Heading;
    assert(h1>0.);
    auto changed=B::Solve(h1,-.8,.025);
    assert(changed.Heading<h1); ++cases;
    std::cout<<"PASS "<<cases<<" independent synthetic turn cases\n";
}