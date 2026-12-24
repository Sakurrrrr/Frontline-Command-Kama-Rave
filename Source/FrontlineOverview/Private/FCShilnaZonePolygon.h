#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <utility>
#include <vector>

// Metric 2D board coordinates; no screen-space thresholds or artificial padding.
namespace FCShilnaZonePolygon {
struct Point { double X,Y; };
using Loop=std::vector<Point>;
inline double Turn(Point A,Point B,Point C){
 return (B.X-A.X)*(C.Y-A.Y)-(B.Y-A.Y)*(C.X-A.X);
}
inline bool Same(Point A,Point B){return A.X==B.X && A.Y==B.Y;}
inline void AppendFootprint(Loop& P,double X,double Y,double HX,double HY,double C,double S){
 for(int i:{-1,1})for(int j:{-1,1}) P.push_back({X+i*HX*C-j*HY*S,Y+i*HX*S+j*HY*C});
}
// One closed boundary for one already-local group. First point is not repeated.
// Group generation, not this presentation layer, owns which homes can cluster.
inline Loop Hull(Loop P){
 std::sort(P.begin(),P.end(),[](Point A,Point B){return A.X!=B.X?A.X<B.X:A.Y<B.Y;});
 P.erase(std::unique(P.begin(),P.end(),Same),P.end());
 if(P.size()<3)return {};
 Loop H; H.reserve(2*P.size());
 auto Append=[&](Point Q,size_t Base){
  while(H.size()>=Base+2 && Turn(H[H.size()-2],H.back(),Q)<=0.) H.pop_back();
  H.push_back(Q);
 };
 for(auto Q:P)Append(Q,0);
 const size_t LowerEnd=H.size()-1;
 for(size_t I=P.size()-1;I-->0;)Append(P[I],LowerEnd);
 H.pop_back();
 return H.size()>=3?H:Loop{};
}
inline bool Contains(const Loop& H,Point P){
 if(H.size()<3||!std::isfinite(P.X)||!std::isfinite(P.Y))return false;
 for(size_t I=0;I<H.size();++I)if(Turn(H[I],H[(I+1)%H.size()],P)<-1.e-7)return false;
 return true;
}
inline double FootDistSq(Point P,double X,double Y,double HX,double HY,double C,double S){
 const double DX=P.X-X,DY=P.Y-Y;
 const double DU=std::max(0.,std::abs(DX*C+DY*S)-HX);
 const double DV=std::max(0.,std::abs(-DX*S+DY*C)-HY);
 return DU*DU+DV*DV;
}
}
