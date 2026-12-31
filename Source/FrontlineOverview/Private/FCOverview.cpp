#include "FCOverview.h"
#include "FCMeadow.h"
#include "FCBoardCatalogLoader.h"
#include "CoreGlobals.h"
#include "FCOverviewMap.h"
#include "FCMatchHudPresentation.h"
#include "FCWingHUD.h"
#include "FCAuthoredMap.h"
#include "FCBoardEnvironmentWorld.h"
#include "FCBoardRoadLoader.h"
#include "FCAtnyaLabels.h"
#include "FCShilnaObjectiveAreas.h"
#include "FCSoloSelectionFocus.h"
#include "FCShilnaForestRuntime.h"
#include "FCShilnaTonalBalance.h"
#include "FCShilnaExposureView.h"
#include "FCSoloLabelLayout.h"
#include "FCAtnyaScoringOverview.h"
#include "FCFictionalMinimap.h"
#include "FCShilnaAtlasUnreal.h"
#include "FCInfantryTransportCatalog.h"
#include "ShilnaAudio.h"
#include "FCShilnaReserve.h"
#include "FCObjectiveLoopComponent.h"
#include "FCFullPortUnits.h"
#include "FCLocalSession.h"
#include "scoring_menu_receipt.hpp"
#include "FCBoardCardPrices.h"
#include "FCSoloReserveCatalog.h"
#include "FCRustSoloDefaults.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Serialization/Archive.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TargetPoint.h"
#include "CollisionQueryParams.h"
#include "PhysicsEngine/BodySetup.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/App.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/Package.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "FCRevisionArtPhoto.inl"
#include "FCIntegratedShilnaPhoto.inl"
#include "FCRevisionSelectionSmoke.inl"
#include "FCRevisionWaterProbe.inl"
#include "FCDeploymentRuntimeQA.inl"
#include "FCShilnaReserveLiveQA.inl"
#include "FCShilnaHUDProjection.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "FCShilnaLandmarkHUD.inl"

DEFINE_LOG_CATEGORY_STATIC(LogFrontlineOverview,Log,All);

namespace
{
constexpr TCHAR ShilnaMatchPackage[]=TEXT("/Game/Frontline/Maps/FullPort/ShilnaMatch");
constexpr TCHAR ShilnaCompactPackage[]=TEXT("/Game/Frontline/Maps/FullPort/ShilnaMatchCompact");
constexpr TCHAR ShilnaScaledPackage[]=TEXT("/Game/Frontline/Maps/FullPort/ShilnaMatchScaled");
constexpr TCHAR ShilnaRev2Package[]=TEXT("/Game/Frontline/Maps/FullPort/ShilnaMatchRev2");
constexpr TCHAR ShilnaPlusPackage[]=TEXT("/Game/Frontline/Maps/FullPort/ShilnaMatchPlus");
constexpr TCHAR AtnyaPackage[]=TEXT("/Game/Frontline/Maps/FullPort/AtnyaMatch");
constexpr double ShilnaScaledMinZoom=80.;
constexpr double ShilnaReliefTraceHalfSpanCm=500.;
constexpr double ShilnaBoardTilt=79.;

double ShilnaBoardFit(double Aspect,double Tilt,double FieldOfView)
{
    const auto& D=FCAuthoredMap::Desc();
    return FCView::AuthoredBoardFit(D.X,D.Y,Aspect,Tilt,FieldOfView);
}

bool IsShilnaMatchWorld(const UWorld* W)
{
    if(!W)return false;
    const FString Package=UWorld::RemovePIEPrefix(W->GetOutermost()->GetName());
    return Package==ShilnaMatchPackage||Package==ShilnaCompactPackage||Package==ShilnaScaledPackage||
        Package==ShilnaRev2Package||Package==ShilnaPlusPackage||Package==AtnyaPackage;
}

TOptional<FVector> FindShilnaSceneryCenter(UWorld* W)
{
    static const FName Tag(TEXT("Frontline.Shilna.SceneryCenter"));
    TOptional<FVector> Center;
    for(TActorIterator<ATargetPoint> It(W);It;++It)
    {
        if(!It->ActorHasTag(Tag))continue;
        const FVector Point=It->GetActorLocation();
        if(Center.IsSet()||Point.ContainsNaN())return {};
        Center=Point;
    }
    return Center;
}

using FCBoardCatalogLoader::LoadBoardCatalog;
bool LoadBoardCardPrices(TArray<int32>& Out)
{
    const auto Prices=FCBoardCardPrices::Build(LoadBoardCatalog(TEXT("ue-cards.csv"),false));
    const auto HQ=LoadBoardCatalog(TEXT("ue-hq.csv"),true);
    if(!Prices||!HQ||HQ.Rows.size()!=1||HQ.Rows[0].Local!=48||
       HQ.Rows[0].Price<1||HQ.Rows[0].Price>fc::scoring_parity::MaxAward)return false;
    Out.Reset();
    for(const int V:*Prices)Out.Add(V);
    Out[48]=HQ.Rows[0].Price;
    return true;
}
}

static bool IsInspectable(UStaticMeshComponent* C) {
    if(!IsValid(C)||!IsValid(C->GetStaticMesh())||!IsValid(C->GetOwner())||C->GetOwner()->IsHidden())return false;
    const auto P=C->GetStaticMesh()->GetOutermost()->GetName();
    return P.StartsWith(TEXT("/Game/Frontline/Art/")) || P.StartsWith(TEXT("/Game/Frontline/ReserveArt/")) || C->GetOwner()->ActorHasTag(TEXT("FC_Inspectable"));
}

// Retrieve only locally selected, visible-on-board figures; GetSelectedUnits
// filters seated figures. No commands, selection or match state are modified.
static bool FocusSoloSelection(UFCFullPortRosterComponent* Roster, FCView::Pose& View, double Aspect,double MaxZoom=FCView::SoloMaxZoom)
{
    const auto Group = Roster->GetSelectedUnits();
    if (Group.IsEmpty()) return false;
    FVector Center = FVector::ZeroVector;
    for (const AFCFullPortUnit* U : Group)
    {
        const FVector P = U->GetActorLocation();
        if (P.ContainsNaN()) return false;
        Center += P;
    }
    Center /= Group.Num();
    if (Center.ContainsNaN()) return false;
    const FCSoloFocus::Lens Lens(View.yaw, Aspect);
    double D = FCSoloFocus::PreferredDistance(Group[0]->GetBoardCardId());
    for (const AFCFullPortUnit* U : Group)
    {
        FVector Origin, Extent;
        U->GetActorBounds(false, Origin, Extent);
        if (Origin.ContainsNaN() || Extent.ContainsNaN()) return false;
        for (int I = 0; I < 8; ++I)
        {
            const double X = Origin.X - Center.X + ((I & 1) ? Extent.X : -Extent.X);
            const double Y = Origin.Y - Center.Y + ((I & 2) ? Extent.Y : -Extent.Y);
            const double Z = Origin.Z + ((I & 4) ? Extent.Z : -Extent.Z);
            D = FMath::Max(D, Lens.Required(X, Y, Z));
        }
    }
    if (!std::isfinite(D)) return false;
    View.x = Center.X;
    View.y = Center.Y;
    View.tilt = FCSoloFocus::PitchDegrees;
    View.target = View.distance = FCView::Clamp(D, 320., MaxZoom);
    return true;
}

AFCOverviewPawn::AFCOverviewPawn(){
    PrimaryActorTick.bCanEverTick=true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("ViewAnchor")));
    Arm=CreateDefaultSubobject<USpringArmComponent>(TEXT("OverviewArm"));
    Arm->SetupAttachment(GetRootComponent()); Arm->bDoCollisionTest=false;
    Arm->bUsePawnControlRotation=false;
    Lens=CreateDefaultSubobject<UCameraComponent>(TEXT("OverviewLens"));
    Lens->SetupAttachment(Arm,USpringArmComponent::SocketName); Lens->FieldOfView=55.f;
    // Sharp map markers during a camera pan or snap. Applies to this camera, not the user's general quality settings.
    Lens->PostProcessSettings.bOverride_MotionBlurAmount=true;
    Lens->PostProcessSettings.MotionBlurAmount=0.f;
    Lens->PostProcessBlendWeight=1.f;
    AutoPossessPlayer=EAutoReceiveInput::Disabled;
}
void AFCOverviewPawn::BeginPlay(){ Super::BeginPlay(); ResetOverview(); }
void AFCOverviewPawn::CalcCamera(float DeltaTime,FMinimalViewInfo& OutResult)
{
    Super::CalcCamera(DeltaTime,OutResult);
    const auto* W=GetWorld();
    const auto* GM=W?W->GetAuthGameMode<AFCOverviewGameMode>():nullptr;
    if(!GM||!GM->UsesShilnaSourceCover()||!FCShilnaExposureView::IsEdgeCandidate(OutResult))return;
    const auto Eye=OutResult.Location;
    const auto* Env=FCBoardEnvironment::ForWorld(W);
    const auto& Board=Env?*Env:FCBoardEnvironment::Shilna;
    double GroundZ=0.;
    if(!GM->SampleShilnaTerrain(FMath::Clamp(Eye.X,-Board.X+6.,Board.X-6.),
             FMath::Clamp(Eye.Y,-Board.Y+6.,Board.Y-6.),GroundZ))return;
    double Aspect=OutResult.AspectRatio;
    if(!OutResult.bConstrainAspectRatio)
        if(const auto* PC=Cast<APlayerController>(GetController()))
        {
            int32 Width=0,Height=0;PC->GetViewportSize(Width,Height);
            if(Width>0&&Height>0)Aspect=static_cast<double>(Width)/Height;
        }
    const auto D=FCShilnaExposureView::Apply(OutResult,GroundZ,Aspect);
#if !UE_BUILD_SHIPPING
    static const bool bAudit=FParse::Param(FCommandLine::Get(),TEXT("FCShilnaExposureAudit"));
    if(bAudit&&D.Strength>.005)
    {
        static double Next=0.;
        const double Now=FPlatformTime::Seconds();
        if(Now>=Next)
        {
            Next=Now+1.;
            UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SHILNA_EDGE_METER eye=%s tilt=%.2f terrain=%.3f mix=%.3f low=%.2f high=%.2f bloom=%.3f")
                ,*Eye.ToString(),OutResult.Rotation.Pitch,D.TerrainRatio,D.Strength,D.Low,D.High,OutResult.PostProcessSettings.BloomIntensity);
        }
    }
