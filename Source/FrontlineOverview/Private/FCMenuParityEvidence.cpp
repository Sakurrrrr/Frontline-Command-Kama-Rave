// Development Editor evidence only. No automatic registration of a ticker without a
// full explicit test command; no access to OS windows, normal profiles, saves or network.
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "CoreMinimal.h"
#include "FCExpandedCards.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "ImageUtils.h"
#include "FCUnitPreview.h"
#include "Layout/Children.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Widgets/SWindow.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"

namespace FCMenuParityEvidence {
using Widget=TSharedRef<SWidget>;
static TSharedPtr<SButton> Button(const Widget& Node,const FString& Text,const TSharedPtr<SButton>& Parent={},int Level=0){
    if(Level>120||!Node->GetVisibility().IsVisible())return {};
    const auto Type=Node->GetType();
    TSharedPtr<SButton> B=Type==FName(TEXT("SButton"))?StaticCastSharedRef<SButton>(Node).ToSharedPtr():Parent;
    if(B&&Type==FName(TEXT("STextBlock"))&&StaticCastSharedRef<STextBlock>(Node)->GetText().ToString()==Text&&
       B->IsEnabled()&&B->GetCachedGeometry().GetLocalSize().X>1.)return B;
    if(FChildren* Children=Node->GetChildren())for(int32 I=0;I<Children->Num();++I)
        if(auto Found=Button(Children->GetChildAt(I),Text,B,Level+1))return Found;
    return {};
}
static bool TextPresent(const Widget& Node,const FString& Part,int Level=0){
    if(Level>120||!Node->GetVisibility().IsVisible())return false;
    if(Node->GetType()==FName(TEXT("STextBlock"))&&Node->GetCachedGeometry().GetLocalSize().X>1.&&
       StaticCastSharedRef<STextBlock>(Node)->GetText().ToString().Contains(Part))return true;
    if(FChildren* Children=Node->GetChildren())for(int32 I=0;I<Children->Num();++I)
        if(TextPresent(Children->GetChildAt(I),Part,Level+1))return true;
    return false;
}
static bool Save(const TSharedRef<SWindow>& Window,const TCHAR* Leaf,const FString& Dir){
    TArray<FColor> Pixels;FIntVector Size(0,0,0);
    if(!FSlateApplication::Get().TakeScreenshot(Window,Pixels,Size)||Size.X<600||Size.Y<360||Pixels.Num()<Size.X*Size.Y)return false;
    bool Varied=false;const FColor First=Pixels[0];
    for(int32 I=0;I<Pixels.Num();I+=109){const FColor P=Pixels[I];if(FMath::Abs(int32(P.R)-First.R)+FMath::Abs(int32(P.G)-First.G)+FMath::Abs(int32(P.B)-First.B)>60){Varied=true;break;}}
    if(!Varied)return false;
    TArray64<uint8> Encoded;FImageUtils::PNGCompressImageArray(Size.X,Size.Y,Pixels,Encoded);
    if(!IFileManager::Get().MakeDirectory(*Dir,true)||!FFileHelper::SaveArrayToFile(Encoded,*FPaths::Combine(Dir,Leaf)))return false;
    UE_LOG(LogTemp,Display,TEXT("FC_MENU_EVIDENCE image=%s size=%dx%d bytes=%lld"),Leaf,Size.X,Size.Y,int64(Encoded.Num()));
    return true;
}
static TSharedPtr<SWidget> Tagged(const Widget& Node,const FName Tag,int Level=0){
    if(Level>120||!Node->GetVisibility().IsVisible())return {};
    if(Node->GetTag()==Tag&&Node->GetCachedGeometry().GetLocalSize().X>1.)return Node.ToSharedPtr();
    if(FChildren* C=Node->GetChildren())for(int32 I=0;I<C->Num();++I)if(auto Found=Tagged(C->GetChildAt(I),Tag,Level+1))return Found;
    return {};
}
struct PanelProof {
    TArray<FColor> Empty;
    FIntVector EmptySize=FIntVector::ZeroValue;
    bool Read(const Widget& W,TArray<FColor>& P,FIntVector& S)const{
        auto Main=FSlateApplication::Get().FindWidgetWindow(W);if(!Main)return false;
        // Never request an unclipped child-rect from RHI: a letterboxed/scrolled Slate image
        // can extend beyond the actual backbuffer. Read the proven whole window, crop on CPU.
        TArray<FColor> Full;FIntVector Back=FIntVector::ZeroValue;
        if(!FSlateApplication::Get().TakeScreenshot(Main.ToSharedRef(),Full,Back)||Back.X<100||Back.Y<60||Full.Num()<int64(Back.X)*Back.Y)return false;
        const auto& WindowGeo=Main->GetCachedGeometry();const auto& LeafGeo=W->GetCachedGeometry();
        const FVector2D WindowLocal=WindowGeo.GetLocalSize(),LeafLocal=LeafGeo.GetLocalSize();
        if(WindowLocal.X<1||WindowLocal.Y<1)return false;
        const FVector2D Lo=WindowGeo.AbsoluteToLocal(LeafGeo.LocalToAbsolute(FVector2D::ZeroVector));
        const FVector2D Hi=WindowGeo.AbsoluteToLocal(LeafGeo.LocalToAbsolute(LeafLocal));
        const int X0=FMath::Clamp(FMath::FloorToInt(Lo.X*Back.X/WindowLocal.X),0,Back.X);
        const int Y0=FMath::Clamp(FMath::FloorToInt(Lo.Y*Back.Y/WindowLocal.Y),0,Back.Y);
        const int X1=FMath::Clamp(FMath::CeilToInt(Hi.X*Back.X/WindowLocal.X),0,Back.X);
        const int Y1=FMath::Clamp(FMath::CeilToInt(Hi.Y*Back.Y/WindowLocal.Y),0,Back.Y);
        const int Width=X1-X0,Height=Y1-Y0;if(Width<100||Height<60)return false;
        S=FIntVector(Width,Height,1);P.SetNumUninitialized(Width*Height);
        for(int YY=0;YY<Height;++YY)FMemory::Memcpy(P.GetData()+YY*Width,Full.GetData()+(YY+Y0)*Back.X+X0,Width*sizeof(FColor));
        return true;
    }
    bool ModelRestored(const Widget& W)const{
        TArray<FColor> Body;FIntVector S=FIntVector::ZeroValue;
        if(!Read(W,Body,S)||S.X!=EmptySize.X||S.Y!=EmptySize.Y)return false;
        const int Wrt=FMath::Min(S.X,FMath::RoundToInt(S.Y*1.6f)),Hrt=FMath::RoundToInt(Wrt/1.6f);
        const int x0=(S.X-Wrt)/2+Wrt/10,x1=(S.X+Wrt)/2-Wrt/10,y0=(S.Y-Hrt)/2+Hrt/10,y1=(S.Y+Hrt)/2-Hrt/10;
        int Changed=0;for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x){
            const FColor A=Body[y*S.X+x],B=Empty[y*S.X+x];
            if(FMath::Abs(int(A.R)-int(B.R))+FMath::Abs(int(A.G)-int(B.G))+FMath::Abs(int(A.B)-int(B.B))>=45)++Changed;
        }
        const int Area=(x1-x0)*(y1-y0);
        const int Minimum=FMath::Max(250,FMath::RoundToInt(float(Area)*5000.f/(512.f*320.f)));
        UE_LOG(LogTemp,Display,TEXT("FC_MENU_MODEL_PIXELS leaf=%dx%d roi=%d,%d..%d,%d changed=%d min=%d"),S.X,S.Y,x0,y0,x1,y1,Changed,Minimum);
        return Changed>=Minimum;
    }
    bool Photo(const Widget& W)const{
        TArray<FColor> P;FIntVector S=FIntVector::ZeroValue;if(!Read(W,P,S))return false;
        bool Seen[512]={};int K=0;
        for(int Y=0;Y<S.Y;Y+=7)for(int X=0;X<S.X;X+=7){FColor C=P[Y*S.X+X];int B=(C.R>>5)*64+(C.G>>5)*8+(C.B>>5);if(!Seen[B]){Seen[B]=true;++K;}}
        UE_LOG(LogTemp,Display,TEXT("FC_MENU_PHOTO leaf=%dx%d rgbBuckets=%d"),S.X,S.Y,K);
        return K>=12;
    }
};
static void Start(){
    const TCHAR* Cmd=FCommandLine::Get();FString UserDir;
    if(!FParse::Param(Cmd,TEXT("FCMenuParityEvidence"))||!FParse::Param(Cmd,TEXT("game"))||
       !FParse::Param(Cmd,TEXT("Unattended"))||!FParse::Param(Cmd,TEXT("RenderOffscreen"))||
       !FParse::Param(Cmd,TEXT("SaveToUserDir"))||!FParse::Value(Cmd,TEXT("UserDir="),UserDir)||
       UserDir.IsEmpty()||FPaths::IsRelative(UserDir))return;
    static bool bRequested=false;if(bRequested)return;bRequested=true;
    const FString Dir=FPaths::Combine(UserDir,TEXT("MenuEvidence"));
    const double Started=FPlatformTime::Seconds();
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Started,Dir,Step=0,Proof=MakeShared<PanelProof>()](float)mutable{
        if(FPlatformTime::Seconds()-Started>150.){UE_LOG(LogTemp,Error,TEXT("FC_MENU_EVIDENCE FAIL stalled stage=%d"),Step);
            FPlatformMisc::RequestExitWithStatus(false,21,TEXT("FCMenuParityEvidence"));return false;}
        if(!FSlateApplication::IsInitialized()||!GEngine||!GEngine->GameViewport)return true;
        auto Main=GEngine->GameViewport->GetWindow();UWorld* World=GEngine->GameViewport->GetWorld();
        if(!Main||!World||!World->IsGameWorld()||!World->GetMapName().Contains(TEXT("FrontlineMainMenu")))return true;
        const auto Root=Main.ToSharedRef();auto Click=[&](const TCHAR* Name){auto B=Button(Root,Name);if(!B)return false;B->SimulateClick();return true;};
        if(Step==0){auto Home=Tagged(Root,TEXT("FCMainHeadquartersRoot"));auto Photo=Tagged(Root,TEXT("FCHeadquartersMapPhoto"));if(!Home||!Photo||!Button(Root,TEXT("АРСЕНАЛ И КОЛОДЫ")))return true;
            if(!Proof->Photo(Photo.ToSharedRef())){Save(Root,TEXT("DIAGNOSTIC-HQ.png"),Dir);UE_LOG(LogTemp,Error,TEXT("FC_MENU_EVIDENCE FAIL map-photo region empty or unavailable"));FPlatformMisc::RequestExitWithStatus(false,25,TEXT("FCMenuParityEvidence"));return false;}
            if(!Save(Root,TEXT("01-HQ.png"),Dir)||!Click(TEXT("АРСЕНАЛ И КОЛОДЫ")))return true;}
        else if(Step==1){if(!Button(Root,TEXT("СОСТАВ КОЛОДЫ"))||!Click(TEXT("Германия")))return true;}
        else if(Step==2){if(!TextPresent(Root,TEXT("82 карт"))||!Click(TEXT("Танки")))return true;
            UE_LOG(LogTemp,Display,TEXT("FC_MENU_ROSTER_COUNT PASS Germany=82 visible shelf"));}
        else if(Step==3){if(!IsFCUnitPreviewReady(4,6)||!SetFCUnitPreviewEvidenceBodyVisible(4,6,false))return true;}
        else if(Step==4){auto Panel=Tagged(Root,TEXT("FCModelPreviewImage"));if(!Panel||!IsFCUnitPreviewReady(4,6)||!Proof->Read(Panel.ToSharedRef(),Proof->Empty,Proof->EmptySize))return true;
            if(!SetFCUnitPreviewEvidenceBodyVisible(4,6,true))return true;}
        else if(Step==5){auto Panel=Tagged(Root,TEXT("FCModelPreviewImage"));if(!Panel||!IsFCUnitPreviewReady(4,6))return true;
            const bool Shown=Proof->ModelRestored(Panel.ToSharedRef());if(!Save(Root,Shown?TEXT("02-Arsenal-Germany.png"):TEXT("DIAGNOSTIC-empty-Arsenal.png"),Dir))return true;
            if(!Shown){UE_LOG(LogTemp,Error,TEXT("FC_MENU_EVIDENCE FAIL model not visible in displayed Slate viewport"));FPlatformMisc::RequestExitWithStatus(false,23,TEXT("FCMenuParityEvidence"));return false;}
            if(!Click(TEXT("СОСТАВ КОЛОДЫ")))return true;}
        else if(Step==6){
            if(!Tagged(Root,TEXT("FCWorkshopDeckRoot"))||!Save(Root,TEXT("03-Deck.png"),Dir))return true;
            auto B=Button(Root,TEXT("\u0421\u041e\u0421\u0422\u0410\u0412 \u041a\u041e\u041b\u041e\u0414\u042b"));if(!B)return true;
            auto& App=FSlateApplication::Get();
            // The input is routed in this offscreen Slate window only; it is not an OS keystroke.
            App.SetKeyboardFocus(B,EFocusCause::Navigation);
            App.ProcessKeyDownEvent(FKeyEvent(EKeys::F,FModifierKeysState(false,false,true,false,false,false,false,false,false),uint32(0),false,0,0));}
        else if(Step==7){
            auto& App=FSlateApplication::Get();const auto Focus=App.GetKeyboardFocusedWidget();if(!Focus||!Focus->GetTypeAsString().Contains(TEXT("EditableText")))return true;
            App.ProcessKeyCharEvent(FCharacterEvent('2',FModifierKeysState(),0u,false));
            App.ProcessKeyCharEvent(FCharacterEvent('7',FModifierKeysState(),0u,false));}
        else if(Step==8){
            // A fresh isolated profile starts in faction 0. Global 27 only matches its one card.
            // We previously browsed Germany, so remaining in that faction cannot survive this check.
            if(Tagged(Root,TEXT("FCWorkshopDeckRoot"))||!Button(Root,TEXT("\u0415\u0413\u0415\u0420\u042f")))return true;
            UE_LOG(LogTemp,Display,TEXT("FC_MENU_DECK_SEARCH PASS Ctrl+F > visible input > card id=27 active faction (not previously browsed Germany)"));
            auto& App=FSlateApplication::Get();const auto Focus=App.GetKeyboardFocusedWidget();
            if(!Focus||!Focus->GetTypeAsString().Contains(TEXT("EditableText")))return true;
            App.ProcessKeyDownEvent(FKeyEvent(EKeys::A,FModifierKeysState(false,false,true,false,false,false,false,false,false),uint32(0),false,0,0));
            for(TCHAR C: FString(TEXT("381")))App.ProcessKeyCharEvent(FCharacterEvent(C,FModifierKeysState(),0u,false));}
        else if(Step==9){
            // Global 381 = faction 0/local 112, a genuine new card borrowing old art.
            if(!TextPresent(Root,TEXT("ВАРИАНТ КАРТОЧКИ  /  ОБЩАЯ МОДЕЛЬ"))||
               !Button(Root,TEXT("КАМАЗ-65117 · Дальний конвой"))||
               !IsFCUnitPreviewReady(0,112)||!SetFCUnitPreviewEvidenceBodyVisible(0,112,false))return true;}
        else if(Step==10){auto Panel=Tagged(Root,TEXT("FCModelPreviewImage"));
            if(!Panel||!IsFCUnitPreviewReady(0,112)||!Proof->Read(Panel.ToSharedRef(),Proof->Empty,Proof->EmptySize))return true;
            if(!SetFCUnitPreviewEvidenceBodyVisible(0,112,true))return true;}
        else if(Step==11){auto Panel=Tagged(Root,TEXT("FCModelPreviewImage"));
            if(!Panel||!IsFCUnitPreviewReady(0,112))return true;
            const bool Shown=Proof->ModelRestored(Panel.ToSharedRef());
            if(!Save(Root,Shown?TEXT("04-Arsenal-Expanded-381.png"):TEXT("DIAGNOSTIC-empty-Expanded.png"),Dir))return true;
            if(!Shown){UE_LOG(LogTemp,Error,TEXT("FC_MENU_EVIDENCE FAIL expanded 381 model blank"));FPlatformMisc::RequestExitWithStatus(false,26,TEXT("FCMenuParityEvidence"));return false;}
            if(!Click(TEXT("＋  Добавить в колоду")))return true;}
        else if(Step==12){
            if(!TextPresent(Root,TEXT("Уже в колоде"))||!Click(TEXT("СОСТАВ КОЛОДЫ")))return true;}
        else if(Step==13){
            if(!Tagged(Root,TEXT("FCWorkshopDeckRoot"))||!Button(Root,TEXT("КАМАЗ-65117 · Дальний конвой"))||
               !Save(Root,TEXT("05-Deck-Expanded-381.png"),Dir)||!Click(TEXT("Отменить правки")))return true;}
        else if(Step==14){
            if(!Tagged(Root,TEXT("FCWorkshopDeckRoot"))||Button(Root,TEXT("КАМАЗ-65117 · Дальний конвой"))||
                Button(Root,TEXT("Отменить правки")))return true;
            UE_LOG(LogTemp,Display,TEXT("FC_MENU_EXPANDED PASS id=381 local=112 visible A/B add draft duplicate gate undo"));
            if(!Click(TEXT("ШТАБ")))return true;}
        else if(Step==15){if(!Tagged(Root,TEXT("FCMainHeadquartersRoot"))||Tagged(Root,TEXT("FCWorkshopDeckRoot")))return true;
            UE_LOG(LogTemp,Display,TEXT("FC_MENU_EVIDENCE PASS HQ > real Arsenal > Germany > category + visible 3D > deck > keyboard search > expanded 381 3D/draft/undo > HQ"));
            FPlatformMisc::RequestExitWithStatus(false,0,TEXT("FCMenuParityEvidence"));return false;}
        ++Step;return true;
    }),1.25f);
}
static FAutoConsoleCommand Run(TEXT("FC.Parity.CaptureMenu"),TEXT("Capture the actual HQ/Arsenal/Deck in an isolated offscreen Editor game, only with FCMenuParityEvidence."),
    FConsoleCommandDelegate::CreateStatic(&Start));
}

