#include "FCFullPortUnits.h"
#include "FCVehicleWreckArt.h"
#include "Components/StaticMeshComponent.h"
#include "FCOverview.h"
#include "FCObjectiveLoopComponent.h"
#include "FCCombatCatalog.h"
#include "FCShilnaForestRules.h"
#include "FCShilnaForestRuntime.h"
#include "FCShilnaHome.h"
#include "FCShilnaCombatPresentation.h"
#include "ShilnaAudio.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include <algorithm>

namespace {
    int32 CombatCardIndex(int32 Group,int32 Local)
    {
        if(Local==48)return 336;
        if(Group<0||Group>=7)return INDEX_NONE;
        if(FCExpanded::Known(Local))return FCExpanded::Global(Group,Local);
        if(Local>=0&&Local<48)return Group*48+Local;
        const int32 Extra=Local==49?0:Local==60?1:Local==63?2:INDEX_NONE;
        return Extra==INDEX_NONE?INDEX_NONE:337+Group*3+Extra;
    }
    const FCCombatCatalog::FCard* CombatCard(const AFCFullPortUnit& U) {
        return FCCombatCatalog::Find(CombatCardIndex(U.GetBoardCardGroup(),U.GetBoardCardId()));
    }
    bool IsRepair(const FCCombatCatalog::FSlot& S) { return S.Action==FCCombatCatalog::EAction::Repair; }
    FVector2D BoardXY(const AFCFullPortUnit& U) {const auto P=U.GetActorLocation();return {P.X,P.Y};}
    double BoardDistance(FVector2D A,FVector2D B) {return FCBoardCombat::BoardDistanceSquared(A.X-B.X,A.Y-B.Y);}
    bool BoardReach(FVector2D A,FVector2D B,double Range) {return FCBoardCombat::WithinBoardReach(A.X-B.X,A.Y-B.Y,Range);}
    bool WantsCombatAudit()
    {
#if !UE_BUILD_SHIPPING
        static const bool On=FParse::Param(FCommandLine::Get(),TEXT("FCBoardCombatAudit"));
        return On;
#else
        return false;
#endif
    }
}

void AFCFullPortUnit::InitializeBoardCombat()
{
    if(const auto* C=CombatCard(*this))
        BoardHealth.Initialize(FMath::RoundToInt(C->MaxHP),FMath::RoundToInt(C->ArmorPct));
}

TOptional<FVector2D> AFCFullPortUnit::GetCombatPresentationDirection() const
{
    const auto* G=Cast<AFCOverviewGameMode>(GetOwner());
    if(!G||!G->CanRunShilnaCombat()||!BoardHealth.Active()||BoardCombatDirectionSeconds<=0.)return {};
    return BoardCombatDirection;
}

void AFCFullPortUnit::CancelBoardCombatFocus(bool bHaltApproach,bool bPreserveShotCue)
{
    if(bHaltApproach&&bBoardCombatApproach)Halt();
    BoardCombatFocus.Reset();bBoardCombatApproach=false;
    if(!bPreserveShotCue)BoardCombatDirectionSeconds=0.;
    BoardCombatApproachRetry=0.;
}

bool UFCFullPortRosterComponent::CanProvideShilnaBoardSight(const AFCFullPortUnit* U) const
{
    return IsValid(U)&&FCShilnaForestRules::CanObserve(IsSeatedFigure(U),
        bShilnaHomesActive&&HomeOccupied.Contains(U->GetUnitId()));
}

bool UFCFullPortRosterComponent::CanUnitJoinBoardCombat(const AFCFullPortUnit* U) const
{
    return CanProvideShilnaBoardSight(U)&&U->BoardHealth.Active();
}

bool UFCFullPortRosterComponent::BoardUnitKnownTo(const AFCFullPortUnit& Target,EFCFullPortSide Observing) const
{
    if(!CanUnitJoinBoardCombat(&Target))return false;
    if(Target.GetSide()==Observing)return true;
    const auto TargetXY=BoardXY(Target);
    const bool bWoods=FCShilnaForestRules::Ground(Target.GetBoardCardId())&&FCShilnaForestRules::ForestAt(TargetXY.X,TargetXY.Y);
    for(const AFCFullPortUnit* Obs:Units)
    {
        if(!CanUnitJoinBoardCombat(Obs)||Obs->GetSide()!=Observing)continue;
        const auto From=BoardXY(*Obs);
        if(FCShilnaForestRules::VisibleFrom(TargetXY.X,TargetXY.Y,From.X,From.Y,Obs->GetBoardCardId(),bWoods))return true;
    }
    return false;
}

