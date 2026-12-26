#pragma once
// Input collected by the solo purchase overlay only. It never synthesizes game keys
// or unit commands; the existing board-camera integrator consumes one frame at a time.
namespace FCReserveCamera {
enum class Key : unsigned { None, Forward, Up, Back, Down, Right, ArrowRight, Left, ArrowLeft,
    YawLeft, YawRight, PitchUp, PitchUpAlt, PitchDown, PitchDownAlt, ShiftL, ShiftR,
    CtrlL, CtrlR, ZoomIn, ZoomOut };
constexpr unsigned Bit(Key K){return K==Key::None?0u:1u<<(unsigned(K)-1);}
struct Frame {
    unsigned Held=0;
    double Wheel=0., Zoom=0., DX=0., DY=0.;
    bool Orbit=false;
    bool Has(Key K) const {return (Held&Bit(K))!=0;}
    double Forward() const {return int(Has(Key::Forward)||Has(Key::Up))-int(Has(Key::Back)||Has(Key::Down));}
    double Side() const {const bool Ctrl=Has(Key::CtrlL)||Has(Key::CtrlR);
        return int(Has(Key::Right)||Has(Key::ArrowRight))-int((!Ctrl&&Has(Key::Left))||Has(Key::ArrowLeft));}
    double Yaw() const {return int(Has(Key::YawRight))-int(Has(Key::YawLeft));}
    double Pitch() const {return int(Has(Key::PitchUp)||Has(Key::PitchUpAlt))-int(Has(Key::PitchDown)||Has(Key::PitchDownAlt));}
    bool Fast() const {return Has(Key::ShiftL)||Has(Key::ShiftR);}
    void Set(Key K,bool Down,bool Repeat=false){
        if(Down){Held|=Bit(K);if(!Repeat)Zoom+=int(K==Key::ZoomIn)-int(K==Key::ZoomOut);}
        else Held&=~Bit(K);
    }
    void FinishFrame(){Wheel=Zoom=DX=DY=0.;}
};
}