#endif
}
void AFCOverviewPawn::ResetOverview(){ View=FCView::Pose{}; Selected.Reset(); ShilnaSceneryFocus.Reset(); ApplyPose(); }
void AFCOverviewPawn::ApplyPose(){
    double GroundZ=0.;
    const auto* World=GetWorld();
    const auto* GM=World?World->GetAuthGameMode<AFCOverviewGameMode>():nullptr;
    if(GM&&GM->IsShilnaScaled()&&View.distance<1400.&&GM->SampleShilnaTerrain(View.x,View.y,GroundZ))
    {
        const double Blend=FMath::Clamp((1400.-View.distance)/1050.,0.,1.);
        GroundZ*=Blend*Blend*(3.-2.*Blend);
    }
    SetActorLocationAndRotation(FVector(View.x,View.y,GroundZ),FRotator(0,View.yaw,0));
    Arm->SetRelativeRotation(FRotator(-View.tilt,0,0)); Arm->TargetArmLength=(float)View.distance;
}
void AFCOverviewPawn::Pick(const FVector& Origin,const FVector& Dir){
    Selected.Reset(); double closest=1e12;
    for(TActorIterator<AStaticMeshActor> it(GetWorld());it;++it){
        auto* C=it->GetStaticMeshComponent(); if(!IsInspectable(C))continue;
        const FTransform T=C->GetComponentTransform();
        const auto scale=T.GetScale3D();
        if(FMath::Min3(FMath::Abs(scale.X),FMath::Abs(scale.Y),FMath::Abs(scale.Z))<=1.e-6)continue;
        const FVector O=T.InverseTransformPosition(Origin),D=T.InverseTransformVector(Dir);
        const FBox B=C->GetStaticMesh()->GetBoundingBox();
        double ori[]={O.X,O.Y,O.Z},dir[]={D.X,D.Y,D.Z},mn[]={B.Min.X,B.Min.Y,B.Min.Z},mx[]={B.Max.X,B.Max.Y,B.Max.Z},t;
        if(FCView::Slab(ori,dir,mn,mx,t)&&t<closest){closest=t;Selected=C;}
    }
}
FString AFCOverviewPawn::GetInspection() const {
    auto* C=Selected.Get();if(!IsInspectable(C))return FString();
    UStaticMesh* mesh=C->GetStaticMesh().Get(); const FVector dims=mesh->GetBoundingBox().GetSize()*C->GetComponentTransform().GetScale3D().GetAbs()*0.01;
    FString label=mesh->GetName();label.RemoveFromStart(TEXT("SM_"));label.ReplaceInline(TEXT("_"),TEXT(" "));
    return FString::Printf(TEXT("%s   |   %.2f x %.2f x %.2f m   |   %d mat."),*label,dims.X,dims.Y,dims.Z,mesh->GetStaticMaterials().Num());
}
void AFCOverviewPawn::Tick(float dt){
    const auto* Env=FCBoardEnvironment::ForWorld(GetWorld());
    FCAuthoredMap::Scoped MapScope(Env?Env->Board:FCAuthoredMap::Id::Shilna);
    Super::Tick(dt);
    auto* PC=Cast<APlayerController>(GetController()); if(!PC || !PC->IsLocalController()) return;
    if(!bArmed){FInputModeGameAndUI Mode; Mode.SetHideCursorDuringCapture(false); Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); PC->SetInputMode(Mode);PC->bShowMouseCursor=true;bArmed=true;}
    auto down=[PC](FKey k){return PC->IsInputKeyDown(k)?1.:0.;};
    auto pressed=[PC](FKey k){return PC->WasInputKeyJustPressed(k)?1.:0.;};
    auto* GM=GetWorld()->GetAuthGameMode<AFCOverviewGameMode>();
    if(Env&&GM&&GetNetMode()==NM_Standalone&&GM->IsShilnaScaled()){
        if(!Meadow)Meadow=MakeShared<FFCMeadow>();
        Meadow->Update(*this,View.x,View.y,View.distance,GetWorld()->GetTimeSeconds(),
            [GM](double X,double Y,double& Z){return GM->SampleShilnaTerrain(X,Y,Z);});
    }
    const bool bShilnaCompact=Env||(GM&&GM->IsShilnaCompact());
    const auto D=FCAuthoredMap::Desc();
    const auto Board=bShilnaCompact?FCOverviewMap::Extents{D.X,D.Y}:FCOverviewMap::Standard;
    int32 CompactW=0,CompactH=0;
    if(bShilnaCompact)PC->GetViewportSize(CompactW,CompactH);
    const double CompactAspect=CompactW>0&&CompactH>0 ?
        FMath::Clamp(static_cast<double>(CompactW)/CompactH,.25,4.) : 16./9.;
    const double CompactFit=bShilnaCompact?ShilnaBoardFit(CompactAspect,ShilnaBoardTilt,Lens->FieldOfView):0.;
    const auto ShowCompactBoard=[&]()
    {
        View.x=View.y=0.;
        View.yaw=-90.;
        View.tilt=ShilnaBoardTilt;
        View.target=View.distance=CompactFit;
        ApplyPose();
    };
    FCReserveCamera::Frame ShopInput;
    auto* ShopController=Cast<AFCLocalNavigationController>(PC);
    const bool InShop=ShopController&&ShopController->ReadSoloShopCamera(ShopInput);
    if(InShop)ShilnaSceneryFocus.Reset();
    const bool bWideViewShortcut=!InShop&&pressed(EKeys::O)!=0.;
    if(ShilnaSceneryFocus.IsSet()&&(bWideViewShortcut||pressed(EKeys::Home)||pressed(EKeys::Tab)))
        ShilnaSceneryFocus.Reset();
    else if(bWideViewShortcut&&GetNetMode()==NM_Standalone&&IsShilnaMatchWorld(GetWorld()))
    {
        const auto* Navigation=Cast<AFCLocalNavigationController>(PC);
        if(!Navigation||Navigation->AllowsSoloBoardCamera())
        {
            ShilnaSceneryFocus=bShilnaCompact?TOptional<FVector>(FVector::ZeroVector):FindShilnaSceneryCenter(GetWorld());
            bMinimapDragging=false;
            bMouseOrbit=false;
        }
    }
    if(ShilnaSceneryFocus.IsSet())
    {
        int32 ScreenW=0,ScreenH=0;
        PC->GetViewportSize(ScreenW,ScreenH);
        const double Aspect=ScreenW>0&&ScreenH>0 ?
            FMath::Clamp(static_cast<double>(ScreenW)/ScreenH,.25,4.) : 16./9.;
        const double HalfX=bShilnaCompact?Board.X:403200.;
        const double HalfY=bShilnaCompact?Board.Y:302400.;
        const double Fit=FMath::Max(FMath::Max(HalfX,HalfY*Aspect),FMath::Max(HalfX/Aspect,HalfY));
        const double HalfFov=FMath::DegreesToRadians(static_cast<double>(Lens->FieldOfView)*.5);
        // Keep the normal board pose untouched; leaving this view restores it.
        SetActorLocationAndRotation(ShilnaSceneryFocus.GetValue(),FRotator(0,-90,0));
        Arm->SetRelativeRotation(FRotator(-90,0,0));
        const double SceneryDistance=bShilnaCompact?ShilnaBoardFit(Aspect,90.,Lens->FieldOfView):Fit*1.14/FMath::Tan(HalfFov);
        Arm->TargetArmLength=static_cast<float>(SceneryDistance);
        return;
    }
    float mx=0,my=0; const bool orbit=InShop?ShopInput.Orbit:PC->IsInputKeyDown(EKeys::MiddleMouseButton);
    if(InShop){mx=float(ShopInput.DX);my=float(ShopInput.DY);}
    else if(orbit&&bMouseOrbit){PC->GetInputMouseDelta(mx,my);}
    bMouseOrbit=orbit;
    double f=(down(EKeys::W)||down(EKeys::Up))-(down(EKeys::S)||down(EKeys::Down));
    const bool Ctrl=down(EKeys::LeftControl)||down(EKeys::RightControl);
    double r=(down(EKeys::D)||down(EKeys::Right))-((!Ctrl&&down(EKeys::A))||down(EKeys::Left));
    // Rust aliases apply only to HQ-selected solo matches. Preview keeps R for reset.
    const bool bRustPitch=GM&&GetNetMode()==NM_Standalone&&GM->UsesSelectedParity();
    const double MinBoardZoom=(Env||(GM&&GM->IsShilnaScaled()))?FCView::AuthoredMinZoom:320.;
    const double DefaultMaxZoom=bRustPitch?FCView::SoloMaxZoom:FCView::LegacyMaxZoom;
    const double MaxBoardZoom=bShilnaCompact?FMath::Max(DefaultMaxZoom,CompactFit*1.12):DefaultMaxZoom;
    const double PitchUp=down(EKeys::PageUp)||(bRustPitch&&down(EKeys::R));
    const double PitchDown=down(EKeys::PageDown)||(bRustPitch&&down(EKeys::F));
    const bool bFastPan=bRustPitch&&(down(EKeys::LeftShift)||down(EKeys::RightShift));
    const double Wheel=InShop?ShopInput.Wheel:pressed(EKeys::MouseScrollUp)-pressed(EKeys::MouseScrollDown);
    if(bRustPitch&&Wheel!=0.&&!orbit&&!bMinimapDragging)
    {
        const auto* Navigation=Cast<AFCLocalNavigationController>(PC);
        int32 ScreenW=0,ScreenH=0; PC->GetViewportSize(ScreenW,ScreenH);
        float CursorX=0,CursorY=0;
        const auto Mini=FCOverviewMap::Layout(ScreenW,ScreenH, Board);
        if((InShop||!Navigation||Navigation->AllowsSoloBoardCamera())&&PC->GetMousePosition(CursorX,CursorY)
            && CursorX>=0&&CursorY>=0&&CursorX<ScreenW&&CursorY<ScreenH
            && !FCOverviewMap::Contains(Mini,CursorX,CursorY)
            && FCOverviewMap::PickCamera(Mini,CursorX,CursorY)==FCOverviewMap::CameraPick::None
            && CursorY>=40 && CursorY<ScreenH-53)
        {
            FVector Origin,Ray;
            FCOverviewMap::Point Ground;
            const bool bHasRay=PC->DeprojectMousePositionToWorld(Origin,Ray);
            FVector ReliefHit=FVector::ZeroVector;
            const bool bRelief=bHasRay&&GM&&GM->IsShilnaScaled()
                &&GM->TraceShilnaTerrain(Origin,Origin+Ray*140000.,ReliefHit);
            if(bRelief)Ground={ReliefHit.X,ReliefHit.Y};
            const bool Anchor=bRelief||(bHasRay&&FCOverviewMap::PlanePoint(Origin.X,Origin.Y,Origin.Z,Ray.X,Ray.Y,Ray.Z,Ground));
            View.SoloWheel(Wheel,Anchor,Ground.x,Ground.y,Board.X,Board.Y,MaxBoardZoom,MinBoardZoom);
        }
    }
    const double KeyboardZoom=InShop?ShopInput.Zoom:pressed(EKeys::Equals)-pressed(EKeys::Hyphen);
    View.Step(dt,InShop?ShopInput.Forward():f,InShop?ShopInput.Side():r,
        InShop?ShopInput.Yaw():down(EKeys::E)-down(EKeys::Q),InShop?ShopInput.Pitch():PitchUp-PitchDown,
        KeyboardZoom+(bRustPitch?0.:Wheel),mx,my,FCView::RustPanMultiplier(InShop?ShopInput.Fast():bFastPan),MaxBoardZoom,MinBoardZoom);
    if(bShilnaCompact)
    {
        View.x=FMath::Clamp(View.x,-Board.X,Board.X);
        View.y=FMath::Clamp(View.y,-Board.Y,Board.Y);
    }
    if(InShop)bMinimapDragging=false;
    if(!InShop&&pressed(EKeys::Home)&&!bRustPitch)ResetOverview();
    else if(!InShop&&bShilnaCompact&&!bRustPitch&&pressed(EKeys::Tab))ShowCompactBoard();
    else ApplyPose();
    if(!InShop&&pressed(bRustPitch?EKeys::K:EKeys::H))bShowHelp=!bShowHelp;
    UFCFullPortRosterComponent* Roster=GM?GM->GetFullPortRoster():nullptr;
    const bool bRoster=Roster&&Roster->IsScenarioActive();
    if(bRoster){
        WheelDetailPoll-=FMath::Max(0.f,dt);
        if(WheelDetailPoll<=0.f){
            WheelDetailPoll=.20f;
            FVector Eye;FRotator LensRotation; PC->GetPlayerViewPoint(Eye,LensRotation);
            const auto* Local=Cast<AFCLocalNavigationController>(PC);
            const bool Reduced=Local&&Local->WantsReducedSoloArt();
            for(TActorIterator<AFCFullPortUnit> Unit(GetWorld());Unit;++Unit)
                if(Unit->HasCameraDependentArt())
                    Unit->ApplyDecorativeDetailFromView(FVector::Dist(Eye,Unit->GetActorLocation()),Reduced);
        }
    }
    if(!InShop&&bRoster)
    {
        int32 MapW=0, MapH=0; PC->GetViewportSize(MapW,MapH);
        const auto MapRect=FCOverviewMap::Layout(MapW,MapH, Board);
        float MapX=0,MapY=0;
        double WorldX=0,WorldY=0;
        const bool bMapAllowed=bRustPitch&&!orbit&&Roster->CanAcceptLocalOrders();
        const bool bHeld=bMapAllowed&&PC->IsInputKeyDown(EKeys::LeftMouseButton);
        const bool bMapPress=bMapAllowed&&pressed(EKeys::LeftMouseButton)!=0.;
        const bool bPointer=(bHeld||bMapPress)&&PC->GetMousePosition(MapX,MapY);
        const auto CameraPick=bMapPress&&bPointer?FCOverviewMap::PickCamera(MapRect,MapX,MapY):FCOverviewMap::CameraPick::None;
        const bool bFocusHome=pressed(EKeys::Home)!=0.||CameraPick==FCOverviewMap::CameraPick::Home;
        const bool bFocusBoard=pressed(EKeys::Tab)!=0.||CameraPick==FCOverviewMap::CameraPick::Overview;
        const bool bWarpByMap=FCOverviewMap::UpdateDrag(MapRect,bMapPress,bHeld,bPointer,
            MapX,MapY,bMinimapDragging,WorldX,WorldY, Board);
        if(bWarpByMap)
        {
            View.x=WorldX;View.y=WorldY;ApplyPose();
        }
        const auto Input=bMinimapDragging||bWarpByMap||CameraPick!=FCOverviewMap::CameraPick::None?EFCFullPortInput::Idle:Roster->HandleLocalInput(PC);
        if(Input==EFCFullPortInput::InspectScene){FVector o,d;if(PC->DeprojectMousePositionToWorld(o,d))Pick(o,d);}
        if(Input==EFCFullPortInput::SelectedOrDragging&&Roster->GetSelectedCount()>0)Selected.Reset();
        if (pressed(EKeys::C))
        {
            if (bRustPitch)
            {
                const double Aspect = MapW > 0 && MapH > 0 ? static_cast<double>(MapW) / MapH : 16./9.;
                if (FocusSoloSelection(Roster, View, Aspect,MaxBoardZoom)) ApplyPose();
            }
            else
            {
                FVector Center;
                if (Roster->GetSelectionCentroid(Center)) { View.x=Center.X; View.y=Center.Y; ApplyPose(); }
            }
        }
        if(!bFullPortCameraFocused||bFocusHome)
        {
            const auto Squad=Roster->GetSideUnits(EFCFullPortSide::Player);
            if(!Squad.IsEmpty())
            {
                FVector Center=FVector::ZeroVector;
                for(const auto* Unit:Squad)Center+=Unit->GetActorLocation();
                Center/=Squad.Num();
                View.x=Center.X; View.y=Center.Y; View.target=View.distance=3000.;
                ApplyPose();
                bFullPortCameraFocused=true;
            }
        }
        if(bRustPitch&&bFocusHome)
        {
            if(const auto Home=Roster->SoloHomePoint();Home.IsSet())
            {
                View.x=Home->X;View.y=Home->Y;View.target=View.distance=3000.;
                ApplyPose();
            }
        }
        if(bFocusBoard&&bShilnaCompact)ShowCompactBoard();
        else if(bFocusBoard)
        {
            ResetOverview();
            if(bRustPitch){
                const double Aspect=MapW>0&&MapH>0?static_cast<double>(MapW)/MapH:16./9.;
                View.yaw=FCView::SoloBoardYaw; View.tilt=FCView::SoloBoardTilt;
                View.target=View.distance=FCView::SoloBoardDistance(FCOverviewMap::X,FCOverviewMap::Y,Aspect);
            }
            else View.target=View.distance=9000.;
            ApplyPose();
        }
        if(pressed(EKeys::SpaceBar)&&!PC->IsA<AFCLocalNavigationController>())GM->ToggleFullPortPause();
    }
    else if(!InShop&&pressed(EKeys::LeftMouseButton)){FVector o,d;if(PC->DeprojectMousePositionToWorld(o,d))Pick(o,d);}
    if(!InShop&&pressed(EKeys::BackSpace))Selected.Reset();
    // Camera/inspection are shared; standalone shortcuts must never mutate a network match.
    if(!InShop&&GM&&GetNetMode()==NM_Standalone)
    {
        if(!bRoster)
        {
            if(pressed(EKeys::One))GM->CycleObjective(0);
            if(pressed(EKeys::Two))GM->CycleObjective(1);
            if(pressed(EKeys::Three))GM->CycleObjective(2);
        }
        if(GM->UsesSelectedParity())
        {
            if(pressed(EKeys::Enter))GM->ConfirmSelectedReady();
        }
        else if(pressed(EKeys::R))GM->RestartObjectives();
    }
#if !UE_BUILD_SHIPPING
    static const bool bReserveEntranceAudit=FParse::Param(FCommandLine::Get(),TEXT("FCShilnaReserveLiveQA")) &&
        FParse::Param(FCommandLine::Get(),TEXT("RenderOffScreen")) && FParse::Param(FCommandLine::Get(),TEXT("FrontlineHQSmoke")) &&
        FParse::Param(FCommandLine::Get(),TEXT("SaveToUserDir")) &&
        !FParse::Param(FCommandLine::Get(),TEXT("FCDeploymentRuntimeQA")) &&
        !FParse::Param(FCommandLine::Get(),TEXT("FCIntegratedShilnaPhoto")) &&
        !FParse::Param(FCommandLine::Get(),TEXT("FCFullPortSmoke"));
    if(bReserveEntranceAudit){FCShilnaReserveLiveQA::Tick(GM);return;}
    static const bool bPlacementAudit=FParse::Param(FCommandLine::Get(),TEXT("FCDeploymentRuntimeQA"));
    if(bPlacementAudit && FParse::Param(FCommandLine::Get(),TEXT("RenderOffScreen")))
    {
        FCDeploymentRuntimeQA::Tick(PC,GM,[this](const FVector& At){
            View.x=At.X;View.y=At.Y;View.yaw=-68.;View.tilt=58.;View.target=View.distance=280.;
            ApplyPose();
        });
        return;
    }
    static const bool bRevisionHomeAudit=FParse::Param(FCommandLine::Get(),TEXT("FCShilnaHomeAudit"));
    if(bRevisionHomeAudit)
    {
        static double GarrisonDeadline=0.;
        const double WallNow=FPlatformTime::Seconds();
        if(GarrisonDeadline==0.) GarrisonDeadline=WallNow+180.;
        if(WallNow>GarrisonDeadline)
        {
            UE_LOG(LogTemp,Error,TEXT("FRONTLINE_HOME_AUDIT FAIL timeout_waiting_for_ready_or_fixture"));
            FPlatformMisc::RequestExitWithStatus(false,31);return;
        }
        if(IsValid(GM)&&GM->UsesReadableShilnaUnits()&&!GM->IsShilnaRev2()&&GetNetMode()==NM_Standalone&&GM->CanConfirmSoloReady())
        {
            if(GM->ConfirmSelectedReady()) UE_LOG(LogTemp,Display,TEXT("FRONTLINE_HOME_AUDIT_READY confirmed=1"));
        }
        return;
    }

    static const bool bRevisionWaterProbe=FParse::Param(FCommandLine::Get(),TEXT("FCShilnaWaterRuntimeQA"));
    if(bRevisionWaterProbe){FCRevisionWaterProbe::Tick(GM);return;}
#if !UE_BUILD_SHIPPING
    static const bool bIntegratedArtPhoto=FParse::Param(FCommandLine::Get(),TEXT("FCIntegratedShilnaPhoto"));
    if(bIntegratedArtPhoto)
    {
        FCIntegratedShilnaPhoto::Tick(PC,GM,[this](const FVector& Target,double Yaw,double Tilt,double Distance){
            SetActorLocationAndRotation(Target,FRotator(0,Yaw,0));
            Arm->SetRelativeRotation(FRotator(-Tilt,0,0));Arm->TargetArmLength=(float)Distance;
        });
        return;
    }
#endif
    static const bool bRevisionArtPhoto=FParse::Param(FCommandLine::Get(),TEXT("FCRevisionArtPhoto"));
    if(bRevisionArtPhoto)
    {
        FCRevisionUnitPhoto::Tick(PC,GM,[this](const FVector& Target,double Yaw,double Tilt,double Distance){
            SetActorLocationAndRotation(Target,FRotator(0,Yaw,0));
            Arm->SetRelativeRotation(FRotator(-Tilt,0,0)); Arm->TargetArmLength=(float)Distance;
        });
        return;
    }
    static const bool bRevisionSelectionSmoke=FParse::Param(FCommandLine::Get(),TEXT("FCRevisionSelectionSmoke"));
    if(bRevisionSelectionSmoke)
    {
        FCRevisionSelectionQA::Tick(PC,GM,[this](const FVector& At){
            View.x=At.X;View.y=At.Y;View.yaw=-68.;View.tilt=58.;View.target=View.distance=110.;
            ApplyPose();
        });
        return;
    }
