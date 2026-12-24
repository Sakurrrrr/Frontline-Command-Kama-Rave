#include "FCShilnaHomeZone.h"
// Optional real-camera fixture for the miniature strategy board. Never runs in normal gameplay.
#pragma once
#if !UE_BUILD_SHIPPING
namespace {
template<typename FPick>
bool FCCheckHomeZonePick(AFCOverviewGameMode* Game,APlayerController* PC,FPick&& Pick) {
 if(!Game||!PC)return false;
 int32 W=0,H=0;PC->GetViewportSize(W,H);
 auto Visible=[&](const FVector& Q,FVector2D& Pt){
  return PC->ProjectWorldLocationToScreen(Q,Pt,false)&&Pt.X>=W*.12&&Pt.X<=W*.88&&Pt.Y>=H*.16&&Pt.Y<=H*.80;
 };
 int32 Same=INDEX_NONE,Single=INDEX_NONE,Court=INDEX_NONE,Outside=INDEX_NONE;
 bool Ok=true;
 // First suitable *visible witness* per case is checked, including unexpected failures.
 for(int32 G=0;G<FCShilnaHome::Groups();++G){
  if(Same!=INDEX_NONE&&Single!=INDEX_NONE&&Court!=INDEX_NONE&&Outside!=INDEX_NONE)break;
  const auto M=FCShilnaHome::Members(G);if(!M.Num())continue;
  const auto Center=[&](int32 I){const auto& F=FCShilnaHome::At(I);return FVector2D(F.X,F.Y);};
  const auto CheckRoof=[&](int32 I,bool& Match){
   const FVector Q=FCShilnaHome::Roof(I);FVector2D Pt;FVector O,D,Occl;double Distance=0.;
   if(!Visible(Q,Pt)||!PC->DeprojectScreenPositionToWorld(Pt.X,Pt.Y,O,D)||FCShilnaHome::Pick(O,D,&Distance)!=I||
      Game->TraceShilnaTerrain(O,O+D*FMath::Max(0.,Distance-.8),Occl))return false;
   Match=Pick(Pt)==I;return true;
  };
  if(M.Num()==1&&Single==INDEX_NONE){bool Match=false;if(CheckRoof(M[0],Match)){Single=G;Ok&=Match;}}
  if(M.Num()>1&&Same==INDEX_NONE){int32 Tested=0;bool Match=true;
   for(int32 I:M){bool J=false;if(CheckRoof(I,J)){++Tested;Match&=J;}if(Tested>=2)break;}
   if(Tested>=2){Same=G;Ok&=Match;}
  }
  if(Court!=INDEX_NONE&&Outside!=INDEX_NONE)continue;
  // Accept candidate only when it projects to visible terrain and no building blocks the ray.
  auto GroundProbe=[&](FVector2D XY,int32 Expected,int32& Witness){
   const int32 V=FCShilnaHomeZone::Lookup(XY);
   if(Expected==INDEX_NONE?V!=INDEX_NONE:(V==INDEX_NONE||FCShilnaHome::At(V).Group!=Expected))return;
   double Z=0.;if(!Game->SampleShilnaTerrain(XY.X,XY.Y,Z))return;
   const FVector Q(XY.X,XY.Y,Z);FVector2D Pt;FVector O,D,Hit;
   if(!Visible(Q,Pt)||!PC->DeprojectScreenPositionToWorld(Pt.X,Pt.Y,O,D)||
      !Game->TraceShilnaTerrain(O,O+D*140000.,Hit)||FVector::Dist2D(Q,Hit)>.45)return;
   double DirectT=0.;const int32 Direct=FCShilnaHome::Pick(O,D,&DirectT);
   if(Direct!=INDEX_NONE&&DirectT<=FVector::Dist(O,Hit)+.8)return;
   const int32 Got=Pick(Pt);Ok&=Expected==INDEX_NONE?Got==INDEX_NONE:(Got!=INDEX_NONE&&FCShilnaHome::At(Got).Group==Expected);
   Witness=G;
  };
  FVector2D CenterPt=FVector2D::ZeroVector;for(int32 I:M)CenterPt+=Center(I);CenterPt/=M.Num();
  FVector2D ApproxScreen;if(!Visible(FVector(CenterPt.X,CenterPt.Y,FCShilnaHome::Roof(M[0]).Z),ApproxScreen))continue;
  if(M.Num()>1&&Court==INDEX_NONE){
   for(int32 A=0;A<M.Num()&&Court==INDEX_NONE;++A)for(int32 B=A+1;B<M.Num()&&Court==INDEX_NONE;++B){
    for(const double T:{.5,.4,.6,.3,.7,.2,.8}){GroundProbe(Center(M[A])*(1.-T)+Center(M[B])*T,G,Court);if(Court!=INDEX_NONE)break;}
   }
  }
  if(Outside==INDEX_NONE)for(const auto& P:FCShilnaHomeZone::Outline(G)){
   GroundProbe(P+(P-CenterPt).GetSafeNormal()*16.,INDEX_NONE,Outside);if(Outside!=INDEX_NONE)break;
  }
 }
 Ok&=Same!=INDEX_NONE&&Single!=INDEX_NONE&&Court!=INDEX_NONE&&Outside!=INDEX_NONE;
 UE_LOG(LogTemp,Display,TEXT("FRONTLINE_HOME_ZONE_PICK %s roof_pair_group=%d singleton_group=%d courtyard_group=%d open_ground_near_group=%d"),Ok?TEXT("PASS"):TEXT("FAIL"),Same,Single,Court,Outside);
 return Ok;
}
}
#endif
