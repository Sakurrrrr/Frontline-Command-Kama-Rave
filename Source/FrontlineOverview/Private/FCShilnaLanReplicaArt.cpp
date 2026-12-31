#include "FCShilnaLanReplicaArt.h"
#include "FCFullPortUnits.h"
#include "FCCombatCatalog.h"
#include "FCShilnaFigureScale.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
const FName ReplicaArtTag(TEXT("Frontline.LAN.SnapshotArt"));
}

void FCLanReplicaArt::Remove(UStaticMeshComponent* Previous)
{
    if(!IsValid(Previous))return;
    if(AFCFullPortUnit* Unit=Cast<AFCFullPortUnit>(Previous->GetOwner());Unit&&Unit->ActorHasTag(ReplicaArtTag))
        Unit->Destroy(); // Also tears down all registered wheels/feet/squad meshes.
}

UStaticMeshComponent* FCLanReplicaArt::Update(APlayerController& Viewer,UStaticMeshComponent* Previous,
    int32 PieceId,int32 Group,int32 LocalCard,FVector2D XY,double Yaw,bool bAir,bool bRunning,
    float DeltaSeconds,TFunctionRef<FVector(double,double)> Ground)
{
    UWorld* W=Viewer.GetWorld();
    if(!W||W->GetNetMode()==NM_DedicatedServer||!Viewer.IsLocalController()||XY.ContainsNaN()||!FMath::IsFinite(Yaw))
        return Previous;
    AFCFullPortUnit* U=IsValid(Previous)?Cast<AFCFullPortUnit>(Previous->GetOwner()):nullptr;
    if(U&&(!U->ActorHasTag(ReplicaArtTag)||U->GetOwner()!=&Viewer))return Previous;
    if(U&&(U->UnitId!=PieceId||U->BoardCardId!=LocalCard||U->BoardCardGroup!=Group))
    {
        Remove(Previous);
        U=nullptr;
    }

    const float Dt=FMath::IsFinite(DeltaSeconds)?FMath::Clamp(DeltaSeconds,0.f,.125f):0.f;
    const bool Fresh=!U;
    const auto* FlightCard=bAir?FCCombatCatalog::Find(FCCombatCatalog::StableCardId(Group,LocalCard)):nullptr;
    const int32 FlightKind=FlightCard&&FlightCard->bAir?FlightCard->Role:INDEX_NONE;
    const FVector2D Old=Fresh?XY:FVector2D(U->GetActorLocation());
    const double Err=FVector2D::Distance(Old,XY);
    // Never "walk" a freshly visible unit from an old location, a deployment
    // reposition or a large snapshot correction. Actual movement uses observed XY only.
    const bool Discontinuity=Fresh||!bRunning||Err>400.;
    auto Track=Fresh?FCBoardTravelArt::SnapshotTrack{}:U->ReplicaTravelArt;
    const auto Sample=Track.Update({Old.X,Old.Y},{XY.X,XY.Y},Dt,Discontinuity);
    const FVector2D Draw(Sample.X,Sample.Y);
    const double Travel=FVector2D::Distance(Old,Draw);
    FVector Pos;
    if(Fresh||FCBoardTravelArt::HasTravel(Travel))
    {
        Pos=Ground(Draw.X,Draw.Y);
        if(Pos.ContainsNaN())return U?U->Model.Get():nullptr;
        Pos.X=Draw.X;Pos.Y=Draw.Y;Pos.Z+=bAir?FCFlight::Clearance(FlightKind):.25;
    }
    else Pos=U->GetActorLocation();

    const double YawRad=FMath::DegreesToRadians(Yaw);
    if(Fresh)
    {
        FActorSpawnParameters S;
        S.Owner=&Viewer;S.ObjectFlags|=RF_Transient;
        S.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        U=W->SpawnActor<AFCFullPortUnit>(AFCFullPortUnit::StaticClass(),Pos,FRotator::ZeroRotator,S);
        if(!U)return nullptr;
        U->Tags.Add(ReplicaArtTag);
        U->SetActorEnableCollision(false);
        U->CollisionRoot->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        U->CollisionRoot->SetCanEverAffectNavigation(false);
        U->SetSimulationPaused(true);
        // Bind *identity only*. Do NOT Configure, BindBoardCard, start its AI,
        // initialize board health/orders, or register an authoritative token.
        U->UnitId=PieceId;U->BoardCardGroup=Group;U->BoardCardId=LocalCard;
        U->FlightRole=FlightKind;
        U->DesiredVisualYaw=YawRad;U->VisualMotion={YawRad,0.};
        // Plane is exactly at this proxy's anchor. The common appearance loader
        // does the same pivot/ground centering as solo for the selected mesh.
        U->bShilnaTerrainPresentation=true;
        U->ShilnaPresentationPlaneZ=Pos.Z;
        U->ModelScalePivot->SetRelativeScale3D(FVector(2.*FCShilnaFigureScale::ForMap()));
        const bool Bound=U->BindRustVisualRig(Group,LocalCard);
        U->SetActorTickEnabled(false); // Some solo art loaders enable their owner's tick.
        if(!Bound)
        {
            // The HUD can still display/select this snapshot anchor, but do not
            // substitute another model's art. All three viewers report missing meshes.
            UE_LOG(LogTemp,Warning,TEXT("FC_LAN MODEL_MISSING id=%d group=%d local=%d"),PieceId,Group,LocalCard);
        }
        TInlineComponentArray<UPrimitiveComponent*> Pieces(U);
        for(UPrimitiveComponent* C:Pieces)if(C)
        {
            C->SetCanEverAffectNavigation(false);
            C->SetGenerateOverlapEvents(false);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        }
#if !UE_BUILD_SHIPPING
        if(FParse::Param(FCommandLine::Get(),TEXT("FCLanVisualProof")))
            UE_LOG(LogTemp,Display,TEXT("FC_LAN_SNAPSHOT_ART id=%d group=%d local=%d bound=%d feet=%d rotor=%d wheels=%d squad=%d replicated=%d tick=%d collision=%d"),
                PieceId,Group,LocalCard,Bound,U->HasNativeFootParts(),U->HasNativeRotorParts(),U->ShilnaDriveWheels.Num()+U->GetNativeDecorativeWheelCount(),
                U->GetCosmeticInfantryCount(),U->GetIsReplicated(),U->IsActorTickEnabled(),U->GetActorEnableCollision());
#endif
    }
    else if(FCBoardTravelArt::HasTravel(Travel))
        U->SetActorLocation(Pos,false,nullptr,ETeleportType::TeleportPhysics);

    U->ReplicaTravelArt=Track; // Only consume a sample after resolving the surface.
    U->DesiredVisualYaw=YawRad;
    if(Discontinuity)
    {
        U->VisualMotion={YawRad,0.};
        U->UnitMotion={};U->FlightBank=0.;
        U->NextTrail=U->CosmeticClock;U->TrailDistance=U->CosmeticTravelMeters;
        U->ShilnaFootClock.Reset(U->CosmeticTravelMeters*100.);
        U->ShilnaSwivel.Reset(YawRad);
        U->ShilnaDrive.Reset(U->CosmeticTravelMeters*100.,YawRad);
    }
    else U->CosmeticTravelMeters+=Travel*.01;
    if(U->HasCameraDependentArt())
    {
        FVector Eye;FRotator Direction;
        Viewer.GetPlayerViewPoint(Eye,Direction);
        U->ApplyDecorativeDetailFromView(FVector::Distance(Eye,Pos),false);
    }
    // Same cosmetic blending, panel calibration, foot support, component LOD and
    // ambient rotor as solo. Only the displayed transform is an interpolation.
    // Only a locally simulated driver owns DriveHeadingRadians. A replica must
    // smooth YawRad, never overwrite the server heading with a default angle.
    U->AdvanceVisualFacing(Dt,!Discontinuity&&FCBoardTravelArt::HasTravel(Travel),false);
    return U->Model.Get();
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFCLanSnapshotArtTest,"Frontline.LAN.SnapshotArt",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FFCLanSnapshotArtTest::RunTest(const FString&)
{
    auto* Pkg=CreatePackage(*FString::Printf(TEXT("/Temp/FCLanArt_%s/ShilnaMatchPlus"),*FGuid::NewGuid().ToString(EGuidFormats::Digits)));
    UWorld* W=UWorld::CreateWorld(EWorldType::Game,false,FName(TEXT("ShilnaMatchPlus")),Pkg);
    if(!TestNotNull(TEXT("Transient fixture, no real match/map cook"),W))return false;
    ON_SCOPE_EXIT { W->DestroyWorld(false); };
    auto* PC=W->SpawnActor<APlayerController>();
    if(!TestNotNull(TEXT("Fixture local viewer"),PC))return false;
    PC->SetAsLocalPlayerController();
    const auto Snap=[&](UStaticMeshComponent* Old,int Id,int Local,double X,double Yaw,bool Air=false)
    {
        return FCLanReplicaArt::Update(*PC,Old,Id,0,Local,{X,0},Yaw,Air,true,.025f,
            [](double X0,double Y0){return FVector(X0,Y0,0.);});
    };
    auto* M1=Snap(nullptr,1,1,0.,0.);
    auto* M2=Snap(nullptr,2,3,0.,0.);
    auto* M3=Snap(nullptr,3,18,0.,0.,true);
    if(!M1||!M2||!M3){AddError(TEXT("Missing one of the LAN replicas"));return false;}
    auto* Truck=CastChecked<AFCFullPortUnit>(M1->GetOwner());
    auto* Squad=CastChecked<AFCFullPortUnit>(M2->GetOwner());
    auto* Copter=CastChecked<AFCFullPortUnit>(M3->GetOwner());
    for(AFCFullPortUnit* A:{Truck,Squad,Copter})
    {
        TestTrue(TEXT("No authority state, tick, collision or replication on the visual replica"),
            !A->HasCombatStats()&&!A->HasMoveOrder()&&!A->IsActorTickEnabled()&&!A->GetActorEnableCollision()&&!A->GetIsReplicated());
    }
    TestTrue(TEXT("Native foot rig and full squad"),Squad->HasNativeFootParts()&&Squad->GetCosmeticInfantryCount()==10);
    TestTrue(TEXT("Native rotor rig"),Copter->HasNativeRotorParts());
    auto* Leg=Cast<UStaticMeshComponent>(Squad->GetDefaultSubobjectByName(TEXT("RustFootLeftArt")));
    auto* Rotor=Cast<UStaticMeshComponent>(Copter->GetDefaultSubobjectByName(TEXT("RustRotorVisual")));
    UStaticMeshComponent* Wheel=nullptr;
    TInlineComponentArray<UStaticMeshComponent*> Components(Truck);
    for(auto* C:Components)if(C&&C->ComponentHasTag(TEXT("Frontline.FieldDriveWheel"))){Wheel=C;break;}
    if(!Leg||!Rotor||!Wheel||!Wheel->IsVisible()){AddError(TEXT("Visible split pieces missing at near distance"));return false;}
    const FQuat Wheel0=Wheel->GetRelativeRotation().Quaternion(),Rotor0=Rotor->GetRelativeRotation().Quaternion();
    const double Yaw0=M1->GetComponentRotation().Yaw;
    Snap(M1,1,1,6.,90.);Snap(M3,3,18,0.,0.,true);
    const double Turn=FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw0,M1->GetComponentRotation().Yaw));
    TestTrue(TEXT("New snapshot changes the heading without snapping to 90 degrees"),Turn>.01&&Turn<30.);
    TestTrue(TEXT("Travel spins real near wheel mesh"),!Wheel0.Equals(Wheel->GetRelativeRotation().Quaternion(),.00001f));
    TestTrue(TEXT("Stationary rotor spins without changing its anchor"),!Rotor0.Equals(Rotor->GetRelativeRotation().Quaternion(),.00001f)&&Copter->GetActorLocation().Equals(FVector(0,0,110.),.0001));
    double MaxLeg=0.;
    for(int I=1;I<=60;++I)
    {
        Snap(M2,2,3,I*.4,0.);
        MaxLeg=FMath::Max(MaxLeg,FMath::Abs(Leg->GetRelativeRotation().Roll));
    }
    TestTrue(TEXT("Received positions move actual split leg"),MaxLeg>2.);
    const FVector Pos=Truck->GetActorLocation();
    Truck->Tick(.1f);
    TestTrue(TEXT("An unsolicited actor tick cannot change the proxy position"),Pos.Equals(Truck->GetActorLocation(),.0001));
    FCLanReplicaArt::Remove(M1);
    TestTrue(TEXT("Removing a non-visible snapshot destroys the owner and all parts"),!IsValid(Truck)||Truck->IsActorBeingDestroyed());
    FCLanReplicaArt::Remove(M2);FCLanReplicaArt::Remove(M3);
    UE_LOG(LogTemp,Display,TEXT("FC_LAN_SNAPSHOT_ART_TEST turn_deg=%.3f peak_leg_deg=%.3f"),Turn,MaxLeg);
    return !HasAnyErrors();
}
#endif