#endif
    if(FullPortSmokeStage>=0&&FParse::Param(FCommandLine::Get(),TEXT("FCFullPortSmoke")))TickFullPortSmoke();
    if(SmokeFrame>=0 && FParse::Param(FCommandLine::Get(),TEXT("FCOverviewSmoke")) && ++SmokeFrame>=5){SmokeFrame=-1;Smoke();}
}
void AFCOverviewPawn::Smoke(){
    int32 count=0;bool picked=false;
    for(TActorIterator<AStaticMeshActor> it(GetWorld());it;++it){
        auto* C=it->GetStaticMeshComponent(); if(!IsInspectable(C))continue;
        ++count; if(!picked){Pick(C->Bounds.Origin+FVector(0,0,C->Bounds.BoxExtent.Z+80.),FVector(0,0,-1));picked=Selected.IsValid()&&!GetInspection().IsEmpty();}
    }
    const double ox=View.x,oy=View.y,od=View.distance,oa=View.yaw;
    View.Step(.05,1,0,1,0,1);ApplyPose();
    auto* GM=GetWorld()->GetAuthGameMode<AFCOverviewGameMode>();
    const bool rulesPass=GM&&GM->ProbeObjectives();
    UE_LOG(LogFrontlineOverview,Display,TEXT("FC_OBJECTIVE_COMPONENT_%s %s"),rulesPass?TEXT("PASS"):TEXT("FAIL"),GM?*GM->GetScoreboard():TEXT("no mode"));
    const bool pass=rulesPass && count>0 && picked && Lens && Lens->IsActive() && GetController() && (View.x!=ox||View.y!=oy) && View.distance<od && View.yaw!=oa;
    UE_LOG(LogFrontlineOverview,Display,TEXT("FC_OVERVIEW_SMOKE_%s count=%d selection=%s"),pass?TEXT("PASS"):TEXT("FAIL"),count,*GetInspection());
    FPlatformMisc::RequestExitWithStatus(false,pass?0:6);
}
void AFCOverviewPawn::TickFullPortSmoke()
{
    auto* GM=GetWorld()->GetAuthGameMode<AFCOverviewGameMode>();
    auto* R=GM?GM->GetFullPortRoster():nullptr;
    const auto Report=[](bool bPass,int32 Players,int32 Others,int32 Goals,double Travel)
    {
        UE_LOG(LogFrontlineOverview,Display,TEXT("FC_FULLPORT_SMOKE_%s players=%d opponents=%d goals=%d travel_cm=%.1f"),
            bPass?TEXT("PASS"):TEXT("FAIL"),Players,Others,Goals,Travel);
        FPlatformMisc::RequestExitWithStatus(false,bPass?0:7);
    };
    if(!R || !R->IsScenarioActive())
    {
        if(++FullPortSmokeWaitTicks>=12){FullPortSmokeStage=-1;Report(false,0,0,0,0);}
        return;
    }
    const auto Players=R->GetSideUnits(EFCFullPortSide::Player);
    const int32 Others=R->GetSideUnits(EFCFullPortSide::Opponent).Num();
    const int32 Goals=GM->GetRegisteredFullPortObjectiveCount();
    if(FullPortSmokeStage==0)
    {
        if(Players.Num()<2||Others<2||Goals<1)
        {
            FullPortSmokeStage=-1;
            Report(false,Players.Num(),Others,Goals,0);
            return;
        }
        // Only this explicitly invoked future diagnostic simulates pressing Ready.
        if(GM->UsesSelectedParity()&&!GM->ConfirmSelectedReady())
        {
            FullPortSmokeStage=-1;
            Report(false,Players.Num(),Others,Goals,0);
            return;
        }
        R->SelectAllPlayerUnits(); R->StoreControlGroup(4); R->ClearSelection(); R->RecallControlGroup(4);
        SmokeUnit=Players[0]; FullPortSmokeOrigin=Players[0]->GetActorLocation();
        FVector Center=FVector::ZeroVector;
        const bool bCenters=R->GetSelectionCentroid(Center);
        const FVector2D Goal(Center.X+(Center.X>0?-330.0:330.0),Center.Y);
        const bool bPresence=R->CountSideInRadius(EFCFullPortSide::Player,FullPortSmokeOrigin,20.0f)>0;
        if(R->GetSelectedCount()!=Players.Num() || !bCenters || !bPresence || R->IssueSelectedMove(Goal)!=Players.Num())
        {
            FullPortSmokeStage=-1;
            Report(false,Players.Num(),Others,Goals,0);
            return;
        }
        FullPortSmokeDeadline=GetWorld()->GetTimeSeconds()+8.0;
        FullPortSmokeStage=1;
        return;
    }
    const double Distance=SmokeUnit.IsValid()?FVector::Dist2D(FullPortSmokeOrigin,SmokeUnit->GetActorLocation()):0.0;
    const bool bWantsAI=FParse::Param(FCommandLine::Get(),TEXT("FCFullPortAISmoke"));
    const bool bAIReady=!bWantsAI||GM->HasPassedFullPortAISmoke();
    if((Distance>=30.0&&bAIReady) || GetWorld()->GetTimeSeconds()>=FullPortSmokeDeadline || !SmokeUnit.IsValid())
    {
        FullPortSmokeStage=-1;
        const bool bCapture=GM->ProbeFullPortPresenceRoundTrip();
        Report(Distance>=30.0&&bCapture&&bAIReady&&Lens&&Lens->IsActive(),Players.Num(),Others,Goals,Distance);
    }
}
void AFCOverviewHUD::DrawHUD(){
    FCAuthoredMap::Scoped MapScope(GetWorld()&&GetWorld()->GetMapName().EndsWith(TEXT("AtnyaMatch"))?FCAuthoredMap::Id::Atnya:FCAuthoredMap::Id::Shilna);
    CSV_SCOPED_TIMING_STAT(Exclusive,FrontlineOverviewHUD);
    Super::DrawHUD();auto* PC=GetOwningPlayerController();
    auto* P=PC?Cast<AFCOverviewPawn>(PC->GetPawn()):nullptr; if(!Canvas||!P)return;
    const float w=FMath::Min(695.f,Canvas->ClipX-24.f); if(w<=0)return;
    const auto* CameraHUDGame=GetWorld()->GetAuthGameMode<AFCOverviewGameMode>();
    const bool bIsExactShilna=CameraHUDGame&&CameraHUDGame->UsesShilnaSourceCover();
    const FCShilnaHUDProjection Projection(*PC,bIsExactShilna);
    if(P->IsShilnaSceneryView())
    {
        if(CameraHUDGame&&CameraHUDGame->IsAtnya()){
            FCAtnyaLabels::Draw(*this,*PC,*P,Projection,Canvas->ClipX,Canvas->ClipY,w,true);
            FCAtnyaScoringOverview::Draw(*this,*PC,*CameraHUDGame,Projection,Canvas->ClipX,Canvas->ClipY,w);
        }
        else FCShilnaLandmarkHUD::Draw(*this,*PC,*P,CameraHUDGame,Projection,Canvas->ClipX,Canvas->ClipY,w,true);
        DrawRect(FLinearColor(.025f,.033f,.045f,.84f),12,12,w,60.f);
        DrawText(CameraHUDGame&&CameraHUDGame->IsAtnya()?TEXT("\u0410\u0442\u043d\u044f: \u0432\u0441\u044f \u043a\u0430\u0440\u0442\u0430"):TEXT("\u0428\u0438\u043b\u044c\u043d\u0430: \u0432\u0441\u044f \u043a\u0430\u0440\u0442\u0430"),FLinearColor(.75f,.89f,1.f),23,18);
        DrawText(TEXT("O / Home / Tab: \u043a \u043c\u0430\u0442\u0447\u0443"),FLinearColor::White,23,42);
        return;
    }
    const FString inspect=P->GetInspection();
    const auto* Navigation=Cast<AFCLocalNavigationController>(PC);
    if(Navigation&&Navigation->WantsSoloFps())
    {
        const double Delta=FApp::GetDeltaTime();
        if(FMath::IsFinite(Delta)&&Delta>UE_SMALL_NUMBER)
            DrawText(FString::Printf(TEXT("%.0f FPS"),FMath::Min(999.0,1.0/Delta)),
                FLinearColor::White,FMath::Max(12.f,Canvas->ClipX-100.f),48.f);
    }
    if(CameraHUDGame&&CameraHUDGame->IsAtnya())FCAtnyaLabels::Draw(*this,*PC,*P,Projection,Canvas->ClipX,Canvas->ClipY,w,false);
    else FCShilnaLandmarkHUD::Draw(*this,*PC,*P,CameraHUDGame,Projection,Canvas->ClipX,Canvas->ClipY,w,false);
    const bool bRustSoloHUD=CameraHUDGame&&CameraHUDGame->UsesSelectedParity()&&GetNetMode()==NM_Standalone;
    const bool bShilnaTacticalGuide=bRustSoloHUD&&bIsExactShilna;
    const bool bShilnaCompact=CameraHUDGame&&CameraHUDGame->IsShilnaCompact();
    const auto D=FCAuthoredMap::Desc();
    const auto Board=bShilnaCompact?FCOverviewMap::Extents{D.X,D.Y}:FCOverviewMap::Standard;
    bool bFullPort=false;
    if(const auto* GM=GetWorld()->GetAuthGameMode<AFCOverviewGameMode>())
        if(const auto* R=GM->GetFullPortRoster();R&&R->IsScenarioActive()){bFullPort=true;R->DrawOrdersHUD(this);}
    if(bFullPort&&GetNetMode()==NM_Standalone)
    if(const auto* GM=GetWorld()->GetAuthGameMode<AFCOverviewGameMode>();GM&&GM->UsesSelectedParity())
    {
        const bool bAuthoredAreas=GM->UsesShilnaAuthoredObjectiveAreas();
        if(Canvas->ClipX>=620.f&&Canvas->ClipY>=400.f)
            for(int32 I=0;I<GM->GetExpectedFullPortObjectiveCount();++I)
            {
                FVector Center;float Radius=0.f;
                if(!GM->GetSoloMapMarkerGeometry(I,Center,Radius))continue;
                const double MarkerFloorZ=GM->IsShilnaScaled()?Center.Z:0.;
                const bool Contested=GM->IsSoloMapMarkerContested(I);
                const auto MarkerOwner=GM->GetSoloMapMarkerOwner(I);
                const FLinearColor Tint=Contested?FLinearColor(.97f,.88f,.30f,.78f):
                    MarkerOwner==EFCObjectiveSide::Amber?FLinearColor(.99f,.57f,.30f,.66f):
                    MarkerOwner==EFCObjectiveSide::Teal?FLinearColor(.36f,.88f,.69f,.66f):FLinearColor(.78f,.81f,.75f,.56f);
                const auto OnScreen=[this](FVector2D Pt){
                    return FCOverviewMap::Contains({0,0,Canvas->ClipX,Canvas->ClipY},Pt.X,Pt.Y);
                };
                const auto Outline=GM->GetSoloMapMarkerOutline(I);
                if(Outline.Num()>=3)
                {
                    FVector2D Previous;
                    bool bPrevious=Projection.Project(Outline.Last(),Previous);
                    for(const FVector& V:Outline)
                    {
                        FVector2D Next;const bool bHere=Projection.Project(V,Next);
                        if(bPrevious&&bHere)
                        {
                            FCOverviewMap::Point S{Previous.X,Previous.Y},E{Next.X,Next.Y};
                            if(FCSoloLabelLayout::ClipOrderLine(Canvas->ClipX,Canvas->ClipY,S,E))
                            {
                                DrawLine(S.x,S.y,E.x,E.y,FLinearColor(.025f,.045f,.04f,.78f),2.7f);
                                DrawLine(S.x,S.y,E.x,E.y,Tint.CopyWithNewOpacity(.92f),1.35f);
                            }
                        }
                        if(bHere)Previous=Next;
                        bPrevious=bHere;
                    }
                }
                else
                {
                // Older boards retain their authored round radius.
                constexpr int32 Segments=18;
                FVector2D Previous=FVector2D::ZeroVector;
                bool bPrevious=false;
                for(int32 K=0;K<=Segments;++K){
                    const double Angle=2.*UE_PI*K/Segments;
                    const FVector Edge(Center.X+Radius*FMath::Cos(Angle),Center.Y+Radius*FMath::Sin(Angle),MarkerFloorZ+4.);
                    FVector2D Next=FVector2D::ZeroVector;
                    const bool bHere=Projection.Project(Edge,Next)&&OnScreen(Next);
                    if(bPrevious&&bHere)DrawLine(Previous.X,Previous.Y,Next.X,Next.Y,Tint,1.f);
                    if(bHere)Previous=Next;
                    bPrevious=bHere;
                }
                }
                FVector2D LabelPosition;
                if(!Projection.Project(FVector(Center.X,Center.Y,MarkerFloorZ+36.),LabelPosition)||!OnScreen(LabelPosition))continue;
                const FString Text=GM->GetSoloMapMarkerCaption(I);
                float TW=0.,TH=0.; constexpr float Scale=.80f;
                GetTextSize(Text,TW,TH,nullptr,Scale);
                const auto Box=FCSoloLabelLayout::MarkerCaption(Canvas->ClipX,Canvas->ClipY,LabelPosition.X,LabelPosition.Y,TW,TH);
                if(!Box)continue;
                DrawRect(FLinearColor(.026f,.047f,.047f,.78f),Box->x,Box->y,Box->w,Box->h);
                DrawText(Text,Tint.CopyWithNewOpacity(.98f),Box->x+4.,Box->y+2.,nullptr,Scale);
            }
        int32 MapW=0,MapH=0; PC->GetViewportSize(MapW,MapH);
        const auto M=FCOverviewMap::Layout(MapW,MapH, Board);
        if(M.w>0)
        {
            for(bool bHome:{true,false})
            {
                const auto Button=FCOverviewMap::CameraButton(M,bHome);
                if(Button.w<=0.)continue;
                DrawRect(FLinearColor(.06f,.12f,.15f,.95f),Button.x,Button.y,Button.w,Button.h);
                DrawText(bHome?TEXT("Старт [Home]"):TEXT("Обзор [Tab]"),FLinearColor(.86f,.94f,.87f,1.f),
                    Button.x+6.,Button.y+4.,nullptr,.70f);
            }
            DrawRect(FLinearColor(.36f,.56f,.59f,1.f),M.x-1,M.y-1,M.w+2,M.h+2);
            // The authored layer is exact to the Plus map. Use the plain diagram again on explicit opt-out.
            static const bool bDisableAtlas=FParse::Param(FCommandLine::Get(),TEXT("FCDisableShilnaDetailedMinimap"));
            const bool bUseAtlas=GM->UsesShilnaSourceCover()&&!bDisableAtlas;
            if(bUseAtlas&&!bShilnaAtlasAttempted)
            {
                bShilnaAtlasAttempted=true;
                ShilnaAtlasTexture=FCShilnaAtlas::MakeTexture();
            }
            if(bUseAtlas&&ShilnaAtlasTexture&&ShilnaAtlasTexture->GetResource())
                DrawTexture(ShilnaAtlasTexture.Get(),M.x,M.y,M.w,M.h,0,0,1,1,FLinearColor::White,BLEND_Opaque);
            else DrawRect(FLinearColor(.04f,.12f,.13f,.96f),M.x,M.y,M.w,M.h);
            const auto World=FCMatch::Index(GM->GetSoloMap());
            const auto Sketch=FCFictionalMinimap::For(FCMatch::Worlds[World].Id,bShilnaCompact,bAuthoredAreas);
            for(std::size_t Index=0;Index<Sketch.WaterCount;++Index)
            {
                const auto& Water=Sketch.Water[Index];
                const auto A=FCOverviewMap::ToPanel(M,Water.x-Water.width*.5,Water.y-Water.height*.5, Board);
                const auto B=FCOverviewMap::ToPanel(M,Water.x+Water.width*.5,Water.y+Water.height*.5, Board);
                DrawRect(FLinearColor(.04f,.22f,.33f,1.f),A.x,A.y,B.x-A.x,B.y-A.y);
            }
            for(std::size_t Index=0;Index<Sketch.EdgeCount;++Index)
            {
                const auto& Edge=Sketch.Edges[Index];
                const auto A=FCOverviewMap::ToPanel(M,Edge.ax,Edge.ay, Board);
                const auto B=FCOverviewMap::ToPanel(M,Edge.bx,Edge.by, Board);
                DrawLine(A.x,A.y,B.x,B.y,FLinearColor(.50f,.46f,.34f,.86f),1.25f);
            }
            for(std::size_t Index=0;Index<Sketch.MarkCount;++Index)
            {
                const auto& Mark=Sketch.Marks[Index];
                const auto At=FCOverviewMap::ToPanel(M,Mark.x,Mark.y, Board);
                const auto Side=GM->GetSoloMapMarkerOwner(Mark.ordinal-1);
                const auto Tint=Side==EFCObjectiveSide::Amber?FLinearColor(1.f,.55f,.26f,1.f):
                    Side==EFCObjectiveSide::Teal?FLinearColor(.22f,.80f,.58f,1.f):FLinearColor(.71f,.73f,.70f,1.f);
                const bool bContested=GM->IsSoloMapMarkerContested(Mark.ordinal-1);
                const auto ActiveTint=bContested?FLinearColor(.97f,.88f,.28f,1.f):Tint;
                if(bAuthoredAreas)
                {
                    const auto& A=FCShilnaObjectiveAreas::MapAreas()[Mark.ordinal-1];
                    auto Last=FCOverviewMap::ToPanel(M,A.Outline[A.VertexCount-1].X,A.Outline[A.VertexCount-1].Y,Board);
                    for(std::size_t K=0;K<A.VertexCount;++K)
                    {
                        const auto Current=FCOverviewMap::ToPanel(M,A.Outline[K].X,A.Outline[K].Y,Board);
                        DrawLine(Last.x,Last.y,Current.x,Current.y,ActiveTint.CopyWithNewOpacity(.75f),1.f);
                        Last=Current;
                    }
                    if(A.IsEntrance)
                    {
                        DrawLine(At.x-3,At.y,At.x,At.y-3,ActiveTint,1.15f);
                        DrawLine(At.x,At.y-3,At.x+3,At.y,ActiveTint,1.15f);
                        DrawLine(At.x+3,At.y,At.x,At.y+3,ActiveTint,1.15f);
                        DrawLine(At.x,At.y+3,At.x-3,At.y,ActiveTint,1.15f);
                    }
                    else DrawRect(ActiveTint,At.x-1,At.y-1,2,2);
                }
                else
                {
                    if(bContested)DrawRect(FLinearColor(.97f,.88f,.28f,1.f),At.x-4,At.y-4,8,8);
                    DrawRect(Tint,At.x-2,At.y-2,4,4);
                }
                const int32 Progress=GM->GetSoloMapMarkerProgress(Mark.ordinal-1);
                if(Progress>0&&Side==EFCObjectiveSide::None)
                    DrawLine(At.x-4,At.y+5,At.x-4+8.0*FMath::Clamp(Progress/6.0,0.0,1.0),At.y+5,
                        FLinearColor(1.f,.92f,.65f,.92f),1.25f);
            }
#if !UE_BUILD_SHIPPING
            if(bAuthoredAreas&&FParse::Param(FCommandLine::Get(),TEXT("FCShilnaObjectiveOverlayAudit")))
            {
                static bool bMapAudited=false;
                if(!bMapAudited)
                {
                    bMapAudited=true;
                    int32 WorldPolygons=0;
                    for(int32 I=0;I<GM->GetExpectedFullPortObjectiveCount();++I)
                        WorldPolygons+=GM->GetSoloMapMarkerOutline(I).Num()>=3?1:0;
                    UE_LOG(LogFrontlineOverview,Display,TEXT("FRONTLINE_SHILNA_OBJECTIVE_HUD world_polygons=%d minimap_markers=%d entrances=%d"),
                        WorldPolygons,static_cast<int32>(Sketch.MarkCount),FCShilnaObjectiveAreas::EntryCount);
                }
            }
#endif
            if(const auto* Roster=GM->GetFullPortRoster())
            {
                Roster->DrawDeploymentMinimap(this,MapW,MapH);
                auto PaintVisible=[&](EFCFullPortSide RenderSide,FLinearColor Tint){
                    for(const auto* Unit:Roster->GetSideUnits(RenderSide))
                    {
                        // Reflect the same presentation visibility as the main view. No new board sensors.
                        if(!Roster->IsVisibleOnBoard(Unit))continue;
                        const auto At=Unit->GetActorLocation();
                        if(FMath::Abs(At.X)>Board.X||FMath::Abs(At.Y)>Board.Y)continue;
                        const auto Dot=FCOverviewMap::ToPanel(M,At.X,At.Y, Board);
                        DrawRect(Tint,Dot.x-1,Dot.y-1,2,2);
                    }
                };
                PaintVisible(EFCFullPortSide::Player,FLinearColor(.40f,.93f,.69f,1.f));
                PaintVisible(EFCFullPortSide::Opponent,FLinearColor(1.f,.49f,.31f,1.f));
            }

            const FVector2D Corners[]={{0.,0.},{double(MapW-1),0.},
                {double(MapW-1),double(MapH-1)},{0.,double(MapH-1)}};
            FCOverviewMap::Point ViewEdge[4];
            bool bGround[4]={};
            for(int32 I=0;I<4;++I)
            {
                FVector Origin,Dir;
                bGround[I]=Projection.Deproject(Corners[I].X,Corners[I].Y,Origin,Dir)&&
                    FCOverviewMap::PlanePoint(Origin.X,Origin.Y,Origin.Z,Dir.X,Dir.Y,Dir.Z,ViewEdge[I]);
            }
            for(int32 I=0;I<4;++I)
            {
                const int32 Next=(I+1)%4;
                if(!bGround[I]||!bGround[Next])continue;
                auto A=ViewEdge[I],B=ViewEdge[Next];
                if(!FCOverviewMap::ClipToBoard(A,B, Board))continue;
                A=FCOverviewMap::ToPanel(M,A.x,A.y, Board);
                B=FCOverviewMap::ToPanel(M,B.x,B.y, Board);
                DrawLine(A.x,A.y,B.x,B.y,FLinearColor(.89f,.92f,.85f,.85f),1.f);
            }
            const auto Pos=P->GetActorLocation();
            const auto Dot=FCOverviewMap::ToPanel(M,Pos.X,Pos.Y, Board);
            DrawRect(FLinearColor(1.f,.82f,.48f,1.f),Dot.x-3,Dot.y-3,6,6);
            DrawText(TEXT("КАРТА"),FLinearColor::White,M.x+5,M.y+3);
        }
    }
    const bool SharedHUD=bFullPort&&bRustSoloHUD&&FCAuthoredMap::IsAuthored(CameraHUDGame->GetSoloMap());
    if(SharedHUD){
        const auto* G=CameraHUDGame;
        const auto* Clock=G->FindComponentByClass<UFCObjectiveLoopComponent>();
        if(Clock){
            const int W=Canvas->SizeX,H=Canvas->SizeY;
            const bool Deploy=G->IsSoloDeploymentPhase();
            FCMatchHudPresentation::DrawHeader(*this,W,{G->GetSoloMap(),Deploy,Clock->IsParityDestruction(),Clock->GetSecondsRemaining(),Clock->GetAmberScore(),Clock->GetTealScore(),G->GetSoloShopBalance()});
            const FString Action=G->CanConfirmSoloReady()?TEXT("Готов [Enter]"):G->CanCycleSoloSpeed()?FString(TEXT("Скорость "))+G->SoloSpeedLabel():FString();
            const FString Hint=!inspect.IsEmpty()?inspect:Deploy?FString(TEXT("Ctrl + ЛКМ: поставить в своей зоне")):FString(FCMatchHudPresentation::MoveHelp());
            FCMatchHudPresentation::DrawRail(*this,W,H,false,P->IsHelpVisible(),G->IsSoloShopAvailable(),Hint,Action);
            if(auto* Nav=Cast<AFCLocalNavigationController>(PC);Nav&&Nav->AllowsSoloBoardCamera()&&!P->IsHelpVisible()&&G->IsSoloShopAvailable()){
                if(!Nav->WingHUD)Nav->WingHUD=MakeShared<FFCWingHUD>();
                FCWing::Summary StripData;
                if(G->ReadyAircraftTotal())for(int K=0;K<FCWing::Capacity;++K)StripData.Stock(K,G->ReadyAircraft(K));
                if(const auto* R=G->GetFullPortRoster())for(const auto* Unit:R->GetSelectedUnits())
                    StripData.Unit(Unit->GetUnitId(),Unit->GetBoardCardId(),Unit->IsFieldDepot(),Unit->GetCombatHP(),Unit->GetMaxCombatHP());
                float SX=-1,SY=-1;PC->GetMousePosition(SX,SY);
                Nav->WingHUD->Draw(*this,W,H,G->ReserveGroup(),!Deploy,SX,SY,GetWorld()->GetTimeSeconds(),StripData,
                    [G](int K){return G->GetSoloShopCardLabel(K);});
            }
        }
    }else{
    DrawRect(FLinearColor(.025f,.033f,.045f,.84f),12,12,w,inspect.IsEmpty()?34.f:60.f);
    DrawText(TEXT("FRONTLINE  /  Обзор окружения"),FLinearColor(.75f,.89f,1.f),23,18);
    if(bShilnaTacticalGuide&&!P->IsHelpVisible()&&w>=315.f)
    {
        const FString Guide=TEXT("[K] \u0423\u043F\u0440\u0430\u0432\u043B\u0435\u043D\u0438\u0435");
        constexpr float GuideScale=.79f;
        float TW=0.f,TH=0.f;GetTextSize(Guide,TW,TH,nullptr,GuideScale);
        if(TW>0.f&&TW+222.f<w)DrawText(Guide,FLinearColor(.62f,.80f,.85f,1.f),w-TW+1.f,19.f,nullptr,GuideScale);
    }
    if(!inspect.IsEmpty())DrawText(inspect,FLinearColor::White,23,42);
    if(GetNetMode()==NM_Standalone)if(auto* GM=GetWorld()->GetAuthGameMode<AFCOverviewGameMode>()){
        const float y=inspect.IsEmpty()?51.f:77.f;
        const FString Reserve=w>=275.f ? GM->GetNextReservePreview() : FString();
        DrawRect(FLinearColor(.025f,.033f,.045f,.84f),12,y,w,Reserve.IsEmpty()?55.f:78.f);
        DrawText(GM->GetScoreboard(),FLinearColor(1.f,.82f,.48f),23,y+4);
        DrawText(GM->GetObjectiveLegend(),FLinearColor::White,23,y+27);
        if(!Reserve.IsEmpty())
        {
            const auto ReserveButton=FCOverviewMap::ReserveHud(Canvas->ClipX,!inspect.IsEmpty());
            DrawRect(FLinearColor(.06f,.12f,.15f,.88f),ReserveButton.x,ReserveButton.y,ReserveButton.w,ReserveButton.h);
            DrawText(Reserve+TEXT("   [V]"),FLinearColor(.75f,.89f,1.f),23,y+51);
            if(GM->CanCycleSoloSpeed())
            {
                const auto SpeedButton=FCOverviewMap::ReadyHud(Canvas->ClipX,!inspect.IsEmpty());
                if(SpeedButton.w>0)
                {
                    DrawRect(FLinearColor(.12f,.25f,.31f,.98f),SpeedButton.x,SpeedButton.y,SpeedButton.w,SpeedButton.h);
                    DrawText(FString(TEXT("Скорость "))+GM->SoloSpeedLabel(),FLinearColor::White,SpeedButton.x+10,y+51);
                }
            }
            else if(GM->CanConfirmSoloReady())
            {
                const auto ReadyButton=FCOverviewMap::ReadyHud(Canvas->ClipX,!inspect.IsEmpty());
                if(ReadyButton.w>0)
                {
                    DrawRect(FLinearColor(.17f,.31f,.23f,.95f),ReadyButton.x,ReadyButton.y,ReadyButton.w,ReadyButton.h);
                    DrawText(TEXT("Готов [Enter]"),FLinearColor(.92f,1.f,.84f,1.f),ReadyButton.x+10,y+51);
                }
            }
        }
    }
    }
    if(P->IsHelpVisible()&&Canvas->ClipY>230){
        // Keep the compact camera guide on small viewports; expand to the actual
        // FullPort input bindings only where the extra lines fit.
        const bool bExpanded=bFullPort&&Canvas->ClipY>=400.f&&Canvas->ClipX>=620.f;
        const bool bShilnaHint=GetNetMode()==NM_Standalone&&IsShilnaMatchWorld(GetWorld());
        const float BaseHeight=bExpanded?130.f:82.f;
        const bool bMovementHelp=SharedHUD&&!CameraHUDGame->IsSoloDeploymentPhase();
        const float h=BaseHeight+(bShilnaHint?23.f:0.f)+(bMovementHelp?23.f:0.f);
        const float y=Canvas->ClipY-h-(SharedHUD?60.f:12.f);
        DrawRect(FLinearColor(.02f,.03f,.04f,.84f),12,y,w,h);
        const auto GuideLine=[&](const TCHAR* Long,const TCHAR* Short,float LineY,FLinearColor Ink)
        {
            constexpr float GuideScale=.82f;
            float TW=0.f,TH=0.f;
            GetTextSize(Long,TW,TH,nullptr,GuideScale);
            const TCHAR* Fits=TW<=w-22.f?Long:Short;
            GetTextSize(Fits,TW,TH,nullptr,GuideScale);
            if(TW<=w-22.f)DrawText(Fits,Ink,23.f,LineY,nullptr,GuideScale);
        };
        if(bShilnaTacticalGuide&&CameraHUDGame->IsSoloDeploymentPhase())
        {
            GuideLine(TEXT("\u041B\u041A\u041C: \u0432\u044B\u0431\u0440\u0430\u0442\u044C \u0441\u0432\u043E\u0438\u0445    Ctrl+\u041B\u041A\u041C: \u0440\u0430\u0441\u0441\u0442\u0430\u0432\u0438\u0442\u044C \u0432 \u0441\u0432\u043E\u0435\u0439 \u0437\u043E\u043D\u0435    Enter: \u0433\u043E\u0442\u043E\u0432"),
                TEXT("Ctrl+\u041B\u041A\u041C: \u0440\u0430\u0441\u0441\u0442\u0430\u043D\u043E\u0432\u043A\u0430    Enter: \u0433\u043E\u0442\u043E\u0432"),y+BaseHeight-3.f,FLinearColor(.58f,.96f,.83f,1.f));
        }
        else if(bShilnaTacticalGuide&&CameraHUDGame->CanRunShilnaCombat())
        {
            GuideLine(TEXT("\u041B\u041A\u041C \u043F\u043E \u0441\u0432\u043E\u0435\u0439 \u0442\u0430\u0431\u043B\u0438\u0447\u043A\u0435: \u0432\u044B\u0431\u0440\u0430\u0442\u044C    \u041F\u041A\u041C \u043F\u043E \u0432\u0438\u0434\u0438\u043C\u043E\u043C\u0443 \u0432\u0440\u0430\u0433\u0443: \u0430\u0442\u0430\u043A\u043E\u0432\u0430\u0442\u044C"),
                TEXT("\u041B\u041A\u041C: \u0432\u044B\u0431\u043E\u0440    \u041F\u041A\u041C \u043F\u043E \u0432\u0440\u0430\u0433\u0443: \u0430\u0442\u0430\u043A\u0430"),y+BaseHeight-3.f,FLinearColor(.58f,.96f,.83f,1.f));
        }
        else if(bShilnaHint)
        {
            constexpr TCHAR CompactHint[]=TEXT("Tab: \u043a\u0430\u0440\u0442\u0430 \u0438 \u043a\u043e\u043c\u0430\u043d\u0434\u044b    O: \u0442\u043e\u043b\u044c\u043a\u043e \u043e\u0431\u0437\u043e\u0440");
            constexpr TCHAR CompactHintWide[]=TEXT("Tab: \u043a\u0430\u0440\u0442\u0430 \u0438 \u043a\u043e\u043c\u0430\u043d\u0434\u044b    O: \u0442\u043e\u043b\u044c\u043a\u043e \u043e\u0431\u0437\u043e\u0440    Home: \u043a \u0441\u0432\u043e\u0438\u043c");
            const TCHAR* Hint=bShilnaCompact?(w>=580.f?CompactHintWide:CompactHint):TEXT("O: \u0432\u0441\u044f \u043a\u0430\u0440\u0442\u0430");
            DrawText(Hint,FLinearColor::White,23,y+BaseHeight-3.f);
        }
        if(bMovementHelp)GuideLine(FCMatchHudPresentation::MoveHelp(),FCMatchHudPresentation::MoveHelpShort(),
            y+BaseHeight+(bShilnaHint?23.f:0.f)-3.f,FLinearColor(.58f,.96f,.83f,1.f));
        DrawText(TEXT("WASD / стрелки: сдвиг    Q/E: поворот    колесо: масштаб"),FLinearColor::White,23,y+5);
        if(bShilnaTacticalGuide)
            GuideLine(TEXT("\u0423\u0434\u0435\u0440\u0436\u0438\u0432\u0430\u0442\u044C H: \u0441\u043A\u0440\u044B\u0442\u044C \u0442\u0430\u0431\u043B\u0438\u0447\u043A\u0438    K: \u0441\u043F\u0440\u0430\u0432\u043A\u0430    Home: \u043A \u0441\u0432\u043E\u0438\u043C    O: \u0432\u0441\u044F \u043A\u0430\u0440\u0442\u0430"),
                TEXT("\u0423\u0434\u0435\u0440\u0436\u0438\u0432\u0430\u0442\u044C H: \u0441\u043A\u0440\u044B\u0442\u044C \u0442\u0430\u0431\u043B\u0438\u0447\u043A\u0438    K: \u0441\u043F\u0440\u0430\u0432\u043A\u0430"),y+29.f,FLinearColor::White);
        else if(bRustSoloHUD)DrawText(TEXT("Колесо: масштаб    Home: старт    H: скрыть подписи    K: справка"),FLinearColor::White,23,y+29,nullptr,.78f);
        else DrawText(TEXT("СКМ: обзор    ЛКМ: объект    Home: сброс    H: подсказки"),FLinearColor::White,23,y+29);
        if(GetNetMode()==NM_Standalone&&!bFullPort)DrawText(TEXT("1 / 2 / 3: сменить присутствие на точке    R: новая партия"),FLinearColor::White,23,y+52);
        else if(bExpanded){
            DrawText(TEXT("PgUp/PgDn: \u043d\u0430\u043a\u043b\u043e\u043d    Ctrl+A: \u0432\u044b\u0431\u0440\u0430\u0442\u044c \u0432\u0441\u0435    Backspace: \u0441\u043d\u044f\u0442\u044c \u0432\u044b\u0431\u043e\u0440"),FLinearColor::White,23,y+52);
            DrawText(TEXT("Ctrl+F1-F5: \u0437\u0430\u043f\u043e\u043c\u043d\u0438\u0442\u044c \u0433\u0440\u0443\u043f\u043f\u0443    F1-F5: \u0432\u044b\u0431\u0440\u0430\u0442\u044c \u0433\u0440\u0443\u043f\u043f\u0443"),FLinearColor::White,23,y+75);
            DrawText(TEXT("C: к группе    Home: база    Tab: карта    V: резерв    1–6: покупка    Esc: пауза"),FLinearColor::White,23,y+98);
        }
        else if(bFullPort)DrawText(TEXT("C: к группе    Tab: обзор    Esc: пауза / штаб    Enter: готов    B: резерв"),FLinearColor::White,23,y+52);
    }
}
AFCOverviewGameMode::AFCOverviewGameMode()
{
    PrimaryActorTick.bCanEverTick=true;
    DefaultPawnClass=AFCOverviewPawn::StaticClass();
    HUDClass=AFCOverviewHUD::StaticClass();
    Rules=CreateDefaultSubobject<UFCObjectiveLoopComponent>(TEXT("ObjectiveLoop"));
    FullPortRoster=CreateDefaultSubobject<UFCFullPortRosterComponent>(TEXT("FullPortRoster"));
}
void AFCOverviewGameMode::InitGame(const FString& MapName,const FString& Options,FString& ErrorMessage)
{
    UWorld* W=GetWorld();
    const FString Package=W?UWorld::RemovePIEPrefix(W->GetOutermost()->GetName()):FString();
    bShilnaRev2=Package==ShilnaRev2Package;
    bAtnya=Package==AtnyaPackage;
    FCAuthoredMap::Set(bAtnya?FCAuthoredMap::Id::Atnya:FCAuthoredMap::Id::Shilna);
    if(const auto* Env=FCBoardEnvironment::ForWorld(W))FCBoardRoadLoader::Load(Env->Board);
    bShilnaPlus=Package==ShilnaPlusPackage||bAtnya;
    bShilnaScaled=Package==ShilnaScaledPackage||bShilnaRev2||bShilnaPlus;
    bShilnaCompact=Package==ShilnaCompactPackage||bShilnaScaled;
    if(bShilnaCompact&&FullPortRoster)
    {
        const auto Board=FCAuthoredMap::Desc();
        FullPortRoster->SetPlayableArea(FVector2D(-Board.X,-Board.Y),FVector2D(Board.X,Board.Y),0.f);
    }
    const bool bLocalFullMap=W&&W->GetNetMode()==NM_Standalone&&(
        Package==TEXT("/Game/Frontline/Maps/FullPort/AlderQuay")||
        Package==TEXT("/Game/Frontline/Maps/FullPort/OrchardRise")||
        Package==TEXT("/Game/Frontline/Maps/FullPort/KilnFields")||Package==ShilnaMatchPackage||bShilnaCompact);
    if(auto* Session=UFCMatchSession::Find(this))
    {
        const bool bValidChoice=Session->EnterWorld(W,Options);
        bParityRequested=bLocalFullMap&&(bValidChoice||Options.Contains(TEXT("FCWorldId="))||
            Options.Contains(TEXT("FCDeck="))||Options.Contains(TEXT("FCMinutes=")));
        if(bParityRequested)
        {
            FullPortRoster->DeferAutoRoster();
            Rules->bAutoStart=false;
            if(const auto* Receipt=bValidChoice?Session->GetActiveReceipt():nullptr)
            {
                const auto Scoring=fc::scoring_parity::match_options(*Receipt);
                if(Scoring&&!Receipt->Deck.Items.empty()&&SelectedDeck.Load(Receipt->Options,Receipt->Deck)&&
                   Rules->PrepareParityMatch(*Scoring,FCMatch::Rules(Receipt->Options).ClaimSeconds))
                    ParityConfig=Receipt->Options;
                else SelectedDeck.Clear();
            }
        }
    }
    if(UsesShilnaAuthoredObjectiveAreas())
    {
        TArray<int32> Weights;
        for(const auto& A:FCShilnaObjectiveAreas::MapAreas())Weights.Add(A.Income);
        if(!Rules->ConfigureObjectiveIncome(Weights))
            UE_LOG(LogFrontlineOverview,Error,TEXT("FRONTLINE_SHILNA_OBJECTIVES invalid_weights"));
    }
    if(bLocalFullMap)PlayerControllerClass=AFCLocalNavigationController::StaticClass();
    Super::InitGame(MapName,Options,ErrorMessage);
}
#include "FCShilnaObjectiveActors.inl"
bool AFCOverviewGameMode::TraceShilnaTerrain(const FVector& Start,const FVector& End,FVector& OutPoint) const
{
    UWorld* W=GetWorld();
    if(!bShilnaScaled||!W||Start.ContainsNaN()||End.ContainsNaN())return false;
    auto* Ground=ShilnaGround.Get();
    if(!Ground)
    {
        // Misses used to perform a world-wide actor iteration per camera/label/ground sample.
        // On success the original fast weak-pointer path remains; on a miss, wait at most
        // one real second for streamed components and report the first cause without log spam.
        const double Now=FPlatformTime::Seconds();
        if(Now<NextReliefBindAttempt)return false;
        NextReliefBindAttempt=Now+1.;
        const auto FailBind=[this, W](FName Why,const UStaticMeshComponent* Candidate){
            if(LastReliefBindIssue!=Why){
                UE_LOG(LogFrontlineOverview,Warning,TEXT("FRONTLINE_RELIEF_BIND_RETRY map=%s reason=%s mesh=%s retry_seconds=1"),
                    *W->GetMapName(),*Why.ToString(),*GetPathNameSafe(Candidate?Candidate->GetStaticMesh():nullptr));
                LastReliefBindIssue=Why;
            }
            return false;
        };
        static const FName Tag(TEXT("Frontline.Shilna.ScaledGround"));
        for(TActorIterator<AStaticMeshActor> It(W);It;++It)
        {
            if(!It->ActorHasTag(Tag))continue;
            if(Ground)return FailBind(TEXT("duplicate-tag"),Ground);
            Ground=It->GetStaticMeshComponent();
        }
        if(!IsValid(Ground))return FailBind(TEXT("missing-tagged-component"),nullptr);
        if(bShilnaPlus)
        {
            // The tagged visual relief, never the hidden planar movement floor.
            if(!Ground->GetStaticMesh()||!Ground->IsVisible()||!Ground->GetOwner()||Ground->GetOwner()->IsHidden())
                return FailBind(TEXT("not-visible-or-missing-mesh"),Ground);
            if(Ground->GetCollisionEnabled()!=ECollisionEnabled::QueryOnly||
                Ground->GetCollisionObjectType()!=ECC_WorldDynamic||
                Ground->GetCollisionResponseToChannel(ECC_Pawn)!=ECR_Ignore||
                Ground->GetCollisionResponseToChannel(ECC_Visibility)!=ECR_Block)return FailBind(TEXT("component-profile"),Ground);
            const auto* Body=Ground->GetStaticMesh()->GetBodySetup();
            if(!Body)return FailBind(TEXT("missing-body"),Ground);
            // Plus authors explicit complex collision; reject an implicit project default.
            const auto Trace=Body->CollisionTraceFlag;
            if(Trace!=CTF_UseComplexAsSimple&&Trace!=CTF_UseSimpleAndComplex)return FailBind(TEXT("body-trace-mode"),Ground);
            UE_LOG(LogFrontlineOverview,Display,TEXT("FRONTLINE_SHILNA_PLUS_TERRAIN_BOUND mesh=%s"),
                *GetPathNameSafe(Ground->GetStaticMesh()));
        }
        ShilnaGround=Ground;NextReliefBindAttempt=0.;LastReliefBindIssue=NAME_None;
    }
    FHitResult Hit;
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(ShilnaScaledGround),true);
    if(!Ground->LineTraceComponent(Hit,Start,End,Params)||Hit.ImpactPoint.ContainsNaN())return false;
    OutPoint=Hit.ImpactPoint;
    return true;
}

