#include "FCShilnaHome.h"
#include "FCShilnaBuildingGeometry.h"
namespace FCShilnaHome {
namespace {
constexpr double Bin=192.;
FIntPoint Cell(double X,double Y){
 // Source footprints and cursor rays are bounded to the miniature board. Clamp
 // the numerical endpoints too, before narrowing UE5's double floor result.
 const auto Grid=[](double V){return static_cast<int32>(FMath::FloorToInt(FMath::Clamp(V,-32768.,32768.)/Bin));};
 return FIntPoint(Grid(X),Grid(Y));
}
struct FIndex {
 TArray<TArray<int32>> Blocks; TMap<FIntPoint,TArray<int32>> Cells;
 double Lo=1.e10,Hi=-1.e10;
 explicit FIndex(FCAuthoredMap::Id M){
  for(int32 I=0;I<FCShilnaBuildingData::HomeCount(M);++I){const auto& H=FCShilnaBuildingData::HomeAt(M,I);if(H.Group>=Blocks.Num())Blocks.SetNum(H.Group+1);Blocks[H.Group].Add(I);
   Lo=FMath::Min(Lo,double(H.Lo));Hi=FMath::Max(Hi,double(H.Hi));const double A=FMath::Abs(H.C)*H.HX+FMath::Abs(H.S)*H.HY+1.,B=FMath::Abs(H.S)*H.HX+FMath::Abs(H.C)*H.HY+1.;
   const auto L=Cell(H.X-A,H.Y-B),R=Cell(H.X+A,H.Y+B);
   for(int32 X=L.X;X<=R.X;++X)for(int32 Y=L.Y;Y<=R.Y;++Y)Cells.FindOrAdd(FIntPoint(X,Y)).Add(I);
  }
 }
};
const FIndex& Index(){const auto M=FCAuthoredMap::Active();if(M==FCAuthoredMap::Id::Atnya){static const FIndex A(M);return A;}static const FIndex S(M);return S;}
bool Clip(double P,double V,double A,double B,double& T0,double& T1){
 if(FMath::Abs(V)<1.e-10)return P>=A&&P<=B;
 double S=(A-P)/V,E=(B-P)/V;if(S>E)Swap(S,E);T0=FMath::Max(T0,S);T1=FMath::Min(T1,E);return T0<=T1;
}
}
int32 Count(){return FCShilnaBuildingData::HomeCount(FCAuthoredMap::Active());} int32 Groups(){return Index().Blocks.Num();}
const FFoot& At(int32 H){check(H>=0&&H<Count());return FCShilnaBuildingData::HomeAt(FCAuthoredMap::Active(),H);}
TConstArrayView<int32> Members(int32 G){return MakeArrayView(Index().Blocks[G]);}
FVector Roof(int32 H){const auto& R=At(H);return {R.X,R.Y,R.Hi};}
int32 Nearest(FVector2D P){
 int32 K=INDEX_NONE; double B=1.e30;for(int32 I=0;I<Count();++I){const auto& D=At(I);const double V=FVector2D::DistSquared(P,FVector2D(D.X,D.Y));if(V<B){B=V;K=I;}}return K;
}
FVector2D Door(int32 I,FVector2D From){
 const auto& H=At(I);
 const double DX=From.X-H.X,DY=From.Y-H.Y;
 const double U=DX*H.C+DY*H.S,V=-DX*H.S+DY*H.C;
 // Choose nearest facade from the arriving unit; keep the approach and release at the same dry point.
 double A=FMath::Clamp(U,-.65*H.HX,.65*H.HX),B=FMath::Clamp(V,-.65*H.HY,.65*H.HY);
 if(FMath::Abs(U)/H.HX>FMath::Abs(V)/H.HY)A=(U>=0?1.:-1.)*(H.HX+4.);
 else B=(V>=0?1.:-1.)*(H.HY+4.);
 return {H.X+A*H.C-B*H.S,H.Y+A*H.S+B*H.C};
}
int32 Pick(FVector O,FVector D,double* OutDistance){
 if(O.ContainsNaN()||D.ContainsNaN()||D.Z>=-1.e-6)return INDEX_NONE;
 const auto& Ix=Index();const auto& Bnd=FCAuthoredMap::Desc();double T0=0.,T1=150000.;
 if(!Clip(O.Z,D.Z,Ix.Lo-1.,Ix.Hi+1.,T0,T1)||!Clip(O.X,D.X,-Bnd.X-700.,Bnd.X+700.,T0,T1)||!Clip(O.Y,D.Y,-Bnd.Y-650.,Bnd.Y+650.,T0,T1))return INDEX_NONE;
 const auto A=O+D*T0,B=O+D*T1;auto CellNow=Cell(A.X,A.Y);const auto End=Cell(B.X,B.Y);
 const int32 SX=D.X>0.?1:-1,SY=D.Y>0.?1:-1;constexpr double Inf=1.e30;
 auto EdgeT=[&](double P,double V,int32 C,int32 Sign){return FMath::Abs(V)>1.e-10 ? (((C+(Sign>0?1:0))*Bin-P)/V) : Inf;};
 double NextX=EdgeT(O.X,D.X,CellNow.X,SX),NextY=EdgeT(O.Y,D.Y,CellNow.Y,SY);
 const double StepX=FMath::Abs(D.X)>1.e-10?Bin/FMath::Abs(D.X):Inf,StepY=FMath::Abs(D.Y)>1.e-10?Bin/FMath::Abs(D.Y):Inf;
 int32 Best=INDEX_NONE;double BestT=T1;
 for(int32 Limit=0;Limit<320;++Limit){
  if(const auto* List=Ix.Cells.Find(CellNow))for(int32 I:*List){const auto& H=At(I);
   const double X=O.X-H.X,Y=O.Y-H.Y;
   double S=T0,E=BestT;
   if(Clip(X*H.C+Y*H.S,D.X*H.C+D.Y*H.S,-H.HX,H.HX,S,E)&&
      Clip(-X*H.S+Y*H.C,-D.X*H.S+D.Y*H.C,-H.HY,H.HY,S,E)&&Clip(O.Z,D.Z,H.Lo,H.Hi,S,E)&&
      (S<BestT||(S==BestT&&(Best==INDEX_NONE||I<Best)))){BestT=S;Best=I;}
  }
  if(CellNow==End||FMath::Min(NextX,NextY)>BestT)break;
  if(NextX<NextY){CellNow.X+=SX;NextX+=StepX;}else{CellNow.Y+=SY;NextY+=StepY;}
 }
 if(Best!=INDEX_NONE&&OutDistance)*OutDistance=BestT;
 return Best;
}
}
