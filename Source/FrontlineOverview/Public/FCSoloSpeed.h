#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace FCSoloSpeed
{
// One clock per match. A click changes the label immediately, but the
// simulation switches on the next frame, independent of actor tick order.
class Clock
{
    double Selected=1.0;
    double Previous=1.0;
    std::uint64_t ChangedFrame=0;
public:
    double Rate() const { return Selected; }
    void Reset() { *this=Clock{}; }
    void Cycle(std::uint64_t Frame)
    {
        if(Frame!=ChangedFrame) Previous=Selected;
        ChangedFrame=Frame;
        Selected=Selected==2.0 ? 0.5 : Selected*2.0;
    }
    double Seconds(double Delta,bool Paused,std::uint64_t Frame) const
    {
        if(Paused||!std::isfinite(Delta)||Delta<=0.0)return 0.0;
        return std::min(Delta,0.2)*(Frame==ChangedFrame?Previous:Selected);
    }
};

// The movement integrator has its own cap. Feed small sweeps instead of
// truncating a fast frame at that cap. At most 24 slices for 0.2 s at x2.
template<class Callback>
inline void MovementSteps(double Seconds,Callback&& Step)
{
    if(!(Seconds>0.0)||!std::isfinite(Seconds))return;
    constexpr double MaxStep=1.f/60.f; // Match float tick input without a tiny extra sweep at 60 Hz.
    for(int I=0;I<24 && Seconds>0.0;++I)
    {
        const double Slice=std::min(Seconds,MaxStep);
        Step(static_cast<float>(Slice));
        Seconds-=Slice;
    }
}
}
