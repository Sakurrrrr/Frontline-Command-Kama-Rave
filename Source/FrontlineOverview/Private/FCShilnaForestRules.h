#pragma once
#include <cmath>
namespace FCShilnaForestRules
{
    // Dimensionless play-space coordinates of the authored Rust Shilna board (maps.rs), not real-world sensors.
    inline constexpr double UEWidth=23600., UEHeight=17700., RustWidth=8740., RustHeight=5400., OpenRadius=2400.;
    constexpr int Kind(int Card) {return Card<0?-1:(Card==48?16:Card%24)/3;}
    constexpr bool Ground(int Card){return Kind(Card)>=0&&Kind(Card)<6;}
    constexpr bool Scout(int Card){return Kind(Card)==0;}
    // The local board treats an occupied home as a position; transport riders cannot observe.
    constexpr bool CanObserve(bool Seated, bool InGarrison) {return !Seated||InGarrison;}
    bool ForestAt(double X,double Y);
    inline bool VisibleFrom(double TargetX,double TargetY,double ObserverX,double ObserverY,int ObserverCard,bool InForest)
    {
        const double X=TargetX-ObserverX, Y=TargetY-ObserverY;
        if(!InForest)return X*X+Y*Y<=OpenRadius*OpenRadius; // keep the existing UE open-board behavior.
        const double RX=X*(RustWidth/UEWidth),RY=Y*(RustHeight/UEHeight);
        const double R=Scout(ObserverCard)?100.:54.; // Game::visible, original game units.
        return RX*RX+RY*RY<=R*R;
    }
}