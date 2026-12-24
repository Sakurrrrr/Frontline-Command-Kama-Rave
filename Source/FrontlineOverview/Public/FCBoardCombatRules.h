#pragma once
#include <algorithm>
#include <cmath>

namespace FCBoardCombat
{
    // Pure rules for miniature fictional RTS game tokens. All effect values are points.
    struct Health {
        int Maximum100=0,Current100=0,ArmorPct=0;
        constexpr bool Exists() const { return Maximum100>0; }
        constexpr bool Active() const { return Exists()&&Current100>0; }
        constexpr int DisplayHP() const { return (Current100+99)/100; }
        constexpr int DisplayMax() const { return Maximum100/100; }
        constexpr void Initialize(int HP,int Armor) {
            Maximum100=std::clamp(HP,0,10000)*100;Current100=Maximum100;ArmorPct=std::clamp(Armor,0,100);
        }
    };
    constexpr int DamagePoints(int Power100,int ArmorPct,bool bGarrison) {
        const int SafePower=std::clamp(Power100,0,10000000),Armor=std::clamp(ArmorPct,0,100);
        return (SafePower*(100-Armor)+(bGarrison?100:50))/(bGarrison?200:100);
    }
    constexpr int ApplyDamage(Health& H,int Power100,bool bGarrison) {
        if(!H.Active())return 0;
        const int Observed=std::min(H.Current100,DamagePoints(Power100,H.ArmorPct,bGarrison));
        H.Current100-=Observed;return Observed;
    }
    constexpr int ApplyRepair(Health& H,int Power100) {
        if(!H.Active())return 0;
        const int Observed=std::clamp(Power100,0,H.Maximum100-H.Current100);
        H.Current100+=Observed;return Observed;
    }
    constexpr bool CanTick(bool bStarted,bool bPaused,bool bFinished) { return bStarted&&!bPaused&&!bFinished; }
    inline double AdvanceCooldown(double Remaining,double GameSeconds,bool bRunning) {
        return bRunning&&std::isfinite(GameSeconds)&&GameSeconds>0. ? std::max(0.,Remaining-GameSeconds) : Remaining;
    }
    constexpr double BoardDistanceSquared(double DX,double DY) {
        constexpr double Sx=8740./23600.,Sy=5400./17700.;
        return DX*DX*Sx*Sx+DY*DY*Sy*Sy;
    }
    constexpr bool WithinBoardReach(double DX,double DY,double Reach) {
        return Reach>0.&&BoardDistanceSquared(DX,DY)<=Reach*Reach;
    }
}
