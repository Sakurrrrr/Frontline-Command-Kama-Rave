#include "FCShilnaForestRuntime.h"
#if !UE_BUILD_SHIPPING
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
void FCShilnaForestRuntime::Audit(UFCFullPortRosterComponent& R)
{
    UWorld* W=R.GetWorld();if(!W)return;
    const FVector Grove(-8528.649139,-6873.084259,256.);
    const FVector Village(-6024.230576,-3038.871574,256.);
    TArray<AFCFullPortUnit*> Pieces;
    ON_SCOPE_EXIT {for(auto* P:Pieces)if(IsValid(P))P->Destroy();};
    const auto New=[&](int Card,EFCFullPortSide Side){
        FActorSpawnParameters S;S.ObjectFlags|=RF_Transient;
        S.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* U=W->SpawnActor<AFCFullPortUnit>(AFCFullPortUnit::StaticClass(),Grove,FRotator::ZeroRotator,S);
        if(U){Pieces.Add(U);U->Configure(1200000+Pieces.Num(),Side,EFCFullPortRole::Scout,nullptr);U->BindBoardCard(Card);}
        return U;
    };
    const auto P=EFCFullPortSide::Player,E=EFCFullPortSide::Opponent;
    auto* Vehicle=New(12,E);auto* Foot=New(4,E);auto* Air=New(18,E);
    auto* Own=New(12,P);auto* ScoutView=New(1,P);auto* Standard=New(7,P);auto* Rival=New(7,E);
    if(!Vehicle||!Foot||!Air||!Own||!ScoutView||!Standard||!Rival)
    {UE_LOG(LogTemp,Error,TEXT("FRONTLINE_FOREST_AUDIT FAIL spawn"));return;}
    TArray<AFCFullPortUnit*> Normal{Standard},Scouts{ScoutView},Rivals{Rival};
    Standard->SetActorLocation(Grove+FVector(180,0,0));ScoutView->SetActorLocation(Grove+FVector(180,0,0));
    Rival->SetActorLocation(Grove+FVector(180,0,0));
    SetOpponentVisibility(R,*Vehicle,Normal);SetOpponentVisibility(R,*Foot,Normal);SetOpponentVisibility(R,*Air,Normal);
    const bool Both=Vehicle->IsHidden()&&Foot->IsHidden(),AirVisible=!Air->IsHidden();
    SetOpponentVisibility(R,*Vehicle,Scouts);SetOpponentVisibility(R,*Foot,Scouts);
    const bool ScoutSees=!Vehicle->IsHidden()&&!Foot->IsHidden();
    ScoutView->SetActorLocation(Grove+FVector(700,0,0));SetOpponentVisibility(R,*Foot,Scouts);
    const bool FarHidden=Foot->IsHidden();
    Standard->SetActorLocation(Grove+FVector(35,0,0));SetOpponentVisibility(R,*Vehicle,Normal);
    const bool Near=!Vehicle->IsHidden();
    Vehicle->SetActorLocation(Village);Standard->SetActorLocation(Village+FVector(700,0,0));
    SetOpponentVisibility(R,*Vehicle,Normal);const bool Open=!Vehicle->IsHidden();
    SetOpponentVisibility(R,*Own,Normal);const bool Friendly=!Own->IsHidden();
    const bool RivalHidden=!KnownToRival(R,*Own,Rivals);Rival->SetActorLocation(Grove+FVector(35,0,0));
    const bool RivalNear=KnownToRival(R,*Own,Rivals);
    // Matched positions and distance for the two actual archetypes, independently
    // of clicks. Keep the rendering side and the opposing AI's knowledge separate.
    auto FindFogWitness=[&](int Card,EFCFullPortSide Side){
        FActorSpawnParameters S;S.ObjectFlags|=RF_Transient;S.Owner=R.GetOwner();
        S.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* WUnit=W->SpawnActor<AFCFullPortUnit>(AFCFullPortUnit::StaticClass(),Grove,FRotator::ZeroRotator,S);
        if(!WUnit)return static_cast<AFCFullPortUnit*>(nullptr);
        Pieces.Add(WUnit);
        WUnit->Configure(1200000+Pieces.Num(),Side,EFCFullPortRole::Scout,nullptr);
        WUnit->BindBoardCard(Card);
        WUnit->ConfigureShilnaPresentation(20.);
        if(!WUnit->ApplyRustUnitAppearance(0,Card)||WUnit->GetRustVisualPath().IsEmpty())return static_cast<AFCFullPortUnit*>(nullptr);
        return WUnit;
    };
    auto* VehicleVisualA=FindFogWitness(12,P);auto* FootVisualA=FindFogWitness(4,P);
    auto* VehicleVisualB=FindFogWitness(12,E);auto* FootVisualB=FindFogWitness(4,E);
    auto* RivalScout=New(1,E);
    if(VehicleVisualA&&FootVisualA&&VehicleVisualB&&FootVisualB&&RivalScout)
    {
        const auto Match=[&](const FVector& Center,double Distance,AFCFullPortUnit* ObserverA,
                             AFCFullPortUnit* ObserverB,bool ExpectShown){
            const auto ObserveAt=Center+FVector(Distance,0,0);
            ObserverA->SetActorLocation(ObserveAt);
            ObserverB->SetActorLocation(ObserveAt);
            TArray<AFCFullPortUnit*> WatchingA{ObserverA},WatchingB{ObserverB};
            VehicleVisualA->SetActorLocation(Center);FootVisualA->SetActorLocation(Center);
            VehicleVisualB->SetActorLocation(Center);FootVisualB->SetActorLocation(Center);
            SetOpponentVisibility(R,*VehicleVisualB,WatchingA);
            SetOpponentVisibility(R,*FootVisualB,WatchingA);
            const bool VehicleFromPlayer=R.IsVisibleOnBoard(VehicleVisualB)==ExpectShown;
            const bool InfantryFromPlayer=R.IsVisibleOnBoard(FootVisualB)==ExpectShown;
            const bool VehicleFromRival=KnownToRival(R,*VehicleVisualA,WatchingB)==ExpectShown;
            const bool InfantryFromRival=KnownToRival(R,*FootVisualA,WatchingB)==ExpectShown;
            return VehicleFromPlayer&&InfantryFromPlayer&&VehicleFromRival&&InfantryFromRival&&
                   R.IsVisibleOnBoard(VehicleVisualA)&&R.IsVisibleOnBoard(FootVisualA);
        };
        const bool FieldsVerified=ForestAt(Grove.X,Grove.Y)&&!ForestAt(Village.X,Village.Y);
        const bool OpenMatched=Match(Village,180.,Standard,Rival,true);
        const bool WoodsMedium=Match(Grove,180.,Standard,Rival,false);
        const bool WoodsClose=Match(Grove,35.,Standard,Rival,true);
        const bool WoodsScout=Match(Grove,180.,ScoutView,RivalScout,true);
        const bool MatrixOK=FieldsVerified&&OpenMatched&&WoodsMedium&&WoodsClose&&WoodsScout;
        UE_LOG(LogTemp,Display,TEXT("FRONTLINE_FOREST_MATRIX %s sides=2 models=4 actual_art=1 open_dist_cm=180 open_visible=%d wooded_dist_cm=180 wooded_hidden=%d close_dist_cm=35 close_visible=%d scout_dist_cm=180 scout_visible=%d"),
            MatrixOK?TEXT("PASS"):TEXT("FAIL"),OpenMatched,WoodsMedium,WoodsClose,WoodsScout);
    }
    else UE_LOG(LogTemp,Error,TEXT("FRONTLINE_FOREST_MATRIX FAIL archetype_mesh_missing"));
    // A real token subsequently walks across a sampled canopy boundary in both
    // directions. No teleport occurs between endpoints after the starting placement.
    const FVector2D EdgeOpen(-6837.5,-6162.5),EdgeWood(-6987.5,-6162.5);
    Foot->SetActorLocation(FVector(EdgeOpen.X,EdgeOpen.Y,256.));
    Standard->SetActorLocation(FVector(EdgeOpen.X+700.,EdgeOpen.Y,256.));
    Foot->SetActorEnableCollision(false); // test visibility, not obstacle collision
    SetOpponentVisibility(R,*Foot,Normal);
    bool bSawFootBefore=R.IsVisibleOnBoard(Foot);
    const auto Walk=[&](FVector2D Destination){
        const FCFullPortOrder::Bounds Board{{-11800.,-8850.},{11800.,8850.}};
        if(!Foot->IssueMove(Destination,FCFullPortOrder::Pace::Move,false,Board))return false;
        for(int I=0;I<50&&Foot->HasMoveOrder();++I)
        {
            Foot->Tick(.033f);
            SetOpponentVisibility(R,*Foot,Normal);
        }
        const FVector At=Foot->GetActorLocation();
        return !Foot->HasMoveOrder()&&FVector2D::DistSquared(FVector2D(At.X,At.Y),Destination)<1.;
    };
    const bool bWalkedIn=Walk(EdgeWood)&&UnderCover(*Foot)&&!R.IsVisibleOnBoard(Foot);
    const bool bWalkedOut=Walk(EdgeOpen)&&!UnderCover(*Foot)&&R.IsVisibleOnBoard(Foot);
    UE_LOG(LogTemp,Display,TEXT("FRONTLINE_FOREST_MOVEMENT %s walked_into_woods=%d walked_back_to_open=%d"),bSawFootBefore&&bWalkedIn&&bWalkedOut?TEXT("PASS"):TEXT("FAIL"),bWalkedIn,bWalkedOut);
    const bool OK=Both&&AirVisible&&ScoutSees&&FarHidden&&Near&&Open&&Friendly&&RivalHidden&&RivalNear;
    UE_LOG(LogTemp,Display,TEXT("FRONTLINE_FOREST_AUDIT %s infantry_vehicle_hidden=%d scout=%d far=%d near=%d air=%d open=%d friendly=%d ai_hidden=%d ai_near=%d"),OK?TEXT("PASS"):TEXT("FAIL"),Both,ScoutSees,FarHidden,Near,AirVisible,Open,Friendly,RivalHidden,RivalNear);
}
#endif