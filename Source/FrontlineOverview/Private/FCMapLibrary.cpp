#include "FCMapLibrary.h"
#include "FCBoardEnvironmentWorld.h"
#include "FCViewMath.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Text/STextBlock.h"

namespace {
const TCHAR* const LobbyPackage=TEXT("/Game/Frontline/Maps/FullPort/FrontlineMainMenu");
const FLinearColor Ink(.03f,.043f,.037f,.96f), Gold(.94f,.73f,.35f,1.f);
FString BoardPath(bool bAtnya) {return UTF8_TO_TCHAR((bAtnya?FCBoardEnvironment::Atnya:FCBoardEnvironment::Shilna).Package.data());}
bool RequestTravel(UWorld* W,const FString& P,bool bViewer) {
    if(!W || W->GetNetMode()!=NM_Standalone || !FPackageName::DoesPackageExist(P))return false;
    const FString Options=bViewer?FString(TEXT("game="))+AFCMapLibraryMode::StaticClass()->GetPathName():FString(TEXT("FCMapLibraryReturn"));
    UGameplayStatics::OpenLevel(W,FName(*P),true,Options);
    return true;
}
TSharedRef<STextBlock> Label(const TCHAR* T,int Size,FLinearColor C) {
    return SNew(STextBlock).Text(FText::FromString(T)).Font(FCoreStyle::GetDefaultFontStyle("Regular",Size)).ColorAndOpacity(C);
}
}

bool FCMapLibrary::Open(UWorld* W) {
    return RequestTravel(W,BoardPath(false),true);
}

