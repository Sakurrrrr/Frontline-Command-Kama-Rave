#include "FCFullPortUnits.h"
#include "FCFieldOrders.h"
#include "FCMatchMoveInput.h"
#include "FCPlayerRoutePreview.h"
#include "FCMatchHudPresentation.h"
#include "FCBoardEnvironmentWorld.h"
#include "FCVehicleWreckArt.h"
#include "FCShilnaStartAnchors.h"
#include "FCShilnaWater.h"
#include "FCShilnaFormationTravel.h"
#include "FCShilnaCombatPresentation.h"
#include "FCShilnaObjectiveAreas.h"
#include "FCShilnaReserve.h"
#include "FCShilnaReserveSpawnData.h"
#include "FCOverview.h"
#include "FCRustSoloDefaults.h"
#include "FCFullPortSkirmishAI.h"
#include "FCDeckSpawnBridge.h"
#include "FCInfantryTransportCatalog.h"
#include "Templates/UnrealTemplate.h"
#include "FCLocalSession.h"
#include "FCWingModel.h"
#include "FCSoloLabelLayout.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "UObject/Package.h"

namespace
{
constexpr double SpawnClearance=50.;
FCFullPortOrder::Point ToPoint(FVector2D P){return {P.X,P.Y};}
FVector2D ToVector(FCFullPortOrder::Point P){return {P.X,P.Y};}
FCFullPortOrder::Pattern ToPattern(EFCFullPortFormation F)
{
    return F==EFCFullPortFormation::Row ? FCFullPortOrder::Pattern::Row :
           F==EFCFullPortFormation::Column ? FCFullPortOrder::Pattern::Column : FCFullPortOrder::Pattern::Grid;
}
const TCHAR* RoleName(EFCFullPortRole Role)
{
    return Role==EFCFullPortRole::Scout?TEXT("РАЗВЕДЧИК"):
           Role==EFCFullPortRole::Guard?TEXT("СТРАЖ"):TEXT("ПЕРЕВОЗЧИК");
}
const TCHAR* PatternName(EFCFullPortFormation Pattern)
{
    return Pattern==EFCFullPortFormation::Row?TEXT("линия"):
           Pattern==EFCFullPortFormation::Column?TEXT("колонна"):TEXT("сетка");
}
}
#include "FCShilnaHomeRoster.inl"
#include "FCSoloSeatBridge.inl"
#include "FCDeployment.inl"
#include "FCShilnaUnitPlates.inl"
#include "FCShilnaAttackInput.inl"

bool UFCFullPortRosterComponent::TryReleaseOpponentCompanion(AFCFullPortUnit* Carrier)
{
    if(!IsValid(Carrier)||Carrier->GetSide()!=EFCFullPortSide::Opponent||!Carrier->IsIncludedTransportCompanion()||
       !bHasDeckSpawn||!FCFullPortOrder::Valid(MoveArea))return false;
    const auto Key=static_cast<unsigned>(Carrier->GetUnitId());
    const auto Passenger=SoloSeats.SeatTakenBy(Key);
    if(!Passenger)return false;
    auto* Rider=SoloSeatActors.FindRef(static_cast<int32>(Passenger)).Get();
    const auto* Seat=SoloSeats.Find(Key);
    if(!IsValid(Rider)||Rider->GetSide()!=EFCFullPortSide::Opponent||!Seat)return false;

    const FVector Origin=Carrier->GetActorLocation();
    if(!FCFullPortOrder::Fits({Origin.X,Origin.Y},MoveArea))return false;
    const FVector2D Axis=RivalDeckSpawnXY-DeckSpawnXY;
    const bool bX=FMath::Abs(Axis.X)>=FMath::Abs(Axis.Y); // Same frontage convention as deployment.
    const double Delta=bX?Axis.X:Axis.Y;
    if(FMath::Abs(Delta)<100.)return false;
    const double Min=bX?MoveArea.Min.X:MoveArea.Min.Y,Max=bX?MoveArea.Max.X:MoveArea.Max.Y;
    const double At=bX?Origin.X:Origin.Y,Home=bX?RivalDeckSpawnXY.X:RivalDeckSpawnXY.Y;
    const double HomeEdge=Delta>0.?Max:Min;
    const double HomeDepth=FMath::Abs(Home-HomeEdge);
    constexpr double RustRearFraction=850./4800.; // Authored game-board band, game.rs opening AI.
    const double AuthoredDepth=RustRearFraction*(Max-Min);
    const double Threshold=HomeDepth<AuthoredDepth?AuthoredDepth:HomeDepth+RustRearFraction*FMath::Abs(Delta);
    if(FMath::Abs(At-HomeEdge)<=Threshold)return false;

    const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
    const auto* W=GetWorld();
    if(!Game||!W)return false;
    const bool bDry=Game->UsesReadableShilnaUnits()&&!Game->IsShilnaRev2();
    const FVector2D From(Origin.X,Origin.Y),Preferred=SeatWorldPoint(FCSoloTokenSeats::ReleaseAt(Seat->Pos));
    const FVector Extent=DeploymentExtent(*Rider);
    const FCollisionObjectQueryParams StaticGeometry(ECC_WorldStatic);
    const FCollisionQueryParams GeometryQuery(NAME_None,false,GetOwner());
    const auto Box=FCollisionShape::MakeBox(Extent);
    const double Step=FMath::Clamp(.5*FMath::Max(Extent.X,Extent.Y),12.,48.);
    struct FOffset {int32 X,Y;};
    TArray<FOffset,TInlineAllocator<81>> Offsets;
    for(int32 Y=-4;Y<=4;++Y)for(int32 X=-4;X<=4;++X)Offsets.Add({X,Y});
    Offsets.StableSort([](const FOffset& A,const FOffset& B){return A.X*A.X+A.Y*A.Y<B.X*B.X+B.Y*B.Y;});

    // Actual board footprints are used even for enemies currently hidden by fog.
    // Nearby checks are cached for this single bounded search, not across frames.
    struct FNeighbor {FCFullPortOrder::Point Point,Half;};
    TArray<FNeighbor,TInlineAllocator<16>> Neighbors;
    for(const AFCFullPortUnit* U:Units)
    {
        if(!IsValid(U)||U==Rider||IsSeatedFigure(U))continue;
        const FVector P=U->GetActorLocation();
        const FVector E=DeploymentExtent(*U);
        if(FMath::Abs(P.X-Preferred.X)>4.*Step+E.X+Extent.X+3.||
           FMath::Abs(P.Y-Preferred.Y)>4.*Step+E.Y+Extent.Y+3.)continue;
        Neighbors.Add({{P.X,P.Y},{E.X,E.Y}});
    }
    for(const auto& O:Offsets)
    {
        const FVector2D Nominal=Preferred+FVector2D(O.X*Step,O.Y*Step);
        const auto Checked=SeatBoardPoint(FVector(Nominal.X,Nominal.Y,PlaneZ));
        const FVector2D Pos=SeatWorldPoint(Checked);
        const auto Center=ToPoint(Pos);
        if(!FCDeployment::FitsFootprint(MoveArea,Center,{Extent.X,Extent.Y}))continue;
        bool Clear=true;
        for(const auto& V:Neighbors)
            if(FCDeployment::Overlap(Center,{Extent.X,Extent.Y},V.Point,V.Half)){Clear=false;break;}
        if(!Clear)continue;
        if(bDry)
        {
            if(!FCShilnaWater::ClearSegment(ToPoint(From),Center))continue;
            if(!FCShilnaSetupSurface::ClearFootprint(Center,{Extent.X,Extent.Y}))continue;
        }
        double Ground=PlaneZ;
        if(Game->IsShilnaScaled()&&!Game->SampleShilnaTerrain(Pos.X,Pos.Y,Ground))continue;
        if(W->OverlapAnyTestByObjectType(FVector(Pos.X,Pos.Y,FMath::Max<double>(Ground,PlaneZ)+Extent.Z+3.),
             FQuat::Identity,StaticGeometry,Box,GeometryQuery))continue;
        FCSoloTokenSeats::Events Released;
        if(!SoloSeats.UnloadTo(1,Key,Checked,Released))return false;
        ApplySeatEvents(Released); // Never force-reveal the opponent model.
        return true;
    }
    return false; // Blocked or wet: preserve the seat relationship and retry on the next poll.
}