bool AFCOverviewGameMode::SampleShilnaTerrain(double X,double Y,double& OutZ) const
{
    FVector Point;
    if(!TraceShilnaTerrain(FVector(X,Y,ShilnaReliefTraceHalfSpanCm),FVector(X,Y,-ShilnaReliefTraceHalfSpanCm),Point))
        return false;
    OutZ=Point.Z;
    return true;
}

void AFCOverviewGameMode::BeginPlay()
{
    FCAuthoredMap::Scoped MapScope(bAtnya?FCAuthoredMap::Id::Atnya:FCAuthoredMap::Id::Shilna);
    SoloClock.Reset();
    Super::BeginPlay();
    if(bShilnaPlus&&GetWorld())FCShilnaExposureView::LimitAdditiveSunShafts(*GetWorld());
    if(bShilnaPlus && FCShilnaTonalBalance::Install(this))
        UE_LOG(LogFrontlineOverview,Display,TEXT("FRONTLINE_SHILNA_HIGHLIGHTS gain=%.2f start=%.2f full=%.2f"),
            FCShilnaTonalBalance::HighlightGain,FCShilnaTonalBalance::HighlightStart,FCShilnaTonalBalance::HighlightFull);
    if(ParityConfig.IsSet() && FullPortRoster &&
       !FullPortRoster->StartSelectedRoster(SelectedDeck,ParityConfig->Human==FCMatch::Side::Teal,FCMatch::RivalGroup(ParityConfig.GetValue())))
    {
        UE_LOG(LogFrontlineOverview,Error,TEXT("FRONTLINE_SCORING_DEPLOY_REJECTED real_selected_spawn"));
        SelectedDeck.Clear();ParityConfig.Reset();return;
    }
    if(!FullPortRoster || !FullPortRoster->IsScenarioActive())return;
    if(UsesShilnaAuthoredObjectiveAreas())
    {
        if(!InstallShilnaObjectiveAreas())
        {
            UE_LOG(LogFrontlineOverview,Error,TEXT("FRONTLINE_SHILNA_OBJECTIVES install_failed"));
            return;
        }
    }
    else
    {
    const FString RadiusPrefix(TEXT("Frontline.Objective.RadiusCm."));
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        AActor* A=*It;
        if(!A->ActorHasTag(TEXT("Frontline.Objective")))continue;
        for(int32 I=0;I<3;++I)
        {
            const FName IndexTag(*FString::Printf(TEXT("Frontline.Objective.Index.%d"),I));
            if(!A->ActorHasTag(IndexTag))continue;
            if(FullPortGoals[I].IsValid() && !A->GetFName().LexicalLess(FullPortGoals[I]->GetFName()))continue;
            FullPortGoals[I]=A;
            if(bShilnaScaled)
            {
                const FVector Center=A->GetActorLocation();
                ShilnaGoalGroundZ[I]=0.;
                SampleShilnaTerrain(Center.X,Center.Y,ShilnaGoalGroundZ[I]);
            }
            FullPortGoalRadii[I]=600.f;
            for(const FName Tag:A->Tags)
            {
                const FString Raw=Tag.ToString();
                if(!Raw.StartsWith(RadiusPrefix))continue;
                const FString Tail=Raw.RightChop(RadiusPrefix.Len());
                if(Tail.IsNumeric())FullPortGoalRadii[I]=static_cast<float>(FMath::Clamp(FCString::Atoi(*Tail),20,10000));
            }
        }
    }
    }
    if(ParityConfig.IsSet())
    {
        FCSoloTreasury::State Candidate;
        bSoloTreasuryReady=PrepareSoloTreasury(Candidate);
        if(bSoloTreasuryReady)SoloTreasury=MoveTemp(Candidate);
        else UE_LOG(LogFrontlineOverview,Error,TEXT("FRONTLINE_SOLO_RESERVE_REJECTED invalid_catalog_or_opening"));
        TWeakObjectPtr<AFCOverviewGameMode> Weak(this);
        Rules->SetBeforeParitySecond([Weak](){if(auto* GM=Weak.Get())GM->ResolveNeutralContestSecond();});
        UE_LOG(LogFrontlineOverview,Display,TEXT("FRONTLINE_SCORING_DEPLOY mode=%s minutes=%d limit=%d spawned=%d reserve=%d goals=%d"),
            Rules->IsParityDestruction()?TEXT("destruction"):TEXT("capture"),ParityConfig->Minutes,ParityConfig->Limit,
            SelectedDeck.NumDeployed(),SelectedDeck.NumReserve(),GetRegisteredFullPortObjectiveCount());
    }
    RefreshFullPortPresence();
    RefreshSoloBoardPresentation();
}
bool AFCOverviewGameMode::CanCycleSoloSpeed() const
{
    return GetNetMode()==NM_Standalone && UsesSelectedParity() && Rules && Rules->IsMatchRunning();
}
void AFCOverviewGameMode::CycleSoloSpeed()
{
    if(CanCycleSoloSpeed())SoloClock.Cycle(GFrameCounter);
}
FString AFCOverviewGameMode::SoloSpeedLabel() const
{
    return SoloClock.Rate()==2.0 ? TEXT("×2") : SoloClock.Rate()==0.5 ? TEXT("×0,5") : TEXT("×1");
}
double AFCOverviewGameMode::SoloSeconds(double Delta) const
{
    if(!UsesSelectedParity()||GetNetMode()!=NM_Standalone)return Delta;
    const auto* World=GetWorld();
    return SoloClock.Seconds(Delta,!World||World->IsPaused()||bFullPortPaused||
        !Rules||!Rules->IsMatchRunning(),GFrameCounter);
}
void AFCOverviewGameMode::Tick(float Dt)
{
    FCAuthoredMap::Scoped MapScope(bAtnya?FCAuthoredMap::Id::Atnya:FCAuthoredMap::Id::Shilna);
    Super::Tick(Dt);
    if(UsesShilnaSourceCover() && GetWorld())
        if(auto* Audio=GetWorld()->GetSubsystem<UShilnaAudioSubsystem>())
            Audio->SetMatchAudible(FullPortRoster && FullPortRoster->CanAcceptLocalOrders() && CanRunShilnaCombat());
    if(!FullPortRoster||!FullPortRoster->IsScenarioActive()||bFullPortPaused||!Rules->IsMatchRunning())return;
    Dt=static_cast<float>(SoloSeconds(Dt));
    if(Dt<=0.f)return;
    if(CanRunShilnaCombat())FullPortRoster->AdvanceBoardCombat(Dt,Rules.Get());
    FullPortPoll+=Dt;
    if(FullPortPoll>=.12f)
    {
        FullPortPoll=0;
        FullPortRoster->AdvanceSoloSeats();
        RefreshFullPortPresence();
        RefreshSoloBoardPresentation();
    }
    AdvanceSoloTreasury(Dt);
    SkirmishAI.Advance(Dt,FullPortRoster.Get(),Rules.Get(),bFullPortPaused);
}
void AFCOverviewGameMode::RefreshSoloBoardPresentation()
{
    if(!ParityConfig.IsSet()||!FullPortRoster||GetNetMode()!=NM_Standalone)return;
    const auto Friends=FullPortRoster->GetSideUnits(EFCFullPortSide::Player);
    const auto Opponents=FullPortRoster->GetSideUnits(EFCFullPortSide::Opponent);
    if(UsesShilnaSourceCover())
    {
        for(auto* Other:Opponents)if(IsValid(Other))
            FCShilnaForestRuntime::SetOpponentVisibility(*FullPortRoster,*Other,Friends);
#if !UE_BUILD_SHIPPING
        static const bool WantsAudit=FParse::Param(FCommandLine::Get(),TEXT("FCShilnaFogAudit"));
        static bool Audited=false;
        if(WantsAudit&&!Audited){Audited=true; FCShilnaForestRuntime::Audit(*FullPortRoster);}
#endif
        return;
    }
    // Presentation only, on a fictional board. This never changes orders, collision, economy or scoring.
    constexpr double RevealRadius=2400.0;
    for(auto* Other:Opponents)
    {
        if(!IsValid(Other))continue;
        if(FullPortRoster->IsSeatedFigure(Other))
        {
            if(!Other->IsHidden())Other->SetActorHiddenInGame(true);
            continue;
        }
        bool bShown=false;
        for(const auto* Friend:Friends)
        {
            if(FullPortRoster->CanProvideShilnaBoardSight(Friend)&&FVector::DistSquared2D(Friend->GetActorLocation(),Other->GetActorLocation())<=RevealRadius*RevealRadius)
            {
                bShown=true;
                break;
            }
        }
        if(Other->IsHidden()==bShown)Other->SetActorHiddenInGame(!bShown);
    }
}
bool AFCOverviewGameMode::RefreshFullPortPresence()
{
    if(!FullPortRoster||!FullPortRoster->IsScenarioActive()||!Rules->IsMatchRunning())return false;
    bool bAny=false;
    for(int32 I=0;I<UE_ARRAY_COUNT(FullPortGoals);++I)
    {
        if(!FullPortGoals[I].IsValid())continue;
        const bool Player=CountFullPortGoalPresence(I,EFCFullPortSide::Player,ParityConfig.IsSet())>0;
        const bool Enemy=CountFullPortGoalPresence(I,EFCFullPortSide::Opponent,ParityConfig.IsSet())>0;
        bool bAmber=false,bTeal=false;
        // Use the choice already validated and installed by this local game mode.
        if(ParityConfig.IsSet()){
            const bool bPlayerAmber=ParityConfig->Human==FCMatch::Side::Amber;
            bAmber=bPlayerAmber?Player:Enemy;
            bTeal=bPlayerAmber?Enemy:Player;
        }else FFCFullPortSkirmishAI::ResolvePresence(this,Player,Enemy,bAmber,bTeal);
        if(Rules->SetObjectivePresence(I,bAmber,bTeal))
        {
            bAny=true;
            DemoPresence[I]=static_cast<uint8>((bAmber?1:0)|(bTeal?2:0));
        }
    }
    return bAny;
}
int32 AFCOverviewGameMode::GetRegisteredFullPortObjectiveCount() const
{
    int32 Count=0;
    for(const auto& Goal:FullPortGoals)if(Goal.IsValid())++Count;
    return Count;
}
bool AFCOverviewGameMode::ProbeFullPortPresenceRoundTrip()
{
    if(!RefreshFullPortPresence())return false;
    for(int32 I=0;I<UE_ARRAY_COUNT(FullPortGoals);++I)
    {
        const AActor* A=FullPortGoals[I].Get();
        if(!A)continue;
        const bool Player=(ParityConfig.IsSet()?FullPortRoster->CountControlTokensInRadius(EFCFullPortSide::Player,A->GetActorLocation(),FullPortGoalRadii[I]):FullPortRoster->CountSideInRadius(EFCFullPortSide::Player,A->GetActorLocation(),FullPortGoalRadii[I]))>0;
        const bool Enemy=(ParityConfig.IsSet()?FullPortRoster->CountControlTokensInRadius(EFCFullPortSide::Opponent,A->GetActorLocation(),FullPortGoalRadii[I]):FullPortRoster->CountSideInRadius(EFCFullPortSide::Opponent,A->GetActorLocation(),FullPortGoalRadii[I]))>0;
        bool bAmber=false,bTeal=false;
        // Use the choice already validated and installed by this local game mode.
        if(ParityConfig.IsSet()){
            const bool bPlayerAmber=ParityConfig->Human==FCMatch::Side::Amber;
            bAmber=bPlayerAmber?Player:Enemy;
            bTeal=bPlayerAmber?Enemy:Player;
        }else FFCFullPortSkirmishAI::ResolvePresence(this,Player,Enemy,bAmber,bTeal);
        if(DemoPresence[I]!=static_cast<uint8>((bAmber?1:0)|(bTeal?2:0)))return false;
    }
    return true;
}
void AFCOverviewGameMode::ToggleFullPortPause()
{
    if(!FullPortRoster||!FullPortRoster->IsScenarioActive()||!Rules->IsMatchRunning())return;
    bFullPortPaused=!bFullPortPaused;
    FullPortRoster->SetSimulationPaused(bFullPortPaused);
    Rules->SetComponentTickEnabled(!bFullPortPaused);
}
FString AFCOverviewGameMode::GetScoreboard() const{
    const int32 t=Rules->GetSecondsRemaining();
    if(bParityRequested&&!ParityConfig.IsSet())return TEXT("Не удалось подготовить выбранный матч. Esc: в штаб.");
    if(ParityConfig.IsSet())
    {
        if(Rules->IsParityReady())
            return FString::Printf(TEXT("Расстановка  %02d:%02d   %s   цель %d   резерв %d    Enter: готов"),
                t/60,t%60,Rules->IsParityDestruction()?TEXT("Уничтожение"):TEXT("Захват"),Rules->ScoreGoal,SelectedDeck.NumReserve());
        return FString::Printf(TEXT("%s  %02d:%02d   Я %d : %d Б   цель %d   резерв %d"),
            Rules->IsMatchRunning()?TEXT("Матч"):TEXT("Итог"),t/60,t%60,Rules->GetAmberScore(),Rules->GetTealScore(),Rules->ScoreGoal,SelectedDeck.NumReserve());
    }
    return FString::Printf(TEXT("%s  %02d:%02d     Янтарь %d : %d Бирюза"),Rules->IsMatchRunning()?TEXT("Время"):TEXT("Итог"),t/60,t%60,Rules->GetAmberScore(),Rules->GetTealScore());
}
EFCObjectiveSide AFCOverviewGameMode::GetSoloMapMarkerOwner(int32 I) const
{
    return Rules&&I>=0&&I<UE_ARRAY_COUNT(FullPortGoals)?Rules->GetBoardControlOwner(I):EFCObjectiveSide::None;
}
bool AFCOverviewGameMode::IsSoloMapMarkerContested(int32 I) const
{
    return I>=0&&I<UE_ARRAY_COUNT(FullPortGoals)&&DemoPresence[I]==3;
}
int32 AFCOverviewGameMode::GetSoloMapMarkerProgress(int32 I) const
{
    return Rules&&I>=0&&I<UE_ARRAY_COUNT(FullPortGoals)?Rules->GetBoardControlProgress(I):0;
}
bool AFCOverviewGameMode::GetSoloMapMarkerGeometry(int32 I,FVector& Center,float& Radius) const
{
    if(!ParityConfig.IsSet()||I<0||I>=UE_ARRAY_COUNT(FullPortGoals)||!FullPortGoals[I].IsValid())return false;
    Center=FullPortGoals[I]->GetActorLocation();
    if(bShilnaScaled)Center.Z=ShilnaGoalGroundZ[I];
    Radius=FullPortGoalRadii[I];
    return true;
}
FString AFCOverviewGameMode::GetSoloMapMarkerCaption(int32 I) const
{
    if(!ParityConfig.IsSet()||I<0||I>=GetExpectedFullPortObjectiveCount())return {}; 
    if(UsesShilnaAuthoredObjectiveAreas())
    {
        const auto& A=FCShilnaObjectiveAreas::MapAreas()[I];
        const auto ZoneOwner=GetSoloMapMarkerOwner(I);
        const auto Human=ParityConfig->Human==FCMatch::Side::Amber?EFCObjectiveSide::Amber:EFCObjectiveSide::Teal;
        const FString Title=FString::Printf(TEXT("%s  +%d"),A.Name,A.Income);
        if(IsSoloMapMarkerContested(I))return Title+TEXT(" \u2022 \u0441\u043f\u043e\u0440");
        if(ZoneOwner==Human)return Title+TEXT("/\u0441");
        if(ZoneOwner!=EFCObjectiveSide::None)return Title+TEXT(" \u2022 \u0418\u0418");
        const int32 P=GetSoloMapMarkerProgress(I);
        return P>0?FString::Printf(TEXT("%s  %d/%d"),*Title,P,Rules->CaptureSeconds):Title;
    }
    static const TCHAR* Names[3][3]={
        {TEXT("Рынок"),TEXT("Переправа"),TEXT("Пристань")},
        {TEXT("Пресс"),TEXT("Поляна"),TEXT("Сад")},
        {TEXT("Мастерская"),TEXT("Площадь"),TEXT("Двор")}
    };
    const int32 W=FCMatch::Index(ParityConfig->Map);
    if(W<0||W>=3)return {};
    const TCHAR* Title=Names[W][I];
    if(IsSoloMapMarkerContested(I))return FString::Printf(TEXT("%s: спор"),Title);
    const auto Current=GetSoloMapMarkerOwner(I);
    const auto Human=ParityConfig->Human==FCMatch::Side::Amber?EFCObjectiveSide::Amber:EFCObjectiveSide::Teal;
    if(Current==Human)return FString::Printf(TEXT("%s: +%d/с"),Title,FCSoloTreasury::ZoneIncome(I+1));
    if(Current!=EFCObjectiveSide::None)return FString::Printf(TEXT("%s: ИИ"),Title);
    const int32 Progress=GetSoloMapMarkerProgress(I);
    if(Progress>0)return FString::Printf(TEXT("%s: %d/6"),Title,Progress);
    return FString(Title);
}

