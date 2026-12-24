#pragma once
#include <cmath>
#include "FCAuthoredMap.h"
namespace FCShilnaDrivingRecovery {
inline constexpr double VehicleClearance=4.;
inline double Clearance(){return VehicleClearance*FCAuthoredMap::Scale();}
inline double FootClearance(){return FCAuthoredMap::Scale();}
inline constexpr double FormationSpacing=155.;
inline double Spacing(){return FormationSpacing*FCAuthoredMap::Scale();}
inline constexpr int MaxAttempts=3;
struct State {
    int Attempts=0;
    double Wait=0.,Distance=0.;
    bool bWaiting=false,bExhausted=false;
    void Reset(){*this={};}
    bool Waiting()const{return bWaiting;}
    bool Exhausted()const{return bExhausted;}
    void Block(){
        Distance=0.;
        if(bWaiting||bExhausted)return;
        if(Attempts>=MaxAttempts){bExhausted=true;return;}
        Wait=.25*(Attempts+1);bWaiting=true;
    }
    bool Poll(double Dt){
        if(!bWaiting||!std::isfinite(Dt)||Dt<=0.)return false;
        Wait-=Dt;
        if(Wait>1.e-8)return false;
        bWaiting=false;++Attempts;return true;
    }
    // A few tiny shuffles do not grant endless replanning; genuinely clear travel does.
    void Progress(double Moved){
        if(std::isfinite(Moved)&&Moved>0.)Distance+=Moved;
        if(Distance>=24.)Reset();
    }
};
}