bool UFCFullPortRosterComponent::TryIssueSelectedAttack(AFCFullPortUnit* Enemy)
{
    const auto* G=Cast<AFCOverviewGameMode>(GetOwner());
    if(!G||!G->CanRunShilnaCombat()||!CanAcceptLocalOrders()||!CanUnitJoinBoardCombat(Enemy)||
       Enemy->GetSide()!=EFCFullPortSide::Opponent||!IsVisibleOnBoard(Enemy)||!BoardUnitKnownTo(*Enemy,EFCFullPortSide::Player))return false;
    int32 Count=0;
    for(AFCFullPortUnit* U:Units)
    {
        if(!CanUnitJoinBoardCombat(U)||U->GetSide()!=EFCFullPortSide::Player||!Selected.Contains(U->GetUnitId()))continue;
        const auto* C=CombatCard(*U);
        if(!C||!std::any_of(C->Slots.begin(),C->Slots.begin()+C->SlotCount,[](const auto& S){return !IsRepair(S)&&S.Power>0.;}))continue;
        const int32 Id=U->GetUnitId();
        if(U->BoardCombatFocus.Get()!=Enemy)
        {
            // Changing focus must not erase the still-active cue from an already resolved hit.
            U->CancelBoardCombatFocus(true,true);
            HomePending.Remove(Id);if(!HomeOccupied.Contains(Id))HomeDoors.Remove(Id);
            SoloSeats.Cancel(0,static_cast<unsigned>(Id));
            U->Halt();U->BoardCombatFocus=Enemy;
            if(U->BoardCombatDirectionSeconds>0.&&!U->IsHidden()&&!IsSeatedFigure(U))
                U->SetActorTickEnabled(true);
        }
        ++Count;
    }
    if(Count&&WantsCombatAudit())
        UE_LOG(LogTemp,Display,TEXT("FRONTLINE_BOARD_COMBAT state=focus source_count=%d target=%d"),Count,Enemy->GetUnitId());
    return Count>0;
}

void UFCFullPortRosterComponent::RemoveCombatCasualty(AFCFullPortUnit* U)
{
    if(!IsValid(U)||U->BoardHealth.Active())return;
    const int32 Id=U->GetUnitId();
    // Snapshot scenery before the unit's normal retirement; do not keep the gameplay actor.
    if(auto* G=Cast<AFCOverviewGameMode>(GetOwner());G&&G->UsesShilnaSourceCover()&&
       !IsSeatedFigure(U)&&!HomeOccupied.Contains(Id)&&FCVehicleWreckArt::Eligible(U->GetBoardCardGroup(),U->GetBoardCardId())){
        const FVector Pos=U->GetActorLocation();double Z=PlaneZ;G->SampleShilnaTerrain(Pos.X,Pos.Y,Z);
        const double ArtYaw=U->Model?U->Model->GetComponentRotation().Yaw:U->GetActorRotation().Yaw;
        const FCWreckStamp Stamp{Id,U->GetBoardCardGroup(),U->GetBoardCardId(),FVector(Pos.X,Pos.Y,Z),ArtYaw};
        if(!WreckScenery)WreckScenery=MakeShared<FCVehicleWreckArt>();
        if(IsVisibleOnBoard(U))WreckScenery->Add(*G,Stamp);else WreckScenery->Undiscovered.Add(Stamp);
    }
    if(auto* Audio=GetWorld()->GetSubsystem<UShilnaAudioSubsystem>()) Audio->Forget(Id);
    U->CancelBoardCombatFocus(true);U->Halt();
    U->SetActorEnableCollision(false);U->SetActorHiddenInGame(true);U->SetSelected(false);
    U->SetActorTickEnabled(false);
    Selected.Remove(Id);for(auto& List:ControlGroups)List.Remove(Id);
    HomePending.Remove(Id);HomeOccupied.Remove(Id);HomeDoors.Remove(Id);
    FCSoloTokenSeats::Events SeatEvents;SoloSeats.Remove(static_cast<unsigned>(Id),SeatEvents);SoloSeatActors.Remove(Id);
    Units.RemoveSingle(U);
    for(AFCFullPortUnit* Other:Units)
        if(IsValid(Other)&&Other->BoardCombatFocus.Get()==U)Other->CancelBoardCombatFocus(true);
    ApplySeatEvents(SeatEvents);
    U->Destroy();
}