class SFCMapLibraryView final : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SFCMapLibraryView) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AFCMapLibraryController>,Controller)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args)
    {
        Owner=Args._Controller;
        const bool At=Owner.IsValid() && Owner->IsAtnyaBoard();
        TSharedRef<SWrapBox> Tabs=SNew(SWrapBox).UseAllottedSize(true);
        const auto Button=[&Tabs](const TCHAR* T,bool Active,TFunction<void()> Action) {
            Tabs->AddSlot().Padding(2,1)[SNew(SButton).IsFocusable(false)
                .ContentPadding(FMargin(9,4)).ButtonColorAndOpacity(Active?FLinearColor(.35f,.48f,.33f,1.f):FLinearColor(.12f,.16f,.14f,1.f))
                .OnClicked_Lambda([Action=MoveTemp(Action)](){Action();return FReply::Handled();})
                [Label(T,12,FLinearColor::White)]];
        };
        Button(TEXT("Шильна"),!At,[this](){if(Owner.IsValid())Owner->SwitchBoard(false);});
        Button(TEXT("Атня"),At,[this](){if(Owner.IsValid())Owner->SwitchBoard(true);});
        Button(TEXT("Общий вид"),false,[this](){if(Owner.IsValid())Owner->Fit();});
        Button(TEXT("К сюжету и картам"),false,[this](){if(Owner.IsValid())Owner->ExitLibrary();});
        const TWeakObjectPtr<AFCMapLibraryController> PC=Owner;
        SetVisibility(EVisibility::Visible);
        ChildSlot[SNew(SOverlay)
            + SOverlay::Slot()[SNew(SBox).Visibility(EVisibility::HitTestInvisible)]
            + SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Top).Padding(12)
            [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Ink).Padding(FMargin(12,7))
              [SNew(SVerticalBox)
                +SVerticalBox::Slot().AutoHeight()[Label(At?TEXT("3D-БИБЛИОТЕКА   /   АТНЯ"):TEXT("3D-БИБЛИОТЕКА   /   ШИЛЬНА"),16,Gold)]
                +SVerticalBox::Slot().AutoHeight().Padding(0,4,0,0)[Tabs]]]
            + SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Bottom).Padding(12)
            [SNew(SBorder).Visibility(EVisibility::HitTestInvisible).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Ink).Padding(FMargin(12,7))
              [SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor::White)
                 .Text_Lambda([PC]() {
                    return FText::FromString(PC.IsValid()&&!PC->Status.IsEmpty()?PC->Status:FString(TEXT("ЛКМ: сдвиг   ·   ПКМ: вращение   ·   Колесо: масштаб   |   WASD / стрелки: сдвиг   ·   Q/E: поворот   ·   Home: общий вид   ·   Esc: к сюжету и картам")));
                 })]]];
    }
    virtual bool SupportsKeyboardFocus() const override{return true;}
    virtual FReply OnMouseButtonDown(const FGeometry&,const FPointerEvent& E) override {
        const FKey K=E.GetEffectingButton();
        if(K!=EKeys::LeftMouseButton&&K!=EKeys::RightMouseButton)return FReply::Unhandled();
        DragKey=K;
        return FReply::Handled().SetUserFocus(SharedThis(this),EFocusCause::Mouse).CaptureMouse(SharedThis(this));
    }
    virtual FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent& E) override {
        if(E.GetEffectingButton()!=DragKey)return FReply::Unhandled();
        DragKey=EKeys::Invalid;return FReply::Handled().ReleaseMouseCapture();
    }
    virtual void OnMouseCaptureLost(const FCaptureLostEvent& E) override {DragKey=EKeys::Invalid; SCompoundWidget::OnMouseCaptureLost(E);}
    virtual void OnFocusLost(const FFocusEvent& E) override {Held.Reset();DragKey=EKeys::Invalid;SCompoundWidget::OnFocusLost(E);}
    virtual FReply OnMouseMove(const FGeometry& G,const FPointerEvent& E) override {
        if(!Owner.IsValid()||!HasMouseCapture()||DragKey==EKeys::Invalid)return FReply::Unhandled();
        const FVector2D Delta=G.AbsoluteToLocal(E.GetScreenSpacePosition())-G.AbsoluteToLocal(E.GetLastScreenSpacePosition());
        if(DragKey==EKeys::RightMouseButton)Owner->Rotate(Delta.X*.28,-Delta.Y*.23);
        else {const double H=FMath::Max(160.,static_cast<double>(G.GetLocalSize().Y));Owner->Pan(-Delta.X/H,Delta.Y/H);}
        return FReply::Handled();
    }
    virtual FReply OnMouseWheel(const FGeometry&,const FPointerEvent& E) override {
        if(Owner.IsValid())Owner->Zoom(E.GetWheelDelta());return FReply::Handled();
    }
    virtual FReply OnKeyDown(const FGeometry&,const FKeyEvent& E) override {
        if(!Owner.IsValid())return FReply::Unhandled();
        const FKey K=E.GetKey();
        if(K==EKeys::Escape){if(!E.IsRepeat())Owner->ExitLibrary();return FReply::Handled();}
        if(K==EKeys::Home){Owner->Fit();return FReply::Handled();}
        if(K==EKeys::Add||K==EKeys::Equals){Owner->Zoom(1);return FReply::Handled();}
        if(K==EKeys::Subtract||K==EKeys::Hyphen){Owner->Zoom(-1);return FReply::Handled();}
        if(K==EKeys::W||K==EKeys::A||K==EKeys::S||K==EKeys::D||K==EKeys::Q||K==EKeys::E||
           K==EKeys::Up||K==EKeys::Down||K==EKeys::Left||K==EKeys::Right){Held.Add(K);return FReply::Handled();}
        return FReply::Unhandled();
    }
    virtual FReply OnKeyUp(const FGeometry&,const FKeyEvent& E) override {
        return Held.Remove(E.GetKey())?FReply::Handled():FReply::Unhandled();
    }
    virtual void Tick(const FGeometry& G,double Now,float Dt) override {
        SCompoundWidget::Tick(G,Now,Dt);
        if(!Owner.IsValid()||Held.IsEmpty())return;
        if(!HasKeyboardFocus()||!FSlateApplication::Get().IsActive()){Held.Reset();return;}
        const double Step=FMath::Clamp(static_cast<double>(Dt),0.,.08);
        const double Right=int32(Held.Contains(EKeys::D)||Held.Contains(EKeys::Right))-int32(Held.Contains(EKeys::A)||Held.Contains(EKeys::Left));
        const double Forward=int32(Held.Contains(EKeys::W)||Held.Contains(EKeys::Up))-int32(Held.Contains(EKeys::S)||Held.Contains(EKeys::Down));
        const double Scale=(Forward!=0&&Right!=0)?.70710678:1.;
        if(Right||Forward)Owner->Pan(Right*Step*.8*Scale,Forward*Step*.8*Scale);
        const double Turn=int32(Held.Contains(EKeys::E))-int32(Held.Contains(EKeys::Q));
        if(Turn)Owner->Rotate(Turn*Step*60.,0.);
    }
private:
    TWeakObjectPtr<AFCMapLibraryController> Owner;
    TSet<FKey> Held;
    FKey DragKey=EKeys::Invalid;
};

