#pragma once
#include "FCOverview.h"
#include "FCOverviewMap.h"
#include "FCShilnaHUDProjection.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "FCBoardEnvironmentWorld.h"
#include "InputCoreTypes.h"

// Passive place captions transcribed from the user's orange overlay.
// These are visual game-board artwork anchors only: no objective, score, orders,
// navigation, collision, team association, selection, or world georeferencing.
namespace FCAtnyaLabels {
struct FPlace { double PixelX,PixelY; const TCHAR* Label; };
inline constexpr FPlace Places[]={
    {644.,298.,TEXT("\u0420\u0443\u0441\u0441\u043a\u0438\u0439 \u0423\u0440\u0442\u0435\u043c")},
    {653.,427.,TEXT("\u041a\u0443\u043b\u043b\u0435-\u041a\u0438\u043c\u0438")},
    {844.,616.,TEXT("\u041a\u0430\u0435\u043d\u0441\u0430\u0440")},
    {802.,754.,TEXT("\u0410\u0439\u0448\u0438\u044f\u0437")},
    {578.,860.,TEXT("\u041d\u043e\u0432\u044b\u0439 \u0428\u0438\u043c\u0431\u0435\u0440")},
    {597.,932.,TEXT("\u0421\u0442\u0430\u0440\u044b\u0439 \u0428\u0438\u043c\u0431\u0435\u0440")},
    {332.,1098.,TEXT("\u041a\u0430\u0437\u0430\u043a\u043b\u0430\u0440")},
    {1277.,764.,TEXT("\u0417\u0438\u043b\u044c\u0433\u0438\u043b\u044c\u0434\u0435")},
    {1547.,338.,TEXT("\u041a\u0448\u043a\u043b\u043e\u0432\u043e")},
    {1824.,331.,TEXT("\u0421\u0442\u0430\u0440\u044b\u0439 \u0423\u0437\u044e\u043c")},
    {1884.,550.,TEXT("\u041c\u043e\u043a\u0448\u0430")},
    {1513.,968.,TEXT("\u041d\u043e\u0432\u0430\u044f \u0410\u0442\u043d\u044f")},
    {1850.,991.,TEXT("\u041c\u0435\u043d\u0434\u044e\u0448")},
    {1716.,1098.,TEXT("\u0421\u0442\u0430\u0440\u044b\u0439 \u041c\u0435\u043d\u0433\u0435\u0440")},
    {1266.,1214.,TEXT("\u0428\u0435\u043a\u0430\u043d\u044f\u0441\u044c")}
};
constexpr double HalfX=11800.,HalfY=5900.;
inline FVector2D BoardPoint(const FPlace& P) {
    return {-HalfX+(P.PixelX-20.)*(2.*HalfX)/(2027.-20.),
            -HalfY+(P.PixelY-257.)*(2.*HalfY)/(1274.-257.)};
}
inline double OpacityAt(double Distance) {
    if(!FMath::IsFinite(Distance))return 0.;
    const double T=FMath::Clamp((Distance-2400.)/3200.,0.,1.);return T*T*(3.-2.*T);
}
inline bool IsAtnya(const UWorld* W){return FCBoardEnvironment::ForWorld(W)==&FCBoardEnvironment::Atnya;}
inline void Draw(AHUD& HUD,APlayerController& PC,const FCShilnaHUDProjection& Projection,
    double Distance,double W,double H,double ScoreWidth,bool bHelp,bool bScenery=false)
{
    if(!IsAtnya(PC.GetWorld())||W<620.||H<400.||PC.IsInputKeyDown(EKeys::H))return;
    const float A=bScenery?1.f:static_cast<float>(OpacityAt(Distance));if(A<.12f)return;
    using FCOverviewMap::Rect;
    TArray<Rect,TInlineAllocator<24>> Used;
    // Leave the actual HUD fully usable on either solo or LAN.
    Used.Add({0.,0.,FMath::Min(W,ScoreWidth+22.),bScenery?84.:183.});
    if(!bScenery){
        Used.Add({FMath::Max(0.,W-396.),0.,396.,118.});
        Used.Add({0.,H-45.,W,45.});
        if(bHelp)Used.Add({0.,H-194.,FMath::Min(W,ScoreWidth+32.),194.});
        auto Mini=FCOverviewMap::Layout(static_cast<int>(W),static_cast<int>(H),{HalfX,HalfY});
        if(Mini.w>0.)Used.Add({Mini.x-8.,Mini.y-34.,Mini.w+16.,Mini.h+42.});
    }
    const auto Overlap=[](Rect L,Rect R){return L.x<R.x+R.w&&L.x+L.w>R.x&&L.y<R.y+R.h&&L.y+L.h>R.y;};
    const float Scale=W>=1200.?.87f:.77f;
    for(const auto& P:Places){
        const auto XY=BoardPoint(P);FVector2D Mid;
        // Passive board text projects from its artwork, not a clickable object.
        if(!Projection.Project(FVector(XY.X,XY.Y,8.),Mid))continue;
        float TW=0.,TH=0.;const FString Name(P.Label);HUD.GetTextSize(Name,TW,TH,nullptr,Scale);
        if(TW<=0.f||TH<=0.f)continue;
        const Rect R{Mid.X-TW*.5-3.,Mid.Y-TH*.5-2.,TW+6.,TH+4.};
        if(R.x<4.||R.y<4.||R.x+R.w>W-4.||R.y+R.h>H-4.)continue;
        bool bConflict=false;for(const auto U:Used)if(Overlap(R,U)){bConflict=true;break;}if(bConflict)continue;
        const double X=Mid.X-TW*.5,Y=Mid.Y-TH*.5;
        HUD.DrawText(Name,FLinearColor(.025f,.022f,.016f,.92f*A),X+1.4,Y+1.4,nullptr,Scale);
        HUD.DrawText(Name,FLinearColor(1.f,.55f,.19f,A),X,Y,nullptr,Scale);
        Used.Add(R);
    }
}
inline void Draw(AHUD& HUD,APlayerController& PC,const AFCOverviewPawn& Pawn,
    const FCShilnaHUDProjection& Projection,double W,double H,double ScoreWidth,bool bScenery)
{
    if(!IsAtnya(PC.GetWorld()))return;FVector Eye;FRotator View;PC.GetPlayerViewPoint(Eye,View);
    Draw(HUD,PC,Projection,FVector::Dist(Eye,Pawn.GetActorLocation()),W,H,ScoreWidth,Pawn.IsHelpVisible(),bScenery);
}
}
