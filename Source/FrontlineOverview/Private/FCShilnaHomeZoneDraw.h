#pragma once
#include "FCShilnaHomeZone.h"

// One terrain-following loop per active parcel, not a solid world floor.
namespace FCShilnaHomeZoneDraw {
struct TerrainCache {
 TWeakObjectPtr<AFCOverviewGameMode> Owner; TMap<int32,TArray<FVector>> Points;
 const TArray<FVector>& Get(AFCOverviewGameMode* Game,int32 Group){
  if(Owner.Get()!=Game){Points.Reset();Owner=Game;}
  if(const auto* P=Points.Find(Group))return *P;
  // Only visited areas need height samples. Keep the HUD cache bounded.
  if(Points.Num()>=256)Points.Reset();
  auto& Out=Points.Add(Group);const auto Loop=FCShilnaHomeZone::Outline(Group);
  const auto M=FCShilnaHome::Members(Group);if(Loop.Num()<3||M.Num()==0)return Out;
  for(int32 I=0;I<Loop.Num();++I){
   const auto A=Loop[I],B=Loop[(I+1)%Loop.Num()];
   const int32 Steps=FMath::Clamp(int32(FMath::CeilToDouble((B-A).Size()/24.)),1,16);
   for(int32 K=0;K<Steps;++K){const auto XY=A+(B-A)*(double(K)/Steps);double Z=0.;
    if(!Game || !Game->SampleShilnaTerrain(XY.X,XY.Y,Z)){
     double Best=1.e30;for(const int32 H:M){const auto& F=FCShilnaHome::At(H);
      const double D=FVector2D::DistSquared(XY,FVector2D(F.X,F.Y));if(D<Best){Z=F.Lo;Best=D;}}
    }
    Out.Emplace(XY.X,XY.Y,Z+.6);
   }
  }
  return Out;
 }
};
inline void Draw(AHUD* HUD,APlayerController* PC,AFCOverviewGameMode* Game,int32 G,int32 W,int32 H,const FLinearColor& Ink,float Width){
 static TerrainCache Cache;
 const auto& P=Cache.Get(Game,G);if(P.Num()<3)return;
 FVector2D A,B;bool First=PC->ProjectWorldLocationToScreen(P.Last(),A,false);
 for(const auto& Q:P){const bool Second=PC->ProjectWorldLocationToScreen(Q,B,false);
  if(First&&Second){FCOverviewMap::Point S{A.X,A.Y},E{B.X,B.Y};
   if(FCSoloLabelLayout::ClipOrderLine(W,H,S,E)){
    HUD->DrawLine(S.x,S.y,E.x,E.y,FLinearColor(.024f,.043f,.035f,.85f),Width+1.5f);
    HUD->DrawLine(S.x,S.y,E.x,E.y,Ink,Width);
   }
  }
  if(Second)A=B;
  First=Second;
 }
}
}
