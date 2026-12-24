#pragma once
#include "FCAtnyaMarkerGround.h"
// Height binding only: this adapter never changes XY polygons, presence, score, or ownership.
namespace FCObjectiveMarkerSurface {
namespace Areas=FCShilnaObjectiveAreas;
template<class Sample,class Dry>
bool Center(bool Atnya,int I,double& Z,Sample&& SampleTerrain,Dry&& IsDry){
    if(I<0||I>=(Atnya?Areas::AtnyaCount:Areas::Count))return false;
    if(Atnya){Z=FCAtnyaMarkerGround::Centers[I].Z;return true;}
    const auto P=Areas::Areas[I].Center;return SampleTerrain(P.X,P.Y,Z)&&IsDry(P.X,P.Y);
}
template<class Sample,class Emit>
void Boundary(bool Atnya,int I,double CenterZ,Sample&& SampleTerrain,Emit&& Add){
    if(I<0||I>=(Atnya?Areas::AtnyaCount:Areas::Count))return;
    if(Atnya){
        using namespace FCAtnyaMarkerGround;
        for(int N=Offsets[I];N<Offsets[I+1];++N){const auto& P=FCAtnyaMarkerGround::Boundary[N];Add(P.X,P.Y,P.Z+4.);}
        return;
    }
    const auto& A=Areas::Areas[I];
    for(std::size_t J=0;J<A.VertexCount;++J){
        const auto V=A.Outline[J],Next=A.Outline[(J+1)%A.VertexCount];
        const int Split=std::clamp(int(std::ceil(std::hypot(Next.X-V.X,Next.Y-V.Y)/140.)),1,12);
        for(int K=0;K<Split;++K){
            const double T=double(K)/Split,X=V.X+(Next.X-V.X)*T,Y=V.Y+(Next.Y-V.Y)*T;
            double Ground=0.;const double Z=SampleTerrain(X,Y,Ground)?Ground:CenterZ;Add(X,Y,Z+4.);
        }
    }
}
}

