#pragma once
#include "FCWingModel.h"
#include "FCMatchHudPresentation.h"
#include "FCReserveArt.h"
#include "UObject/StrongObjectPtr.h"

struct FFCWingHUD {
    FCWing::State Strip;
    TStrongObjectPtr<UTexture2D> Atlas;
    bool Tried=false;
    FString Note;
    double Until=0.;
    void Feedback(const FString& S,double Now){Note=S;Until=Now+2.;}
    void Draw(AHUD& Hud,int W,int H,int Army,bool Running,double X,double Y,double Now,
              const FCWing::Summary& S,TFunctionRef<FString(int)> Label){
        using namespace FCWing;
        using namespace FCMatchHudPresentation;
        Strip.Show(W,H,S);
        if(!Tried&&(S.Units||S.Aircraft)){Atlas.Reset(FCReserveArt::Load());Tried=true;}
        const FLinearColor Mint(.39f,.93f,.76f),Sky(.41f,.80f,1.f),Warn(1.f,.38f,.23f);
        auto In=[&](FCWing::Rect B){return B.w>0&&FCOverviewMap::Contains(B,X,Y);};
        auto Fill=[&](FCWing::Rect B,FLinearColor C){Hud.DrawRect(C,B.x,B.y,B.w,B.h);};
        FString Tip;
        for(bool Air:{true,false}){
            const auto& P=Air?Strip.View.Air:Strip.View.Team;
            if(!P.Slots)continue;
            const auto B=P.Bounds;
            const auto Tint=Air?Sky:Mint;
            Fill(B,Ink());
            Hud.DrawRect(Tint,B.x,B.y,3.,B.h);
            FString Caption=Air?FString::Printf(TEXT("ВВС  /  %d"),S.Aircraft):FString::Printf(TEXT("ВЫБРАНО  /  %d"),S.Units);
            if(P.Pages>1)Caption+=FString::Printf(TEXT("     %d/%d"),P.Page+1,P.Pages);
            Fitted(Hud,{B.x+4,B.y,B.w-(P.Pages>1?63.:6.),23},Caption,Tint,.86f);
            if(P.Pages>1)for(bool Next:{false,true}){
                auto R=P.Arrow(Next);
                Fill(R,In(R)?FLinearColor(.15f,.29f,.32f):FLinearColor(.05f,.09f,.106f));
                Fitted(Hud,{R.x+3,R.y,R.w-3,R.h},Next?TEXT(">"):TEXT("<"),White());
            }
            for(int I=0;I<P.Slots;++I){
                const int K=KeyAt(S,Air,P,I);
                if(K<0)break;
                const auto R=P.Tile(I);
                const bool Hover=In(R);
                Fill(R,Hover?FLinearColor(.11f,.21f,.22f):FLinearColor(.031f,.062f,.072f));
                const FString Name=K==Base?FString(TEXT("FOB")):Label(K);
                const auto& T=S.Types[K];
                const int Count=Air?S.Ready[K]:T.N;
                const int Cell=K==Base||K==FCFieldOrders::Command?-1:FCWorkshopFacts::ThumbnailTile(Army,K);
                Fitted(Hud,{R.x,R.y,R.w-31,21},Name,White(),.87f);
                Fitted(Hud,{R.x+R.w-36,R.y,36,21},FString::Printf(TEXT("×%d"),Count),Tint,.84f);
                double Pad=0.;
                if(Atlas.IsValid()&&Cell>=0&&Cell<FCWorkshopFacts::TileCount){
                    const auto UV=FCReserveArt::Region(Cell);
                    Hud.DrawTexture(Atlas.Get(),R.x+5,R.y+20,49,28,UV.Min.X,UV.Min.Y,UV.Max.X-UV.Min.X,UV.Max.Y-UV.Min.Y,White(),BLEND_Opaque);
                    Pad=55.;
                }
                const auto HPColor=T.Max>0&&int64_t(T.HP)*3<T.Max?Warn:Tint;
                const FString Status=Air?(Running?TEXT("ВЫЛЕТ"):TEXT("ОЖИДАНИЕ")):
                    T.Max>0?FString::Printf(TEXT("%d / %d"),T.HP,T.Max):FString(TEXT("—"));
                Fitted(Hud,{R.x+Pad,R.y+20,R.w-Pad,29},Status,Air&&!Running?Gold():HPColor,.84f);
                if(!Air&&T.Max>0){
                    Hud.DrawRect(FLinearColor(.13f,.20f,.21f),R.x+4,R.y+50,R.w-8,3);
                    Hud.DrawRect(HPColor,R.x+4,R.y+50,(R.w-8)*double(T.HP)/T.Max,3);
                }
                if(Hover){
                    Hud.DrawRect(Tint,R.x,R.y,R.w,1);
                    Tip=Name;
                    if(Air)Tip+=Running?TEXT("    /    ЛКМ — выпустить один самолёт"):TEXT("    /    Вылет после начала боя");
                    else{
                        if(T.Max>0)Tip+=FString::Printf(TEXT("    %d/%d HP"),T.HP,T.Max);
                        Tip+=TEXT("    ЛКМ — оставить тип    Shift — убрать");
                        if(T.Low>=0)Tip+=TEXT("    Ctrl — самый повреждённый");
                    }
                }
            }
        }
        if(Now<Until)Tip=Note;
        if(!Tip.IsEmpty()){
            FCWing::Rect R{12.,H-173.,FMath::Min(695.,W-220.),25.};
            Fill(R,Ink());Fitted(Hud,R,Tip,Now<Until?Gold():White(),.89f);
        }
    }
};