void UFCFullPortRosterComponent::AdvanceBoardCombat(double Dt,UFCObjectiveLoopComponent* Rules)
{
    const auto* G=Cast<AFCOverviewGameMode>(GetOwner());
    if(!G||!G->CanRunShilnaCombat()||!Rules||!bScenarioActive||bPaused||!FMath::IsFinite(Dt)||Dt<=0.)return;
    BoardCombatCarry+=Dt;
    if(BoardCombatCarry<.085)return;
    const double Step=FMath::Min(BoardCombatCarry,.5);BoardCombatCarry=0.;
    const bool bAudit=WantsCombatAudit();
    if(WreckScenery&&!WreckScenery->Undiscovered.IsEmpty()&&GetWorld()->GetTimeSeconds()>=WreckScenery->NextSurvey){
        WreckScenery->NextSurvey=GetWorld()->GetTimeSeconds()+1.;
        auto& Hidden=WreckScenery->Undiscovered;
        for(int32 I=Hidden.Num()-1;I>=0;--I){
            const auto& S=Hidden[I];const bool Woods=FCShilnaForestRules::ForestAt(S.Floor.X,S.Floor.Y);
            for(const AFCFullPortUnit* O:Units){
                if(!CanUnitJoinBoardCombat(O)||O->GetSide()!=EFCFullPortSide::Player)continue;
                const auto P=O->GetActorLocation();
                if(FCShilnaForestRules::VisibleFrom(S.Floor.X,S.Floor.Y,P.X,P.Y,O->GetBoardCardId(),Woods)){
                    if(WreckScenery->Add(*GetOwner(),S))Hidden.RemoveAtSwap(I);break;
                }
            }
        }
    }
    TArray<AFCFullPortUnit*> Figures,Retired;
    Figures.Reserve(Units.Num());
    for(AFCFullPortUnit* U:Units)
    {
        if(!IsValid(U)||!U->BoardHealth.Active())continue;
        const bool bHadCue=U->BoardCombatDirectionSeconds>0.;
        U->BoardCombatDirectionSeconds=FMath::Max(0.,U->BoardCombatDirectionSeconds-Step);
        if(bHadCue&&U->BoardCombatDirectionSeconds==0.&&!U->IsHidden()&&!IsSeatedFigure(U))U->SetActorTickEnabled(true);
        for(double& Seconds:U->BoardCombatCooldown)Seconds=FCBoardCombat::AdvanceCooldown(Seconds,Step,true);
        U->BoardCombatApproachRetry=FMath::Max(0.,U->BoardCombatApproachRetry-Step);
        if(!CanUnitJoinBoardCombat(U)){U->CancelBoardCombatFocus(false);continue;}
        Figures.Add(U);
    }
    Figures.Sort([](const AFCFullPortUnit& A,const AFCFullPortUnit& B){return A.GetUnitId()<B.GetUnitId();});
    TSet<int32> KnownOpponent;
    for(AFCFullPortUnit* A:Figures)
    {
        const bool bKnown=BoardUnitKnownTo(*A,A->GetSide()==EFCFullPortSide::Player?EFCFullPortSide::Opponent:EFCFullPortSide::Player);
        if(bKnown)KnownOpponent.Add(A->GetUnitId());
        // Publish the same current observation before resolving hits/cues. The slower HUD poll
        // can still run when combat is inactive, but cannot leave a stale visibility flag here.
        FCShilnaForestRuntime::ApplyOpponentVisibilitySnapshot(*this,*A,bKnown);
    }
    if(auto* Trails=GetWorld()->GetSubsystem<UFCShilnaCombatPresentationSubsystem>())
        for(AFCFullPortUnit* U:Figures)
            if(IsVisibleOnBoard(U)&&(U->GetSide()==EFCFullPortSide::Player||KnownOpponent.Contains(U->GetUnitId())))
                Trails->TraceVisible(*U);
    auto* const Audio=GetWorld()->GetSubsystem<UShilnaAudioSubsystem>();
    const auto VehicleKind=[](const AFCFullPortUnit& U) -> TOptional<bool>
    {
        if(U.bShilnaFieldVehicle)
        {
            if(U.RustVisualPath.EndsWith(TEXT("/SM_SR_V007.SM_SR_V007"))) return true;
            if(U.RustVisualPath.EndsWith(TEXT("/SM_SR_V010.SM_SR_V010"))) return false;
        }
        return {};
    };
    if(Audio && Audio->NeedsMotorSample())
    {
        TArray<FShilnaMotorSample> Audible;
        for(const AFCFullPortUnit* U:Figures)
        {
            if(!IsVisibleOnBoard(U) ||
               (U->GetSide()!=EFCFullPortSide::Player && !KnownOpponent.Contains(U->GetUnitId()))) continue;
            const auto Kind=VehicleKind(*U);
            if(Kind.IsSet())
                Audible.Add({U->GetUnitId(),Kind.GetValue(),U->CosmeticTravelMeters,U->GetSelectionAnchor()});
        }
        Audio->Motors(Audible);
    }
    const auto AtSite=[this](const AFCFullPortUnit& U)
    {
        if(const auto* I=HomeOccupied.Find(U.GetUnitId()))return FCShilnaHome::Roof(*I)+FVector(0,0,2.);
        return U.GetSelectionAnchor();
    };
    const auto VisibleOnHumanBoard=[this,&KnownOpponent](const AFCFullPortUnit& U)
    {
        if(U.GetSide()==EFCFullPortSide::Player)
            return !IsSeatedFigure(&U)||HomeOccupied.Contains(U.GetUnitId());
        return KnownOpponent.Contains(U.GetUnitId())&&!U.IsHidden();
    };
    for(AFCFullPortUnit* U:Figures)
    {
        if(!U->BoardHealth.Active())continue;
        const auto* Card=CombatCard(*U);if(!Card)continue;
        const FVector2D From=BoardXY(*U);
        AFCFullPortUnit* Focus=U->BoardCombatFocus.Get();
        if(!CanUnitJoinBoardCombat(Focus)||Focus->GetSide()==U->GetSide()||!KnownOpponent.Contains(Focus->GetUnitId()))
        {
            if(Focus||U->bBoardCombatApproach)U->CancelBoardCombatFocus(true);
            Focus=nullptr;
        }
        if(Focus&&!HomeOccupied.Contains(U->GetUnitId()))
        {
            double Reach=0.;
            for(size_t I=0;I<Card->SlotCount;++I)if(!IsRepair(Card->Slots[I])&&Card->Slots[I].Power>0.)
                Reach=FMath::Max(Reach,double(Card->Slots[I].BoardRange));
            const FVector2D To=BoardXY(*Focus);
            if(Reach>0.&&!BoardReach(From,To,Reach*.96))
            {
                if(U->BoardCombatApproachRetry<=0.&&(!U->HasMoveOrder()||FVector2D::DistSquared(U->BoardCombatApproachPoint,To)>55.*55.))
                {
                    TGuardValue<bool> Branch(U->bIssuingBoardCombatApproach,true);
                    U->bBoardCombatApproach=U->IssueMove(To,FCFullPortOrder::Pace::Move,false,MoveArea)||U->bBoardCombatApproach;
                    U->BoardCombatApproachPoint=To;U->BoardCombatApproachRetry=.75;
                }
            }
            else if(U->bBoardCombatApproach){U->Halt();U->bBoardCombatApproach=false;}
        }
        for(size_t I=0;I<Card->SlotCount&&I<UE_ARRAY_COUNT(U->BoardCombatCooldown);++I)
        {
            const auto& Effect=Card->Slots[I];const bool bRepair=IsRepair(Effect);
            if(U->BoardCombatCooldown[I]>0.||Effect.Power<=0.)continue;
            AFCFullPortUnit* Best=nullptr;double BestDist=1.e30;
            for(AFCFullPortUnit* V:Figures)
            {
                if(V==U||!V->BoardHealth.Active())continue;
                const bool bFriendly=V->GetSide()==U->GetSide();
                if(bRepair)
                {
                    if(!bFriendly||V->BoardHealth.Current100>=V->BoardHealth.Maximum100)continue;
                }
                else if(bFriendly||!KnownOpponent.Contains(V->GetUnitId()))continue;
                const FVector2D XY=BoardXY(*V);const double D=BoardDistance(From,XY);
                if(D>Effect.BoardRange*Effect.BoardRange||Effect.BoardRange<=0.)continue;
                if(!bRepair&&V==Focus){Best=V;break;}
                if(D<BestDist){Best=V;BestDist=D;}
            }
            if(!Best)continue;
            const int32 Before=Best->BoardHealth.Current100;
            const bool bGuard=HomeOccupied.Contains(Best->GetUnitId());
            const bool bVisibleFrom=VisibleOnHumanBoard(*U),bVisibleTo=VisibleOnHumanBoard(*Best);
            const int32 Power=FMath::RoundToInt(Effect.Power*100.);
            const int32 Amount=bRepair?FCBoardCombat::ApplyRepair(Best->BoardHealth,Power):
                FCBoardCombat::ApplyDamage(Best->BoardHealth,Power,bGuard);
            if(Amount==0)continue;
            // Visible source art already locates the audio accent; share it with the drawn cue.
            // Never query a hidden source socket or pass an unseen coordinate to presentation.
            TOptional<FVector> VisibleShotOrigin;
            if(bVisibleFrom&&!bRepair)
            {
                const auto Socket=U->GetCombatPresentationSocket();
                VisibleShotOrigin=Socket.IsSet()&&!Socket->ContainsNaN()?Socket.GetValue():AtSite(*U);
            }
            if(Audio && !bRepair && Amount>0)
            {
                TOptional<FVector> Armor;
                if(bVisibleTo && Best->GetCombatArmor()>0 && VehicleKind(*Best).IsSet())
                    Armor=AtSite(*Best);
                Audio->CombatCue(bVisibleFrom,bVisibleTo,VisibleShotOrigin,Armor);
            }
            U->BoardCombatCooldown[I]=FMath::Max(.05,double(Effect.DelaySeconds));
            const FVector2D Aim=(BoardXY(*Best)-From).GetSafeNormal();
            if(!Aim.IsNearlyZero()){U->BoardCombatDirection=Aim;U->BoardCombatDirectionSeconds=.65;++U->BoardCombatPulse;
                if(!U->IsHidden()&&!IsSeatedFigure(U))U->SetActorTickEnabled(true);}
            if(bVisibleFrom&&!IsSeatedFigure(U)){
                const bool bKnownAim=bVisibleTo&&!Aim.IsNearlyZero();
                U->PlayUnitAction(bRepair,bKnownAim,bKnownAim?FMath::Atan2(Aim.Y,Aim.X):0.);
            }
            if(bVisibleTo&&!bRepair&&Best->BoardHealth.Active()&&!IsSeatedFigure(Best))Best->PlayUnitHit();
            if(bVisibleFrom||bVisibleTo)
            {
                const FVector CueFrom=bVisibleFrom?(VisibleShotOrigin.IsSet()?VisibleShotOrigin.GetValue():AtSite(*U)):FVector::ZeroVector;
                const FVector CueTo=bVisibleTo?AtSite(*Best):FVector::ZeroVector;
                FCShilnaCombatPresentation::Emit(GetWorld(),CueFrom,CueTo,bVisibleFrom,bVisibleTo,true,
                    FCShilnaCombatPresentation::ForAction(Card->Role,bRepair));
            }
            if(bAudit)
                UE_LOG(LogTemp,Display,TEXT("FRONTLINE_BOARD_COMBAT state=%s actor=%d target=%d hp_before100=%d hp_after100=%d armor_pct=%d garrison=%d effect=%d delay_ms=%d visible_from=%d visible_to=%d"),
                    bRepair?TEXT("repair"):TEXT("hit"),U->GetUnitId(),Best->GetUnitId(),Before,Best->BoardHealth.Current100,
                    Best->BoardHealth.ArmorPct,bGuard,static_cast<int32>(I),FMath::RoundToInt32(Effect.DelaySeconds*1000.),bVisibleFrom,bVisibleTo);
            if(!Best->BoardHealth.Active())Retired.Add(Best);
        }
    }
    for(AFCFullPortUnit* Lost:Retired)
    {
        if(!IsValid(Lost))continue;
        const int32 Id=Lost->GetUnitId();
        const bool bScore=Rules->CanRecordParityRemoval(Id)&&Rules->RecordParityRemoval(Id);
        RemoveCombatCasualty(Lost);
        if(bAudit)
            UE_LOG(LogTemp,Display,TEXT("FRONTLINE_BOARD_COMBAT state=retired target=%d score_queued=%d"),Id,bScore);
    }
    if(!Retired.IsEmpty())RefreshSelection();
}

bool AFCOverviewGameMode::CanRunShilnaCombat() const
{
    const auto* W=GetWorld();
    return UsesShilnaSourceCover()&&UsesSelectedParity()&&GetNetMode()==NM_Standalone&&W&&Rules&&
        FCBoardCombat::CanTick(Rules->IsMatchRunning(),bFullPortPaused||W->IsPaused(),!Rules->IsMatchRunning());
}