FString AFCOverviewGameMode::GetNextReservePreview() const
{
    if(GetNetMode()!=NM_Standalone || !UsesSelectedParity() || !Rules ||
       !(Rules->IsParityReady() || Rules->IsMatchRunning()) || !SelectedDeck.IsLoaded())return FString();
    const int32 Balance=bSoloTreasuryReady?GetSoloShopBalance():ParityConfig->StartingReserve;
    if(!bSoloTreasuryReady)return FString();
    if(Rules->IsParityReady())return FString::Printf(TEXT("Очки: %d | Резерв колоды"),Balance);
    return FString::Printf(TEXT("Очки: %d (+%d/с) | Резерв колоды"),Balance,GetSoloShopIncome());
}
FString AFCOverviewGameMode::GetObjectiveLegend() const{
    FString out;
    if(UsesShilnaAuthoredObjectiveAreas())
    {
        const auto Human=ParityConfig->Human==FCMatch::Side::Amber?EFCObjectiveSide::Amber:EFCObjectiveSide::Teal;
        int32 Yours=0,Enemy=0,Contested=0;
        for(int32 I=0;I<GetExpectedFullPortObjectiveCount();++I)
        {
            if(IsSoloMapMarkerContested(I)){++Contested;continue;}
            const auto ZoneOwner=GetSoloMapMarkerOwner(I);
            if(ZoneOwner==Human)++Yours;
            else if(ZoneOwner!=EFCObjectiveSide::None)++Enemy;
        }
        return FString::Printf(TEXT("\u0417\u043e\u043d\u044b: \u0432\u0430\u0448\u0438 %d/%d  |  \u043f\u0440\u043e\u0442\u0438\u0432\u043d\u0438\u043a %d  |  \u0441\u043f\u043e\u0440 %d"),
            Yours,GetExpectedFullPortObjectiveCount(),Enemy,Contested);
    }
    if(ParityConfig.IsSet())
    {
        const auto Human=ParityConfig->Human==FCMatch::Side::Amber?EFCObjectiveSide::Amber:EFCObjectiveSide::Teal;
        for(int32 I=0;I<UE_ARRAY_COUNT(FullPortGoals);++I)
        {
            if(!FullPortGoals[I].IsValid())continue;
            if(!out.IsEmpty())out+=TEXT("   |   ");
            const auto Current=GetSoloMapMarkerOwner(I);
            const int32 Progress=GetSoloMapMarkerProgress(I);
            if(IsSoloMapMarkerContested(I))out+=FString::Printf(TEXT("%d: спор"),I+1);
            else if(Current!=EFCObjectiveSide::None)out+=FString::Printf(TEXT("%d: %s"),I+1,Current==Human?TEXT("наш"):TEXT("ИИ"));
            else if(Progress>0)out+=FString::Printf(TEXT("%d: %d/6"),I+1,Progress);
            else out+=FString::Printf(TEXT("%d: свободен"),I+1);
        }
        return out;
    }
    for(int i=0;i<3;i++){
        const auto side=Rules->GetOwnerOfObjective(i);
        const TCHAR* owner=side==EFCObjectiveSide::Amber?TEXT("Я"):side==EFCObjectiveSide::Teal?TEXT("Б"):TEXT("—");
        const TCHAR* presence=DemoPresence[i]==1?TEXT("Я"):DemoPresence[i]==2?TEXT("Б"):DemoPresence[i]==3?TEXT("оба"):TEXT("нет");
        out+=FString::Printf(TEXT("%d: %s (%s)   "),i+1,owner,presence);
    }
    return out;
}
void AFCOverviewGameMode::CycleObjective(int32 i){
    if((FullPortRoster&&FullPortRoster->IsScenarioActive())||i<0||i>2||!Rules->IsMatchRunning())return;
    uint8 next=(DemoPresence[i]+1)%4;
    if(Rules->SetObjectivePresence(i,(next&1)!=0,(next&2)!=0))DemoPresence[i]=next;
}
void AFCOverviewGameMode::RestartObjectives(){
    SoloClock.Reset();
    Rules->ResetMatch();for(auto& x:DemoPresence)x=0;Rules->StartMatch();
    if(FullPortRoster&&FullPortRoster->IsScenarioActive()){SkirmishAI.ResetForNewMatch();bFullPortPaused=false;FullPortRoster->SetSimulationPaused(false);RefreshFullPortPresence();}
}
void AFCOverviewGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
    if(Rules)Rules->SetBeforeParitySecond({});
    SelectedDeck.Clear();
    ParityConfig.Reset();
    Super::EndPlay(Reason);
}
bool AFCOverviewGameMode::RegisterBoardToken(AFCFullPortUnit* Token,EFCObjectiveSide Side)
{
    if(!IsValid(Token))return false;
    const int32 Local=Token->GetBoardCardId();
    if(!FCSoloTreasury::RosterCard(Local))return false;
    // The Rust included companion belongs to the board, but it never enters the
    // destruction ledger. A zero-priced registered token is still a Debrief loss.
    if(Token->IsIncludedTransportCompanion())
        return FCInfantryTransportCatalog::IsCarrierLocal(Local)&&FCMenu::Index(Token->GetBoardCardGroup(),FCMenu::Groups);
    const bool bPriced=Rules->IsParityDestruction();
    if(bPriced && (!BoardCardAwards.IsValidIndex(Local) || BoardCardAwards[Local]<=0))return false;
    const int32 Cost=bPriced?BoardCardAwards[Local]:0;
    if(!Rules->RegisterParityToken(Token->GetUnitId(),Side,Cost))return false;
    if(bPriced)
        UE_LOG(LogFrontlineOverview,Display,TEXT("FRONTLINE_BOARD_CARD token=%d card=%d team=%s cost=%d"),
            Token->GetUnitId(),Local,Side==EFCObjectiveSide::Amber?TEXT("amber"):TEXT("teal"),Cost);
    return true;
}
bool AFCOverviewGameMode::PrepareSoloTreasury(FCSoloTreasury::State& Candidate)
{
    if(!ParityConfig.IsSet()||!FullPortRoster)return false;
    const auto Cards=LoadBoardCatalog(TEXT("ue-cards.csv"),false);
    const auto HQ=LoadBoardCatalog(TEXT("ue-hq.csv"),true);
    const auto First=FCSoloTreasury::FullRosterFromCatalog(Cards,HQ,ParityConfig->DeckGroup);
    const auto Second=FCSoloTreasury::FullRosterFromCatalog(Cards,HQ,FCMatch::RivalGroup(ParityConfig.GetValue()));
    if(!First||!Second||!Candidate.SetUp(ParityConfig->StartingReserve,*First,*Second,true))return false;
    std::vector<int> FirstPlaced,SecondPlaced;
    int32 FirstHQ=0,SecondHQ=0,FirstFOB=0,SecondFOB=0;
    for(const auto* Unit:FullPortRoster->GetSideUnits(EFCFullPortSide::Player))
    {
        if(!IsValid(Unit))continue;
        const int32 Local=Unit->GetBoardCardId();
        // One opening card consumes one stock item; the independently bought
        // carrier at that same Local remains a normal stock item.
        if(Unit->IsIncludedTransportCompanion())
        {
            if(!FCInfantryTransportCatalog::IsCarrierLocal(Local)||Unit->GetBoardCardGroup()!=ParityConfig->DeckGroup)return false;
            continue;
        }
        if(Unit->IsFieldDepot()&&Local==FCFieldOrders::Depot)++FirstFOB;else if(Local==48)++FirstHQ;else FirstPlaced.push_back(Local);
    }
    for(const auto* Unit:FullPortRoster->GetSideUnits(EFCFullPortSide::Opponent))
    {
        if(!IsValid(Unit))continue;
        const int32 Local=Unit->GetBoardCardId();
        // One opening card consumes one stock item; the independently bought
        // carrier at that same Local remains a normal stock item.
        if(Unit->IsIncludedTransportCompanion())
        {
            if(!FCInfantryTransportCatalog::IsCarrierLocal(Local)||Unit->GetBoardCardGroup()!=FCMatch::RivalGroup(ParityConfig.GetValue()))return false;
            continue;
        }
        if(Unit->IsFieldDepot()&&Local==FCFieldOrders::Depot)++SecondFOB;else if(Local==48)++SecondHQ;else SecondPlaced.push_back(Local);
    }
    if(FirstFOB!=1||SecondFOB!=1||FirstHQ!=1||SecondHQ!=1||!FirstPlaced.empty()||!SecondPlaced.empty()||!Candidate.OpeningPlacedOrders(FirstPlaced,SecondPlaced,[]{return true;},true))return false;
    const auto Committed=SelectedDeck.Observed();
    if(!Committed||FCMenu::Validate(Committed->Items)!=FCMenu::Reject::None)return false;
    SoloAirfield={};bRivalDeployed=false;
    SoloShopCards=Committed->Items;
    SoloShopLabels.Reset();
    for(const auto& Row:Cards.Rows)
    {
        if(FCSoloTreasury::CatalogId(ParityConfig->DeckGroup,Row.Local)!=Row.Id)continue;
        const FUTF8ToTCHAR Label(Row.Label.data(),static_cast<int32>(Row.Label.size()));
        SoloShopLabels.Add(Row.Local,FString(Label.Length(),Label.Get()));
    }
    return true;
}
void AFCOverviewGameMode::AdvanceSoloTreasury(float Dt)
{
    if(!ParityConfig.IsSet()||!Rules||bFullPortPaused||!FMath::IsFinite(Dt)||Dt<=0.f)return;
    const double Elapsed=TreasuryFractionMillis+1000.0*FMath::Min(static_cast<double>(Dt),1.0);
    const int32 Whole=static_cast<int32>(Elapsed);
    TreasuryFractionMillis=Elapsed-Whole;
    if(Whole<1)return;
    const auto Human=ParityConfig->Human==FCMatch::Side::Amber?EFCObjectiveSide::Amber:EFCObjectiveSide::Teal;
    std::vector<FCSoloTreasury::Zone> Zones;
    for(int32 I=0;I<UE_ARRAY_COUNT(FullPortGoals);++I)
    {
        if(!FullPortGoals[I].IsValid())continue;
        const auto ZoneOwner=Rules->GetBoardControlOwner(I);
        const int State=ZoneOwner==EFCObjectiveSide::None?-1:ZoneOwner==Human?0:1;
        Zones.push_back({I+1,State,DemoPresence[I]==3,Rules->GetObjectiveIncome(I)});
    }
    if(!SoloTreasury.Advance(Whole,Zones))return;
    RivalReserveMillis+=Whole;
    while(RivalReserveMillis>=1000)
    {
        RivalReserveMillis-=1000;
        TryRivalReserve();
    }
}
void AFCOverviewGameMode::TryRivalReserve()
{
    if(!ParityConfig.IsSet()||!FullPortRoster||!Rules->IsMatchRunning())return;
    // Board-game economy only: a slower queue for easier opponents, no location/target evaluation.
    const int32 Delay[]={14,10,7};
    const int32 Difficulty=FCMatch::AIDifficultyIndex(ParityConfig->AI);
    if(Difficulty<0||Difficulty>=UE_ARRAY_COUNT(Delay)||++RivalReserveClock<Delay[Difficulty])return;
    RivalReserveClock=0;
    // The existing buy cap counts purchased/recruited board cards, not included transport companions.
    int32 RivalCards=0;
    for(const auto* Unit:FullPortRoster->GetSideUnits(EFCFullPortSide::Opponent))
        if(IsValid(Unit)&&!Unit->IsIncludedTransportCompanion())++RivalCards;
    if(RivalCards>=18)return;
    const int32 Group=FCMatch::RivalGroup(ParityConfig.GetValue());
    const auto Defaults=FCRustSoloDefaults::Make();
    const auto& Cards=Defaults.Rows[Group][1];
    if(Cards.empty())return;
    const auto Side=ParityConfig->Human==FCMatch::Side::Amber?EFCObjectiveSide::Teal:EFCObjectiveSide::Amber;
    const int32 Count=static_cast<int32>(Cards.size());
    const int32 Start=RivalReserveCursor%Count;
    for(int32 I=0;I<Count;++I)
    {
        const int32 Slot=(Start+I)%Count;
        const int32 Local=Cards[Slot];
        if(!SoloTreasury.CanBuy(FCSoloTreasury::Side::Second,Local))continue;
        constexpr auto Opponent=EFCFullPortSide::Opponent;
        const bool Captured=UsesCapturedShilnaEntrances();
        const int32 Candidates=Captured?FCShilnaReserve::SlotCount():1;
        for(int32 E=0;E<Candidates;++E)
        {
            if(Captured&&!CanUseShilnaReinforcementEntry(Opponent,E))continue;
            if(SoloTreasury.Purchase(FCSoloTreasury::Side::Second,Local,[this,Side,Group,Local,Captured,E]()
            {
                const int32 Carrier=FCInfantryTransportCatalog::DefaultCarrierLocal(Local);
                if(Carrier!=INDEX_NONE)
                    return DeploySoloIncludedPair(Group,Local,Carrier,EFCFullPortSide::Opponent,Captured?E:1,Captured,
                        [](AFCFullPortUnit*){return true;});
                auto* Token=Captured?FullPortRoster->DeployPurchasedCardAtShilnaEntrance(Group,Local,EFCFullPortSide::Opponent,E):
                    FullPortRoster->DeployPurchasedCard(Group,Local,EFCFullPortSide::Opponent);
                if(!Token)return false;
                if(RegisterBoardToken(Token,Side))
                {
                    Token->SetActorHiddenInGame(true); // The next presentation refresh decides whether to reveal this actor.
                    return true;
                }
                Token->Destroy();
                return false;
            }))
            {
                RivalReserveCursor=(Slot+1)%Count;
                if(Captured)UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SHILNA_RESERVE_APPLIED side=opponent area=%d card=%d"),FCShilnaReserve::AreaFor(E),Local);
                return;
            }
        }
    }
}
bool AFCOverviewGameMode::IsSoloDeploymentPhase() const
{
    return GetNetMode()==NM_Standalone&&ParityConfig.IsSet()&&Rules&&Rules->IsParityReady();
}
bool AFCOverviewGameMode::AllowsSoloBoardOrders() const
{
    return !ParityConfig.IsSet()||(Rules&&Rules->IsMatchRunning());
}
bool AFCOverviewGameMode::CanConfirmSoloReady() const
{
    return GetNetMode()==NM_Standalone&&GetWorld()&&!GetWorld()->IsPaused()&&
        ParityConfig.IsSet()&&bSoloTreasuryReady&&FullPortRoster&&FullPortRoster->IsScenarioActive()&&
        Rules&&Rules->IsParityReady()&&Rules->ObjectiveCount==GetExpectedFullPortObjectiveCount()
        &&GetRegisteredFullPortObjectiveCount()==GetExpectedFullPortObjectiveCount();
}
// Purchase on confirmation while still in setup. The normal Ready pass registers each token once.
void AFCOverviewGameMode::BuyRivalOpening()
{
    if(bRivalDeployed||!IsSoloDeploymentPhase()||!FullPortRoster)return;
    bRivalDeployed=true;
    const auto Catalog=FCRustSoloDefaults::Make();
    const int32 Group=FCMatch::RivalGroup(ParityConfig.GetValue());
    constexpr auto Opponent=EFCFullPortSide::Opponent;
    int32 Bought=0;
    for(int32 Local:Catalog.Rows[Group][1]){
        if(FCFieldOrders::Plane(Local))continue;
        if(SoloTreasury.Purchase(FCSoloTreasury::Side::Second,Local,[&](){
            const int32 Carrier=FCInfantryTransportCatalog::DefaultCarrierLocal(Local);
            if(Carrier!=INDEX_NONE)return DeploySoloIncludedPair(Group,Local,Carrier,Opponent,Bought%3,false,[](AFCFullPortUnit*){return true;});
            return IsValid(FullPortRoster->DeployPurchasedCard(Group,Local,Opponent,Bought%3));
        })&&++Bought>=6)break;
    }
    UE_LOG(LogTemp,Display,TEXT("FC_FIELD_OPENING purchased_ai=%d"),Bought);
}
bool AFCOverviewGameMode::ConfirmSelectedReady()
{
    return ConfirmSelectedReadyWithSession(UFCMatchSession::Find(this));
}
bool AFCOverviewGameMode::ConfirmSelectedReadyWithSession(UFCMatchSession* Session)
{
    if(!CanConfirmSoloReady())return false;
    const auto Actual=SelectedDeck.Observed();
    const auto* Rule=Rules->GetParityOptions();
    if(!Actual||!Rule||!Session)return false;
    if(Rules->IsParityDestruction() && !LoadBoardCardPrices(BoardCardAwards))
    {
        UE_LOG(LogFrontlineOverview,Error,TEXT("FRONTLINE_SCORING_START_REJECTED invalid_card_prices"));
        return false;
    }
    SoloClock.Reset();
    BuyRivalOpening();
    if(!bSoloTreasuryReady||!Rules->StartMatch())return false;
    const auto Players=FullPortRoster->GetSideUnits(EFCFullPortSide::Player);
    const auto Others=FullPortRoster->GetSideUnits(EFCFullPortSide::Opponent);
    const bool bPlayerAmber=ParityConfig->Human==FCMatch::Side::Amber;
    bool bRegistered=!Players.IsEmpty()&&!Others.IsEmpty();
    for(auto* Token:Players)bRegistered&=RegisterBoardToken(Token,bPlayerAmber?EFCObjectiveSide::Amber:EFCObjectiveSide::Teal);
    for(auto* Token:Others)bRegistered&=RegisterBoardToken(Token,bPlayerAmber?EFCObjectiveSide::Teal:EFCObjectiveSide::Amber);
    auto Observed=ParityConfig.GetValue();
    Observed.Rule=Rule->mode==fc::scoring_parity::Mode::Capture?FCMatch::Mode::Capture:FCMatch::Mode::Destruction;
    Observed.Minutes=static_cast<int32>(Rule->minutes);
    Observed.Limit=static_cast<int32>(Rule->scoreLimit);
    Observed.DeckGroup=Actual->Group;Observed.DeckSlot=Actual->Slot;
    if(!bRegistered||!Session->ConfirmMatchApplied(Observed,*Actual))
    {
        Rules->ResetMatch();
        UE_LOG(LogFrontlineOverview,Error,TEXT("FRONTLINE_SCORING_START_REJECTED registration_or_runtime_mismatch"));
        return false;
    }
    RivalReserveClock=0;
    RivalReserveCursor=0;
    RivalReserveMillis=0;
    TreasuryFractionMillis=0.0;
    if(!SoloTreasury.Begin())
    {
        Rules->ResetMatch();
        UE_LOG(LogFrontlineOverview,Error,TEXT("FRONTLINE_SOLO_RESERVE_REJECTED illegal_phase"));
        return false;
    }
    RefreshFullPortPresence();
    UE_LOG(LogFrontlineOverview,Display,TEXT("FRONTLINE_SCORING_STARTED mode=%s minutes=%d limit=%d deployed=%d reserve=%d"),
        Rules->IsParityDestruction()?TEXT("destruction"):TEXT("capture"),Observed.Minutes,Observed.Limit,
        SelectedDeck.NumDeployed(),SelectedDeck.NumReserve());
    return true;
}
bool AFCOverviewGameMode::DeploySelectedReserve()
{
    if(!ParityConfig.IsSet()||!Rules->IsMatchRunning()||!FullPortRoster||!SelectedDeck.Peek())return false;
    if(bFullPortPaused)return false;
    const int32 Local=*SelectedDeck.Peek();
    if(FCFieldOrders::Plane(Local))return PurchaseSoloShopCard(Local);
    const bool Captured=UsesCapturedShilnaEntrances();
    const int32 Entry=Captured?GetChosenShilnaReinforcementEntry(true):INDEX_NONE;
    if(Captured&&Entry==INDEX_NONE)return false;
    const bool Bought=SoloTreasury.Purchase(FCSoloTreasury::Side::First,Local,[this,Captured,Entry,Local]()
    {
        auto Candidate=SelectedDeck;
        const int32 Carrier=FCInfantryTransportCatalog::DefaultCarrierLocal(Local);
        if(Carrier!=INDEX_NONE)
        {
            // Reserve cursor belongs to the rider. The included carrier consumes no deck slot.
            if(!DeploySoloIncludedPair(ParityConfig->DeckGroup,Local,Carrier,EFCFullPortSide::Player,
                Captured?Entry:1,Captured,[&Candidate,Local](AFCFullPortUnit* Rider)
                {
                    return Candidate.ConfirmSpawn(Local,Rider->GetUnitId());
                }))return false;
            SelectedDeck=MoveTemp(Candidate);
            return true;
        }
        auto* Token=Captured?FullPortRoster->DeployPurchasedCardAtShilnaEntrance(ParityConfig->DeckGroup,Local,EFCFullPortSide::Player,Entry):
            FullPortRoster->DeployDeckReserve(Candidate);
        if(!Token)return false;
        const auto Team=ParityConfig->Human==FCMatch::Side::Amber?EFCObjectiveSide::Amber:EFCObjectiveSide::Teal;
        if((Captured&&!Candidate.ConfirmSpawn(Local,Token->GetUnitId()))||!RegisterBoardToken(Token,Team))
        {
            Token->Destroy();
            return false;
        }
        SelectedDeck=MoveTemp(Candidate);
        return true;
    });
    if(Captured&&Bought)UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SHILNA_RESERVE_APPLIED side=player area=%d card=%d"),FCShilnaReserve::AreaFor(Entry),Local);
    return Bought;
}
bool AFCOverviewGameMode::IsSoloShopAvailable() const
{
    return GetNetMode()==NM_Standalone&&GetWorld()&&!GetWorld()->IsPaused()&&ParityConfig.IsSet()&&Rules&&bSoloTreasuryReady&&
        (Rules->IsParityReady()||Rules->IsMatchRunning())&&!bFullPortPaused;
}
std::optional<FCSoloShop::View> AFCOverviewGameMode::GetSoloShopView() const
{
    if(!IsSoloShopAvailable())return std::nullopt;
    auto View=FCSoloShop::Make(SoloTreasury,FCSoloTreasury::Side::First,SoloShopCards);
    if(View&&UsesCapturedShilnaEntrances()&&GetChosenShilnaReinforcementEntry(false)==INDEX_NONE)
    {
        const auto Block=[](FCSoloShop::Tile& T){if(T.BuyEnabled&&!FCFieldOrders::Plane(T.Card)){T.BuyEnabled=false;T.Reason=FCSoloShop::Block::NotNow;}};
        for(auto& Category:View->Categories)for(auto& T:Category)Block(T);
        if(View->Headquarters)Block(*View->Headquarters);
    }
    return View;
}
std::optional<FCSoloShop::Tile> AFCOverviewGameMode::GetSoloShopTile(int32 Local) const
{
    if(!IsSoloShopAvailable()||!FCSoloTreasury::RosterCard(Local))return {};
    if(Local!=48&&std::find(SoloShopCards.begin(),SoloShopCards.end(),Local)==SoloShopCards.end())return {};
    auto Item=FCSoloShop::Observe(SoloTreasury,FCSoloTreasury::Side::First,Local);
    if(Item.BuyEnabled&&!FCFieldOrders::Plane(Local)&&UsesCapturedShilnaEntrances()&&GetChosenShilnaReinforcementEntry(false)==INDEX_NONE)
    {Item.BuyEnabled=false;Item.Reason=FCSoloShop::Block::NotNow;}
    return Item.Price>0?std::optional<FCSoloShop::Tile>(Item):std::nullopt;
}
int32 AFCOverviewGameMode::GetSoloShopIncome() const
{
    return Rules&&Rules->IsMatchRunning()&&!bFullPortPaused
        ?SoloTreasury.IncomePerSecond(FCSoloTreasury::Side::First):0;
}
int32 AFCOverviewGameMode::GetSoloShopBalance() const
{
    return SoloTreasury.BalanceMilli(FCSoloTreasury::Side::First)/FCSoloTreasury::Scale;
}
FString AFCOverviewGameMode::GetSoloShopCardLabel(int32 Local) const
{
    if(Local==48)return TEXT("КШМ");
    if(const FString* Label=SoloShopLabels.Find(Local))return *Label;
    return FString::Printf(TEXT("#%d"),Local);
}
bool AFCOverviewGameMode::PurchaseSoloQuickSlot(int32 Slot)
{
    if(Slot<0||Slot>=6)return false;
    if(static_cast<std::size_t>(Slot)>=SoloShopCards.size())return false;
    return PurchaseSoloShopCard(SoloShopCards[Slot]);
}
bool AFCOverviewGameMode::SetSoloReserveEntry(int32 Entry)
{
    if(!CanSetSoloReserveEntry(Entry))return false;
    if(UsesCapturedShilnaEntrances())
    {
        if(!CanUseShilnaReinforcementEntry(EFCFullPortSide::Player,Entry))return false;
        SoloCapturedReserveEntry=Entry;
    }
    else SoloReserveEntry=Entry;
    return true;
}
bool AFCOverviewGameMode::IsSoloIncludedCarrierAvailable(FCSoloTreasury::Side Shelf,int32 Rider,int32 Carrier) const
{
    if(!ParityConfig.IsSet()||
       (Shelf!=FCSoloTreasury::Side::First&&Shelf!=FCSoloTreasury::Side::Second))return false;
    const int32 Group=Shelf==FCSoloTreasury::Side::First?ParityConfig->DeckGroup:FCMatch::RivalGroup(ParityConfig.GetValue());
    // Only the authored included-carrier family is selectable; the supplemental manual-only Local 63 is unchanged.
    if(!FCInfantryTransportCatalog::IsPairedCarrierLocal(Carrier)||
       !FCInfantryTransportCatalog::IsPermittedPair(Group,Rider,Carrier))return false;
    const auto Candidate=SoloTreasury.Get(Shelf,Carrier);
    // Standalone stock is never consumed. Only elected alternatives require positive standalone availability;
    // the authored companion is included independently of that shelf's remaining standalone copies.
    return Candidate.Price>0 &&
        (Carrier==FCInfantryTransportCatalog::DefaultCarrierLocal(Rider)||Candidate.Stock>0);
}

