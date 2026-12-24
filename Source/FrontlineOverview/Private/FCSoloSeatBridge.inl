#include "FCShilnaWater.h"
// Included from FCFullPortRoster.cpp. UI control for two generic pieces on a fictional board.
// Unit coordinates are adapted to the rectangular demo board, not a reconstruction of terrain.
bool UFCFullPortRosterComponent::SoloSeatMode() const
{
    const auto* G=Cast<AFCOverviewGameMode>(GetOwner());
    return bScenarioActive && G && G->UsesSelectedParity() && G->AllowsSoloBoardOrders() && G->GetNetMode()==NM_Standalone;
}
bool UFCFullPortRosterComponent::IsSeatedFigure(const AFCFullPortUnit* U) const
{
    if(!IsValid(U))return false;
    if(bShilnaHomesActive&&HomeOccupied.Contains(U->GetUnitId()))return true;
    const auto* T=SoloSeats.Find(static_cast<unsigned>(U->GetUnitId()));
    return T && T->Parent!=0;
}
FCSoloTokenSeats::Point UFCFullPortRosterComponent::SeatBoardPoint(const FVector& V) const
{
    return {(V.X-MoveArea.Min.X)*4800.0/(MoveArea.Max.X-MoveArea.Min.X),
            (V.Y-MoveArea.Min.Y)*2400.0/(MoveArea.Max.Y-MoveArea.Min.Y)};
}
FVector2D UFCFullPortRosterComponent::SeatWorldPoint(FCSoloTokenSeats::Point P) const
{
    return {MoveArea.Min.X+P.X*(MoveArea.Max.X-MoveArea.Min.X)/4800.0,
            MoveArea.Min.Y+P.Y*(MoveArea.Max.Y-MoveArea.Min.Y)/2400.0};
}
void UFCFullPortRosterComponent::ApplySeatEvents(const FCSoloTokenSeats::Events& Events)
{
    using E=FCSoloTokenSeats::EventType;
    for(const auto& Ev:Events.Items)
    {
        const auto* Weak=SoloSeatActors.Find(static_cast<int32>(Ev.Subject));
        auto* U=Weak?Weak->Get():nullptr;
        if(!IsValid(U))continue;
        FVector2D To=SeatWorldPoint(Ev.Position);
        if(Ev.Type==E::Released){
            const auto* G=Cast<AFCOverviewGameMode>(GetOwner());
            if(G && G->UsesReadableShilnaUnits() && !G->IsShilnaRev2() && !FCShilnaWater::CanStand({To.X,To.Y})){
                FCFullPortOrder::Point Dry;
                if(FCShilnaWater::NearestDry({To.X,To.Y},Dry))To=FVector2D(Dry.X,Dry.Y);
                else {const FVector Safe=U->GetActorLocation();To=FVector2D(Safe.X,Safe.Y);}
            }
        }
        if(Ev.Type==E::Seek)
        {
            // Chase only the position, through the existing move queue. Do not reset a stable route each poll.
            const auto& Q=U->GetMoveQueue();
            const bool Same=Q.Count>0 && (FVector2D(Q.Items[Q.Count-1].Pos.X,Q.Items[Q.Count-1].Pos.Y)-To).SizeSquared()<1.;
            if(!Same && !U->IsMovementBlocked())U->IssueMove(To,FCFullPortOrder::Pace::Move,false,MoveArea);
            continue;
        }
        if(Ev.Type==E::Cancelled){U->Halt();continue;}
        if(Ev.Type!=E::Follow)U->Halt();
        if(Ev.Type==E::Boarded)
        {
            U->SetActorEnableCollision(false); U->SetActorHiddenInGame(true); U->SetActorTickEnabled(false);
            // Hide the active highlight but retain the ID, just like the source game's selection.
            U->SetSelected(false);
        }
        U->SetActorLocation(FVector(To.X,To.Y,U->GetActorLocation().Z),false,nullptr,ETeleportType::TeleportPhysics);
        if(Ev.Type==E::Released)
        {
            U->RefreshShilnaPresentation();
            U->SetActorEnableCollision(true);
            // Only local riders are shown immediately; opponent reveal is owned by the normal fog pass.
            if(U->GetSide()==EFCFullPortSide::Player)U->SetActorHiddenInGame(false);
            U->SetSelected(U->GetSide()==EFCFullPortSide::Player&&Selected.Contains(U->GetUnitId()));
        }
        if(Ev.Type!=E::Follow)
            UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SOLO_SEAT event=%s rider=%u carrier=%u"),
                Ev.Type==E::Boarded?TEXT("boarded"):TEXT("released"),Ev.Subject,Ev.Carrier);
    }
}
void UFCFullPortRosterComponent::AdvanceSoloSeats()
{
    if(!SoloSeatMode() || bPaused)return;
    AdvanceHomes();
#if !UE_BUILD_SHIPPING
    AdvanceHomeAudit();
#endif
    TSet<int32> Live;
    FCSoloTokenSeats::Events Ev;
    for(AFCFullPortUnit* U:Units)
    {
        if(!IsValid(U))continue;
        const int32 Key=U->GetUnitId();
        // Non-player pairs are inserted only by the atomic opening/purchase path.
        // Do not register any other opponent as a manual boarding target.
        if(U->GetSide()!=EFCFullPortSide::Player&&!SoloSeatActors.Contains(Key))continue;
        const int32 Local=U->GetBoardCardId();
        if(!((Local>=0 && Local<48) || Local==48 || Local==49 || Local==60 || Local==63 || FCExpanded::Known(Local)))continue;
        const auto P=SeatBoardPoint(U->GetActorLocation());
        Live.Add(Key);
        if(!SoloSeatActors.Contains(Key))
        {
            // For every valid group the packed model modulo 24 equals the local slot modulo 24, except HQ.
            if(SoloSeats.Add(static_cast<unsigned>(Key),0,FCSoloTokenSeats::Classify(static_cast<unsigned>(Local),Local==48),P))
                SoloSeatActors.Add(Key,U);
        }
        else SoloSeats.Sample(static_cast<unsigned>(Key),P);
    }
    TArray<int32> Removed;
    for(const auto& Pair:SoloSeatActors)if(!Live.Contains(Pair.Key))Removed.Add(Pair.Key);
    Removed.Sort();
    for(const int32 Key:Removed){SoloSeats.Remove(static_cast<unsigned>(Key),Ev);SoloSeatActors.Remove(Key);}
    SoloSeats.Step(Ev);
    ApplySeatEvents(Ev);
    const double Now=GetWorld()->GetTimeSeconds();
    if(Now>=NextOpponentSeatReleaseAt)
    {
        NextOpponentSeatReleaseAt=Now+.5;
        for(AFCFullPortUnit* U:Units)TryReleaseOpponentCompanion(U);
    }
}
bool UFCFullPortRosterComponent::TryBoardAtCursor(APlayerController* PC,FVector2D Cursor)
{
    if(!SoloSeatMode() || !CanAcceptLocalOrders())return false;
    AdvanceSoloSeats();
    const auto Chosen=GetSelectedUnits(); if(Chosen.Num()!=1)return false;
    const unsigned Id=static_cast<unsigned>(Chosen[0]->GetUnitId());
    const auto* P=SoloSeats.Find(Id); if(!P || P->Type!=FCSoloTokenSeats::Kind::Rider || P->Parent)return false;
    // Hit-test all visible pieces rather than picking a carrier through a nearer, unrelated piece.
    TArray<FCFullPortOrder::ScreenItem> Items;
    for(AFCFullPortUnit* U:Units)
    {
        FVector2D Screen;
        if(!IsValid(U)||U->IsHidden()||!ProjectUnit(PC,U,Screen))continue;
        Items.Add({static_cast<unsigned>(U->GetUnitId()),{Screen.X,Screen.Y}});
    }
    const unsigned C=FCFullPortOrder::Pick(Items.GetData(),static_cast<size_t>(Items.Num()),{Cursor.X,Cursor.Y},29.0);
    const auto* Carrier=SoloSeats.Find(C); if(!Carrier || Carrier->Type!=FCSoloTokenSeats::Kind::Carrier)return false;
    // A real click on a full carrier is still consumed; Rust rejects loading rather than issuing a move.
    const auto* Ref=SoloSeatActors.Find(static_cast<int32>(C));
    if(Ref)RequestSoloBoarding(Chosen[0],Ref->Get());
    return true;
}
void UFCFullPortRosterComponent::UnloadSelectedSeats()
{
    if(!SoloSeatMode() || !CanAcceptLocalOrders())return;
    AdvanceSoloSeats(); FCSoloTokenSeats::Events Events;
    for(const auto* U:GetSelectedUnits())SoloSeats.Unload(0,static_cast<unsigned>(U->GetUnitId()),Events);
    ApplySeatEvents(Events);
}

bool UFCFullPortRosterComponent::RequestSoloBoarding(AFCFullPortUnit* Rider,AFCFullPortUnit* Carrier)
{
    if(!SoloSeatMode() || !CanAcceptLocalOrders() || !IsValid(Rider) || !IsValid(Carrier))return false;
    if(Rider->GetSide()!=EFCFullPortSide::Player || Carrier->GetSide()!=EFCFullPortSide::Player)return false;
    AdvanceSoloSeats();
    const int32 R=Rider->GetUnitId(), C=Carrier->GetUnitId();
    if(SoloSeatActors.FindRef(R).Get()!=Rider || SoloSeatActors.FindRef(C).Get()!=Carrier)return false;
    if(!SoloSeats.Request(0,static_cast<unsigned>(R),static_cast<unsigned>(C)))return false;
    HomePending.Remove(R);HomeDoors.Remove(R);
    Rider->Halt();AdvanceSoloSeats();return true;
}
