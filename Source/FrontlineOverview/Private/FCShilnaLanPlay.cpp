#include "FCShilnaLan.h"
#include "FCReserveArt.h"
#include "FCWingHUD.h"
#include "FCMeadow.h"
#include "FCFullPortUnits.h"
#include "FCMatchHudPresentation.h"
#include "FCMatchMoveInput.h"
#include "FCBoardEnvironmentWorld.h"
#include "FCAuthoredMap.h"
#include "FCAtnyaLabels.h"
#include "FCBoardPlaceCaptions.h"
#include "FCAtnyaMarkerGround.h"
#include <limits>
#include "FCVehicleWreckArt.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "FCShilnaLanWire.h"
#include "FCShilnaLanProtocol.h"
#include "FCCombatCatalog.h"
#include "FCShilnaHome.h"
#include "Engine/Canvas.h"
#include "Engine/HitResult.h"
#include "CollisionQueryParams.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/Package.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/CameraTypes.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "FCShilnaLanUiHelpers.h"
#include "FCShilnaLanReplicaArt.h"
#include "FCSoloSelectionFocus.h"
#include "FCShilnaUnitPlates.h"
#include "FCShilnaCombatPresentation.h"

namespace {
// Shared by drawing and hit testing. Coordinates are relative to the viewport centre.
struct FShilnaLobbyLayout {
    static constexpr int Height=46,Actions=146;
    static int Width(int W){return FMath::Clamp((W-42)/2,80,350);}
    static int Left(int Seat,int W){return (Seat&1)?8:-8-Width(W);}
    static int Top(int Seat){return -112+(Seat/2)*54;}
    static bool Inside(FVector2D P,int Seat,int W){
        return P.X>=Left(Seat,W)&&P.X<Left(Seat,W)+Width(W)&&P.Y>=Top(Seat)&&P.Y<Top(Seat)+Height;
    }
};
UStaticMeshComponent* LANGround(AFCLanController& PC){
    if(PC.WreckGround.IsValid())return PC.WreckGround.Get();
    for(TActorIterator<AStaticMeshActor> It(PC.GetWorld());It;++It)
        if(It->ActorHasTag(FName(TEXT("Frontline.Shilna.ScaledGround")))){
            if(PC.WreckGround.IsValid()){PC.WreckGround.Reset();return nullptr;}
            PC.WreckGround=It->GetStaticMeshComponent();
        }
    return PC.WreckGround.Get();
}
FVector LANFloor(AFCLanController& PC,double X,double Y){
    FHitResult Hit;const FCollisionQueryParams Q(SCENE_QUERY_STAT(ShilnaLanFloor),true);
    if(auto* Ground=LANGround(PC);Ground&&Ground->LineTraceComponent(Hit,{X,Y,1400.},{X,Y,-1400.},Q))return {X,Y,Hit.ImpactPoint.Z};
    if(FCAuthoredMap::Active()==FCAuthoredMap::Id::Atnya)return FVector(std::numeric_limits<double>::quiet_NaN());
    return {X,Y,0};
}
}
AFCLanController::AFCLanController(){
    bAutoManageActiveCameraTarget=false;
    bShowMouseCursor=true;
}
void AFCLanController::BeginPlay(){
    Super::BeginPlay();
    if(!IsLocalController())return;
    SetActorHiddenInGame(false);
    SetViewTarget(this);
    // Do not build the default Shilna atlas before host-authoritative identity arrives.
    FInputModeGameAndUI Mode;
    Mode.SetHideCursorDuringCapture(false).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    SetInputMode(Mode);
}
std::optional<FCMatch::World> AFCLanController::VerifiedMap() const {
    const auto* Env=FCBoardEnvironment::ForWorld(GetWorld());
    if(!Env)return std::nullopt;
    const auto W=FCMatch::PlayableWorldFromPackage(Env->Package);
    return W&&FCMatch::Index(*W)==BoardView.MapId?W:std::nullopt;
}
void AFCLanController::CalcCamera(float DeltaTime,FMinimalViewInfo& OutResult){
    OutResult.Rotation=FRotator(-LanTilt,Heading,0);
    OutResult.Location=Center-OutResult.Rotation.Vector()*Zoom;
    OutResult.FOV=FCView::BoardFov;
    OutResult.PostProcessSettings.bOverride_MotionBlurAmount=true;OutResult.PostProcessSettings.MotionBlurAmount=0.f;OutResult.PostProcessBlendWeight=1.f;
}
bool AFCLanController::Screen(const FFCLanPiece& Piece,FVector2D& Pixel)const{
    auto* Ref=Models.Find(Piece.Id);
    return !Piece.Carrier&&FCLanUI::PieceCard(Piece)&&Ref&&Ref->IsValid()&&ProjectWorldLocationToScreen(Ref->Get()->Bounds.Origin,Pixel,true);
}
void AFCLanController::ClientWreckBatch_Implementation(int32 Round,const TArray<FFCLanWreck>& Batch){
    if(!IsLocalController()||Round<WreckDrawRound||Round<PendingWreckRound||Batch.Num()>24)return;
    // RPC and BoardView need not arrive in the same frame.
    if(PendingWreckRound!=Round){PendingWreckRound=Round;PendingWrecks.Reset();}
    PendingWrecks.Append(Batch);
}
void AFCLanController::UpdateWreckScenery(){
    if(WreckDrawRound!=BoardView.Round){
        if(WreckScenery){WreckScenery->Clear();WreckScenery.Reset();}
        if(PendingWreckRound<BoardView.Round)PendingWrecks.Reset();
        WreckDrawRound=BoardView.Round;
    }
    if(PendingWreckRound!=WreckDrawRound||PendingWrecks.IsEmpty())return;
    if(!WreckScenery)WreckScenery=MakeShared<FCVehicleWreckArt>();
    if(FCAuthoredMap::Active()==FCAuthoredMap::Id::Atnya&&!LANGround(*this))return;
    for(const auto& D:PendingWrecks){
        const auto* C=FCCombatCatalog::Find(FCCombatCatalog::StableCardId(D.Group,D.Kind));
        if(!C||!FCVehicleWreckArt::Eligible(D.Group,D.Kind))continue;
        // Ground vehicles' native models face +Y; preserve the same correction as their live rig.
        double Yaw=double(D.Yaw)-90.;
        // Never place a crashed aircraft on a roof, tree canopy or at its former flying altitude.
        const FVector Floor=LANFloor(*this,D.X,D.Y);
        if(Floor.ContainsNaN())continue;
        WreckScenery->Add(*this,{D.Id,D.Group,D.Kind,Floor,Yaw});
    }
    PendingWrecks.Reset();
}
void AFCLanController::EndPlay(const EEndPlayReason::Type Reason){
    if(WreckScenery){WreckScenery->Clear();WreckScenery.Reset();}
    PendingWrecks.Reset();Super::EndPlay(Reason);
}
void AFCLanController::UpdateModels(float Seconds){
    TSet<int32> Alive;
    auto* Trails=GetWorld()->GetSubsystem<UFCShilnaCombatPresentationSubsystem>();
    TMap<int32,FCUnitMotion::Observation> NextFlash;
    for(auto& P:BoardView.Pieces){
        const auto* Meta=FCLanUI::PieceCard(P);
        if(P.Carrier||!Meta)continue;
        Alive.Add(P.Id);
        auto& Ref=Models.FindOrAdd(P.Id);
        Ref=FCLanReplicaArt::Update(*this,Ref.Get(),P.Id,P.Group,P.Kind,FVector2D(P.X,P.Y),double(P.Yaw),
            Meta->bAir,BoardView.Running,Seconds,[this](double X,double Y){return LANFloor(*this,X,Y);});
        if(P.bDepot&&Ref.IsValid())if(auto* DepotUnit=Cast<AFCFullPortUnit>(Ref->GetOwner()))DepotUnit->ConfigureFieldDepot();
        if(BoardView.Running&&Ref.IsValid()){
            const FCUnitMotion::Observation Sample{P.Health,P.MotionCue,(P.Flags&1)!=0};
            const auto* Before=LanVisualFlash.Find(P.Id);
            auto* Figure=Cast<AFCFullPortUnit>(Ref->GetOwner());
            if(Trails&&Figure&&P.Home<0&&!P.bDepot)Trails->TraceVisible(*Figure);
            if(Figure&&Sample.Trigger(Before)){
                Figure->PlayUnitAction(Sample.Repair(),Sample.Aimed(),Sample.Aimed()?Sample.Bearing():0.);
                const auto Socket=Figure->GetCombatPresentationSocket();
                const FVector Anchor=Socket.IsSet()?Socket.GetValue():Ref->Bounds.Origin;
                FCShilnaCombatPresentation::Emit(GetWorld(),Anchor,Anchor,true,false,false,
                    FCShilnaCombatPresentation::ForAction(Meta->Role,Sample.Repair()));
            }
            if(Figure&&Sample.Damaged(Before)){
                Figure->PlayUnitHit();
                FCShilnaCombatPresentation::Emit(GetWorld(),FVector::ZeroVector,Ref->Bounds.Origin,false,true,true,
                    FCShilnaCombatPresentation::EStyle::Light);
            }
            NextFlash.Add(P.Id,Sample);
        }
    }
    LanVisualFlash=MoveTemp(NextFlash);
    for(auto It=Models.CreateIterator();It;++It)if(!Alive.Contains(It.Key())){
        if(auto* M=It.Value().Get())FCLanReplicaArt::Remove(M);
        It.RemoveCurrent();
    }
    auto Invalid=[this](int Id){
        return !BoardView.Pieces.ContainsByPredicate([this,Id](const FFCLanPiece& P){return P.Id==Id&&P.Seat==BoardView.Seat&&!P.Carrier;});
    };
    Selected.RemoveAll(Invalid);
    for(auto& Group:Squads)Group.RemoveAll(Invalid);
}
void AFCLanController::PlayerTick(float DeltaTime){
    Super::PlayerTick(DeltaTime);
    if(!IsLocalController())return;
    using namespace ShilnaLan;
    auto& V=BoardView;
    const auto Active=VerifiedMap();if(!Active)return;
    const FCAuthoredMap::Scoped MapScope(*Active);
    if(V.Deployment||V.Running||Meadow.IsValid()){
        if(!Meadow)Meadow=MakeShared<FFCMeadow>();
        Meadow->Update(*this,Center.X,Center.Y,V.Deployment||V.Running?Zoom:2000.,GetWorld()->GetTimeSeconds(),
            [this](double X,double Y,double& Z){const auto PointOnMap=LANFloor(*this,X,Y);Z=PointOnMap.Z;return !PointOnMap.ContainsNaN();});
    }
    if(!LanMapTexture)LanMapTexture=FCShilnaAtlas::MakeTexture(FCAuthoredMap::ForWorld(*Active));
    int32 W,H;GetViewportSize(W,H);
    if(!W||!H)return;
    const bool Cursor=GetMousePosition(Mouse.X,Mouse.Y);
    auto Press=[this](FKey K){return WasInputKeyJustPressed(K);};
    auto Down=[this](FKey K){return IsInputKeyDown(K);};
    bool Click=Cursor&&Press(EKeys::LeftMouseButton);
    auto Button=[&](int X,int Y,int Width){return Click&&Mouse.X>=X&&Mouse.X<X+Width&&Mouse.Y>=Y&&Mouse.Y<Y+36;};
    if(V.Round!=LanSeenRound){
        LanSeenRound=V.Round;WingHUD.Reset();LanVisualFlash.Reset();LanPlateHit.Reset();Centered=false;Selected.Reset();for(auto& G:Squads)G.Reset();
        for(auto& Pair:Models)if(auto* M=Pair.Value.Get())FCLanReplicaArt::Remove(M);Models.Reset();
        bLanOrbitHeld=false;bLanShop=bLanHelp=Dragging=bLanMapDrag=ConfirmExit=false;LanPickedEntrance=LanPickedCard=LanPickedCarrier=LanShopCategory=INDEX_NONE;LanShopPage=0;
    }
    if(Press(EKeys::Escape)){if(bLanShop)bLanShop=false;else if(bLanHelp)bLanHelp=false;else ConfirmExit=!ConfirmExit;Dragging=false;bLanMapDrag=false;}
    UpdateWreckScenery();
    if(V.Running||V.Deployment)UpdateModels(DeltaTime);
    if(V.ReplySerial!=LanSeenReply){LanSeenReply=V.ReplySerial;FCLanUI::Notice(*this,V.ReplyCode==1?TEXT("Приказ принят."):TEXT("Приказ отклонён. Проверьте место, запас или контроль въезда."));}
    if(V.Result||ConfirmExit){
        const bool ShowReplay=V.Result&&V.bCanReplay;
        if(ShowReplay&&!(V.ReplayMask&(1<<V.Seat))&&(Button(W/2-230,H/2+56,220)||Press(EKeys::R))){ServerCommand(ShilnaLan::Rematch,{},0,FVector2D::ZeroVector,false);return;}
        if(Button(W/2+(ShowReplay?10:-110),H/2+56,220)||Press(EKeys::Enter)){
            UGameplayStatics::OpenLevel(this,FName(TEXT("/Game/Frontline/Maps/FullPort/FrontlineMainMenu")),true);
        }
        return;
    }
    if(V.Seat<0)return;
    if(!V.Running&&!V.Deployment){
        using Layout=FShilnaLobbyLayout;
        if(V.Capacity!=SeatCount)return;
        if(Click){
            const auto Pointer=Mouse-FVector2D(W/2,H/2);
            for(int I=0;I<SeatCount;++I)if(Layout::Inside(Pointer,I,W)){
                if(!(V.Connected&(1<<I)))ServerCommand(ChooseSeat,{},I,FVector2D::ZeroVector,false);
                return;
            }
        }
        if(Press(EKeys::SpaceBar)||Button(W/2+Layout::Left(0,W),H/2+Layout::Actions,Layout::Width(W)))
            ServerCommand(ShilnaLan::Ready,{},0,FVector2D::ZeroVector,false);
        else if(Press(EKeys::T))ServerCommand(SwitchTeam,{},0,FVector2D::ZeroVector,false);
        else if(V.Seat==V.HostSeat&&CanLaunch(V.Connected,V.Ready)&&
                (Press(EKeys::Enter)||Button(W/2+Layout::Left(1,W),H/2+Layout::Actions,Layout::Width(W))))
            ServerCommand(ShilnaLan::Start,{},0,FVector2D::ZeroVector,false);
        return;
    }
    using namespace FCLanUI;
    const auto Mini=FCShilnaLanHudLayout::Mini(W,H,ShilnaLan::MapExtent());
    const auto ShopRect=FCShilnaLanHudLayout::Shop(W,H);
    auto In=[&](FCOverviewMap::Rect R){return Cursor&&FCLanUI::Hit(R,Mouse.X,Mouse.Y);};
    const bool Shift=Down(EKeys::LeftShift)||Down(EKeys::RightShift);
    const bool Ctrl=Down(EKeys::LeftControl)||Down(EKeys::RightControl);
    const bool Alt=Down(EKeys::LeftAlt)||Down(EKeys::RightAlt);
    const auto CameraPick=Cursor?FCOverviewMap::PickCamera(Mini,Mouse.X,Mouse.Y):FCOverviewMap::CameraPick::None;
    const bool CameraActive=!bLanShop&&!bLanHelp;
    if(!Centered||(CameraActive&&(Press(EKeys::Home)||(Click&&CameraPick==FCOverviewMap::CameraPick::Home)))){
        const auto P=Base(V.Seat);const FVector2D Mid=(V.DeployMin+V.DeployMax)*.5;Center=V.Deployment?FVector(Mid.X,Mid.Y,0):FVector(P.X,P.Y,0);if(!Centered){Heading=(V.Seat&1)?180:0;LanTilt=52.;}Zoom=LanZoomTarget=3000.;Centered=true;
        for(const auto& U:V.Pieces)if(U.Seat==V.Seat&&U.Kind==48){Center=FVector(U.X,U.Y,0);break;}
    }
    if(!V.Running&&!V.Deployment)bLanShop=false;
    if((V.Running||V.Deployment)&&(Press(EKeys::V)||Press(EKeys::B)||(Click&&In(ShopButton(W,H))))){
        bLanShop=!bLanShop;bLanHelp=false;Dragging=false;bLanMapDrag=false;bLanOrbitHeld=false;return;
    }
    if(Press(EKeys::K)||(Click&&In(HelpButton(W,H)))){bLanHelp=!bLanHelp;bLanShop=false;Dragging=false;bLanMapDrag=false;return;}
    const double Aspect=double(W)/H;
    const auto Ext=ShilnaLan::MapExtent();
    const double Fit=FCView::AuthoredBoardFit(Ext.X,Ext.Y,Aspect);
    const double MaxZoom=FMath::Max(FCView::SoloMaxZoom,Fit*1.12);
    auto StepBoardCamera=[&](bool PointerCamera){
        const bool Orbit=PointerCamera&&Down(EKeys::MiddleMouseButton);float MX=0,MY=0;if(Orbit&&bLanOrbitHeld)GetInputMouseDelta(MX,MY);bLanOrbitHeld=Orbit;
        bool OverCommandBar=false;if(V.Running&&Selected.Num())for(int I=0;I<4;++I)OverCommandBar|=In(FCShilnaLanHudLayout::Command(W,I));
        FCView::Pose Pose;Pose.x=Center.X;Pose.y=Center.Y;Pose.yaw=Heading;Pose.tilt=LanTilt;Pose.distance=Zoom;Pose.target=LanZoomTarget;
        const int Wheel=int(Press(EKeys::MouseScrollUp))-int(Press(EKeys::MouseScrollDown));
        if(PointerCamera&&Wheel!=0&&Cursor&&!Orbit&&!bLanMapDrag&&Mouse.Y>=40&&Mouse.Y<H-53&&!In(Mini)&&!OverCommandBar&&CameraPick==FCOverviewMap::CameraPick::None){
            FVector O,D,P=FVector::ZeroVector;const bool Found=PointUnderCursor(*this,O,D,P);
            Pose.SoloWheel(Wheel,Found,P.X,P.Y,Ext.X,Ext.Y,MaxZoom,FCView::AuthoredMinZoom);
        }
        const double PanForward=int(Down(EKeys::W)||Down(EKeys::Up))-int(Down(EKeys::S)||Down(EKeys::Down));
        const double R=int(Down(EKeys::D)||Down(EKeys::Right))-int((!Ctrl&&Down(EKeys::A))||Down(EKeys::Left));
        Pose.Step(DeltaTime,PanForward,R,int(Down(EKeys::E))-int(Down(EKeys::Q)),int(Down(EKeys::PageUp)||Down(EKeys::R))-int(Down(EKeys::PageDown)||Down(EKeys::F)),
            int(Press(EKeys::Equals))-int(Press(EKeys::Hyphen)),MX,MY,FCView::RustPanMultiplier(Shift),MaxZoom,FCView::AuthoredMinZoom);
        Center=FVector(FMath::Clamp(Pose.x,-Ext.X,Ext.X),FMath::Clamp(Pose.y,-Ext.Y,Ext.Y),0.);Zoom=Pose.distance;LanZoomTarget=Pose.target;LanTilt=Pose.tilt;Heading=Pose.yaw;
        return Orbit;
    };
    if(bLanShop){
        if(!bAtlasTried){ReserveAtlas=FCReserveArt::Load();bAtlasTried=true;}
        StepBoardCamera(Cursor&&!In(ShopRect));
        const auto Shelf=Cards(V,LanShopCategory);const int PgCount=FMath::Max(1,FMath::DivideAndRoundUp(Shelf.Num(),PerPage));
        LanShopPage=FMath::Clamp(LanShopPage,0,PgCount-1);
        if(Click){
            if(In(FCShilnaLanHudLayout::Airfield(ShopRect))){
                LanShopCategory=8;LanShopPage=0;LanPickedCard=LanPickedCarrier=INDEX_NONE;return;
            }
            for(int I=0;I<9;++I)if(In(FCShilnaLanHudLayout::Category(ShopRect,I))){LanShopCategory=I-1;LanShopPage=0;LanPickedCard=INDEX_NONE;LanPickedCarrier=INDEX_NONE;return;}
            if(In(Page(ShopRect,false)))LanShopPage=FMath::Max(0,LanShopPage-1);
            else if(In(Page(ShopRect,true)))LanShopPage=FMath::Min(PgCount-1,LanShopPage+1);
            else if(In(Entry(ShopRect))&&!V.Deployment){auto A=Entries(V);A.Insert(INDEX_NONE,0);LanPickedEntrance=Cycle(A,LanPickedEntrance);}
            else if(In(Carrier(ShopRect)))LanPickedCarrier=Cycle(Carriers(V,LanPickedCard),LanPickedCarrier);
            else if(In(FCShilnaLanHudLayout::Buy(ShopRect))){
                if(LanShopCategory==8){
                    if(!V.Running)Notice(*this,TEXT("Вылет доступен после начала боя."));
                    else if(!Shelf.Contains(LanPickedCard))Notice(*this,TEXT("Выберите готовый самолёт."));
                    else ServerCommand(ShilnaLan::LaunchPlane,{},LanPickedCard,FVector2D::ZeroVector,false);
                    return;
                }
                if(LanPickedCard<0)Notice(*this,TEXT("Сначала выберите карточку."));
                else if(!Stock(V,LanPickedCard))Notice(*this,TEXT("Запас исчерпан."));
                else if(V.Credits<Price(V,LanPickedCard))Notice(*this,TEXT("Недостаточно очков."));
                else if(FCInfantryTransportCatalog::IsRiderLocal(LanPickedCard)&&!Carriers(V,LanPickedCard).Contains(LanPickedCarrier))Notice(*this,TEXT("Транспорт закончился. Выберите доступную машину."));
                else if(!FCFieldOrders::Plane(LanPickedCard)&&!V.Deployment&&!Entries(V).Num())Notice(*this,TEXT("Для вызова нужен свой въезд."));
                else{
                    if(!FCFieldOrders::Plane(LanPickedCard)&&!V.Deployment&&LanPickedEntrance!=INDEX_NONE&&!OpenEntry(V,LanPickedEntrance)){Notice(*this,TEXT("Выбранный въезд потерян. Выберите другой."));return;}
                    ServerCommand(ShilnaLan::Buy,{LanPickedCarrier,LanPickedEntrance},LanPickedCard,FVector2D::ZeroVector,false);
                    Notice(*this,TEXT("Запрос передан серверу."));
                }
            }else{
                for(int I=0;I<PerPage;++I)if(In(FCShilnaLanHudLayout::Card(ShopRect,I))&&Shelf.IsValidIndex(LanShopPage*PerPage+I)){
                    LanPickedCard=Shelf[LanShopPage*PerPage+I];LanPickedCarrier=FCInfantryTransportCatalog::DefaultCarrierLocal(LanPickedCard);break;
                }
            }
        }
        // Consume overlay input: buying, paging and help never select or order a unit under the UI.
        return;
    }
    if(bLanHelp)return;
    if(WingHUD&&Cursor&&!bLanMapDrag&&(Click||Press(EKeys::RightMouseButton))){
        const auto Picked=WingHUD->Strip.Pick(W,H,Mouse.X,Mouse.Y,Click,V.Running);
        if(Picked.What==FCWing::Action::Launch&&V.Running&&V.FlightStock.IsValidIndex(Picked.Key)&&V.FlightStock[Picked.Key]){
            ServerCommand(ShilnaLan::LaunchPlane,{},Picked.Key,FVector2D::ZeroVector,false);
            Notice(*this,TEXT("Вылет запрошен"));
        }
        if(Picked.What==FCWing::Action::Filter){
            TArray<int32> Kept;
            for(const auto& U:V.Pieces)if(U.Seat==V.Seat&&!U.Carrier&&Selected.Contains(U.Id)&&
                FCWing::Keep(U.Id,U.Kind,U.bDepot,Picked.Key,Picked.Low,Shift,Ctrl))Kept.Add(U.Id);
            if(!Kept.IsEmpty()||(Shift&&!Ctrl))Selected=MoveTemp(Kept);
        }
        if(Picked.What!=FCWing::Action::None){Dragging=false;return;}
    }
    const FKey QuickKeys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six};
    if(!Ctrl&&!Shift&&!Alt)for(int Q=0;Q<6;++Q)if(Press(QuickKeys[Q])&&V.DeckCards.IsValidIndex(Q)){
        const int K=V.DeckCards[Q];
        if(!Stock(V,K)||V.Credits<Price(V,K))Notice(*this,TEXT("Карточка недоступна: проверьте очки и запас."));
        else if(!FCFieldOrders::Plane(K)&&V.Running&&(!Entries(V).Num()||(LanPickedEntrance>=0&&!OpenEntry(V,LanPickedEntrance))))Notice(*this,TEXT("Нет выбранного доступного въезда."));
        else ServerCommand(ShilnaLan::Buy,{FCInfantryTransportCatalog::DefaultCarrierLocal(K),LanPickedEntrance},K,FVector2D::ZeroVector,false);
        return;
    }
    if(V.Deployment){
        const bool AllReady=CanLaunch(V.Connected,V.Ready), Host=V.Seat==V.HostSeat;
        if(Press(EKeys::Enter)||Press(EKeys::SpaceBar)||(Click&&In(ReadyButton(W,H)))){
            if(Host&&AllReady&&!Press(EKeys::SpaceBar))ServerCommand(ShilnaLan::Start,{},0,FVector2D::ZeroVector,false);
            else ServerCommand(ShilnaLan::Ready,{},0,FVector2D::ZeroVector,false);
            Dragging=false;return;
        }
    }
    double WorldX=0.,WorldY=0.;
    const bool Warp=FCOverviewMap::UpdateDrag(Mini,Click,Down(EKeys::LeftMouseButton),Cursor,Mouse.X,Mouse.Y,bLanMapDrag,WorldX,WorldY,ShilnaLan::MapExtent());
    if(Warp){Center.X=WorldX;Center.Y=WorldY;Dragging=false;return;}
    if(In(Mini)&&(Click||Press(EKeys::RightMouseButton)))return;
    if(Press(EKeys::Tab)||(Click&&CameraPick==FCOverviewMap::CameraPick::Overview)){Center=FVector::ZeroVector;Heading=-90.;LanTilt=FCView::SoloBoardTilt;Zoom=LanZoomTarget=Fit;Dragging=false;return;}
    if(CameraPick!=FCOverviewMap::CameraPick::None&&(Click||Press(EKeys::RightMouseButton))){Dragging=false;return;}
    if(StepBoardCamera(true)){Dragging=false;return;}
    const FKey GroupKeys[]={EKeys::F1,EKeys::F2,EKeys::F3,EKeys::F4,EKeys::F5};
    for(int I=0;I<5;I++)if(Press(GroupKeys[I])&&!Alt){if(Ctrl)Squads[I]=Selected;else Selected=Squads[I];}
    if(Ctrl&&Press(EKeys::A)){Selected.Reset();for(auto& P:V.Pieces)if(P.Seat==V.Seat&&!P.Carrier)Selected.Add(P.Id);}
    if(Press(EKeys::BackSpace))Selected.Reset();
    int CommandClick=INDEX_NONE;bool OverCommands=false;
    if(V.Running&&Selected.Num())for(int I=0;I<4;++I)if(In(FCShilnaLanHudLayout::Command(W,I))){OverCommands=true;if(Click){CommandClick=I;Dragging=false;}break;}
    if(Press(EKeys::G)||CommandClick==3)Formation=(Formation+1)%3;
    if(!V.Deployment&&Press(EKeys::SpaceBar)&&Selected.Num())if(auto* M=Models.FindRef(Selected[0]).Get()){Center=M->GetComponentLocation();Center.Z=0;}
    if(Press(EKeys::C)&&Selected.Num()){
        TArray<const FFCLanPiece*> Visible;FVector2D Sum=FVector2D::ZeroVector;
        for(const auto& P:V.Pieces)if(P.Seat==V.Seat&&!P.Carrier&&Selected.Contains(P.Id)&&Models.FindRef(P.Id).IsValid()){Visible.Add(&P);Sum+=FVector2D(P.X,P.Y);}
        if(!Visible.IsEmpty()){const FVector2D Mid=Sum/Visible.Num();const FCSoloFocus::Lens Lens(Heading,Aspect);double Dist=FCSoloFocus::PreferredDistance(Visible[0]->Kind);
            for(const auto* P:Visible){auto* M=Models.FindRef(P->Id).Get();FVector Origin,Extent;M->GetOwner()->GetActorBounds(false,Origin,Extent);
                for(int I=0;I<8;++I)Dist=FMath::Max(Dist,Lens.Required(Origin.X-Mid.X+((I&1)?Extent.X:-Extent.X),Origin.Y-Mid.Y+((I&2)?Extent.Y:-Extent.Y),Origin.Z+((I&4)?Extent.Z:-Extent.Z)));}
            if(std::isfinite(Dist)){Center=FVector(Mid.X,Mid.Y,0.);LanTilt=FCSoloFocus::PitchDegrees;Zoom=LanZoomTarget=FCView::Clamp(Dist,320.,MaxZoom);}
        }
    }
    if(Click&&(Mouse.Y<40||Mouse.Y>=H-53)){Dragging=false;return;}
    if(V.Deployment&&Ctrl&&Click){
        if(Selected.Num()>int(FCLanProtocol::MaxUnitOrderIds)){Notice(*this,TEXT("За один приказ выберите не более 40 отрядов."));Dragging=false;return;}
        FVector O,D,P;if(Selected.Num()&&PointUnderCursor(*this,O,D,P))ServerCommand(ShilnaLan::Place,Selected,0,{P.X,P.Y},false);
        else Notice(*this,TEXT("Сначала выберите свой отряд."));
        Dragging=false;return;
    }
    auto Pick=[&](bool Own){
        // Hit-test only rectangles actually painted. Freshness + visible snapshot prevent a stale/shrouded label from receiving input.
        if(!Down(EKeys::H)&&FCShilnaUnitPlates::CacheIsCurrent(GFrameCounter,LanPlateFrame,W,H,LanPlateViewport.X,LanPlateViewport.Y)){
            for(const auto& P:V.Pieces)if(!P.Carrier&&(!Own||P.Seat==V.Seat))if(const FBox2D* Box=LanPlateHit.Find(P.Id))
                if(FCShilnaUnitPlates::ClickInside({Box->Min.X,Box->Min.Y,Box->Max.X-Box->Min.X,Box->Max.Y-Box->Min.Y},Mouse.X,Mouse.Y))return &P;
        }
        double Best=30;const FFCLanPiece* Hit=nullptr;
        for(auto& P:V.Pieces){
            FVector2D Pixel;
            if((Own&&P.Seat!=V.Seat)||!Screen(P,Pixel))continue;
            const double D=FVector2D::Distance(Mouse,Pixel);
            if(D<Best){Hit=&P;Best=D;}
        }
        return Hit;
    };
    if(Click&&!OverCommands){DragStart=Mouse;Dragging=true;}
    if(Dragging&&(!Cursor||!Down(EKeys::LeftMouseButton))){
        Dragging=false;
        if(!Cursor)return;
        if(!Shift)Selected.Reset();
        if(FVector2D::Distance(Mouse,DragStart)<7){
            if(auto* P=Pick(true)){
                if(Shift&&Selected.Contains(P->Id))Selected.Remove(P->Id);
                else Selected.AddUnique(P->Id);
            }else if(!V.Deployment){
                FVector O,D,At;
                if(FCLanUI::PointUnderCursor(*this,O,D,At)){
                    const int Hit=FCLanUI::UnderHouse(O,D,At);
                    if(Hit>=0){const int Gr=FCShilnaHome::At(Hit).Group;
                        for(const auto& U:V.Pieces)if(U.Seat==V.Seat&&U.Home>=0&&U.Home<FCShilnaHome::Count()&&FCShilnaHome::At(U.Home).Group==Gr)Selected.AddUnique(U.Id);
                    }
                }
            }
        }else for(auto& P:V.Pieces){
            FVector2D Pixel;
            if(P.Seat==V.Seat&&Screen(P,Pixel)&&Order::InRect({Pixel.X,Pixel.Y},{DragStart.X,DragStart.Y},{Mouse.X,Mouse.Y}))Selected.AddUnique(P.Id);
        }
    }
    if(!V.Running||!Selected.Num())return;
    auto Send=[&](int Op,int Id=0,FVector2D At=FVector2D::ZeroVector){
        if(Selected.Num()>int(FCLanProtocol::MaxUnitOrderIds)){Notice(*this,TEXT("За один приказ выберите не более 40 отрядов."));return;}
        ServerCommand(Op,Selected,Id,At,Shift);
    };
    if(Press(EKeys::X)||CommandClick==0)Send(ShilnaLan::Stop);
    if(Press(EKeys::J)||CommandClick==1)Send(ShilnaLan::Fire);
    if(Alt&&Press(EKeys::F1))Send(Slot1);
    if(Alt&&Press(EKeys::F2))Send(Slot2);
    if(Alt&&Press(EKeys::F3))Send(Slot3);
    if(Press(EKeys::U)||CommandClick==2){
        TArray<int32> Housed,CarrierIds;
        for(const auto& P:V.Pieces)if(Selected.Contains(P.Id)) {if(P.Flags&2)Housed.Add(P.Id);else if(FCInfantryTransportCatalog::IsCarrierLocal(P.Kind))CarrierIds.Add(P.Id);}
        if(Housed.Num())ServerCommand(ExitHome,Housed,0,FVector2D::ZeroVector,false);
        if(CarrierIds.Num())ServerCommand(Unload,CarrierIds,0,FVector2D::ZeroVector,false);
    }
    if(OverCommands||!Cursor||!Press(EKeys::RightMouseButton)||Mouse.Y>H-53||Mouse.Y<40)return;
    if(!Ctrl&&!Shift&&!Alt)if(auto* P=Pick(false)){
        if((P->Seat&1)!=(V.Seat&1)){Send(ShilnaLan::Focus,P->Id);return;}
        if(P->Seat==V.Seat&&FCInfantryTransportCatalog::IsCarrierLocal(P->Kind)&&FCLanUI::HasInfantry(*this)){Send(ShilnaLan::Load,P->Id);return;}
    }
    FVector Origin,Ray,Goal;if(!FCLanUI::PointUnderCursor(*this,Origin,Ray,Goal))return;
    if(!Shift&&!Alt&&!Ctrl&&FCLanUI::HasInfantry(*this)){
        const int Home=FCLanUI::UnderHouse(Origin,Ray,Goal);if(Home>=0){auto& F=FCShilnaHome::At(Home);Send(ShilnaLan::Enter,0,{F.X,F.Y});return;}
    }
    Send(FCMatchMoveInput::Resolve(Ctrl,Alt,Shift).FastMarch?March:Down(EKeys::R)?Reverse:Down(EKeys::F)?AttackMove:ShilnaLan::Move,Formation,{Goal.X,Goal.Y});

}