int32 AFCOverviewGameMode::GetSoloIncludedTransportLocal(int32 Rider) const
{
    const int32 Carrier=FCInfantryTransportCatalog::DefaultCarrierLocal(Rider);
    if(Carrier==INDEX_NONE||!GetSoloShopTile(Rider)||
       !IsSoloIncludedCarrierAvailable(FCSoloTreasury::Side::First,Rider,Carrier))return INDEX_NONE;
    return Carrier;
}

TArray<int32> AFCOverviewGameMode::GetSoloInfantryTransportChoices(int32 Rider) const
{
    TArray<int32> Choices;
    const int32 Default=GetSoloIncludedTransportLocal(Rider);
    if(Default==INDEX_NONE)return Choices;
    Choices.Add(Default);
    for(int32 Local=0;Local<FCExpanded::Capacity;++Local)
        if(Local!=Default&&IsSoloIncludedCarrierAvailable(FCSoloTreasury::Side::First,Rider,Local))Choices.Add(Local);
    return Choices;
}

bool AFCOverviewGameMode::DeploySoloIncludedPair(int32 Group,int32 Rider,int32 Carrier,EFCFullPortSide Side,
    int32 Entry,bool bCapturedEntry,TFunctionRef<bool(AFCFullPortUnit*)> PrepareRider)
{
    if(!IsSoloShopAvailable()||!FullPortRoster||GetNetMode()!=NM_Standalone||
       (Side!=EFCFullPortSide::Player&&Side!=EFCFullPortSide::Opponent)||bCapturedEntry!=UsesCapturedShilnaEntrances())
        return false;
    const bool bPlayer=Side==EFCFullPortSide::Player;
    const auto Shelf=bPlayer?FCSoloTreasury::Side::First:FCSoloTreasury::Side::Second;
    if(Group!=(bPlayer?ParityConfig->DeckGroup:FCMatch::RivalGroup(ParityConfig.GetValue()))||
       !IsSoloIncludedCarrierAvailable(Shelf,Rider,Carrier))return false;
    if(bCapturedEntry&&!CanUseShilnaReinforcementEntry(Side,Entry))return false;
    const bool bSetup=Rules->IsParityReady();
    if(!bSetup&&!Rules->IsMatchRunning())return false;
    const bool Amber=bPlayer==(ParityConfig->Human==FCMatch::Side::Amber);
    const auto Team=Amber?EFCObjectiveSide::Amber:EFCObjectiveSide::Teal;
    AFCFullPortUnit* RiderActor=nullptr;
    AFCFullPortUnit* CarrierActor=nullptr;
    // The roster has validated/detailed both provisional actors and the exact seat before this callback.
    // Once this commits scoring, no fallible operation may remain before the roster publishes the pair.
    if(!FullPortRoster->SpawnSelectedReinforcementPair(Rider,Carrier,Group,Side,Entry,bCapturedEntry,
        [this,bSetup,Team,Side,Group,Rider,Carrier,&PrepareRider](AFCFullPortUnit* Passenger,AFCFullPortUnit* Vehicle)
        {
            if(!IsValid(Passenger)||!IsValid(Vehicle)||Passenger==Vehicle||
               Passenger->GetSide()!=Side||Vehicle->GetSide()!=Side||
               Passenger->GetBoardCardGroup()!=Group||Vehicle->GetBoardCardGroup()!=Group||
               Passenger->GetBoardCardId()!=Rider||Vehicle->GetBoardCardId()!=Carrier||
               Passenger->IsIncludedTransportCompanion()||!Vehicle->IsIncludedTransportCompanion())return false;
            if(!Rules||(bSetup?!Rules->IsParityReady():!Rules->IsMatchRunning())||!PrepareRider(Passenger))return false;
            // Setup registers the opening roster at Ready; only the infantry is a scored roster card.
            return bSetup||RegisterBoardToken(Passenger,Team);
        },RiderActor,CarrierActor))return false;
    UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SOLO_INCLUDED_TRANSPORT side=%d phase=%s rider_card=%d carrier_card=%d rider=%d carrier=%d"),
        int32(Side),bSetup?TEXT("setup"):TEXT("live"),Rider,Carrier,RiderActor->GetUnitId(),CarrierActor->GetUnitId());
    return true;
}

