#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// Local presentation, in radians and fractions of model size. No commands or hit tests.
namespace FCUnitMotion {
inline constexpr double Tau=6.283185307179586;
inline double Wrap(double Value){return std::remainder(Value,Tau);}
inline double Ease(double T){T=std::clamp(T,0.,1.);return T*T*(3.-2.*T);}
inline double Pulse(double Age,double Peak,double End){
    if(Age<=0.||Age>=End)return 0.;
    return Age<Peak?Ease(Age/Peak):1.-Ease((Age-Peak)/(End-Peak));
}
// This short-lived cue is attached to a visible piece only. Never send a target ID.
// Low byte is the event serial and service bit. A zero high byte means no bearing.
inline std::uint16_t Encode(unsigned Serial,bool Repair,bool BothVisible,double Yaw){
    const unsigned Angle=BothVisible&&std::isfinite(Yaw)?
        1u+unsigned(std::round((Wrap(Yaw)/Tau+.5)*254.)):0u;
    return std::uint16_t((Serial&127u)|(Repair?128u:0u)|(Angle<<8));
}
struct Observation {
    int Health=0;
    std::uint16_t Cue=0;
    bool Flash=false;
    bool Trigger(const Observation* Old)const{
        return Old&&Flash&&(!Old->Flash||((Old->Cue^Cue)&127u));
    }
    bool Damaged(const Observation* Old)const{return Old&&Health>0&&Health<Old->Health;}
    bool Repair()const{return (Cue&128u)!=0;}
    bool Aimed()const{return (Cue>>8)!=0;}
    double Bearing()const{return ((double(Cue>>8)-1.)/254.-.5)*Tau;}
};
struct Pose{
    double Pitch=0.,Roll=0.,Back=0.,Lift=0.,Yaw=0.,Kick=0.;
};
inline double RotorRate(int Id,double Speed,double Surge){
    // radians/sec. Avoid a common phase and fixed multiples of the LAN sample rate.
    return 15.6+double(unsigned(Id)*37u%23u)*.071+2.8*std::clamp(Speed,0.,1.)+.85*Surge;
}
// Analytic underdamped response to a piecewise constant input. Includes settling after a stop.
struct Suspension {
    double Value=0.,Rate=0.;
    void Step(double Dt,double Target,double Decay,double Frequency){
        if(!(Dt>0.)||!std::isfinite(Dt)||!std::isfinite(Target))return;
        const double Y=Value-Target,E=std::exp(-Decay*Dt);
        const double A=std::cos(Frequency*Dt),B=std::sin(Frequency*Dt)/Frequency;
        Value=Target+E*(Y*A+(Rate+Decay*Y)*B);
        Rate=E*(Rate*A-(Decay*Rate+(Decay*Decay+Frequency*Frequency)*Y)*B);
    }
    bool Active()const{return std::abs(Value)>.001||std::abs(Rate)>.01;}
};
struct State {
    double FireAge=2.,HitAge=2.,WorkAge=2.,AimAge=2.,TargetYaw=0.;
    double Throttle=0.,Surge=0.,Lean=0.,AimOffset=0.;
    unsigned Volley=0,Hits=0;
    Suspension Longitudinal{},Lateral{};
    void Action(bool Service,bool HasDirection,double Yaw){
        if(Service)WorkAge=0.;
        else{FireAge=0.;++Volley;}
        AimAge=HasDirection&&std::isfinite(Yaw)?0.:2.;
        if(AimAge==0.)TargetYaw=Yaw;
    }
    void Impact(){HitAge=0.;++Hits;}
    bool Active()const{
        return FireAge<.78||HitAge<.63||WorkAge<.75||AimAge<.72||Longitudinal.Active()||Lateral.Active()||
               Throttle>.001||std::abs(Surge)>.001||std::abs(Lean)>.001||std::abs(AimOffset)>.001;
    }
    void Advance(double Dt,bool Moving,double Heading,double TurnSpeed){
        if(!(Dt>0.)||!std::isfinite(Dt))return;
        FireAge=std::min(2.,FireAge+Dt);HitAge=std::min(2.,HitAge+Dt);
        WorkAge=std::min(2.,WorkAge+Dt);AimAge=std::min(2.,AimAge+Dt);
        const double Gain=1.-std::exp(-9.*Dt);
        const double V=Moving?1.:0.;
        Surge+=((V-Throttle)-Surge)*Gain;
        Throttle+=(V-Throttle)*(1.-std::exp(-5.*Dt));
        Lean+=(std::clamp(TurnSpeed*.45,-1.,1.)*Throttle-Lean)*Gain;
        Longitudinal.Step(Dt,V,6.8,10.5);
        Lateral.Step(Dt,std::clamp(TurnSpeed*.45,-1.,1.)*Throttle,7.2,8.);
        const double Target=AimAge<.72?std::clamp(Wrap(TargetYaw-Heading),-1.15,1.15):0.;
        AimOffset+=(Target-AimOffset)*(1.-std::exp(-13.*Dt));
    }
    Pose Gun(int Role)const{
        Pose G;
        // Recoil travels along the barrel. Recovery and gun lift end at their exact bind pose.
        G.Kick=Pulse(FireAge,.042,Role==3?.41:.32);
        G.Pitch=.033*G.Kick-.012*Pulse(FireAge-.18,.14,.34)
               + (Role==3?.125:.032)*Pulse(AimAge,.18,.72);
        return G;
    }
    Pose Soldier(int Index,double Speed)const{
        const double Delay=.027*((unsigned(Index)*5u+Volley)%6u);
        const double Fire=Pulse(FireAge-Delay,.042,.245);
        const double Flinch=Pulse(HitAge-.36*Delay,.06,.46);
        const double Recovery=Pulse(FireAge-Delay-.19,.16,.44);
        const double Brace=Pulse(AimAge,.065,.62)*(1.-.65*Speed);
        const double Hand=Index%2?1.:-1.;
        Pose P;
        P.Pitch=-.074*Speed+.115*Fire-.21*Flinch-.068*Brace-.054*Recovery-.04*Surge;
        P.Roll=Hand*(.025*Fire+.115*Flinch+.026*Recovery)-.061*Lateral.Value;
        P.Yaw=AimOffset*(.85-.48*Speed)+Hand*(.048*Recovery-.082*Flinch);
        P.Back=.022*Fire;
        P.Lift=-.034*Flinch-.012*Brace-.007*Recovery;
        return P;
    }
    Pose Body(int Role,double Clock,int Id)const{
        Pose P;
        const double H=Pulse(HitAge,.058,.39),K=Pulse(FireAge,.044,.26);
        const double Side=(unsigned(Id)+Hits)%2?1.:-1.;
        const double Return=Pulse(HitAge-.14,.105,.43);
        const double Heave=Longitudinal.Value-Throttle;
        const double Sway=Lateral.Value;
        const double Beat=Clock*(1.68+.026*(unsigned(Id)%9u))+Id;
        const double Work=Pulse(WorkAge,.13,.51)-.32*Pulse(WorkAge-.27,.14,.43);
        P.Kick=K;
        if(Role==7){
            P.Pitch=.055*Surge+.021*Heave+.011*std::sin(Beat)-.05*K+.05*H-.029*Return;
            P.Roll=Side*(.145*H+.043*K-.052*Return)-.073*Sway+.013*std::sin(.77*Beat);
            P.Lift=.030*std::sin(Beat)+.018*std::sin(.61*Beat)-.049*Sway*Sway;
        }else if(Role==6){
            P.Pitch=-.13*Throttle-.21*Surge+.094*Heave+.06*K-.08*H+.033*Return+.012*std::cos(Beat);
            P.Roll=-.207*Sway+.032*std::sin(Beat)+Side*(.135*H-.06*Return);
            P.Lift=.046*std::sin(1.49*Beat)+.021*std::sin(.6*Beat)-.092*Heave-.035*H;
            P.Yaw=(AimOffset*.50+.023*std::sin(Beat*.58))*(1.-Throttle);
        }else{
            const double Mass=Role==2?1.:Role==3?.85:Role==0?.44:.35;
            P.Pitch=Mass*(.067*K-.017*Pulse(FireAge-.12,.09,.36))-.05*H+.026*Return+(.052*Surge+.055*Heave)*(1.18-.49*Mass)-.033*Work;
            P.Roll=-(.065-.033*Mass)*Sway+Side*(.077*H-.032*Return+.021*Work);
            P.Back=.022*Mass*K;
            P.Lift=.009*H-.008*Return-.006*Work;
        }
        return P;
    }
};
}
