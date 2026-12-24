#pragma once
#include "FCExpandedCards.h"
#include "FCAuthoredMap.h"
namespace FCShilnaFigureScale {
inline constexpr double Body=59./2016.;
inline double ForMap(){return Body*FCAuthoredMap::Scale();}
inline constexpr double Visual(int group,int local){return Body*((group==0&&FCExpanded::Art(local)==15)?.90:1.);}
inline double VisualForMap(int group,int local){return FCAuthoredMap::Active()==FCAuthoredMap::Id::Atnya?ForMap():Visual(group,local);}
}