bool AFCOverviewGameMode::PurchaseSoloInfantryBundle(int32 Rider,int32 Carrier)
{
    if(!FullPortRoster)return false;
    const auto Tile=GetSoloShopTile(Rider);
    if(!Tile||!Tile->BuyEnabled)return false; // Deck authorization and current rider stock/funds stay authoritative.
    const int32 Default=GetSoloIncludedTransportLocal(Rider);
    if(Default==INDEX_NONE)return false;
    const int32 Chosen=Carrier==INDEX_NONE?Default:Carrier;
    constexpr auto Shelf=FCSoloTreasury::Side::First;
    if(!IsSoloIncludedCarrierAvailable(Shelf,Rider,Chosen))return false; // Never replace an unavailable explicit choice.
    const bool bCaptured=UsesCapturedShilnaEntrances();
    const int32 Entry=bCaptured?GetChosenShilnaReinforcementEntry(false):SoloReserveEntry;
    if(Entry==INDEX_NONE)return false;
    const bool Bought=SoloTreasury.Purchase(Shelf,Rider,[this,Rider,Chosen,Entry,bCaptured]()
    {
        return DeploySoloIncludedPair(ParityConfig->DeckGroup,Rider,Chosen,EFCFullPortSide::Player,Entry,bCaptured,
            [](AFCFullPortUnit*){return true;});
    });
    if(bCaptured&&Bought)UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SHILNA_RESERVE_APPLIED side=player area=%d card=%d"),FCShilnaReserve::AreaFor(Entry),Rider);
    return Bought;
}