void AFCLanHUD::DrawHUD(){
    Super::DrawHUD();
    auto* PC=Cast<AFCLanController>(GetOwningPlayerController());
    if(!Canvas||!PC||!GEngine)return;
    PC->LanPlateHit.Reset();PC->LanPlateViewport=FIntPoint(Canvas->SizeX,Canvas->SizeY);PC->LanPlateFrame=GFrameCounter;
    const auto& V=PC->BoardView;
    const auto Active=PC->VerifiedMap();
    if(!Active){
        DrawText(V.MapId==INDEX_NONE?TEXT("\u041e\u0436\u0438\u0434\u0430\u043d\u0438\u0435 \u043a\u0430\u0440\u0442\u044b..."):TEXT("\u041a\u0430\u0440\u0442\u0430 \u043d\u0435 \u0441\u043e\u0432\u043f\u0430\u0434\u0430\u0435\u0442 \u0441 \u0441\u0435\u0440\u0432\u0435\u0440\u043e\u043c"),FLinearColor::White,30.f,40.f,GEngine->GetSmallFont(),1.f);
        return;
    }
    const FCAuthoredMap::Scoped MapScope(*Active);
    int W=Canvas->SizeX,H=Canvas->SizeY,C=W/2,Y=H/2;
    const FLinearColor Ink(.009f,.021f,.028f,.93f),Gold(1,.75f,.22f),Blue(.2f,.8f,1),Red(1,.28f,.18f),Green(.45f,1,.42f),White(.94f,.97f,.99f);
    auto Text=[&](FString Label,float X,float Top,FLinearColor Color,float Scale=1.f){
        DrawText(Label,Color,X,Top,GEngine->GetSmallFont(),Scale);
    };
    auto Button=[&](int X,int Top,int Width,FString Label,bool Enabled=true){
        auto M=PC->Mouse;
        bool Hover=M.X>=X&&M.X<X+Width&&M.Y>=Top&&M.Y<Top+36;
        DrawRect(Enabled?(Hover?Green:Gold):FLinearColor(.23f,.27f,.3f),X,Top,Width,36);
        Text(Label,X+8,Top+10,Enabled?Ink:White);
    };
    if(PC->ConfirmExit||V.Result){
        DrawRect(Ink,C-255,Y-128,510,242);
        const TCHAR* Label=!V.Result?TEXT("Выйти из матча?"):V.Result==4?TEXT("Матч прерван"):V.Result==3?TEXT("Ничья"):
            V.Result==(V.Seat&1)+1?TEXT("Победа"):TEXT("Поражение");
        Text(Label,C-220,Y-108,Gold,1.8f);
        Text(FString::Printf(TEXT("%s   /   А  %d    :    %d  Б"),FCMatchHudPresentation::MapName(static_cast<FCMatch::World>(V.MapId)),V.Amber,V.Teal),C-220,Y-73,White,1.25f);
        if(!V.Result)Text(V.Running?TEXT("Esc — отмена. Выход прервёт бой для всех."):TEXT("Esc — отмена. Enter — выйти из лобби."),C-220,Y+5,White);
        const bool ShowReplay=V.Result&&V.bCanReplay;
        if(V.Result){
            const TCHAR* Cause=V.FinishReason==1?TEXT("Лимит очков"):V.FinishReason==2?TEXT("Истекло время"):V.FinishReason==3?TEXT("Игрок покинул матч"):V.FinishReason==4?TEXT("Ошибка матча"):TEXT("Матч завершён");
            Text(FString::Printf(TEXT("%s   •   Время: %02d:%02d"),Cause,V.Elapsed/60,V.Elapsed%60),C-220,Y-42,White);
            if(V.AmberStat>=0&&V.TealStat>=0)Text(FString::Printf(TEXT("%s:   А %d   /   Б %d"),V.Destruction?TEXT("Потери"):TEXT("Контроль зон"),V.AmberStat,V.TealStat),C-220,Y-18,White);
            if(ShowReplay){int Votes=0,Players=0;for(int S=0;S<ShilnaLan::SeatCount;++S)if(V.Connected&(1<<S)){++Players;if(V.ReplayMask&(1<<S))++Votes;}
                Text(FString::Printf(TEXT("Реванш с прежними колодами: %d / %d"),Votes,Players),C-220,Y+15,Gold);
                Button(C-230,Y+56,220,(V.ReplayMask&(1<<V.Seat))?TEXT("Голос принят"):TEXT("Реванш    /    R"),!(V.ReplayMask&(1<<V.Seat)));
            }
        }
        Button(C+(ShowReplay?10:-110),Y+56,220,TEXT("В штаб    /    Enter"));return;
    }
    const TCHAR* Rule=V.Destruction?TEXT("Уничтожение"):TEXT("Захват");
    if(!V.Running&&!V.Deployment){
        using Layout=FShilnaLobbyLayout;
        DrawRect(FLinearColor(0,0,0,.42f),0,0,W,H);
        const int L=C+Layout::Left(0,W),R=C+Layout::Left(1,W)+Layout::Width(W);
        DrawRect(Ink,L-8,Y-236,R-L+16,470);
        if(V.Seat<0||V.Capacity!=ShilnaLan::SeatCount){
            Text(TEXT("Подключение..."),C-130,Y-10,White);return;
        }
        const int ACount=ShilnaLan::TeamSize(V.Connected,0),BCount=ShilnaLan::TeamSize(V.Connected,1);
        const bool Host=V.Seat==V.HostSeat;
        const bool CanStart=ShilnaLan::CanLaunch(V.Connected,V.Ready);
        Text(*Active==FCMatch::World::Atnya?TEXT("\u0410\u0442\u043d\u044f   /   LAN"):TEXT("\u0428\u0438\u043b\u044c\u043d\u0430   /   LAN"),L,Y-218,Gold,1.35f);
        Text(FString::Printf(TEXT("СОСТАВ    %d × %d"),ACount,BCount),R-145,Y-218,White,1.18f);
        Text(FString::Printf(TEXT("%s  •  %d мин / %d очк.  •  %s  •  колода %d (%d карт)"),Rule,V.Minutes,V.ScoreLimit,*FCRustRosterLabels::Name(V.Group).ToString(),V.DeckSlot+1,V.DeckCards.Num()),L,Y-184,White);
        for(int Side=0;Side<2;++Side){
            const int X=C+Layout::Left(Side,W);
            const auto Tint=Side?Red:Blue;
            DrawRect(Tint,X,Y-153,Layout::Width(W),3);
            Text(FString::Printf(TEXT("КОМАНДА %s     %d / 4"),Side?TEXT("Б"):TEXT("А"),Side?BCount:ACount),X+8,Y-143,Tint,1.08f);
        }
        for(int I=0;I<ShilnaLan::SeatCount;++I){
            const int X=C+Layout::Left(I,W),Top=Y+Layout::Top(I);
            const bool Taken=(V.Connected&(1<<I))!=0,IsReady=(V.Ready&(1<<I))!=0;
            const bool Hover=!Taken&&Layout::Inside(PC->Mouse-FVector2D(C,Y),I,W);
            const auto Tint=(I&1)?Red:Blue;
            DrawRect(Hover?FLinearColor(.13f,.23f,.23f):Taken?FLinearColor(.06f,.10f,.12f):FLinearColor(.022f,.038f,.047f),X,Top,Layout::Width(W),Layout::Height);
            DrawRect(I==V.Seat?Gold:Tint,X,Top,4,Layout::Height);
            Text(FString::Printf(TEXT("%s%d"),(I&1)?TEXT("Б"):TEXT("А"),I/2+1),X+14,Top+14,Tint,1.12f);
            if(!Taken){
                Text(Hover?TEXT("+  Занять место"):TEXT("+  Свободно"),X+56,Top+14,Hover?Gold:White);
                continue;
            }
            const FString Nick=V.SeatNames.IsValidIndex(I)&&!V.SeatNames[I].IsEmpty()?V.SeatNames[I]:TEXT("Игрок");
            Text(FCLanUI::Short(Nick,FMath::Max(4,(Layout::Width(W)-150)/8)),X+56,Top+5,White);
            Text(I==V.HostSeat?(I==V.Seat?TEXT("ХОСТ   /   ВЫ"):TEXT("ХОСТ")):I==V.Seat?TEXT("ВЫ"):TEXT("УЧАСТНИК"),X+56,Top+25,I==V.Seat?Gold:Tint,.85f);
            Text(IsReady?TEXT("ГОТОВ"):TEXT("ОЖИДАНИЕ"),X+Layout::Width(W)-96,Top+14,IsReady?Green:Gold);
        }
        const TCHAR* Hint=(!ACount||!BCount)?TEXT("Нужен хотя бы один игрок с каждой стороны"):
            !CanStart?TEXT("Ждём подтверждения готовности всех участников"):
            Host?TEXT("Все готовы. Можно перейти к расстановке."):TEXT("Все готовы. Ждём старта от хоста.");
        Text(Hint,L,Y+110,CanStart?Green:White,1.05f);
        Button(L,Y+Layout::Actions,Layout::Width(W),(V.Ready&(1<<V.Seat))?TEXT("Снять готовность   /   Пробел"):TEXT("Готов   /   Пробел"));
        Button(C+Layout::Left(1,W),Y+Layout::Actions,Layout::Width(W),Host?TEXT("Расстановка   /   Enter"):TEXT("Старт у хоста"),Host&&CanStart);
        Text(TEXT("ЛКМ — занять свободное место      T — сменить сторону      Esc — выйти"),L,Y+198,White);
        return;
    }
    const FCShilnaHUDProjection MarkerProjection(*PC,true);
    const bool bAtnyaMarkers=*Active==FCMatch::World::Atnya;
    if(bAtnyaMarkers)FCAtnyaLabels::Draw(*this,*PC,MarkerProjection,PC->Zoom,W,H,390.,PC->bLanHelp,false);
    else FCBoardPlaceCaptions::DrawShilna(*this,*PC,MarkerProjection,PC->Zoom,W,H,390.,PC->bLanHelp);
    namespace Areas=ShilnaLan::Area;
    if(!V.Deployment)for(int I=0;I<Areas::MapCount();++I){
        auto& A=Areas::MapAreas()[I];int Side=V.Zones.IsValidIndex(I)?V.Zones[I]:0;
        auto Color=Side==1?Blue:Side==2?Red:Side==3?Gold:White;
        FVector2D L,R;
        if(bAtnyaMarkers){
            using namespace FCAtnyaMarkerGround;
            const auto Paint=[&](int J,FVector2D& Out){const auto& N=Boundary[Corners[I][J]];return MarkerProjection.Project({N.X,N.Y,N.Z+4.},Out);};
            bool bPrevious=Paint(int(A.VertexCount)-1,L);
            for(int J=0;J<int(A.VertexCount);++J){
                const bool bHere=Paint(J,R);
                if(bPrevious&&bHere)DrawLine(L.X,L.Y,R.X,R.Y,Color,1.5f);
                if(bHere)L=R;
                bPrevious=bHere;
            }
        }else for(size_t J=0;J<A.VertexCount;++J){
            auto P=A.Outline[J],Q=A.Outline[(J+1)%A.VertexCount];
            if(PC->ProjectWorldLocationToScreen({P.X,P.Y,0},L,true)&&PC->ProjectWorldLocationToScreen({Q.X,Q.Y,0},R,true))
                DrawLine(L.X,L.Y,R.X,R.Y,Color,1.5f);
        }
        if(MarkerProjection.Project({A.Center.X,A.Center.Y,bAtnyaMarkers?FCAtnyaMarkerGround::Centers[I].Z+36.:0.},L)){
            DrawRect(Ink,L.X-90,L.Y-13,180,22);
            Text(FString::Printf(TEXT("+%d  %s"),A.Income,A.Name),L.X-85,L.Y-10,Color);
        }
    }
    using namespace FCLanUI;
    using R=FCOverviewMap::Rect;
    const auto Mini=FCShilnaLanHudLayout::Mini(W,H,ShilnaLan::MapExtent());
    auto Fill=[&](R B,FLinearColor Color){if(B.w>0&&B.h>0)DrawRect(Color,B.x,B.y,B.w,B.h);};
    auto Label=[&](R B,const FString& S,FLinearColor Color,float Scale=1.f){
        Text(Short(S,FMath::Max(3,int((B.w-12.)/(6.8*Scale)))),B.x+6,B.y+FMath::Max(2.,(B.h-15.*Scale)*.5),Color,Scale);
    };
    auto Chip=[&](R B,const FString& S,bool Active=false,bool Enabled=true){Fill(B,Active?FLinearColor(.21f,.31f,.18f):FLinearColor(.068f,.097f,.101f));DrawRect(Enabled?(Active?Green:Gold):FLinearColor(.24f,.28f,.28f),B.x,B.y,3,B.h);Label(B,S,Enabled?White:FLinearColor(.56f,.62f,.60f));};
    auto WorldLine=[&](FVector A,FVector B,FLinearColor Color,float Width){FVector2D P,Q;if(PC->ProjectWorldLocationToScreen(A,P,true)&&PC->ProjectWorldLocationToScreen(B,Q,true))DrawLine(P.X,P.Y,Q.X,Q.Y,Color,Width);};
    if(V.Deployment){
        const auto Z=ShilnaLan::Order::Bounds{{V.DeployMin.X,V.DeployMin.Y},{V.DeployMax.X,V.DeployMax.Y}};
        FVector Corners[]={ {Z.Min.X,Z.Min.Y,3},{Z.Max.X,Z.Min.Y,3},{Z.Max.X,Z.Max.Y,3},{Z.Min.X,Z.Max.Y,3} };
        for(int I=0;I<4;++I)WorldLine(Corners[I],Corners[(I+1)%4],Green,2.4f);
    }else if(!PC->bLanShop&&!PC->bLanHelp&&PC->Mouse.Y>=40&&PC->Mouse.Y<H-53&&!Hit(Mini,PC->Mouse.X,PC->Mouse.Y)){
        FVector O,D,P;if(PointUnderCursor(*PC,O,D,P)){
            const int House=UnderHouse(O,D,P);
            if(House>=0){
                auto& HouseInfo=FCShilnaHome::At(House);const auto Loop=FCShilnaHomeZone::Outline(HouseInfo.Group);
                int Own=0;for(const auto& U:V.Pieces)if(U.Seat==V.Seat&&U.Home>=0&&U.Home<FCShilnaHome::Count()&&FCShilnaHome::At(U.Home).Group==HouseInfo.Group)++Own;
                for(int I=0;I<Loop.Num();++I){const auto A=Loop[I],B=Loop[(I+1)%Loop.Num()];WorldLine({A.X,A.Y,HouseInfo.Lo+1.},{B.X,B.Y,HouseInfo.Lo+1.},Own?Green:Gold,2.f);}
                if(Own||HasInfantry(*PC)){const float X=FMath::Clamp(float(PC->Mouse.X)+16.f,2.f,FMath::Max(2.f,W-183.f)),Top=FMath::Clamp(float(PC->Mouse.Y)+16.f,40.f,FMath::Max(40.f,H-83.f));DrawRect(Ink,X,Top,179,23);Text(Own?FString::Printf(TEXT("Гарнизон: своих %d  /  ЛКМ"),Own):FString(TEXT("Войти в гарнизон / ПКМ")),X+4,Top+3,Own?Green:Gold);}
            }
        }
    }
    if(V.Running)FCShilnaCombatPresentation::DrawHUD(this,PC,W,H);
    const bool Hide=PC->IsInputKeyDown(EKeys::H);
    TArray<R,TInlineAllocator<64>> Used;Used.Add({0.,0.,double(W),40.});Used.Add({0.,H-53.,double(W),53.});
    for(const R Box:{Mini,FCOverviewMap::CameraButton(Mini,true),FCOverviewMap::CameraButton(Mini,false)})if(Box.w>0.)Used.Add(Box);
    if(PC->bLanShop)Used.Add(FCShilnaLanHudLayout::Shop(W,H));
    if(!PC->bLanShop&&!PC->bLanHelp&&(PC->Selected.Num()||V.FlightStock.ContainsByPredicate([](uint8 N){return N!=0;}))&&W>=800&&H>=480)
        Used.Add({12.,double(H)-145.,double(W)-210.,83.});
    if(PC->bLanHelp)Used.Add({8.,48.,FMath::Min(double(W)-16.,560.),246.});
    if(V.Running&&PC->Selected.Num())for(int I=0;I<4;++I)Used.Add(Command(W,I));
    if(!V.Deployment)for(int I=0;I<Areas::MapCount();++I){const auto& Area=Areas::MapAreas()[I];FVector2D Pos;if(MarkerProjection.Project({Area.Center.X,Area.Center.Y,bAtnyaMarkers?FCAtnyaMarkerGround::Centers[I].Z+36.:0.},Pos))Used.Add({Pos.X-90.,Pos.Y-13.,180.,22.});}
    struct FPickCaption {const FFCLanPiece* P; FVector2D Pixel; FCShilnaUnitPlates::Priority Rank; FLinearColor Color;};
    TArray<FPickCaption,TInlineAllocator<40>> Captions;
    for(const auto& P:V.Pieces){
        FVector2D Pt;
        if(!PC->Screen(P,Pt)||Pt.X<0||Pt.Y<0||Pt.X>=W||Pt.Y>=H)continue;
        const bool Sel=PC->Selected.Contains(P.Id);
        const bool Delayed=Sel&&P.Seat==V.Seat&&(P.Flags&128)!=0;
        const auto Color=Delayed?Red:Sel?Gold:P.Seat==V.Seat?Green:((P.Seat^V.Seat)&1)?Red:Blue;
        if(Sel&&(P.Flags&64))WorldLine({double(P.X),double(P.Y),2.},{double(P.DestX),double(P.DestY),2.},Delayed?Red:Gold,1.3f);
        if(!Sel)DrawRect(Color,Pt.X-2,Pt.Y-2,4,4);

        if(Sel)for(int SX:{-1,1})for(int SY:{-1,1}){
            const auto X=Pt.X+9.*SX,Y0=Pt.Y+9.*SY;DrawLine(X,Y0,X-5.*SX,Y0,Color,1.8f);DrawLine(X,Y0,X,Y0-5.*SY,Color,1.8f);
        }
        if(!Hide)Captions.Add({&P,Pt,{Sel,(P.Seat&1)==(V.Seat&1),FVector2D::DistSquared(Pt,FVector2D(W*.5,H*.5)),P.Id},Color});
    }
    Captions.Sort([](const FPickCaption& A,const FPickCaption& B){return FCShilnaUnitPlates::Before(A.Rank,B.Rank);});
    for(const auto& Candidate:Captions){
        if(PC->LanPlateHit.Num()>=FCShilnaUnitPlates::MaxDrawn)break;
        const auto& P=*Candidate.P;const auto* Meta=FCLanUI::PieceCard(P);if(!Meta)continue;
        const bool Delayed=P.Seat==V.Seat&&Candidate.Rank.Selected&&(P.Flags&128)!=0;
        const auto Box=FCShilnaUnitPlates::Place(W,H,Candidate.Pixel.X,Candidate.Pixel.Y,108.,Delayed?46.:34.,
            std::span<const R>(Used.GetData(),Used.Num()));
        if(!Box)continue;
        const auto X=Box->x,Top=Box->y;const auto& Color=Candidate.Color;
        DrawLine(Candidate.Pixel.X,Candidate.Pixel.Y,FMath::Clamp(Candidate.Pixel.X,X,X+Box->w),FMath::Clamp(Candidate.Pixel.Y,Top,Top+Box->h),Color,.7f);
        Fill(*Box,Ink);Text(Short(P.bDepot?FString(TEXT("FOB • Снабжение")):P.Kind==48?FString(TEXT("КШМ")):CardName(P.CardId),15)+(P.Flags&2?TEXT(" ▪"):TEXT("")),X+3,Top+1,Color,.9f);
        Text(FString::Printf(TEXT("%d / %d HP"),int(P.Health),int(Meta->MaxHP)),X+4,Top+15,White,.78f);
        if(Delayed)Text(TEXT("Задержка"),X+4,Top+27,Red,.78f);
        DrawRect(Color,X,Top+Box->h-3.,Box->w*FCShilnaUnitPlates::HealthFraction(P.Health,int(Meta->MaxHP)),3);
        Used.Add(*Box);PC->LanPlateHit.Add(P.Id,FBox2D(FVector2D(X,Top),FVector2D(X+Box->w,Top+Box->h)));
    }
    if(PC->Dragging){auto D=PC->Mouse-PC->DragStart;DrawRect(FLinearColor(.2f,.8f,1,.2f),FMath::Min(PC->Mouse.X,PC->DragStart.X),FMath::Min(PC->Mouse.Y,PC->DragStart.Y),FMath::Abs(D.X),FMath::Abs(D.Y));}
    if(Mini.w>0){
        Fill({Mini.x-2,Mini.y-2,Mini.w+4,Mini.h+4},Ink);Fill(Mini,FLinearColor(.06f,.15f,.12f));
        if(PC->LanMapTexture)DrawTexture(PC->LanMapTexture.Get(),Mini.x,Mini.y,Mini.w,Mini.h,0,0,1,1,FLinearColor::White,BLEND_Opaque);
        auto XY=[&](double X,double Y){return FCOverviewMap::ToPanel(Mini,X,Y,ShilnaLan::MapExtent());};
        for(int I=0;I<Areas::MapCount();++I){const auto& Area=Areas::MapAreas()[I];auto A=XY(Area.Center.X,Area.Center.Y);const int S=V.Zones.IsValidIndex(I)?V.Zones[I]:0;DrawRect(S==1?Blue:S==2?Red:S==3?Gold:White,A.x-2,A.y-2,4,4);}
        if(V.Deployment){auto Z=ShilnaLan::Order::Bounds{{V.DeployMin.X,V.DeployMin.Y},{V.DeployMax.X,V.DeployMax.Y}};auto A=XY(Z.Min.X,Z.Min.Y),B=XY(Z.Max.X,Z.Max.Y);DrawRect(FLinearColor(.2f,.7f,.28f,.38f),A.x,A.y,B.x-A.x,B.y-A.y);}
        for(const auto& U:V.Pieces)if(!U.Carrier){auto A=XY(U.X,U.Y);DrawRect(U.Seat==V.Seat?Green:((U.Seat^V.Seat)&1)?Red:Blue,A.x-1,A.y-1,3,3);}
        FCOverviewMap::Point ViewEdge[4];bool OnBoard[4]={};
        for(int I=0;I<4;++I){FVector O,D;OnBoard[I]=PC->DeprojectScreenPositionToWorld((I==1||I==2)?W-1:0,I>=2?H-1:0,O,D)&&FCOverviewMap::PlanePoint(O.X,O.Y,O.Z,D.X,D.Y,D.Z,ViewEdge[I]);}
        for(int I=0;I<4;++I){const int J=(I+1)%4;if(!OnBoard[I]||!OnBoard[J])continue;auto A=ViewEdge[I],B=ViewEdge[J];if(!FCOverviewMap::ClipToBoard(A,B,ShilnaLan::MapExtent()))continue;A=XY(A.x,A.y);B=XY(B.x,B.y);DrawLine(A.x,A.y,B.x,B.y,White);}
        Chip(FCOverviewMap::CameraButton(Mini,true),TEXT("База [Home]"));Chip(FCOverviewMap::CameraButton(Mini,false),TEXT("Обзор [Tab]"));
        auto A=XY(PC->Center.X,PC->Center.Y);DrawLine(A.x-5,A.y,A.x+5,A.y,Gold);DrawLine(A.x,A.y-5,A.x,A.y+5,Gold);
    }
    FCMatchHudPresentation::DrawHeader(*this,W,{static_cast<FCMatch::World>(V.MapId),!!V.Deployment,!!V.Destruction,V.Remaining,V.Amber,V.Teal,V.Credits});
    const auto* First=FirstSelected(*PC);
    const FString Hint=V.Deployment?TEXT("Ctrl + ЛКМ: поставить в своей зоне"):
        First?FString::Printf(TEXT("%s    %d/%d HP   •   Выбрано: %d"),First->bDepot?TEXT("FOB • Снабжение"):*CardName(First->CardId),int(First->Health),int(FCCombatCatalog::Find(First->CardId)?FCCombatCatalog::Find(First->CardId)->MaxHP:0),PC->Selected.Num()):
        FCMatchHudPresentation::MoveHelp();
    const bool Go=V.Deployment&&V.Seat==V.HostSeat&&ShilnaLan::CanLaunch(V.Connected,V.Ready);
    const FString Action=!V.Deployment?TEXT(""):Go?TEXT("Начать бой [Enter]"):(V.Ready&(1<<V.Seat))?TEXT("Снять готовность"):TEXT("Готов [Enter]");
    FCMatchHudPresentation::DrawRail(*this,W,H,PC->bLanShop,PC->bLanHelp,true,Hint,Action,Go);
    if((V.Running||V.Deployment)&&!PC->bLanShop&&!PC->bLanHelp){
        if(!PC->WingHUD)PC->WingHUD=MakeShared<FFCWingHUD>();
        FCWing::Summary StripData;
        for(int K=0;K<V.FlightStock.Num();++K)StripData.Stock(K,V.FlightStock[K]);
        if(!PC->Selected.IsEmpty())for(const auto& U:V.Pieces)
            if(U.Seat==V.Seat&&!U.Carrier&&PC->Selected.Contains(U.Id)){
                const auto* Info=FCLanUI::PieceCard(U);
                StripData.Unit(U.Id,U.Kind,U.bDepot,U.Health,Info?int(Info->MaxHP):0);
            }
        PC->WingHUD->Draw(*this,W,H,V.Group,V.Running,PC->Mouse.X,PC->Mouse.Y,PC->GetWorld()->GetTimeSeconds(),StripData,
            [&](int K)->FString{return K==48?FString(TEXT("КШМ")):CardName(FCCombatCatalog::StableCardId(V.Group,K));});
    }
    if(V.Running&&First&&!PC->bLanShop&&!PC->bLanHelp){
        const bool CanUnload=V.Pieces.ContainsByPredicate([&](const FFCLanPiece& U){return PC->Selected.Contains(U.Id)&&(U.Home>=0||FCInfantryTransportCatalog::IsCarrierLocal(U.Kind));});
        Chip(Command(W,0),TEXT("Стоп [X]"));Chip(Command(W,1),First->Flags&4?TEXT("Огонь: выкл [J]"):TEXT("Огонь: вкл [J]"),(First->Flags&4)==0);
        Chip(Command(W,2),TEXT("Высадить [U]"),false,CanUnload);Chip(Command(W,3),FString::Printf(TEXT("Строй %d [G]"),PC->Formation+1));
    }
    if(PC->bLanHelp){
        const R Panel={8.,48.,FMath::Min(double(W)-16.,560.),269.};Fill(Panel,Ink);
        const TCHAR* Lines[]={TEXT("УПРАВЛЕНИЕ"),TEXT("ЛКМ / рамка — выбор. Shift добавляет к выделению."),TEXT("ПКМ — приказ, посадка или гарнизон."),FCMatchHudPresentation::MoveHelp(),TEXT("G — сменить строй. X — стоп. U — высадка / выйти из дома."),
            TEXT("Ctrl + F1–F5 — сохранить группу; F1–F5 — выбрать."),TEXT("H — скрыть подписи. J — разрешить / запретить огонь."),TEXT("Alt + F1–F3 — действие. V/B — резерв, 1–6 — быстрый вызов."),
            TEXT("Ctrl + ЛКМ до старта — расстановка. K / Esc — закрыть."),TEXT("C — выбранные, Home — база, Tab — вся карта."),TEXT("СКМ — вращение, колесо — зум к курсору. WASD / стрелки — сдвиг.")};
        for(int I=0;I<UE_ARRAY_COUNT(Lines);++I)Label({Panel.x+5,Panel.y+6+I*23.,Panel.w-10,23.},Lines[I],I?White:Gold);
    }
    if(PC->bLanShop&&(V.Running||V.Deployment)){
        const auto Rct=FCShilnaLanHudLayout::Shop(W,H);Fill(Rct,Ink);const auto Shelf=Cards(V,PC->LanShopCategory);
        const int Pg=FMath::Max(1,FMath::DivideAndRoundUp(Shelf.Num(),PerPage));
        Label({Rct.x+4,Rct.y+4,Rct.w-260.,27.},FString::Printf(TEXT("ПОДКРЕПЛЕНИЯ  /  %s  •  %d из %d"),*FCRustRosterLabels::Name(V.Group).ToString(),PC->LanShopPage+1,Pg),Gold);
        const bool AirMenu=PC->LanShopCategory==8;
        int32 ReadyCount=0;for(uint8 StockValue:V.FlightStock)ReadyCount+=StockValue;
        Chip(FCShilnaLanHudLayout::Airfield(Rct),FString::Printf(TEXT("АЭРОДРОМ  •  %d"),ReadyCount),AirMenu);
        Chip(Page(Rct,false),TEXT("<"),false,PC->LanShopPage>0);Chip(Page(Rct,true),TEXT(">"),false,PC->LanShopPage+1<Pg);
        const TCHAR* Cats[]={TEXT("Все"),TEXT("РЗВ"),TEXT("ПЕХ"),TEXT("ТНК"),TEXT("ПДР"),TEXT("РЕМ"),TEXT("ТРН"),TEXT("ВРТ"),TEXT("СМЛ")};
        for(int I=0;I<9;++I)Chip(FCShilnaLanHudLayout::Category(Rct,I),Cats[I],PC->LanShopCategory==I-1,Cards(V,I-1).Num()>0);
        if(!Shelf.Num())Label({Rct.x+10,Rct.y+74,Rct.w-20,34.},AirMenu?TEXT("Нет готовых самолётов. Для покупки откройте СМЛ."):TEXT("В выбранной колоде нет карт этой категории."),White);
        for(int I=0;I<PerPage;++I){
            if(!Shelf.IsValidIndex(PC->LanShopPage*PerPage+I))break;const int K=Shelf[PC->LanShopPage*PerPage+I];const auto T=FCShilnaLanHudLayout::Card(Rct,I);
            const int Cost=Price(V,K),Count=Stock(V,K);const bool Sel=PC->LanPickedCard==K;
            Fill(T,Sel?FLinearColor(.20f,.30f,.19f):FLinearColor(.060f,.094f,.098f));DrawRect(Sel?Gold:Blue,T.x,T.y,3,T.h);
            const int32 Cell=FCWorkshopFacts::ThumbnailTile(V.Group,K);
            double Pad=6.;
            if(Cell>=0&&PC->ReserveAtlas){
                const auto UV=FCReserveArt::Region(Cell);const double Size=(T.h-4.)*1.75;
                DrawTexture(PC->ReserveAtlas.Get(),T.x+5,T.y+2,Size,T.h-4.,UV.Min.X,UV.Min.Y,UV.Max.X-UV.Min.X,UV.Max.Y-UV.Min.Y,FLinearColor::White,BLEND_Opaque);
                Pad+=Size;
            }
            Label({T.x+Pad,T.y+1,T.w-Pad-3,T.h*.53},CardName(FCCombatCatalog::StableCardId(V.Group,K)),Count||AirMenu?White:Blue);
            const int32 PlaneStock=V.FlightStock.IsValidIndex(K)?V.FlightStock[K]:0;
            const auto CostLine=AirMenu?FString::Printf(TEXT("На аэродроме ×%d"),PlaneStock):FString::Printf(TEXT("%d очк.  •  Запас ×%d"),Cost,Count);
            Label({T.x+Pad,T.y+T.h*.49,T.w-Pad-3,T.h*.51},CostLine,(AirMenu||(V.Credits>=Cost&&Count))?Green:FLinearColor(.63f,.66f,.65f),.88f);
        }
        const int K=PC->LanPickedCard,Car=PC->LanPickedCarrier,EntryId=PC->LanPickedEntrance;const auto Available=Entries(V);
        const int Effective=EntryId==INDEX_NONE?(Available.Num()?Available[0]:INDEX_NONE):(OpenEntry(V,EntryId)?EntryId:INDEX_NONE);
        if(AirMenu){
            Label({Rct.x+8.,Rct.y+Rct.h-101.,Rct.w-16.,47.},V.Running?TEXT("Укажите самолёт. Запуск уже оплачен."):TEXT("Вылет будет доступен после начала боя."),White);
            Chip(FCShilnaLanHudLayout::Buy(Rct),TEXT("ВЫЛЕТ"),true,V.Running&&Shelf.Contains(K));
        }else if(FCFieldOrders::Plane(K)){
            Label({Rct.x+8.,Rct.y+Rct.h-101.,Rct.w-16.,47.},TEXT("После покупки самолёт ждёт команды на аэродроме."),White);
            Chip(FCShilnaLanHudLayout::Buy(Rct),FString::Printf(TEXT("На аэродром  •  %d очк."),Price(V,K)),true,Stock(V,K)>0&&V.Credits>=Price(V,K));
        }else{
        Chip(Entry(Rct),V.Deployment?TEXT("Расстановка  •  своя зона"):Effective>=0?FString::Printf(TEXT("Въезд: %s%s   ›"),EntryId==INDEX_NONE?TEXT("авто • "):TEXT(""),Areas::MapAreas()[Effective].Name):EntryId>=0?TEXT("Выбранный въезд потерян. Выберите другой   ›"):TEXT("Свой контролируемый въезд отсутствует"),false,V.Deployment||Available.Num()>0);
        const bool Rider=FCInfantryTransportCatalog::IsRiderLocal(K), ValidCarrier=!Rider||Carriers(V,K).Contains(Car);
        Chip(Carrier(Rct),Rider?(ValidCarrier?FString::Printf(TEXT("Транспорт: %s   ›"),*CardName(FCCombatCatalog::StableCardId(V.Group,Car))):TEXT("Транспорт закончился. Выбрать другой   ›")):TEXT("Транспорт: не требуется"),false,Rider);
        Chip(FCShilnaLanHudLayout::Buy(Rct),K<0?TEXT("Выберите карточку"):FString::Printf(TEXT("Вызвать: %s   •   %d очк."),*CardName(FCCombatCatalog::StableCardId(V.Group,K)),Price(V,K)),true,K>=0&&ValidCarrier&&Stock(V,K)>0&&V.Credits>=Price(V,K)&&(V.Deployment||Effective>=0));
        }
    }
    if(PC->LanNoticeUntil>PC->GetWorld()->GetTimeSeconds()){R Msg{8.,double(H)-(!PC->bLanShop&&!PC->bLanHelp&&PC->WingHUD&&(PC->WingHUD->Strip.Data.Units||PC->WingHUD->Strip.Data.Aircraft)?204.:86.),FMath::Min(double(W)-16.,650.),25.};Fill(Msg,Ink);Label(Msg,PC->LanNotice,Gold);}
}
