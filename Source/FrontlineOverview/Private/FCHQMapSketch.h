#pragma once
#include "FCFictionalMinimap.h"
#include "FCMatchContract.h"
#include "FCOverviewMap.h"

namespace FCHQMapSketch {
struct Box { double X,Y,W,H; };
inline FCFictionalMinimap::Sketch For(int Index)
{
    if(!FCMenu::Index(Index,static_cast<int>(FCMatch::Worlds.size())))return {};
    return FCFictionalMinimap::For(FCMatch::Worlds[Index].Id);
}
inline FCOverviewMap::Extents BoundsFor(int Index)
{
    const bool bShilna=FCMenu::Index(Index,static_cast<int>(FCMatch::Worlds.size()))&&FCMatch::Worlds[Index].Id=="shilna";
    return bShilna?FCOverviewMap::Compact:FCOverviewMap::Standard;
}
inline FCOverviewMap::Rect Board(double Width,double Height,FCOverviewMap::Extents Bounds=FCOverviewMap::Standard)
{
    if(Width<100.||Height<72.)return {};
    constexpr double Inset=7.;
    const double W=std::min(Width-2*Inset,(Height-2*Inset)*Bounds.X/Bounds.Y);
    const double H=W*Bounds.Y/Bounds.X;
    return {(Width-W)*.5,(Height-H)*.5,W,H};
}
}