bool AFCOverviewGameMode::LaunchAircraft(int32 Id)
{
    if(!IsSoloShopAvailable()||!FullPortRoster||!Rules->IsMatchRunning())return false;
    return SoloAirfield.Launch(Id,true,[&]{
        for(int32 Lane:{1,0,2}){
            auto* Jet=FullPortRoster->DeployPurchasedCard(ReserveGroup(),Id,EFCFullPortSide::Player,Lane);
            if(!Jet)continue;
            const auto Team=ParityConfig->Human==FCMatch::Side::Amber?EFCObjectiveSide::Amber:EFCObjectiveSide::Teal;
            if(RegisterBoardToken(Jet,Team))return true;
            Jet->Destroy();return false;
        }
        return false;
    });
}
bool AFCOverviewGameMode::PurchaseSoloShopCard(int32 Local)
{
    if(FCInfantryTransportCatalog::DefaultCarrierLocal(Local)!=INDEX_NONE)return PurchaseSoloInfantryBundle(Local);
    if(!FullPortRoster)return false;
    const auto Item=GetSoloShopTile(Local);
    if(!Item||!Item->BuyEnabled)return false;
    if(FCFieldOrders::Plane(Local))return SoloAirfield.Order(SoloTreasury,Local);
    const bool Captured=UsesCapturedShilnaEntrances();
    const int32 Entry=Captured?GetChosenShilnaReinforcementEntry(true):SoloReserveEntry;
    if(Entry==INDEX_NONE)return false;
    const bool Bought=SoloTreasury.Purchase(FCSoloTreasury::Side::First,Local,[this,Local,Captured,Entry]()
    {
        auto* Token=Captured?FullPortRoster->DeployPurchasedCardAtShilnaEntrance(ParityConfig->DeckGroup,Local,EFCFullPortSide::Player,Entry):
            FullPortRoster->DeployPurchasedCard(ParityConfig->DeckGroup,Local,EFCFullPortSide::Player,Entry);
        if(!Token)return false;
        const auto Team=ParityConfig->Human==FCMatch::Side::Amber?EFCObjectiveSide::Amber:EFCObjectiveSide::Teal;
        // The entire opening roster, including purchases during setup, is registered at Ready.
        if((!Captured&&Rules->IsParityReady())||RegisterBoardToken(Token,Team))return true;
        Token->Destroy();
        return false;
    });
    if(Captured&&Bought)UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SHILNA_RESERVE_APPLIED side=player area=%d card=%d"),FCShilnaReserve::AreaFor(Entry),Local);
    return Bought;
}
void AFCOverviewGameMode::ResolveNeutralContestSecond()
{
    if(!FullPortRoster||!Rules->IsMatchRunning())return;
    RefreshFullPortPresence();
    if(!Rules->IsParityDestruction()||UsesShilnaSourceCover())return;
    // Legacy fictional board rule for the other maps only: at a neutral disc, sustained numerical imbalance retires
    // one opposing game token. No attack/weapon, damage model, or real-world input.
    for(int32 I=0;I<UE_ARRAY_COUNT(FullPortGoals);++I)
    {
        if(!FullPortGoals[I].IsValid()){NeutralContestSeconds[I]=0;continue;}
        const int32 P=CountFullPortGoalPresence(I,EFCFullPortSide::Player,false);
        const int32 O=CountFullPortGoalPresence(I,EFCFullPortSide::Opponent,false);
        if(P<1||O<1||P==O){NeutralContestSeconds[I]=0;NeutralContestLoser[I]=-1;continue;}
        const int32 Loser=P<O?0:1;
        if(NeutralContestLoser[I]!=Loser){NeutralContestLoser[I]=Loser;NeutralContestSeconds[I]=0;}
        if(++NeutralContestSeconds[I]<3)continue;
        NeutralContestSeconds[I]=0;
        auto Group=FullPortRoster->GetSideUnits(Loser==0?EFCFullPortSide::Player:EFCFullPortSide::Opponent);
        for(auto* Unit:Group)
        {
            if(!IsValid(Unit)||FullPortRoster->IsSeatedFigure(Unit)||!ContainsFullPortGoal(I,Unit->GetActorLocation()))continue;
            const int32 Id=Unit->GetUnitId();
            if(!Rules->CanRecordParityRemoval(Id)||!Unit->Destroy())continue;
            if(Rules->RecordParityRemoval(Id))
            {
                UE_LOG(LogFrontlineOverview,Display,TEXT("FRONTLINE_BOARD_TOKEN_RETIRED id=%d marker=%d"),Id,I);
                RefreshFullPortPresence();
            }
            return; // At most one actual retirement per logical second.
        }
    }
}
bool AFCOverviewGameMode::ProbeObjectives(){
    return Rules->IsMatchRunning() && Rules->GetSecondsRemaining()>0 &&
           Rules->SetObjectivePresence(0,true,false) && !Rules->SetObjectivePresence(-1,true,true);
}
AActor* AFCOverviewGameMode::ChoosePlayerStart_Implementation(AController* Player){
    if(AActor* Start=Super::ChoosePlayerStart_Implementation(Player))return Start;
    FActorSpawnParameters S;S.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    return GetWorld()->SpawnActor<APlayerStart>(APlayerStart::StaticClass(),FVector::ZeroVector,FRotator::ZeroRotator,S);
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCMinimapCameraGeometry,"Frontline.Solo.MinimapCameraGeometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCMinimapCameraGeometry::RunTest(const FString&)
{
    using namespace FCOverviewMap;
    const auto M=Layout(1280,720);
    const auto Home=CameraButton(M,true), Overview=CameraButton(M,false);
    TestTrue(TEXT("Home button has its own hit rectangle"),PickCamera(M,Home.x+5.,Home.y+5.)==CameraPick::Home);
    TestTrue(TEXT("Overview button has its own hit rectangle"),PickCamera(M,Overview.x+5.,Overview.y+5.)==CameraPick::Overview);
    TestTrue(TEXT("Minimap body still uses drag, not fixed preset"),PickCamera(M,M.x+5.,M.y+5.)==CameraPick::None);
    TestTrue(TEXT("No invisible compact-screen buttons"),PickCamera(Layout(700,500),10.,20.)==CameraPick::None);
    {bool Drag=false;double TapX=0.,TapY=0.;TestTrue(TEXT("A quick minimap tap still pans once"),UpdateDrag(M,true,false,true,M.x+4.,M.y+4.,Drag,TapX,TapY)&&!Drag);}
    bool Active=false;
    double WX=0.,WY=0.;
    TestFalse(TEXT("Board press never starts minimap drag"),UpdateDrag(M,true,true,true,15.,15.,Active,WX,WY));
    TestFalse(TEXT("Crossing minimap after board press does not pan"),UpdateDrag(M,false,true,true,M.x+5.,M.y+5.,Active,WX,WY));
    TestTrue(TEXT("Drag begins on minimap"),UpdateDrag(M,true,true,true,M.x+M.w*.5,M.y+M.h*.5,Active,WX,WY));
    TestTrue(TEXT("Center maps to world origin"),FMath::IsNearlyZero(WX)&&FMath::IsNearlyZero(WY));
    TestTrue(TEXT("Drag clamps to edge"),UpdateDrag(M,false,true,true,M.x+M.w+50.,M.y-10.,Active,WX,WY));
    TestTrue(TEXT("Clamped coordinate remains exact"),FMath::IsNearlyEqual(WX,X)&&FMath::IsNearlyEqual(WY,-Y));
    TestFalse(TEXT("Release stops map panning"),UpdateDrag(M,false,false,true,M.x,M.y,Active,WX,WY));
    TestFalse(TEXT("Release clears drag latch"),Active);
    TestFalse(TEXT("Compact viewport rejects minimap input"),UpdateDrag(Layout(700,500),true,true,true,0.,0.,Active,WX,WY));
    Point P;
    TestTrue(TEXT("Ground ray intersection"),PlanePoint(0.,0.,10.,1.,0.,-1.,P)&&P.x==10.&&P.y==0.);
    TestFalse(TEXT("Horizon ray produces no projected marker"),PlanePoint(0.,0.,10.,1.,0.,0.,P));
    TestFalse(TEXT("Upward ray produces no projected marker"),PlanePoint(0.,0.,10.,1.,0.,1.,P));
    Point A{-2*X,0.},B{2*X,0.};
    TestTrue(TEXT("Crossing camera outline clipped on both map sides"),ClipToBoard(A,B)&&A.x==-X&&B.x==X);
    Point C{-3*X,2*Y},D{3*X,2*Y};
    TestFalse(TEXT("Camera outline fully outside map is omitted"),ClipToBoard(C,D));
    return !HasAnyErrors();
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCSoloSelectionFocusLens,"Frontline.Solo.SelectionFocusLens",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCSoloSelectionFocusLens::RunTest(const FString&)
{
    TestTrue(TEXT("Rust angle fits normal tilt limits"), FCSoloFocus::PitchDegrees>22. && FCSoloFocus::PitchDegrees<27.);
    TestTrue(TEXT("First visual kind selects the Rust near/far ratio"),
        FCSoloFocus::PreferredDistance(17)==320. && FCSoloFocus::PreferredDistance(18)>650.
        && FCSoloFocus::PreferredDistance(47)==FCSoloFocus::PreferredDistance(18)
        && FCSoloFocus::PreferredDistance(48)==320.);
    const FVector Corners[] = { FVector(-560,240,40), FVector(845,130,240), FVector(-188,-620,80) };
    for (const double A : {4./3., 16./9., 21./9.})
    {
        const FCSoloFocus::Lens L(37., A);
        double D=320.;
        for (const auto& P : Corners) D=FMath::Max(D,L.Required(P.X,P.Y,P.Z));
        // Independent camera transform (UE X=forward,Y=right,Z=up).
        const FRotator Rotation(-FCSoloFocus::PitchDegrees,37.,0.);
        for (const auto& P : Corners)
        {
            const FVector Local=Rotation.UnrotateVector(P)+FVector(D,0,0);
            TestTrue(TEXT("Landmarks inside padded screen on next pose"), Local.X>0.
                && FMath::Abs(Local.Y)<=Local.X*L.H+1.e-6
                && FMath::Abs(Local.Z)<=Local.X*L.V+1.e-6);
        }
    }
    return !HasAnyErrors();
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCSoloPanSpeed,"Frontline.Solo.CameraPanSpeed",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCSoloPanSpeed::RunTest(const FString&)
{
    auto* CameraWorld=UWorld::CreateWorld(EWorldType::Game,false,FName(TEXT("FCSoloSharpCameraAudit")));
    if(!TestNotNull(TEXT("Transient camera fixture world"),CameraWorld))return false;
    auto* CamPawn=CameraWorld->SpawnActor<AFCOverviewPawn>();
    if(TestNotNull(TEXT("Real map camera pawn"),CamPawn)){
        const auto* Camera=CamPawn->FindComponentByClass<UCameraComponent>();
        if(TestNotNull(TEXT("Native overview lens"),Camera)){
            TestTrue(TEXT("Camera pan cannot smear board markers via motion blur"),
                Camera->PostProcessSettings.bOverride_MotionBlurAmount
                &&Camera->PostProcessSettings.MotionBlurAmount==0.f&&Camera->PostProcessBlendWeight==1.f);
            TestTrue(TEXT("Sharp overview keeps the existing field of view"),Camera->FieldOfView==55.f);
        }
    }
    CameraWorld->DestroyWorld(false);
    FCView::Pose Ordinary,Fast,Parking;
    Ordinary.Step(.05,1.,1.,.2,.1,.1,1.,1.,FCView::RustPanMultiplier(false));
    Fast.Step(.05,1.,1.,.2,.1,.1,1.,1.,FCView::RustPanMultiplier(true));
    const double A=FMath::Sqrt(Ordinary.x*Ordinary.x+Ordinary.y*Ordinary.y);
    const double B=FMath::Sqrt(Fast.x*Fast.x+Fast.y*Fast.y);
    TestTrue(TEXT("Fast pan follows original modifier ratio"),A>0.&&FMath::IsNearlyEqual(B/A,1.5/.65,1.e-6));
    TestTrue(TEXT("Fast pan does not modify camera tilt, rotation or zoom"),
        Fast.tilt==Ordinary.tilt&&Fast.yaw==Ordinary.yaw&&Fast.distance==Ordinary.distance);
    Parking.Step(.05,0.,0.,0.,0.,0.,0.,0.,FCView::RustPanMultiplier(true));
    TestTrue(TEXT("Modifier alone does not move camera"),Parking.x==0.&&Parking.y==0.);
    for(const double Aspect:{4./3.,16./9.,21./9.}){
        const double OverviewDistance=FCView::SoloBoardDistance(FCOverviewMap::X,FCOverviewMap::Y,Aspect);
        constexpr double Radians=UE_PI/180.;
        const double Depth=OverviewDistance-FCOverviewMap::Y*FMath::Cos(FCView::SoloBoardTilt*Radians);
        const double Half=FMath::Tan(FCView::BoardFov*.5*Radians);
        const double WidthRatio=FCOverviewMap::X/Depth;
        const double HeightRatio=FCOverviewMap::Y*FMath::Sin(FCView::SoloBoardTilt*Radians)/Depth;
        TestTrue(TEXT("Full-board framing fits near corners horizontally and vertically"),
            WidthRatio<Half*FMath::Min(1.,Aspect/(16./9.))&&HeightRatio<Half/FMath::Max(Aspect,16./9.));
        FCView::Pose Settled;
        Settled.distance=Settled.target=OverviewDistance;
        Settled.Step(.05,0.,0.,0.,0.,0.,0.,0.,1.,FCView::SoloMaxZoom);
        TestTrue(TEXT("Board zoom remains at the requested framing on the next tick"),Settled.distance==OverviewDistance);
    }
    FCView::Pose Anchored,Outside,Preview;
    Anchored.x=200.;Anchored.y=-50.;Anchored.target=Anchored.distance=1000.;
    Anchored.SoloWheel(1.,true,1900.,1200.,FCOverviewMap::X,FCOverviewMap::Y);
    TestTrue(TEXT("Rust wheel notch uses the original ratio and does not leave a smoothed residual"),
        FMath::IsNearlyEqual(Anchored.distance,810.,1.e-6)&&Anchored.target==Anchored.distance);
    TestTrue(TEXT("Ground spot keeps its projected offset when zoom is anchored"),
        FMath::IsNearlyEqual((1900.-Anchored.x)/Anchored.distance,1.7,1.e-6)
        &&FMath::IsNearlyEqual((1200.-Anchored.y)/Anchored.distance,1.25,1.e-6));
    Anchored.SoloWheel(-1.,true,1900.,1200.,FCOverviewMap::X,FCOverviewMap::Y);
    TestTrue(TEXT("Inverse zoom restores the same pose without a limit crossing"),
        FMath::IsNearlyEqual(Anchored.x,200.,1.e-6)&&FMath::IsNearlyEqual(Anchored.y,-50.,1.e-6));
    Outside.SoloWheel(1.,true,6000.,1200.,FCOverviewMap::X,FCOverviewMap::Y);
    TestTrue(TEXT("Outside board or no ground ray zooms in place"),Outside.x==0.&&Outside.y==0.&&Outside.distance<Preview.distance);
    Outside.SoloWheel(100.,true,0.,0.,FCOverviewMap::X,FCOverviewMap::Y);
    TestTrue(TEXT("Large input is limited without NaNs"),Outside.distance>=320.&&FMath::IsFinite(Outside.target));
    return !HasAnyErrors();
}

#endif