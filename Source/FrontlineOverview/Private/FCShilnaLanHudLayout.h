#pragma once
#include "FCOverviewMap.h"
// One coordinate system for in-match painting / picking, including short viewports.
namespace FCShilnaLanHudLayout {
using FCOverviewMap::Rect;
inline bool Hit(Rect R,double X,double Y){return FCOverviewMap::Contains(R,X,Y);}
inline Rect Mini(int W,int H,FCOverviewMap::Extents Board=FCOverviewMap::Compact){
    return FCOverviewMap::Layout(W,H,Board);
}
inline Rect ShopButton(int W,int H){return {12.,double(H)-47.,double(std::min(172,std::max(92,W/5))),34.};}
inline Rect HelpButton(int W,int H){const auto R=ShopButton(W,H);return {R.x+R.w+5.,R.y,68.,R.h};}
inline Rect ReadyButton(int W,int H){return {double(std::max(8,W-220)),double(H)-47.,204.,34.};}
inline Rect Command(int W,int I){const double CW=std::min(105.,std::max(49.,(double(W)-24.)/4.));return {W-8.-(4-I)*CW,46.,CW-3.,27.};}
inline Rect Shop(int W,int H){const double Width=std::min(double(W)-16.,646.);return {8.,46.,std::max(1.,Width),std::max(1.,std::min(406.,double(H)-102.))};}
inline constexpr int PerPage=8;
inline double RowH(Rect R){return std::max(12.,(R.h-170.)/4.);}
inline Rect Card(Rect R,int I){const double CW=(R.w-24.)/2.;return {R.x+8.+(I%2)*(CW+6.),R.y+62.+(I/2)*RowH(R),CW,RowH(R)-3.};}
inline Rect Category(Rect R,int I){const double CW=(R.w-16.)/9.;return {R.x+8.+I*CW,R.y+34.,CW-2.,24.};}
inline Rect Airfield(Rect R){return {R.x+R.w-252.,R.y+4.,163.,27.};}
inline Rect Page(Rect R,bool Next){return {R.x+R.w-(Next?40.:81.),R.y+4.,35.,27.};}
inline Rect Entry(Rect R){return {R.x+8.,R.y+R.h-105.,R.w-16.,28.};}
inline Rect Carrier(Rect R){return {R.x+8.,R.y+R.h-72.,R.w-16.,28.};}
inline Rect Buy(Rect R){return {R.x+8.,R.y+R.h-38.,R.w-16.,31.};}
}
