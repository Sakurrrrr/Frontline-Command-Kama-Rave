#pragma once
#include "FCShilnaLanHudLayout.h"
#include "FCMatchContract.h"
#include "GameFramework/HUD.h"
#include "Engine/Engine.h"

// Only display data crosses this boundary. Neither HUD owns simulation or issues orders.
namespace FCMatchHudPresentation {
using namespace FCShilnaLanHudLayout;
struct Snapshot {
    FCMatch::World Map;
    bool Deployment, Destruction;
    int Seconds, Amber, Teal, Credits;
};
inline const TCHAR* MapName(FCMatch::World M) {
    switch(M){case FCMatch::World::Atnya:return TEXT("Атня"); case FCMatch::World::Shilna:return TEXT("Шильна"); default:return TEXT("Карта");}
}
inline const TCHAR* MoveHelp(){return TEXT("ПКМ: ход | Ctrl/Alt+ПКМ: Fast March | Shift: очередь");}
inline const TCHAR* MoveHelpShort(){return TEXT("Ctrl/Alt+ПКМ: марш | Shift: очередь");}
inline FLinearColor Ink(){return FLinearColor(.009f,.021f,.028f,.93f);}
inline FLinearColor Gold(){return FLinearColor(1,.75f,.22f);}
inline FLinearColor White(){return FLinearColor(.94f,.97f,.99f);}
inline void Fitted(AHUD& Hud,Rect B,const FString& S,FLinearColor Color,float Scale=1.f) {
    if(S.IsEmpty() || B.w<10 || B.h<=0 || !GEngine)return;
    const auto Font=GEngine->GetSmallFont();float W=0,H=0;Hud.GetTextSize(S,W,H,Font,Scale);
    FString Label=S;
    if(W>B.w-10){int Lo=0,Hi=S.Len();while(Lo<Hi){const int N=(Lo+Hi+1)/2;
        Hud.GetTextSize(S.Left(N)+TEXT("…"),W,H,Font,Scale);if(W>B.w-10)Hi=N-1;else Lo=N;}
        if(!Lo)return;
        Label=S.Left(Lo)+TEXT("…");
    }
    Hud.DrawText(Label,Color,B.x+5,B.y+FMath::Max(1.,(B.h-H)*.5),Font,Scale);
}
inline void DrawHeader(AHUD& Hud,int W,const Snapshot& S) {
    Hud.DrawRect(Ink(),0,0,W,40);
    const int Right=FMath::Clamp(W/5,76,145);
    const int Left=FMath::Min(192,W/3);
    const FString Map=FString(MapName(S.Map)).ToUpper();
    Fitted(Hud,{8,0,double(Left-8),40},S.Deployment?Map+TEXT(" / Расстановка"):Map,Gold(),1.08f);
    const int T=FMath::Max(0,S.Seconds);
    const FString C=W>=760?FString::Printf(TEXT("%s   •   %02d:%02d   •   А %d : %d Б"),S.Destruction?TEXT("Уничтожение"):TEXT("Захват"),T/60,T%60,S.Amber,S.Teal)
        : FString::Printf(TEXT("%02d:%02d  •  %d : %d"),T/60,T%60,S.Amber,S.Teal);
    Fitted(Hud,{double(Left),0,double(W-Left-Right),40},C,White());
    Fitted(Hud,{double(W-Right),0,double(Right),40},FString::Printf(TEXT("Резерв  %d"),S.Credits),Gold(),1.05f);
}
inline void DrawChip(AHUD& Hud,Rect B,const FString& S,bool Active=false,bool Enabled=true) {
    Hud.DrawRect(Active?FLinearColor(.21f,.31f,.18f):FLinearColor(.068f,.097f,.101f),B.x,B.y,B.w,B.h);
    Hud.DrawRect(!Enabled?FLinearColor(.24f,.28f,.28f):Active?FLinearColor(.45f,1,.42f):Gold(),B.x,B.y,3,B.h);
    Fitted(Hud,B,S,Enabled?White():FLinearColor(.56f,.62f,.60f));
}
inline void DrawRail(AHUD& Hud,int W,int H,bool Shop,bool Help,bool CanShop,const FString& Hint,const FString& Action,bool ActiveAction=false) {
    Hud.DrawRect(Ink(),0,H-53,W,53);
    const auto S=ShopButton(W,H),K=HelpButton(W,H),R=ReadyButton(W,H);
    DrawChip(Hud,S,TEXT("Резерв [V/B]"),Shop,CanShop);DrawChip(Hud,K,TEXT("[K] ?"),Help);
    const double X=K.x+K.w+5, End=Action.IsEmpty()?W-8.:R.x-3.;
    if(End>X)Fitted(Hud,{X,double(H)-47.,End-X,34},Hint,White());
    if(!Action.IsEmpty()&&R.x>=X)DrawChip(Hud,R,Action,ActiveAction);
}
}
