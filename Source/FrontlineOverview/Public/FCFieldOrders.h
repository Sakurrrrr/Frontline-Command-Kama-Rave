#pragma once
#include "FCSoloTreasury.h"
#include <array>

namespace FCFieldOrders {
constexpr int Depot=12, Command=48;
inline bool Plane(int Local){ return FCMenu::Known(Local) && (Local%24)/3==7; }
// A paid airframe is not an actor or a scoring token until a launch succeeds.
struct Airfield {
    std::array<int,FCExpanded::Capacity> Ready{};
    int Count(int Local)const{return Plane(Local)?Ready[Local]:0;}
    int Total()const{int Sum=0;for(int CountValue:Ready)Sum+=CountValue;return Sum;}
    bool Order(FCSoloTreasury::State& Wallet,int Local){
        if(!Plane(Local))return false;
        return Wallet.Purchase(FCSoloTreasury::Side::First,Local,[&]{++Ready[Local];return true;});
    }
    template<class Spawn> bool Launch(int Local,bool Running,Spawn Create){
        if(!Running||!Count(Local)||!Create())return false;
        --Ready[Local];return true;
    }
};
}