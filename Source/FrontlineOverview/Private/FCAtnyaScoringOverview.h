#pragma once
#include "FCOverview.h"
#include "FCObjectiveLoopComponent.h"
#include "InputCoreTypes.h"
#include "FCAtnyaMarkerGround.h"
#include "FCOverviewMap.h"
#include "FCShilnaHUDProjection.h"
#include "FCSoloLabelLayout.h"
#include "Engine/Canvas.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
// Full-map mode normally drops the match HUD. Keep real Atnya scoring zones visible,
// not decorative copies, even here. H restores the previous unobstructed scenery view.
namespace FCAtnyaScoringOverview {
inline void Draw(AHUD& HUD,APlayerController& PC,const AFCOverviewGameMode& GM,
    const FCShilnaHUDProjection& Projection,float W,float H,float ScoreWidth)
{
    if(W<620.f||H<400.f||!GM.IsAtnya()||!GM.UsesShilnaAuthoredObjectiveAreas()||PC.IsInputKeyDown(EKeys::H))return;
    using namespace FCAtnyaMarkerGround;
    const auto View=FCOverviewMap::Rect{0.,0.,W,H};
    for(int I=0;I<FCShilnaObjectiveAreas::AtnyaCount;++I){
        FVector Position;float Radius;
        if(!GM.GetSoloMapMarkerGeometry(I,Position,Radius))continue;
        const auto& A=FCShilnaObjectiveAreas::AtnyaAreas[I];
        const auto Owner=GM.GetSoloMapMarkerOwner(I);
        const auto Color=GM.IsSoloMapMarkerContested(I)?FLinearColor(.97f,.88f,.30f,.98f):
            Owner==EFCObjectiveSide::Amber?FLinearColor(.99f,.57f,.30f,.98f):
            Owner==EFCObjectiveSide::Teal?FLinearColor(.36f,.88f,.69f,.98f):FLinearColor(.87f,.9f,.85f,.95f);
        const auto ProjectCorner=[&](int J,FVector2D& Out){const auto& N=Boundary[Corners[I][J]];return Projection.Project({N.X,N.Y,N.Z+4.},Out);};
        FVector2D L,R;bool bPrev=ProjectCorner(int(A.VertexCount)-1,L);
        for(int J=0;J<int(A.VertexCount);++J){
            const bool bHere=ProjectCorner(J,R);
            if(bPrev&&bHere){
                FCOverviewMap::Point S{L.X,L.Y},E{R.X,R.Y};
                if(FCSoloLabelLayout::ClipOrderLine(W,H,S,E))HUD.DrawLine(S.x,S.y,E.x,E.y,Color,1.35f);
            }
            if(bHere)L=R;
            bPrev=bHere;
        }
        FVector2D Pin;if(!Projection.Project(Position+FVector(0,0,4.),Pin)||!FCOverviewMap::Contains(View,Pin.X,Pin.Y))continue;
        const FVector2D Size(26,18);
        const FCOverviewMap::Rect Box{Pin.X-Size.X*.5,Pin.Y-Size.Y*.5,Size.X,Size.Y};
        if(Box.x<2||Box.y<2||Box.x+Box.w>W-2||Box.y+Box.h>H-2||FCSoloLabelLayout::Intersects(Box,{8,8,ScoreWidth+12.,70.}))continue;
        HUD.DrawRect(FLinearColor(.02f,.04f,.04f,.87f),Box.x,Box.y,Box.w,Box.h);
        HUD.DrawText(FString::Printf(TEXT("+%d"),A.Income),Color,Box.x+5.,Box.y+1.,nullptr,.77f);
    }
}
}