AFCMapLibraryMode::AFCMapLibraryMode() {
    PlayerControllerClass=AFCMapLibraryController::StaticClass();
    DefaultPawnClass=nullptr;HUDClass=nullptr;SpectatorClass=nullptr;bStartPlayersAsSpectators=true;
}
AFCMapLibraryController::AFCMapLibraryController() {bAutoManageActiveCameraTarget=false;}
bool AFCMapLibraryController::IsAtnyaBoard() const {
    const auto* D=FCBoardEnvironment::ForWorld(GetWorld());return D&&D->Board==FCBoardEnvironment::Id::Atnya;
}
void AFCMapLibraryController::BeginPlay() {
    Super::BeginPlay();
    UWorld* W=GetWorld();
    if(!IsLocalController()||!W||W->GetNetMode()!=NM_Standalone)return;
    const auto* Board=FCBoardEnvironment::ForWorld(W);
    if(!Board){ExitLibrary();return;}
    FActorSpawnParameters P;P.ObjectFlags|=RF_Transient;P.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    LibraryViewCamera=W->SpawnActor<ACameraActor>(FVector::ZeroVector,FRotator::ZeroRotator,P);
    if(LibraryViewCamera){
        UCameraComponent* Lens=LibraryViewCamera->GetCameraComponent();Lens->FieldOfView=FCView::BoardFov;Lens->bConstrainAspectRatio=false;
        Lens->PostProcessSettings.bOverride_MotionBlurAmount=true;Lens->PostProcessSettings.MotionBlurAmount=0;
        Fit();SetViewTarget(LibraryViewCamera);
    }else Status=TEXT("Камера не создана. Вернитесь в штаб и откройте карту ещё раз.");
    if(UGameViewportClient* VP=W->GetGameViewport()){
        Surface=SNew(SFCMapLibraryView).Controller(TWeakObjectPtr<AFCMapLibraryController>(this));
        VP->AddViewportWidgetContent(Surface.ToSharedRef(),25);
        bShowMouseCursor=true;
        FInputModeUIOnly Mode;Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);Mode.SetWidgetToFocus(Surface);
        SetInputMode(Mode);
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTLINE_MAP_LIBRARY board=%s camera=%d overlay=%d"),UTF8_TO_TCHAR(Board->Label.data()),LibraryViewCamera!=nullptr,Surface.IsValid());
}
void AFCMapLibraryController::Fit() {
    const auto* Board=FCBoardEnvironment::ForWorld(GetWorld());
    if(!Board||!LibraryViewCamera)return;
    int32 W=0,H=0;GetViewportSize(W,H);
    Azimuth=90.;Elevation=62.;Focus=FVector2D::ZeroVector;
    const double Aspect=W>0&&H>0?static_cast<double>(W)/H:16./9.;
    Distance=FCView::AuthoredBoardFit(Board->X,Board->Y,Aspect,Elevation,FCView::BoardFov)*1.23;
    MaxDistance=Distance*1.65;
    PlaceEye();
}
void AFCMapLibraryController::PlaceEye() {
    if(!LibraryViewCamera)return;
    const FRotator Rot(-Elevation,Azimuth,0);
    const FVector Target(Focus.X,Focus.Y,35.);
    LibraryViewCamera->SetActorLocationAndRotation(Target-Rot.Vector()*Distance,Rot);
}
void AFCMapLibraryController::Rotate(double X,double Y) {
    if(bChangingLevel)return;
    Azimuth=FMath::UnwindDegrees(Azimuth+X);
    Elevation=FMath::Clamp(Elevation+Y,32.,85.);PlaceEye();
}
void AFCMapLibraryController::Pan(double Right,double Forward) {
    const auto* Board=FCBoardEnvironment::ForWorld(GetWorld());if(!Board||bChangingLevel)return;
    const double Yaw=FMath::DegreesToRadians(Azimuth), Gain=Distance*.9;
    Focus.X=FMath::Clamp(Focus.X+Gain*(FMath::Cos(Yaw)*Forward-FMath::Sin(Yaw)*Right),-Board->X,Board->X);
    Focus.Y=FMath::Clamp(Focus.Y+Gain*(FMath::Sin(Yaw)*Forward+FMath::Cos(Yaw)*Right),-Board->Y,Board->Y);
    PlaceEye();
}
void AFCMapLibraryController::Zoom(double Steps) {
    if(bChangingLevel)return;
    Distance=FMath::Clamp(Distance*FMath::Pow(.81,FMath::Clamp(Steps,-6.,6.)),800.,MaxDistance);PlaceEye();
}
void AFCMapLibraryController::Travel(const FString& Package,bool bViewer) {
    if(bChangingLevel)return;
    if(RequestTravel(GetWorld(),Package,bViewer)){
        bChangingLevel=true;Status=bViewer?TEXT("Загружается карта…"):TEXT("Возврат к сюжету и картам…");
    }else Status=TEXT("Не удалось открыть карту. Текущий обзор сохранён.");
}
void AFCMapLibraryController::SwitchBoard(bool bAtnya) {
    if(bAtnya!=IsAtnyaBoard())Travel(BoardPath(bAtnya),true);
}
void AFCMapLibraryController::ExitLibrary(){Travel(LobbyPackage,false);}
void AFCMapLibraryController::EndPlay(const EEndPlayReason::Type R) {
    if(Surface&&GetWorld())if(auto* VP=GetWorld()->GetGameViewport())VP->RemoveViewportWidgetContent(Surface.ToSharedRef());
    Surface.Reset();Super::EndPlay(R);
}
