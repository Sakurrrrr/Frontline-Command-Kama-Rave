#pragma once
#include "FCFullPortOrders.h"

// Keep the local path trace bounded while still showing every actual Shift-click.
// Don't join two projected points across omitted road bends or mark detours as commands.
namespace FCPlayerRoutePreview
{
template<class Visitor> void Visit(const FCFullPortOrder::Queue& Q,Visitor&& Draw)
{
    constexpr auto Detail=FCFullPortOrder::Queue::Capacity;
    const auto N=std::min(Q.Count,Q.Items.size());
    std::size_t Previous=0,Ends=0;
    for(std::size_t I=0;I<N;++I)
    {
        const bool Show=Q.Items[I].IsCommandEnd&&Ends<Detail;
        if(I>=Detail&&!Show)continue;
        Draw(I,I==0||I==Previous+1,Show,Show&&Ends==0);
        Previous=I;
        if(Show)++Ends;
    }
}

// The full selected route uses at most 128 projections across the group,
// including all eight command markers per unit. A gap never draws a false chord.
template<class Visitor> void Trace(const FCFullPortOrder::Queue& Q,std::size_t Selected,Visitor&& Draw)
{
    using Queue=FCFullPortOrder::Queue;
    if(!Selected||Selected>Queue::Capacity)return;
    const auto EndCount=Q.Commands();
    const auto Detail=2*Queue::RoutedCapacity/Selected-std::min(EndCount,Queue::Capacity);
    std::size_t Ends=0,Index=0,Used=0;
    bool Connected=true;
    for(auto Part=&Q;Part;Part=Part->Following.get()){
        for(std::size_t I=0;I<std::min(Part->Count,Part->Items.size());++I,++Index){
            const auto& W=Part->Items[I];
            if(W.IsCommandEnd){
                if(Ends>=Queue::Capacity)return;
                ++Ends;
            }else if(Used>=Detail){Connected=false;continue;}
            else ++Used;
            Draw(W,Index,Connected,W.IsCommandEnd?Ends:0);
            Connected=true;
        }
    }
}

enum class Receipt { None, Full, Water, Rejected, Partial, Queued, Accepted };
inline Receipt Feedback(int Requested,int Accepted,bool Append,bool Full,bool WetGround){
    if(Requested<=0)return Receipt::None;
    if(Accepted>0)return Accepted<Requested?Receipt::Partial:Append?Receipt::Queued:Receipt::Accepted;
    if(WetGround)return Receipt::Water;
    return Append&&Full?Receipt::Full:Receipt::Rejected;
}
}