// Isolated 127.0.0.1 test only; exercises the production game controller RPC and
// owner-only replicated snapshots in a listen Editor plus separate client Editor.
#include "FCShilnaLan.h"
#include "FCShilnaLanRules.h"
namespace FCLanWireEvidence {
struct Probe {
    bool Host=false,LobbyReady=false,LobbyStart=false,SetupReady=false,SetupStart=false,Bought=false,Confirmed=false,Passed=false;
    int Stock=-1,Cash=-1,Price=0;
    double Born=FPlatformTime::Seconds(),Done=0;
    bool Fail(const TCHAR* What){
        UE_LOG(LogTemp,Error,TEXT("FC_LAN_WIRE FAIL role=%s stage=%s"),Host?TEXT("host"):TEXT("guest"),What);
        FPlatformMisc::RequestExitWithStatus(false,24,TEXT("FCLanWireEvidence"));return false;
    }
    bool Tick(float){
        const TCHAR* R=Host?TEXT("host"):TEXT("guest");
        if(Passed){if(FPlatformTime::Seconds()-Done>6){FPlatformMisc::RequestExitWithStatus(false,0,TEXT("FCLanWireEvidence"));return false;}return true;}
        if(FPlatformTime::Seconds()-Born>300.)return Fail(TEXT("phase timeout"));
        if(!GEngine||!GEngine->GameViewport)return true;
        UWorld* W=GEngine->GameViewport->GetWorld();if(!W||!W->IsGameWorld()||!W->GetMapName().Contains(TEXT("ShilnaMatchPlus")))return true;
        if(!Host&&!W->URL.Host.IsEmpty()&&W->URL.Host!=TEXT("127.0.0.1"))return Fail(TEXT("not loopback"));
        if(W->GetNetMode()!=(Host?NM_ListenServer:NM_Client))return true;
        auto* PC=Cast<AFCLanController>(W->GetFirstPlayerController());if(!PC||!PC->IsLocalController())return true;const auto& V=PC->BoardView;
        if(V.Connected!=3||V.Seat<0||V.Price.Num()!=FCExpanded::Capacity||V.Stock.Num()!=FCExpanded::Capacity)return true;
        if(V.Seat!=(Host?0:1)||V.HostSeat!=0||V.Group!=(Host?0:6)||V.DeckSlot!=(Host?1:2)||V.Minutes!=15||V.ScoreLimit!=1500||
           V.DeckCards.Num()!=7||V.DeckCards[0]!=(Host?3:27)||V.Zones.Num()!=11||V.CarrierStock.Num()!=FCExpanded::Capacity)return Fail(TEXT("owner snapshot"));
        if(V.Result)return Fail(TEXT("ended before running proof"));
        auto Command=[&](int Op,int Target=0){PC->ServerCommand(Op,TArray<int32>{},Target,FVector2D::ZeroVector,false);};
        if(!V.Deployment&&!V.Running){
            if(!LobbyReady){LobbyReady=true;UE_LOG(LogTemp,Display,TEXT("FC_LAN_WIRE lobby role=%s seat=%d group=%d slot=%d"),R,V.Seat,V.Group,V.DeckSlot);Command(ShilnaLan::Ready);}
            if(Host&&V.Ready==3&&!LobbyStart){LobbyStart=true;Command(ShilnaLan::Start);}return true;
        }
        if(V.Deployment){
            if(V.Pieces.Num()<7||!(V.DeployMax.X>V.DeployMin.X&&V.DeployMax.Y>V.DeployMin.Y))return true;
            for(const auto& P:V.Pieces)if(P.Seat!=V.Seat)return Fail(TEXT("deployed enemy data"));
            if(!Host&&!Confirmed){
                if(!Bought){Stock=V.Stock[7];Cash=V.Credits;Price=V.Price[7];if(Stock<=0||Price<=0)return Fail(TEXT("offered card missing"));
                    Bought=true;Command(ShilnaLan::Buy,7);return true;}
                if(V.Stock[7]!=Stock-1||V.Credits!=Cash-Price)return true;
                Confirmed=true;UE_LOG(LogTemp,Display,TEXT("FC_LAN_WIRE guestBuy local=7 stock=%d->%d cash=%d->%d"),Stock,int(V.Stock[7]),Cash,V.Credits);
            }
            if(!SetupReady){SetupReady=true;UE_LOG(LogTemp,Display,TEXT("FC_LAN_WIRE deployment role=%s pieces=%d boundsX=%.0f..%.0f"),R,V.Pieces.Num(),V.DeployMin.X,V.DeployMax.X);Command(ShilnaLan::Ready);}
            if(Host&&V.Ready==3&&!SetupStart){SetupStart=true;Command(ShilnaLan::Start);}return true;
        }
        if(V.Running&&V.Elapsed>=3){
            if(!LobbyReady||!SetupReady||(!Host&&!Confirmed)||V.Remaining!=15*60-V.Elapsed)return Fail(TEXT("phase/clock"));
            UE_LOG(LogTemp,Display,TEXT("FC_LAN_WIRE PASS role=%s seat=%d group=%d elapsed=%d remaining=%d"),R,V.Seat,V.Group,V.Elapsed,V.Remaining);
            Passed=true;Done=FPlatformTime::Seconds();
        }
        return true;
    }
};
static void Begin(){
 const TCHAR* Cmd=FCommandLine::Get();FString Dir,Bind,Role;
 if(!FParse::Param(Cmd,TEXT("game"))||!FParse::Param(Cmd,TEXT("Unattended"))||!FParse::Param(Cmd,TEXT("SaveToUserDir"))||
    !FParse::Value(Cmd,TEXT("UserDir="),Dir)||Dir.IsEmpty()||FPaths::IsRelative(Dir)||
    !FParse::Value(Cmd,TEXT("MULTIHOME="),Bind)||Bind!=TEXT("127.0.0.1")||
    !FParse::Value(Cmd,TEXT("FCLanWireEvidence="),Role)||(Role!=TEXT("host")&&Role!=TEXT("guest")))return;
 static bool bStarted=false;if(bStarted)return;bStarted=true;auto P=MakeShared<Probe>();P->Host=Role==TEXT("host");
 UE_LOG(LogTemp,Display,TEXT("FC_LAN_WIRE waiting role=%s"),*Role);
 FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([P](float F){return P->Tick(F);}),.25f);
}
static FAutoConsoleCommand Run(TEXT("FC.Parity.Loopback"),TEXT("Explicit single-machine two-editor integration test for Shilna."),FConsoleCommandDelegate::CreateStatic(&Begin));
}
#endif
