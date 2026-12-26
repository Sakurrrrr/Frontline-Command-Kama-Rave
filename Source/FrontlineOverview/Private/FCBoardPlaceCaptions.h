#pragma once
class AHUD;
class APlayerController;
class FCShilnaHUDProjection;
// Passive board-art captions only. Call after the active board is verified as Shilna.
namespace FCBoardPlaceCaptions
{
    void DrawShilna(AHUD& HUD,APlayerController& PC,const FCShilnaHUDProjection& Projection,
                    double CameraDistance,double Width,double Height,double ScoreWidth,bool bHelp);
}
