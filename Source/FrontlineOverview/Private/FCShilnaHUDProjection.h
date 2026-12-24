#pragma once
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SceneView.h"

// One authoritative UE projection per local HUD pass. Uses the exact same constrained rect,
// projection functions and controller post-process callback as UGameplayStatics. No across-frame state.
class FCShilnaHUDProjection
{
public:
    FCShilnaHUDProjection(const APlayerController& InPlayer,bool bForShilna)
        : Player(InPlayer),bEnabled(bForShilna&&!ForceLegacy()) {}
    bool Project(const FVector& World,FVector2D& Screen) const
    {
        if(!bEnabled)return Player.ProjectWorldLocationToScreen(World,Screen,false);
        if(!Sample()){Screen=FVector2D::ZeroVector;return false;}
        return FSceneView::ProjectWorldToScreen(World,ViewRect,Matrix,Screen)
            &&Player.PostProcessWorldToScreen(World,Screen,false);
    }
    bool Deproject(double X,double Y,FVector& World,FVector& Direction) const
    {
        if(!bEnabled)return Player.DeprojectScreenPositionToWorld(X,Y,World,Direction);
        if(!Sample()){World=Direction=FVector::ZeroVector;return false;}
        if(!bInverseReady){Inverse=Matrix.InverseFast();bInverseReady=true;}
        FSceneView::DeprojectScreenToWorld({X,Y},ViewRect,Inverse,World,Direction);
        return true;
    }

private:
    static bool ForceLegacy()
    {
        static const bool bOld=FParse::Param(FCommandLine::Get(),TEXT("FCShilnaHUDLegacyProjection"));
        return bOld;
    }
    bool Sample() const
    {
        if(bTried)return bReady;
        bTried=true;
        const auto* LP=Player.GetLocalPlayer();
        FSceneViewProjectionData Data;
        if(!LP||!LP->ViewportClient||!LP->GetProjectionData(LP->ViewportClient->Viewport,Data))return false;
        ViewRect=Data.GetConstrainedViewRect();Matrix=Data.ComputeViewProjectionMatrix();
        bReady=true;return true;
    }

    const APlayerController& Player;
    const bool bEnabled;
    mutable bool bTried=false,bReady=false,bInverseReady=false;
    mutable FIntRect ViewRect;
    mutable FMatrix Matrix,Inverse;
};