UFCFullPortRosterComponent::UFCFullPortRosterComponent()
{
    PrimaryComponentTick.bCanEverTick=false;
    ScoutArt=TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Frontline/FullPort/Units/SM_FC_Unit_Scout.SM_FC_Unit_Scout")));
    GuardArt=TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Frontline/FullPort/Units/SM_FC_Unit_Guard.SM_FC_Unit_Guard")));
    CarrierArt=TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Frontline/FullPort/Units/SM_FC_Unit_Carrier.SM_FC_Unit_Carrier")));
}
void UFCFullPortRosterComponent::BeginPlay()
{
    Super::BeginPlay();
    const UWorld* W=GetWorld();
    if(bAutoStartFullPortMaps&&W&&W->GetOutermost()->GetName().StartsWith(TEXT("/Game/Frontline/Maps/FullPort/")))
        StartTaggedRoster();
}
void UFCFullPortRosterComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    if(WreckScenery){WreckScenery->Clear();WreckScenery.Reset();}
    if(Reason==EEndPlayReason::Destroyed || Reason==EEndPlayReason::RemovedFromWorld)
        for(AFCFullPortUnit* U:Units) if(IsValid(U))U->Destroy();
    SoloSeats.Reset(); SoloSeatActors.Reset();
    Units.Reset(); Selected.Reset(); bScenarioActive=false;
    Super::EndPlay(Reason);
}
void UFCFullPortRosterComponent::SetPlayableArea(FVector2D Min,FVector2D Max,float FloorZ)
{
    const FCFullPortOrder::Bounds Candidate{ToPoint(Min),ToPoint(Max)};
    if(bScenarioActive || !FCFullPortOrder::Valid(Candidate) || !FMath::IsFinite(FloorZ))return;
    MoveArea=Candidate; PlaneZ=FloorZ;
}
void UFCFullPortRosterComponent::ResolveRoleArt()
{
    if(bRolesResolved)return;
    bRolesResolved=true;
    LoadedRoles.SetNum(3);
    LoadedRoles[0]=ScoutArt.IsNull()?nullptr:ScoutArt.LoadSynchronous();
    LoadedRoles[1]=GuardArt.IsNull()?nullptr:GuardArt.LoadSynchronous();
    LoadedRoles[2]=CarrierArt.IsNull()?nullptr:CarrierArt.LoadSynchronous();
}
AFCFullPortUnit* UFCFullPortRosterComponent::SpawnToken(EFCFullPortSide Side,EFCFullPortRole Role,FVector2D Position,float Yaw)
{
    if(bStagingReinforcementPair||NextUnitId==MAX_int32)return nullptr;
    auto* U=CreateConfiguredToken(Side,Role,Position,Yaw,NextUnitId,false);
    if(!U)return nullptr;
    ++NextUnitId;
    Units.Add(U);
    return U;
}
AFCFullPortUnit* UFCFullPortRosterComponent::CreateConfiguredToken(EFCFullPortSide Side,EFCFullPortRole Role,
    FVector2D Position,float Yaw,int32 Id,bool bProvisional)
{
    UWorld* W=GetWorld();
    if(!W||!W->IsGameWorld()||!GetOwner()||!GetOwner()->HasAuthority()||!FCFullPortOrder::Fits(ToPoint(Position),MoveArea)||!FMath::IsFinite(Yaw))return nullptr;
    if(Side!=EFCFullPortSide::Player && Side!=EFCFullPortSide::Opponent)return nullptr;
    if(Role!=EFCFullPortRole::Scout && Role!=EFCFullPortRole::Guard && Role!=EFCFullPortRole::Carrier)return nullptr;
    ResolveRoleArt();
    FActorSpawnParameters Params;
    Params.Owner=GetOwner();
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if(bProvisional)Params.CustomPreSpawnInitialization=[](AActor* A)
    {
        A->SetActorHiddenInGame(true);
        A->SetActorEnableCollision(false);
        A->SetActorTickEnabled(false);
    };
    auto* U=W->SpawnActor<AFCFullPortUnit>(AFCFullPortUnit::StaticClass(),FVector(Position.X,Position.Y,PlaneZ+SpawnClearance),FRotator(0,Yaw,0),Params);
    if(!U)return nullptr;
    U->Configure(Id,Side,Role,LoadedRoles[static_cast<int32>(Role)].Get());
    U->DriveBounds=MoveArea; // Initial idle flight uses the active scenario extents before the first player order.
    if(const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());Game&&Game->IsShilnaScaled())
        U->ConfigureShilnaPresentation(PlaneZ);
    U->SetSimulationPaused(bPaused);
    return U;
}
bool UFCFullPortRosterComponent::StartTaggedRoster(){return StartRosterInternal(nullptr,false);}
bool UFCFullPortRosterComponent::StartSelectedRoster(FCMatch::RuntimeDeck& Deck,bool bPlayerTeal,int32 RivalGroup)
{
    if(!Deck.IsLoaded()||!Deck.Peek()||Deck.NumDeployed()!=0||bScenarioActive)return false;
    auto Candidate=Deck;
    if(!StartRosterInternal(&Candidate,bPlayerTeal,RivalGroup))return false;
    Deck=MoveTemp(Candidate);
    return true;
}
TOptional<FVector2D> UFCFullPortRosterComponent::FindFreeDeckSpawn(EFCFullPortSide Side,int32 Entry,AFCFullPortUnit* Profile) const
{
    if(!bScenarioActive||!bHasDeckSpawn||Entry<0||Entry>2||
       (Side!=EFCFullPortSide::Player&&Side!=EFCFullPortSide::Opponent))return {};
    const UWorld* W=GetWorld();
    if(!W)return {};
    const FCollisionObjectQueryParams StaticGeometry(ECC_WorldStatic);
    const FCollisionQueryParams GeometryQuery(NAME_None,false,GetOwner());
    const FCollisionShape Clearance=FCollisionShape::MakeSphere(39.f);
    const FVector2D Anchor=Side==EFCFullPortSide::Player?DeckSpawnXY:RivalDeckSpawnXY;
    const double Facing=FMath::DegreesToRadians(Side==EFCFullPortSide::Player?DeckSpawnYaw:RivalDeckSpawnYaw);
    const FVector2D Lateral(-FMath::Sin(Facing),FMath::Cos(Facing));
    const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
    const bool bDeploy=Game&&Game->IsSoloDeploymentPhase();
    const bool bEdgeSetup=bDeploy&&Game->UsesShilnaSourceCover();
    FCFullPortOrder::Point DeploymentShift{};
    if(bEdgeSetup)
    {
        const auto Other=Side==EFCFullPortSide::Player?RivalDeckSpawnXY:DeckSpawnXY;
        FCDeployment::Zone(MoveArea,ToPoint(Anchor),ToPoint(Other),FCDeployment::Depth::HalfAtRearEdge,&DeploymentShift);
    }
    const FVector2D Offset=bEdgeSetup?ShilnaEdgeSetupOffset(Anchor,DeploymentShift):FVector2D::ZeroVector;
    const FVector2D Origin=Anchor+Offset+Lateral*(static_cast<double>(Entry-1)*SlotSpacing*3.0);
    const auto Friends=GetSideUnits(EFCFullPortSide::Player);
    const auto Peers=GetSideUnits(EFCFullPortSide::Opponent);
    const FVector ProfileExtent=IsValid(Profile)?DeploymentExtent(*Profile):FVector(14.,14.,10.);
    AFCFullPortUnit* Ignore[]={Profile};
    // Search across the strip only before Ready. The authored gate and live lane remain unchanged.
    const FVector2D Frontage=FMath::Abs(DeploymentShift.X)>=FMath::Abs(DeploymentShift.Y)?FVector2D(0.,1.):FVector2D(1.,0.);
    for(int32 Scan=0;Scan<(bEdgeSetup?13:1);++Scan)
    for(int32 Y=-2;Y<=2;++Y)for(int32 X=-2;X<=2;++X)
    {
        const int32 Shift=Scan%2?(Scan+1)/2:-(Scan/2);
        const FVector2D Pos=Origin+Frontage*(Shift*4.*SlotSpacing)+FVector2D(X*SlotSpacing,Y*SlotSpacing);
        if(!FCFullPortOrder::Fits(ToPoint(Pos),MoveArea))continue;
        if(bDeploy&&!CanPlaceDuringDeployment(Pos,ProfileExtent,Side,MakeArrayView(Ignore),bEdgeSetup))continue;
        if(W->OverlapAnyTestByObjectType(FVector(Pos.X,Pos.Y,PlaneZ+SpawnClearance),FQuat::Identity,
             StaticGeometry,Clearance,GeometryQuery))continue;
        bool bFree=true;
        const auto FreeOf=[&Pos,Profile](const TArray<AFCFullPortUnit*>& All)
        {
            for(const auto* Unit:All)
                if(Unit!=Profile&&FVector::DistSquared2D(Unit->GetActorLocation(),FVector(Pos.X,Pos.Y,0))<128.0*128.0)return false;
            return true;
        };
        bFree=FreeOf(Friends)&&FreeOf(Peers);
        if(bFree)return Pos;
    }
    return {};
}
AFCFullPortUnit* UFCFullPortRosterComponent::DeployDeckReserve(FCMatch::RuntimeDeck& Deck)
{
    if(!Deck.Peek())return nullptr;
    const auto Position=FindFreeDeckSpawn();
    return Position.IsSet()?FCMatch::TrySpawnSelectedToken(Deck,this,Position.GetValue(),DeckSpawnYaw):nullptr;
}
AFCFullPortUnit* UFCFullPortRosterComponent::DeployPurchasedCard(int32 Group,int32 Local,EFCFullPortSide Side,int32 Entry)
{
    if(!FCMenu::Index(Group,FCMenu::Groups))return nullptr;
    const auto Kind=FCMatch::AppearanceFor(Local);
    if(!Kind&&Local!=48)return nullptr;
    const auto Position=FindFreeDeckSpawn(Side,Entry);
    if(!Position.IsSet())return nullptr;
    const auto Role=Local==48?EFCFullPortRole::Carrier:
        *Kind==FCMatch::TokenAppearance::Scout?EFCFullPortRole::Scout:
        *Kind==FCMatch::TokenAppearance::Guard?EFCFullPortRole::Guard:EFCFullPortRole::Carrier;
    auto* Unit=SpawnToken(Side,Role,Position.GetValue(),Side==EFCFullPortSide::Player?DeckSpawnYaw:RivalDeckSpawnYaw);
    if(!Unit)return nullptr;
    Unit->BindBoardCard(Local,Group);
    if(Unit->ApplyRustUnitAppearance(Group,Local))
    {
        const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
        AFCFullPortUnit* Ignore[]={Unit};
        if(!Game||!Game->IsSoloDeploymentPhase()||CanPlaceDuringDeployment(Position.GetValue(),DeploymentExtent(*Unit),Side,MakeArrayView(Ignore),true))
            return Unit;
        if(const auto Alternate=FindFreeDeckSpawn(Side,Entry,Unit);Alternate.IsSet())
        {
            Unit->SetActorLocation(FVector(Alternate->X,Alternate->Y,Unit->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);
            Unit->RefreshShilnaPresentation();
            return Unit;
        }
    }
    Unit->Destroy();
    return nullptr;
}
TOptional<FVector2D> UFCFullPortRosterComponent::FindShilnaEntranceSpawn(EFCFullPortSide Side,int32 Entry,float& OutYaw) const
{
    const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
    const UWorld* W=GetWorld();
    if(!Game||!W||!bScenarioActive||!Game->CanUseShilnaReinforcementEntry(Side,Entry))return {};
    const int32 Area=FCShilnaReserve::AreaFor(Entry);
    if(Area<0||Area>=FCShilnaObjectiveAreas::MapCount()||!FCShilnaObjectiveAreas::MapAreas()[Area].IsEntrance)return {};
    const auto& Authored=FCShilnaReserveSpawn::ForMap()[Entry];
    if(Authored.Area!=Area)return {};
    const FCollisionObjectQueryParams StaticGeometry(ECC_WorldStatic);
    const FCollisionQueryParams GeometryQuery(NAME_None,false,GetOwner());
    const FCollisionShape Clearance=FCollisionShape::MakeSphere(39.f);
    constexpr double MinCenterSpace=45.;
    for(const auto& P:Authored.Sites)
    {
        const FVector2D Pos(P.X,P.Y);
        if(!FCShilnaObjectiveAreas::Contains(Area,{P.X,P.Y})||!FCFullPortOrder::Fits(ToPoint(Pos),MoveArea)||
            !FCShilnaWater::CanStand(ToPoint(Pos),FCShilnaDrivingRecovery::Clearance()))continue;
        double Ground=0.;
        if(!Game->SampleShilnaTerrain(P.X,P.Y,Ground)||(!Game->IsAtnya()&&!FMath::IsNearlyEqual(Ground,P.Z,1.)))continue;
        if(W->OverlapAnyTestByObjectType(FVector(P.X,P.Y,Ground+SpawnClearance),FQuat::Identity,
             StaticGeometry,Clearance,GeometryQuery))continue;
        bool Free=true;
        for(const AFCFullPortUnit* U:Units)if(IsValid(U) && !IsSeatedFigure(U) &&
            FVector::DistSquared2D(U->GetActorLocation(),FVector(P.X,P.Y,Ground))<MinCenterSpace*MinCenterSpace)
        {Free=false;break;}
        if(!Free)continue;
        OutYaw=float(P.Yaw);
        return Pos;
    }
    return {};
}
AFCFullPortUnit* UFCFullPortRosterComponent::DeployPurchasedCardAtShilnaEntrance(int32 Group,int32 Local,EFCFullPortSide Side,int32 Entry)
{
    if(!FCMenu::Index(Group,FCMenu::Groups))return nullptr;
    const auto Kind=FCMatch::AppearanceFor(Local);
    if(!Kind&&Local!=48)return nullptr;
    float Yaw=0.f;
    const auto Position=FindShilnaEntranceSpawn(Side,Entry,Yaw);
    if(!Position.IsSet())return nullptr;
    const auto Role=Local==48?EFCFullPortRole::Carrier:
        *Kind==FCMatch::TokenAppearance::Scout?EFCFullPortRole::Scout:
        *Kind==FCMatch::TokenAppearance::Guard?EFCFullPortRole::Guard:EFCFullPortRole::Carrier;
    auto* U=SpawnToken(Side,Role,*Position,Yaw);
    if(!U)return nullptr;
    U->BindBoardCard(Local,Group);
    if(U->ApplyRustUnitAppearance(Group,Local))return U;
    Units.Remove(U);
    U->Destroy(); // Only the just-created, uncommitted actor. Treasury still has not charged.
    return nullptr;
}
bool UFCFullPortRosterComponent::SpawnSelectedReinforcementPair(int32 RiderLocal,int32 CarrierLocal,int32 Group,
    EFCFullPortSide Side,int32 Entry,bool bCapturedEntry,
    TFunctionRef<bool(AFCFullPortUnit*,AFCFullPortUnit*)> CommitRules,AFCFullPortUnit*& OutRider,AFCFullPortUnit*& OutCarrier)
{
    OutRider=OutCarrier=nullptr;
    const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
    if(!Game||!GetWorld()||GetWorld()->IsPaused()||GetNetMode()!=NM_Standalone||bPaused||!bScenarioActive||
       !Game->UsesSelectedParity()||(!Game->IsSoloDeploymentPhase()&&!Game->AllowsSoloBoardOrders())||
       bCapturedEntry!=Game->UsesCapturedShilnaEntrances())return false;
    float Yaw=Side==EFCFullPortSide::Player?DeckSpawnYaw:RivalDeckSpawnYaw;
    const auto Pos=bCapturedEntry?FindShilnaEntranceSpawn(Side,Entry,Yaw):FindFreeDeckSpawn(Side,Entry);
    if(!Pos.IsSet())return false;
    // The shop deliberately suppresses map orders while its overlay is open; this
    // transaction does not use CanAcceptLocalOrders or alter manual movement gates.
    const TOptional<int32> SetupEntry=Game->IsSoloDeploymentPhase()?TOptional<int32>(Entry):TOptional<int32>();
    return SpawnReinforcementPairAt(RiderLocal,CarrierLocal,Group,Side,*Pos,Yaw,SetupEntry,
        [&](AFCFullPortUnit* Rider,AFCFullPortUnit* Carrier)
        {
            return (!bCapturedEntry||Game->CanUseShilnaReinforcementEntry(Side,Entry))&&CommitRules(Rider,Carrier);
        },OutRider,OutCarrier);
}
bool UFCFullPortRosterComponent::SpawnReinforcementPairAt(int32 RiderLocal,int32 CarrierLocal,int32 Group,
    EFCFullPortSide Side,FVector2D Pos,float Yaw,TOptional<int32> SetupEntry,
    TFunctionRef<bool(AFCFullPortUnit*,AFCFullPortUnit*)> CommitRules,AFCFullPortUnit*& OutRider,AFCFullPortUnit*& OutCarrier)
{
    OutRider=OutCarrier=nullptr;
    if(&OutRider==&OutCarrier||bStagingReinforcementPair||NextUnitId<=0||NextUnitId>MAX_int32-2||
       !FCMenu::Index(Group,FCMenu::Groups)||!FCInfantryTransportCatalog::IsPairedCarrierLocal(CarrierLocal)||
       !FCInfantryTransportCatalog::IsPermittedPair(Group,RiderLocal,CarrierLocal))return false;
    const auto RiderKind=FCMatch::AppearanceFor(RiderLocal),CarrierKind=FCMatch::AppearanceFor(CarrierLocal);
    if(!RiderKind||!CarrierKind)return false;
    const TGuardValue<bool> Guard(bStagingReinforcementPair,true);
    const int32 RiderId=NextUnitId,CarrierId=NextUnitId+1;
    auto* Rider=CreateConfiguredToken(Side,static_cast<EFCFullPortRole>(*RiderKind),Pos,Yaw,RiderId,true);
    if(!IsValid(Rider))return false;
    auto* Carrier=CreateConfiguredToken(Side,static_cast<EFCFullPortRole>(*CarrierKind),Pos,Yaw,CarrierId,true);
    const auto Reject=[&]()
    {
        if(IsValid(Carrier))Carrier->Destroy();
        if(IsValid(Rider))Rider->Destroy();
        return false;
    };
    if(!IsValid(Carrier))return Reject();
    Rider->BindBoardCard(RiderLocal,Group); Carrier->BindBoardCard(CarrierLocal,Group);
    Carrier->bIncludedTransportCompanion=true;
    if(!Rider->ApplyRustUnitAppearance(Group,RiderLocal)||!Carrier->ApplyRustUnitAppearance(Group,CarrierLocal))return Reject();
    if(SetupEntry.IsSet()&&!CanPlaceDuringDeployment(Pos,DeploymentExtent(*Carrier),Side,{},true))
    {
        const auto Alternate=FindFreeDeckSpawn(Side,*SetupEntry,Carrier);
        if(!Alternate.IsSet())return Reject();
        Pos=*Alternate;
        for(auto* U:{Rider,Carrier})
        {
            U->SetActorLocation(FVector(Pos.X,Pos.Y,U->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);
            U->RefreshShilnaPresentation();
        }
    }
    auto SeatCandidate=SoloSeats;
    FCSoloTokenSeats::Events SeatEvents;
    const unsigned SeatSide=Side==EFCFullPortSide::Player?0u:1u;
    const auto At=SeatBoardPoint(Carrier->GetActorLocation());
    if(!SeatCandidate.Add(RiderId,SeatSide,FCSoloTokenSeats::Kind::Rider,At)||
       !SeatCandidate.Add(CarrierId,SeatSide,FCSoloTokenSeats::Kind::Carrier,At)||
       !SeatCandidate.AttachAtSpawn(RiderId,CarrierId,SeatEvents))return Reject();
    Rider->SetActorTickEnabled(false); Carrier->SetActorTickEnabled(false);
    // Ledger validation/registration is the final veto. Neither provisional actor
    // can be picked, rendered, counted, steered or registered with seats before this.
    if(!CommitRules(Rider,Carrier))return Reject();

    SoloSeats=MoveTemp(SeatCandidate);
    SoloSeatActors.Add(RiderId,Rider); SoloSeatActors.Add(CarrierId,Carrier);
    Units.Add(Rider); Units.Add(Carrier);
    NextUnitId+=2;
    ApplySeatEvents(SeatEvents);
    Carrier->SetActorEnableCollision(true);
    const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
    // During setup/ordinary initial spawn use the prior visibility behavior. A live
    // Shilna opponent purchase must wait for the real board visibility poll.
    if(Side==EFCFullPortSide::Player||!bScenarioActive||!Game||!Game->UsesShilnaSourceCover())
        Carrier->SetActorHiddenInGame(false);
    OutRider=Rider; OutCarrier=Carrier;
    return true;
}
bool UFCFullPortRosterComponent::StartRosterInternal(FCMatch::RuntimeDeck* Deck,bool bPlayerTeal,int32 RivalGroup)
{
    if(bScenarioActive)return true;
    UWorld* W=GetWorld();
    if(!W||!W->IsGameWorld()||!GetOwner()||!GetOwner()->HasAuthority())return false;
    const AActor* Markers[2]={nullptr,nullptr};
    if(!FCShilnaStartAnchors::Find(W,Markers))return false;
    if(Deck&&bPlayerTeal)Swap(Markers[0],Markers[1]);
    const int32 InitialNum=Units.Num(),InitialId=NextUnitId;
    const auto InitialSeats=SoloSeats;
    const auto InitialSeatActors=SoloSeatActors;
    const int32 GroupSize=FMath::Clamp(TokensPerSide,1,24);
    const int32 AiArtGroup=Deck?(FCMenu::Index(RivalGroup,FCMenu::Groups)?RivalGroup:(Deck->DeckGroup()+1)%FCMenu::Groups):0;
    for(int32 Team=0;Team<2;++Team)
    {
        const FVector Origin=Markers[Team]->GetActorLocation();
        const float Yaw=static_cast<float>(Markers[Team]->GetActorRotation().Yaw);
        const int32 Total=Deck?2:GroupSize;
        const auto TeamSide=Team==0?EFCFullPortSide::Player:EFCFullPortSide::Opponent;
        for(int32 I=0;I<Total;++I)
        {
            const auto Dest=FCFullPortOrder::Target(static_cast<size_t>(I),static_cast<size_t>(Total),{Origin.X,Origin.Y},
                MoveArea,FCFullPortOrder::Pattern::Grid,SlotSpacing);
            const bool bHQ=Deck&&I==0;
            const int32 VisualCard=Deck?(bHQ?FCFieldOrders::Command:FCFieldOrders::Depot):I;
            const auto Role=Deck?EFCFullPortRole::Carrier:static_cast<EFCFullPortRole>(I%3);
            AFCFullPortUnit* Unit=SpawnToken(TeamSide,Role,ToVector(Dest),Yaw);
            if(Unit&&Deck)
            {
                const int32 Group=Team==0?Deck->DeckGroup():AiArtGroup;
                Unit->BindBoardCard(VisualCard,Group);
                if(!Unit->ApplyRustUnitAppearance(Group,VisualCard))Unit=nullptr;
                else if(!bHQ)Unit->ConfigureFieldDepot();
            }
            if(!Unit)
            {
                for(int32 Index=InitialNum;Index<Units.Num();++Index)if(IsValid(Units[Index]))Units[Index]->Destroy();
                Units.SetNum(InitialNum);
                NextUnitId=InitialId;
                SoloSeats=InitialSeats;
                SoloSeatActors=InitialSeatActors;
                return false;
            }
        }
        if(Deck&&Team==0){DeckSpawnXY={Origin.X,Origin.Y};DeckSpawnYaw=Yaw;}
        else if(Deck&&Team==1){RivalDeckSpawnXY={Origin.X,Origin.Y};RivalDeckSpawnYaw=Yaw;}
    }
    const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
    if(Deck&&W->GetNetMode()==NM_Standalone&&Game&&Game->UsesShilnaSourceCover())
    {
        // The entire side formation moves as one checked transaction. Do not lose the
        // authored opening/HQ, trap a hull in water or block a live entrance on failure.
        for(const auto Side:{EFCFullPortSide::Player,EFCFullPortSide::Opponent})
        {
            const bool bPlayer=Side==EFCFullPortSide::Player;
            const auto Anchor=bPlayer?DeckSpawnXY:RivalDeckSpawnXY;
            const auto Other=bPlayer?RivalDeckSpawnXY:DeckSpawnXY;
            FCFullPortOrder::Point Shift{};
            const auto Zone=FCDeployment::Zone(MoveArea,ToPoint(Anchor),ToPoint(Other),FCDeployment::Depth::HalfAtRearEdge,&Shift);
            TArray<AFCFullPortUnit*> Opening;
            for(int32 I=InitialNum;I<Units.Num();++I)
                if(IsValid(Units[I])&&Units[I]->GetSide()==Side)Opening.Add(Units[I].Get());
            bool bPlaced=false;
            const auto Offset=ShilnaEdgeSetupOffset(Anchor,Shift);
            for(const double Tangent:{0.,-310.,310.,-620.,620.})
            {
                const auto Move=Offset+FVector2D(0.,Tangent);
                bool bClear=!Opening.IsEmpty();
                for(const auto* U:Opening)
                {
                    if(IsSeatedFigure(U))continue;
                    const auto P=U->GetActorLocation();
                    // A rigid translation preserves any inherited internal art overlap.
                    if(!CanPlaceInDeploymentZone(FVector2D(P.X,P.Y)+Move,DeploymentExtent(*U),Zone,MakeArrayView(Opening),true))
                    {bClear=false;break;}
                }
                if(!bClear)continue;
                for(auto* U:Opening)
                {
                    const auto P=U->GetActorLocation();
                    U->SetActorLocation(P+FVector(Move.X,Move.Y,0.),false,nullptr,ETeleportType::TeleportPhysics);
                    U->RefreshShilnaPresentation();
                    SoloSeats.Sample(static_cast<unsigned>(U->GetUnitId()),SeatBoardPoint(U->GetActorLocation()));
                }
                bPlaced=true;
                UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SHILNA_EDGE_DEPLOYMENT opening_shifted side=%d count=%d dx=%.0f dy=%.0f"),
                    static_cast<int32>(Side),Opening.Num(),Move.X,Move.Y);
                break;
            }
            if(!bPlaced)UE_LOG(LogTemp,Warning,TEXT("FRONTLINE_SHILNA_EDGE_DEPLOYMENT opening_authored_fallback side=%d count=%d"),
                static_cast<int32>(Side),Opening.Num());
        }
    }
    bHasDeckSpawn=Deck!=nullptr;
    bScenarioActive=true;
    bShilnaHomesActive=W->GetNetMode()==NM_Standalone && (W->GetOutermost()->GetName().Contains(TEXT("ShilnaMatchPlus"))||W->GetOutermost()->GetName().Contains(TEXT("AtnyaMatch")));
    return true;
}
TArray<AFCFullPortUnit*> UFCFullPortRosterComponent::GetSideUnits(EFCFullPortSide Side) const
{
    TArray<AFCFullPortUnit*> Out;
    for(AFCFullPortUnit* U:Units) if(IsValid(U)&&U->GetSide()==Side)Out.Add(U);
    return Out;
}
TArray<AFCFullPortUnit*> UFCFullPortRosterComponent::GetSelectedUnits() const
{
    TArray<AFCFullPortUnit*> Out;
    for(AFCFullPortUnit* U:Units) if(IsValid(U)&&!IsSeatedFigure(U)&&U->GetSide()==EFCFullPortSide::Player&&Selected.Contains(U->GetUnitId()))Out.Add(U);
    return Out;
}
int32 UFCFullPortRosterComponent::GetSelectedCount() const { return GetSelectedUnits().Num(); }
int32 UFCFullPortRosterComponent::CountSideInRadius(EFCFullPortSide Side,FVector Center,float Radius) const
{
    if(Center.ContainsNaN()||!FMath::IsFinite(Radius)||Radius<0.f)return 0;
    const double R2=static_cast<double>(Radius)*Radius;
    int32 Count=0;
    for(AFCFullPortUnit* U:Units)
        if(IsValid(U)&&(!IsSeatedFigure(U)||HomeOccupied.Contains(U->GetUnitId()))&&U->GetSide()==Side && FVector::DistSquared2D(U->GetActorLocation(),Center)<=R2)++Count;
    return Count;
}

int32 UFCFullPortRosterComponent::CountControlTokensInRadius(EFCFullPortSide Side,FVector Center,float Radius) const
{
    if(Center.ContainsNaN()||!FMath::IsFinite(Radius)||Radius<0.f)return 0;
    const double R2=static_cast<double>(Radius)*Radius;
    int32 Count=0;
    for(AFCFullPortUnit* U:Units)
        if(IsValid(U)&&U->GetSide()==Side&&U->GetBoardCardId()==48 && FVector::DistSquared2D(U->GetActorLocation(),Center)<=R2)++Count;
    return Count;
}
int32 UFCFullPortRosterComponent::CountObjectiveFigures(EFCFullPortSide Side,bool bControlOnly,TFunctionRef<bool(const FVector&)> Inside) const
{
    int32 Count=0;
    for(const AFCFullPortUnit* U:Units)
    {
        if(!IsValid(U)||U->GetSide()!=Side)continue;
        if(bControlOnly ? U->GetBoardCardId()!=48 : IsSeatedFigure(U)&&!HomeOccupied.Contains(U->GetUnitId()))continue;
        if(Inside(U->GetActorLocation()))++Count;
    }
    return Count;
}
bool UFCFullPortRosterComponent::GetSelectionCentroid(FVector& OutCenter) const
{
    OutCenter=FVector::ZeroVector;
    const auto Group=GetSelectedUnits();
    if(Group.IsEmpty())return false;
    for(const auto* U:Group)OutCenter+=U->GetActorLocation();
    OutCenter/=Group.Num();
    return true;
}
int32 UFCFullPortRosterComponent::IssueSelectedMove(FVector2D Target,bool bMarch,bool bAppend)
{
    if(const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());Game&&!Game->AllowsSoloBoardOrders())return 0;
    if(bShilnaHomesActive && FCShilnaWater::CanLeaveHomeAtOrderCenter(ToPoint(Target),MoveArea))LeaveSelectedHomes();
    return IssueSideMove(EFCFullPortSide::Player,GetSelectedUnits(),Target,bMarch,bAppend);
}
int32 UFCFullPortRosterComponent::IssueSideMove(EFCFullPortSide Side,const TArray<AFCFullPortUnit*>& Group,FVector2D Target,bool bMarch,bool bAppend)
{
    if(!FCFullPortOrder::Fits(ToPoint(Target),MoveArea)||!GetOwner()||!GetOwner()->HasAuthority())return 0;
    const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
    if(Game&&!Game->AllowsSoloBoardOrders())return 0;
    const auto* Env=FCBoardEnvironment::ForWorld(GetWorld());
    const FCAuthoredMap::Scoped Board(Env?Env->Board:FCAuthoredMap::Active());
    const bool bWetCenter=Game&&Game->UsesReadableShilnaUnits()&&!Game->IsShilnaRev2()&&
        !FCShilnaWater::OnDryLand(ToPoint(Target));
    TSet<AFCFullPortUnit*> Requested;
    for(auto* U:Group)if(IsValid(U))Requested.Add(U);
    TArray<AFCFullPortUnit*> Valid;
    for(AFCFullPortUnit* U:Units)if(IsValid(U)&&!IsSeatedFigure(U)&&U->GetSide()==Side&&Requested.Contains(U)&&!U->IsFieldDepot())Valid.Add(U);
    const bool SharedShilna=Game&&Game->UsesShilnaSourceCover();
    const auto Slot=[&](int32 Index){return FCFullPortOrder::Target(static_cast<size_t>(Index),static_cast<size_t>(Valid.Num()),
        ToPoint(Target),MoveArea,ToPattern(Formation),SharedShilna?FCShilnaDrivingRecovery::Spacing():SlotSpacing);};
    TArray<int32> SlotForUnit;
    if(Valid.Num()>1 && Game && Game->UsesShilnaSourceCover() && Game->GetNetMode()==NM_Standalone && !bWetCenter)
    {
        SlotForUnit.SetNumUninitialized(Valid.Num());
        TArray<int32> Ground;
        std::vector<FCFullPortOrder::Point> From,Slots;
        for(int32 I=0;I<Valid.Num();++I)
        {
            SlotForUnit[I]=I;
            if(!FCShilnaWater::IsGroundMovementCard(Valid[I]->GetBoardCardId()))continue;
            const FVector At=Valid[I]->GetActorLocation();
            Ground.Add(I);
            From.push_back(FCShilnaFormationTravel::ApproachOrigin({At.X,At.Y},Valid[I]->GetMoveQueue(),bAppend));
            Slots.push_back(Slot(I));
        }
        const auto Assigned=FCShilnaFormationTravel::Assign(From,Slots);
        for(int32 I=0;I<Ground.Num();++I)SlotForUnit[Ground[I]]=Ground[static_cast<int32>(Assigned[I])];
    }
    int32 Accepted=0;
    const auto Center=ToPoint(Target);
    std::vector<FCFullPortOrder::Point> Claimed;
    const auto FreeSlot=[&](FCFullPortOrder::Point P){
        return FCShilnaFormationTravel::SlotFree(P,Claimed,FCAuthoredMap::Scale());
    };
    for(int32 I=0;I<Valid.Num();++I)
    {
        // A formation's dry offsets do not turn a click on open water into a ground order.
        if(bWetCenter&&FCShilnaWater::IsGroundMovementCard(Valid[I]->GetBoardCardId()))continue;
        const auto Dest=Slot(SlotForUnit.IsEmpty()?I:SlotForUnit[I]);
        const bool Ground=FCShilnaWater::IsGroundMovementCard(Valid[I]->GetBoardCardId());
        const auto* Form=SharedShilna&&Ground&&Valid.Num()>1?&Center:nullptr;
        if(Valid[I]->IssueMove(ToVector(Dest),bMarch?FCFullPortOrder::Pace::March:FCFullPortOrder::Pace::Move,bAppend,MoveArea,Form,FreeSlot)){
            const auto& Q=Valid[I]->GetMoveQueue();if(Ground&&Q.Count)Claimed.push_back(Q.Destination().Pos);
            HomePending.Remove(Valid[I]->GetUnitId());HomeDoors.Remove(Valid[I]->GetUnitId());SoloSeats.Cancel(static_cast<unsigned>(Side),static_cast<unsigned>(Valid[I]->GetUnitId())); ++Accepted;}
    }
    return Accepted;
}
void UFCFullPortRosterComponent::SetOrdersInputSuppressed(bool bValue)
{
    bOrdersInputSuppressed=bValue;
    if(bValue){bDrag=false;ViewportSelectionEvent=EFCFullPortInput::Idle;}
}
void UFCFullPortRosterComponent::SetSimulationPaused(bool bValue)
{
    bPaused=bValue;
    for(AFCFullPortUnit* U:Units)if(IsValid(U))U->SetSimulationPaused(bValue);
}
void UFCFullPortRosterComponent::RefreshSelection()
{
    TSet<int32> Live;
    for(AFCFullPortUnit* U:Units)if(IsValid(U))
    {
        // A boarded member can be in selection intent / a recalled group, but not active on the board.
        const bool bIntent=U->GetSide()==EFCFullPortSide::Player&&Selected.Contains(U->GetUnitId());
        U->SetSelected(bIntent&&!IsSeatedFigure(U));
        if(bIntent)Live.Add(U->GetUnitId());
    }
    Selected=MoveTemp(Live);
}
void UFCFullPortRosterComponent::SelectAllPlayerUnits()
{
    Selected.Reset();
    for(AFCFullPortUnit* U:Units)if(IsValid(U)&&!IsSeatedFigure(U)&&U->GetSide()==EFCFullPortSide::Player)Selected.Add(U->GetUnitId());
    RefreshSelection();
}
void UFCFullPortRosterComponent::ClearSelection(){Selected.Reset();RefreshSelection();}
void UFCFullPortRosterComponent::FilterSelection(int32 Key,int32 Lowest,bool bSubtract,bool bWeakest)
{
    const auto Current=GetSelectedUnits();
    TSet<int32> Kept;
    for(auto* Unit:Current)
        if(FCWing::Keep(Unit->GetUnitId(),Unit->GetBoardCardId(),Unit->IsFieldDepot(),Key,Lowest,bSubtract,bWeakest))
            Kept.Add(Unit->GetUnitId());
    if(Kept.IsEmpty()&&!bSubtract)return;
    Selected=MoveTemp(Kept);
    RefreshSelection();
}
void UFCFullPortRosterComponent::HaltSelection(){for(auto* U:GetSelectedUnits()){HomePending.Remove(U->GetUnitId());HomeDoors.Remove(U->GetUnitId());SoloSeats.Cancel(0,static_cast<unsigned>(U->GetUnitId())); U->CancelBoardCombatFocus(false); U->Halt();}}
void UFCFullPortRosterComponent::StoreControlGroup(int32 Slot)
{
    if(Slot<0||Slot>=5)return;
    RefreshSelection();
    ControlGroups[Slot]=Selected;
}
void UFCFullPortRosterComponent::RecallControlGroup(int32 Slot)
{
    if(Slot<0||Slot>=5)return;
    Selected=ControlGroups[Slot];
    RefreshSelection();
}
bool UFCFullPortRosterComponent::IsVisibleOnBoard(const AFCFullPortUnit* U) const
{
    return IsValid(U)&&!U->IsHidden()&&!IsSeatedFigure(U);
}
bool UFCFullPortRosterComponent::ProjectUnit(const APlayerController* PC,const AFCFullPortUnit* U,FVector2D& Point) const
{
    if(!PC||!IsVisibleOnBoard(U)||!PC->ProjectWorldLocationToScreen(U->GetSelectionAnchor(),Point,false))return false;
    int32 W=0,H=0;
    PC->GetViewportSize(W,H);
    return W>0&&H>0&&Point.X>=0&&Point.X<=W&&Point.Y>=0&&Point.Y<=H;
}
bool UFCFullPortRosterComponent::CursorToGround(const APlayerController* PC,FVector2D Mouse,FVector2D& Point) const
{
    FVector Origin,Ray;
    if(!PC||!PC->DeprojectScreenPositionToWorld(Mouse.X,Mouse.Y,Origin,Ray)||Ray.Z>=-1.e-6)return false;
    if(const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());Game&&Game->IsShilnaScaled())
    {
        FVector Ground;
        if(Game->TraceShilnaTerrain(Origin,Origin+Ray*140000.,Ground))
        {
            Point={Ground.X,Ground.Y};
            return FCFullPortOrder::Fits(ToPoint(Point),MoveArea);
        }
    }
    const double D=(static_cast<double>(PlaneZ)-Origin.Z)/Ray.Z;
    if(D<=0.0||!FMath::IsFinite(D))return false;
    Point={Origin.X+D*Ray.X,Origin.Y+D*Ray.Y};
    return FCFullPortOrder::Fits(ToPoint(Point),MoveArea);
}
bool UFCFullPortRosterComponent::ApplyScreenSelection(APlayerController* PC,FVector2D A,FVector2D B,bool bAdd)
{
    const bool bBox=FCFullPortOrder::IsDrag(ToPoint(A),ToPoint(B));
    if(!bAdd)Selected.Reset();
    if(!bBox)
    {
        const int32 PlateId=PickShilnaUnitPlate(PC,B);
        if(PlateId!=INDEX_NONE)
        {
            Selected.Add(PlateId);
            RefreshSelection();
#if !UE_BUILD_SHIPPING
            UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SOLO_UNIT_PLATE_PICK id=%d selected=%d"),PlateId,GetSelectedCount());
#endif
            return true;
        }
    }
    if(!bBox&&SelectOccupiedHome(PC,B,true)){RefreshSelection();return true;}
    bool bFound=false;
    TArray<FCFullPortOrder::ScreenItem> Candidates;
    for(AFCFullPortUnit* U:Units)
    {
        if(!IsValid(U)||U->GetSide()!=EFCFullPortSide::Player)continue;
        FVector2D P;
        if(!ProjectUnit(PC,U,P))continue;
        if(bBox)
        {
            if(FCFullPortOrder::InRect(ToPoint(P),ToPoint(A),ToPoint(B)))
            {
                Selected.Add(U->GetUnitId()); bFound=true;
            }
        }
        else Candidates.Add({static_cast<unsigned>(U->GetUnitId()),ToPoint(P)});
    }
    if(!bBox)
    {
        const unsigned Id=FCFullPortOrder::Pick(Candidates.GetData(),static_cast<size_t>(Candidates.Num()),ToPoint(B),29.0);
        if(Id){Selected.Add(static_cast<int32>(Id));bFound=true;}
    }
    if(!bBox&&!bFound)bFound=SelectOccupiedHome(PC,B);
    RefreshSelection();
    return bFound;
}
void UFCFullPortRosterComponent::BeginViewportSelection(FVector2D Position)
{
    if(!CanAcceptLocalOrders())return;
    DragBegin=DragNow=Position;
    bDrag=true;
}
void UFCFullPortRosterComponent::EndViewportSelection(APlayerController* PC,FVector2D Position,bool bHasPointer,bool bAdd)
{
    if(!bDrag)return;
    bDrag=false;
    if(!CanAcceptLocalOrders()||!PC||!bHasPointer)return;
    DragNow=Position;
    const bool bBox=FCFullPortOrder::IsDrag(ToPoint(DragBegin),ToPoint(DragNow));
    const bool bFound=ApplyScreenSelection(PC,DragBegin,DragNow,bAdd);
    ViewportSelectionEvent=!bBox&&!bFound&&!bAdd ? EFCFullPortInput::InspectScene : EFCFullPortInput::SelectedOrDragging;
    UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SOLO_SELECTION box=%d selected=%d"), bBox?1:0,GetSelectedCount());
}
EFCFullPortInput UFCFullPortRosterComponent::HandleLocalInput(APlayerController* PC)
{
    if(!bScenarioActive||bOrdersInputSuppressed||!PC||!PC->IsLocalController())return EFCFullPortInput::Idle;
    auto Down=[PC](FKey Key){return PC->IsInputKeyDown(Key);};
    auto Press=[PC](FKey Key){return PC->WasInputKeyJustPressed(Key);};
    const bool Ctrl=Down(EKeys::LeftControl)||Down(EKeys::RightControl);
    const bool Shift=Down(EKeys::LeftShift)||Down(EKeys::RightShift);
    const bool Alt=Down(EKeys::LeftAlt)||Down(EKeys::RightAlt);
    const bool bSoloKeyEvents=PC->GetNetMode()==NM_Standalone&&PC->IsA<AFCLocalNavigationController>();
    const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());
    const bool bCanOrder=!Game||Game->AllowsSoloBoardOrders();
    if(!bSoloKeyEvents&&Ctrl&&Press(EKeys::A))SelectAllPlayerUnits();
    if(Press(EKeys::BackSpace))ClearSelection();
    if(bCanOrder&&Press(EKeys::X))HaltSelection();
    if(bCanOrder&&Press(EKeys::U)){if(!LeaveSelectedHomes())UnloadSelectedSeats();}
    if(Press(EKeys::G))Formation=static_cast<EFCFullPortFormation>((static_cast<uint8>(Formation)+1)%3);
    const FKey Slots[5]={EKeys::F1,EKeys::F2,EKeys::F3,EKeys::F4,EKeys::F5};
    for(int32 I=0;I<5;++I)if(!bSoloKeyEvents&&Press(Slots[I])){if(Ctrl)StoreControlGroup(I);else RecallControlGroup(I);}
    float X=0,Y=0;
    const bool bHasPointer=PC->GetMousePosition(X,Y);
    const FVector2D Mouse(X,Y);
    if(Down(EKeys::MiddleMouseButton))
    {
        bDrag=false;
        return EFCFullPortInput::Idle;
    }
    if(bCanOrder&&bHasPointer&&Press(EKeys::RightMouseButton))
    {
        // Plain RMB on a current visible hostile is an explicit attack; modifiers keep their established move behavior.
        const bool bAttackClick=!Ctrl&&!Shift&&!Alt&&HandleShilnaAttackClick(PC,Mouse);
        FVector2D P;
        const auto Movement=FCMatchMoveInput::Resolve(Ctrl,Alt,Shift);
        const bool bModifiedMove=Movement.FastMarch||Movement.Append;
        if(!bAttackClick&&(bModifiedMove||!TryBoardAtCursor(PC,Mouse))){
            const bool Housed=!bModifiedMove&&bShilnaHomesActive&&OrderHome(PickHome(PC,Mouse,true));
            if(!Housed&&CursorToGround(PC,Mouse,P)){
                const auto OldNotice=HomeMessageUntil;
                const int32 Accepted=IssueSelectedMove(P,Movement.FastMarch,Movement.Append);
                // Only the human RMB path emits a receipt. Preserve a garrison message
                // generated by this very click, and never expose hidden obstacles.
                if(bShilnaHomesActive&&bSoloKeyEvents&&OldNotice==HomeMessageUntil){
                    const auto Chosen=GetSelectedUnits();
                    const int32 N=Chosen.Num();
                    bool Full=Movement.Append,GroundOnly=true;
                    for(const auto* Unit:Chosen){
                        Full=Full&&Unit->GetMoveQueue().Commands()>=FCFullPortOrder::Queue::Capacity;
                        GroundOnly=GroundOnly&&FCShilnaWater::IsGroundMovementCard(Unit->GetBoardCardId());
                    }
                    const auto* Env=FCBoardEnvironment::ForWorld(GetWorld());
                    const FCAuthoredMap::Scoped Scope(Env?Env->Board:FCAuthoredMap::Active());
                    const bool Wet=Env&&GroundOnly&&Accepted==0&&FCFullPortOrder::Fits(ToPoint(P),MoveArea)&&!FCShilnaWater::OnDryLand(ToPoint(P));
                    using Receipt=FCPlayerRoutePreview::Receipt;
                    const auto State=FCPlayerRoutePreview::Feedback(N,Accepted,Movement.Append,Full,Wet);
                    FString Notice;
                    switch(State){
                    case Receipt::Water: Notice=FCHomeText(TEXT("На воде остановиться нельзя"),TEXT("Ground units cannot stop on water"));break;
                    case Receipt::Full: Notice=FCHomeText(TEXT("В очереди уже 8 приказов"),TEXT("Order queue full (8/8)"));break;
                    case Receipt::Rejected: Notice=FCHomeText(TEXT("Приказ не принят. Выберите другую точку"),TEXT("Order rejected. Choose another point"));break;
                    case Receipt::Partial:
                        Notice=FString::Printf(TEXT("%s %d / %d"),FCHomeText(TEXT("Приказ приняли"),TEXT("Orders accepted")),Accepted,N);break;
                    case Receipt::Queued:
                        if(N==1)Notice=FString::Printf(TEXT("%s %d / 8"),FCHomeText(TEXT("В очереди"),TEXT("Orders in queue")),int32(Chosen[0]->GetMoveQueue().Commands()));
                        else Notice=FString::Printf(TEXT("%s %d / %d"),FCHomeText(TEXT("Приказ приняли"),TEXT("Orders accepted")),Accepted,N);
                        break;
                    case Receipt::Accepted:
                        if(HomeMessageUntil>GetWorld()->GetTimeSeconds())Notice=FCHomeText(TEXT("Приказ принят"),TEXT("Order accepted"));
                        break;
                    default: break;
                    }
                    if(!Notice.IsEmpty()){
                        HomeNotice(Notice);
                        HomeMessageUntil=GetWorld()->GetTimeSeconds()+(Accepted==N?1.2:2.2);
                    }
                }
            }
        }
    }
    if(bSoloKeyEvents)
    {
        if(bDrag&&bHasPointer)DragNow=Mouse;
        if(bDrag&&!Down(EKeys::LeftMouseButton))bDrag=false;
        const auto Event=ViewportSelectionEvent;
        ViewportSelectionEvent=EFCFullPortInput::Idle;
        return Event==EFCFullPortInput::Idle&&bDrag ? EFCFullPortInput::SelectedOrDragging : Event;
    }
    if(bHasPointer&&Press(EKeys::LeftMouseButton))
    {
        DragBegin=DragNow=Mouse;
        bDrag=true;
    }
    if(bDrag)
    {
        if(bHasPointer)DragNow=Mouse;
        if(PC->WasInputKeyJustReleased(EKeys::LeftMouseButton))
        {
            bDrag=false;
            if(!bHasPointer)return EFCFullPortInput::SelectedOrDragging;
            const bool bBox=FCFullPortOrder::IsDrag(ToPoint(DragBegin),ToPoint(DragNow));
            const bool bFound=ApplyScreenSelection(PC,DragBegin,DragNow,Shift);
            return !bBox&&!bFound&&!Shift ? EFCFullPortInput::InspectScene : EFCFullPortInput::SelectedOrDragging;
        }
        if(!Down(EKeys::LeftMouseButton))bDrag=false;
        return EFCFullPortInput::SelectedOrDragging;
    }
    return EFCFullPortInput::Idle;
}
void UFCFullPortRosterComponent::DrawOrdersHUD(AHUD* HUD) const
{
    ShilnaUnitPlateHits.Reset();
    ShilnaUnitPlateView.Reset();
    if(!HUD||!bScenarioActive)return;
    APlayerController* PC=HUD->GetOwningPlayerController();
    if(!PC)return;
    int32 W=0,H=0;
    PC->GetViewportSize(W,H);
    if(W<=0||H<=0)return;
    DrawDeployment(HUD,PC,W,H);
    FCShilnaCombatPresentation::DrawHUD(HUD,PC,W,H);
    if(const auto* Game=Cast<AFCOverviewGameMode>(GetOwner());!Game||!Game->IsSoloDeploymentPhase())DrawHousing(HUD,PC,W,H);
    const FLinearColor Mint(.28f,1.f,.75f,.94f);
    if(bDrag&&FCFullPortOrder::IsDrag(ToPoint(DragBegin),ToPoint(DragNow)))
    {
        const float L=static_cast<float>(FMath::Min(DragBegin.X,DragNow.X)), R=static_cast<float>(FMath::Max(DragBegin.X,DragNow.X));
        const float T=static_cast<float>(FMath::Min(DragBegin.Y,DragNow.Y)), B=static_cast<float>(FMath::Max(DragBegin.Y,DragNow.Y));
        HUD->DrawRect(FLinearColor(.28f,1.f,.75f,.09f),L,T,R-L,B-T);
        HUD->DrawLine(L,T,R,T,Mint,1.4f); HUD->DrawLine(R,T,R,B,Mint,1.4f);
        HUD->DrawLine(R,B,L,B,Mint,1.4f); HUD->DrawLine(L,B,L,T,Mint,1.4f);
    }
    const auto Group=GetSelectedUnits();
    const auto* Overview=Cast<AFCOverviewGameMode>(GetOwner());
    const bool bSolo=Overview&&Overview->UsesSelectedParity()&&GetNetMode()==NM_Standalone;
    const bool bHideCaptions=FCSoloLabelLayout::HideCaptions(bSolo,PC->IsInputKeyDown(EKeys::H));
    const bool bBoardPlates=UsesShilnaUnitPlates(PC);
    const auto* PlateUnit=bBoardPlates&&!bHideCaptions&&Group.Num()==1&&IsVisibleOnBoard(Group[0])?Group[0]:nullptr;
    const bool bPlateLive=PlateUnit&&PlateUnit->HasCombatStats()&&PlateUnit->GetMaxCombatHP()>0;
    const auto* PlateBaseCard=PlateUnit&&!bPlateLive?
        FCShilnaUnitPlates::FindCard(PlateUnit->GetBoardCardGroup(),PlateUnit->GetBoardCardId()):nullptr;
    const bool bPlateDetails=bPlateLive||PlateBaseCard!=nullptr;
    // Project the existing ordered destinations for selected local figures. No navigation input changes here.
    if(bSolo&&Group.Num()<=8)
        for(const auto* Unit:Group)
        {
            if(!IsValid(Unit)||Unit->IsHidden()||!Unit->HasMoveOrder())continue;
            FVector2D Previous=FVector2D::ZeroVector;
            const auto Ground=Unit->GetActorLocation();
            bool bHavePrevious=PC->ProjectWorldLocationToScreen(FVector(Ground.X,Ground.Y,PlaneZ+3.+Unit->GetShilnaGroundVisualOffset()),Previous,false);
            const auto& Queue=Unit->GetMoveQueue();
            const bool Numbered=Group.Num()==1&&Queue.Commands()>1;
            TArray<FVector2D,TInlineAllocator<8>> NumberLocations;
            FCPlayerRoutePreview::Trace(Queue,std::size_t(Group.Num()),[&](const FCFullPortOrder::Waypoint& Waypoint,std::size_t I,bool bConnect,std::size_t Number)
            {
                const bool bShowDestination=Number!=0,bFirstDestination=Number==1;
                FVector2D Next=FVector2D::ZeroVector;
                double WaypointFloorZ=PlaneZ;
                if(Overview&&Overview->IsShilnaScaled())Overview->SampleShilnaTerrain(Waypoint.Pos.X,Waypoint.Pos.Y,WaypointFloorZ);
                const bool bVisible=PC->ProjectWorldLocationToScreen(FVector(Waypoint.Pos.X,Waypoint.Pos.Y,WaypointFloorZ+3.),Next,false);
                const bool bFast=Waypoint.Travel==FCFullPortOrder::Pace::March;
                const FLinearColor Line=Unit->IsMovementBlocked()&&I==0?FLinearColor(1.f,.42f,.34f,.78f):
                    bFast?FLinearColor(.97f,.81f,.46f,.70f):FLinearColor(.38f,.94f,.74f,.58f);
                if(bConnect&&bHavePrevious&&bVisible)
                {
                    FCOverviewMap::Point A{Previous.X,Previous.Y},B{Next.X,Next.Y};
                    if(FCSoloLabelLayout::ClipOrderLine(W,H,A,B))HUD->DrawLine(A.x,A.y,B.x,B.y,Line,I==0?1.5f:1.f);
                }
                if(bShowDestination&&bVisible&&FCOverviewMap::Contains({6.,6.,W-12.,H-12.},Next.X,Next.Y))
                {
                    const float R=bFirstDestination?4.f:2.5f;
                    HUD->DrawLine(Next.X-R,Next.Y,Next.X,Next.Y-R,Line,1.f);
                    HUD->DrawLine(Next.X,Next.Y-R,Next.X+R,Next.Y,Line,1.f);
                    HUD->DrawLine(Next.X+R,Next.Y,Next.X,Next.Y+R,Line,1.f);
                    HUD->DrawLine(Next.X,Next.Y+R,Next.X-R,Next.Y,Line,1.f);
                    if(Numbered&&Next.X<W-25.&&Next.Y>11.&&Next.Y<H-11.&&
                       !NumberLocations.ContainsByPredicate([&](const FVector2D& Loc){return (Next-Loc).SizeSquared()<=24.*24.;})){
                        const auto Digit=FString::FromInt(int32(Number));
                        HUD->DrawRect(FLinearColor(.02f,.06f,.06f,.92f),Next.X+6.f,Next.Y-8.f,14.f,16.f);
                        HUD->DrawText(Digit,FLinearColor::White,Next.X+10.f,Next.Y-7.f,nullptr,.85f);
                        NumberLocations.Add(Next);
                    }
                }
                if(bVisible)Previous=Next;
                bHavePrevious=bVisible;
            });
        }
    TArray<FCOverviewMap::Rect,TInlineAllocator<20>> LabelRects;
    int32 LabelsDrawn=0;
    if(bSolo&&(Group.Num()||Overview->ReadyAircraftTotal())&&W>=800&&H>=480)
        LabelRects.Add({12.,double(H)-145.,double(W)-210.,83.});
    if(bSolo)
    {
        const auto* Pawn=Cast<AFCOverviewPawn>(PC->GetPawn());
        const bool bInspect=Pawn&&!Pawn->GetInspection().IsEmpty();
        const double Panel=FMath::Max(0.,FMath::Min(695.,W-24.));
        LabelRects.Add({12.,12.,Panel,bInspect?143.:117.});
        if(W>=620&&H>=400)for(int32 I=0;I<Overview->GetExpectedFullPortObjectiveCount();++I)
        {
            FVector Center;float Radius=0.f;FVector2D Pt;
            if(!Overview->GetSoloMapMarkerGeometry(I,Center,Radius))continue;
            const double LabelZ=(Overview->IsShilnaScaled()?Center.Z:0.)+36.;
            if(!PC->ProjectWorldLocationToScreen(FVector(Center.X,Center.Y,LabelZ),Pt,false))continue;
            float TW=0.f,TH=0.f;
            HUD->GetTextSize(Overview->GetSoloMapMarkerCaption(I),TW,TH,nullptr,.80f);
            if(const auto Box=FCSoloLabelLayout::MarkerCaption(W,H,Pt.X,Pt.Y,TW,TH))LabelRects.Add(*Box);
        }
        const auto* Env=FCBoardEnvironment::ForWorld(PC->GetWorld());
        const auto Mini=FCOverviewMap::Layout(W,H,Env?FCOverviewMap::Extents{Env->X,Env->Y}:FCOverviewMap::Standard);
        LabelRects.Add(Mini);
        LabelRects.Add(FCOverviewMap::CameraButton(Mini,true));
        LabelRects.Add(FCOverviewMap::CameraButton(Mini,false));
        if(W>=1055)LabelRects.Add({W-356.,12.,343.,bPlateDetails?91.:70.});
        if(Pawn&&Pawn->IsHelpVisible()&&H>230)
        {
            const double Height=(W>=620&&H>=400?130.:82.)+(bBoardPlates?23.:0.);
            LabelRects.Add({12.,H-Height-12.,Panel,Height});
        }
    }
    bool bPlayerAmber=false,bPlayerTeal=false;
    FFCFullPortSkirmishAI::ResolvePresence(this,true,false,bPlayerAmber,bPlayerTeal);
    for(const AFCFullPortUnit* U:Units)
    {
        FVector2D P;
        if(!IsValid(U)||U->IsHidden()||!ProjectUnit(PC,U,P))continue;
        const bool bPicked=Selected.Contains(U->GetUnitId());
        const bool bAmber=(U->GetSide()==EFCFullPortSide::Player)==bPlayerAmber;
        FLinearColor C=bAmber?FLinearColor(1.f,.59f,.21f,1.f):FLinearColor(.24f,.88f,.82f,1.f);
        if(bPicked)C=U->IsMovementBlocked()?FLinearColor(1.f,.28f,.19f,1.f):Mint;
        const float Dot=bPicked?7.f:4.f, PX=static_cast<float>(P.X), PY=static_cast<float>(P.Y);
        if(bPicked && Overview && Overview->IsShilnaScaled())
        {
            // Fixed pixels, an open center and a dark rim keep the cue legible at any zoom.
            const float Radius=10.f, Arm=5.f;
            const auto Brackets=[&](FLinearColor Ink,float Width){
                for(int SX=-1;SX<=1;SX+=2)for(int SY=-1;SY<=1;SY+=2)
                {
                    const float X=PX+SX*Radius,Y=PY+SY*Radius;
                    HUD->DrawLine(X,Y,X-SX*Arm,Y,Ink,Width);
                    HUD->DrawLine(X,Y,X,Y-SY*Arm,Ink,Width);
                }
            };
            Brackets(FLinearColor(.015f,.035f,.04f,.86f),3.2f);
            Brackets(C,1.55f);
        }
        else HUD->DrawRect(C,PX-Dot*.5f,PY-Dot*.5f,Dot,Dot);
        if(!bPicked||bHideCaptions||bBoardPlates)continue;
        if(!bSolo)
        {
            if(Group.Num()<=3)HUD->DrawText(RoleName(U->GetRole()),C,PX+8.f,PY-6.f,nullptr,.75f);
            continue;
        }
        if(LabelsDrawn>=8)continue;
        FString Caption=U->IsFieldDepot()?TEXT("FOB • Снабжение"):U->GetBoardCardId()!=INDEX_NONE?Overview->GetSoloShopCardLabel(U->GetBoardCardId()):RoleName(U->GetRole());
        if(Caption.Len()>30)Caption=Caption.Left(29)+TEXT("\u2026");
        constexpr float Scale=.80f;
        float TW=0.f,TH=0.f;
        HUD->GetTextSize(Caption,TW,TH,nullptr,Scale);
        if(TW<=0.f||TH<=0.f)continue;
        const auto Box=FCSoloLabelLayout::Place(W,H,PX,PY,TW+10.f,TH+5.f,
            std::span<const FCOverviewMap::Rect>(LabelRects.GetData(),LabelRects.Num()));
        if(!Box)continue;
        HUD->DrawLine(PX,PY,FMath::Clamp<double>(PX,Box->x,Box->x+Box->w),Box->y+Box->h*.5,
            FLinearColor(C.R,C.G,C.B,.52f),.8f);
        HUD->DrawRect(FLinearColor(.025f,.040f,.049f,.88f),Box->x,Box->y,Box->w,Box->h);
        HUD->DrawText(Caption,C,Box->x+5.,Box->y+2.,nullptr,Scale);
        LabelRects.Add(*Box);
        ++LabelsDrawn;
    }
    if(bBoardPlates&&!bHideCaptions)
    {
        if(!Overview->IsSoloDeploymentPhase())
            AppendHousingPlateReservations(PC,W,H,[&](double X,double Y,double Width,double Height){LabelRects.Add({X,Y,Width,Height});});
        DrawShilnaUnitPlates(HUD,PC,W,H,bPlayerAmber,LabelRects.GetData(),LabelRects.Num());
    }
    // A narrow viewport keeps the bottom-left keyboard help and avoids a competing right panel.
    if(W<1055)return;
    const float Left=static_cast<float>(W)-356.f;
    HUD->DrawRect(FLinearColor(.017f,.024f,.033f,.87f),Left,12.f,343.f,bPlateDetails?91.f:70.f);
    HUD->DrawText(FString::Printf(TEXT("Выбрано: %d   |   %s"),Group.Num(),PatternName(Formation)),Mint,Left+10.f,18.f);
    if(bSolo&&Group.Num()>0)
    {
        int32 Moving=0,Stopped=0,Blocked=0;
        for(const auto* Unit:Group)
        {
            if(!IsValid(Unit))continue;
            if(Unit->IsMovementBlocked())++Blocked;
            else if(Unit->HasMoveOrder())++Moving;
            else ++Stopped;
        }
        const FString Summary=FString::Printf(TEXT("Движение: %d    Ожидают: %d    Препятствие: %d"),Moving,Stopped,Blocked);
        HUD->DrawText(Summary,FLinearColor::White,Left+10.f,40.f,nullptr,.75f);
    }
    else HUD->DrawText(FCMatchHudPresentation::MoveHelp(),FLinearColor::White,Left+10.f,40.f,nullptr,.82f);
    HUD->DrawText(TEXT("X: стоп    G: строй    Ctrl+F1–F5: группы"),FLinearColor::White,Left+10.f,58.f,nullptr,.82f);
    if(bPlateLive)
    {
        const FString Live=FString::Printf(TEXT("\u041F\u0440\u043E\u0447\u043D\u043E\u0441\u0442\u044C: %d / %d    \u0411\u0440\u043E\u043D\u044F: %d%%"),
            PlateUnit->GetCombatHP(),PlateUnit->GetMaxCombatHP(),PlateUnit->GetCombatArmor());
        HUD->DrawText(Live,FLinearColor(.71f,.91f,.86f,1.f),Left+10.f,77.f,nullptr,.79f);
    }
    else if(PlateBaseCard)
    {
        const FString Baseline=FString::Printf(TEXT("\u0411\u0430\u0437\u043E\u0432\u0430\u044F \u043F\u0440\u043E\u0447\u043D\u043E\u0441\u0442\u044C (Rust): %u"),PlateBaseCard->SourceBaseHP);
        HUD->DrawText(Baseline,FLinearColor(.61f,.72f,.73f,1.f),Left+10.f,77.f,nullptr,.74f);
    }
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCSoloLabelLayoutAudit,"Frontline.Solo.HudLabelLayout",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFCSoloLabelLayoutAudit::RunTest(const FString&)
{
    using namespace FCSoloLabelLayout;
    const auto GoalCaption=MarkerCaption(1440,810,720.,430.,112.,16.);
    if(TestTrue(TEXT("Zone caption reserves a visible box"),GoalCaption.has_value())){
        const std::array<Rect,1> Reserved={*GoalCaption};
        const auto Placed=Place(1440,810,720.,430.,92.,17.,Reserved);
        TestTrue(TEXT("Selected unit caption yields to zone caption"),Placed&& !Intersects(*Placed,*GoalCaption));
    }
    TestFalse(TEXT("Off-screen zone does not reserve unrelated space"),MarkerCaption(1440,810,-1.,400.,90.,10.).has_value());
    FCOverviewMap::Point A{-40.,85.},B{110.,85.};
    TestTrue(TEXT("Crossing presentation line is clipped"),ClipOrderLine(100,100,A,B)&&FMath::IsNearlyEqual(A.x,4.)&&FMath::IsNearlyEqual(B.x,96.));
    FCOverviewMap::Point C{-40.,-10.},D{110.,-10.};
    TestFalse(TEXT("Completely offscreen line never submitted"),ClipOrderLine(100,100,C,D));
    FCOverviewMap::Point E{20.,20.},F{20.,20.};
    TestFalse(TEXT("Zero-length order line omitted"),ClipOrderLine(100,100,E,F));
    TestTrue(TEXT("Rust solo holds H to hide labels"),HideCaptions(true,true));
    TestFalse(TEXT("Labels return on release"),HideCaptions(true,false));
    TestFalse(TEXT("Preview still uses H for its original help"),HideCaptions(false,true));
    TArray<Rect> Blocks={{12.,12.,695.,143.},{778.,462.,168.,133.}};
    const auto PlaceNext=[&Blocks](double X,double Y)
    {
        return Place(960,600,X,Y,105,19,std::span<const Rect>(Blocks.GetData(),Blocks.Num()));
    };
    for(int32 I=0;I<5;++I)
    {
        const auto R=PlaceNext(480,330);
        if(!TestTrue(TEXT("A group at one projected point has distinct positions"),R.has_value()))return false;
        for(Rect Earlier:Blocks)TestFalse(TEXT("Caption avoids all previous rectangles"),Intersects(*R,Earlier));
        Blocks.Add(*R);
    }
    const auto Edge=PlaceNext(958,220);
    if(!TestTrue(TEXT("Right-edge caption remains available"),Edge.has_value()))return false;
    TestTrue(TEXT("Full caption is inside viewport"),Edge->x>=6.&&Edge->x+Edge->w<=954.);
    const auto Minimap=PlaceNext(847,520);
    if(Minimap)TestFalse(TEXT("A caption never covers minimap"),Intersects(*Minimap,Blocks[1]));
    TestFalse(TEXT("Offscreen marker is ignored"),PlaceNext(961,590).has_value());
    TestFalse(TEXT("An unfit label has no position"),Place(20,20,10,10,105,19,{}).has_value());
    TestFalse(TEXT("A blocked screen omits the label"),Place(960,600,480,330,105,19,
        std::array<Rect,1>{{{0.,0.,960.,600.}}}).has_value());
    return !HasAnyErrors();
}
#endif