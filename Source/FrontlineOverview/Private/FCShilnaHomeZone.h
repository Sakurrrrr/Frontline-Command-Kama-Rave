#pragma once
#include "FCShilnaHome.h"
#include "FCAuthoredMap.h"
#include "FCShilnaZonePolygon.h"

// Hover, inputs and HUD must share exactly the same world-space boundary.
namespace FCShilnaHomeZone {
namespace Detail {
struct Region {FCShilnaZonePolygon::Loop Poly; TArray<FVector2D> Boundary;};
constexpr double BinSize=128.;
inline FIntPoint Cell(double X,double Y){return {int32(FMath::FloorToDouble(X/BinSize)),int32(FMath::FloorToDouble(Y/BinSize))};}
struct Index {
 TArray<Region> Regions;
 TMap<FIntPoint,TArray<int32>> Grid;
 Index(){
  Regions.SetNum(FCShilnaHome::Groups());
  for(int32 G=0;G<Regions.Num();++G){
   auto& R=Regions[G];FCShilnaZonePolygon::Loop V;
   const auto M=FCShilnaHome::Members(G);V.reserve(M.Num()*4);
   for(const auto I:M){const auto& F=FCShilnaHome::At(I);
    FCShilnaZonePolygon::AppendFootprint(V,F.X,F.Y,F.HX,F.HY,F.C,F.S);}
   R.Poly=FCShilnaZonePolygon::Hull(std::move(V));
   if(R.Poly.empty())continue;
   double X0=R.Poly[0].X,Y0=R.Poly[0].Y,X1=X0,Y1=Y0;
   R.Boundary.Reserve(int32(R.Poly.size()));
   for(const auto P:R.Poly){R.Boundary.Emplace(P.X,P.Y);
    X0=FMath::Min(X0,P.X);Y0=FMath::Min(Y0,P.Y);X1=FMath::Max(X1,P.X);Y1=FMath::Max(Y1,P.Y);}
   auto A=Cell(X0,Y0),B=Cell(X1,Y1);
   for(int32 X=A.X;X<=B.X;++X)for(int32 Y=A.Y;Y<=B.Y;++Y)Grid.FindOrAdd(FIntPoint(X,Y)).Add(G);
  }
 }
};
inline const Index& Info(){if(FCAuthoredMap::Active()==FCAuthoredMap::Id::Atnya){static const Index A;return A;}static const Index S;return S;}
}
inline TConstArrayView<FVector2D> Outline(int32 G){
 const auto& R=Detail::Info().Regions;
 return R.IsValidIndex(G)?MakeArrayView(R[G].Boundary):TConstArrayView<FVector2D>{};
}
inline int32 Lookup(FVector2D P){
 if(!FMath::IsFinite(P.X)||!FMath::IsFinite(P.Y)||FMath::Abs(P.X)>1000000.||FMath::Abs(P.Y)>1000000.)return INDEX_NONE;
 const auto& Ix=Detail::Info();const auto* Groups=Ix.Grid.Find(Detail::Cell(P.X,P.Y));
 if(!Groups)return INDEX_NONE;
 double Best=1.e30;int32 House=INDEX_NONE;
 for(const int32 G:*Groups){
  if(!FCShilnaZonePolygon::Contains(Ix.Regions[G].Poly,{P.X,P.Y}))continue;
  for(const int32 I:FCShilnaHome::Members(G)){
   const auto& F=FCShilnaHome::At(I);
   const double D=FCShilnaZonePolygon::FootDistSq({P.X,P.Y},F.X,F.Y,F.HX,F.HY,F.C,F.S);
   if(D<Best || (D==Best&&(House==INDEX_NONE || I<House))){Best=D;House=I;}
  }
 }
 return House;
}
}
