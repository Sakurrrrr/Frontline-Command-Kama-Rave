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
}
