#include "FCObjectiveLoopComponent.h"
#include "FCOverview.h"
#include "FCSoloTreasury.h"

namespace
{
namespace Score=fc::scoring_parity;
EFCObjectiveSide ToSide(fc_rules::Team T)
{
    return T==fc_rules::Team::Amber?EFCObjectiveSide::Amber:
           T==fc_rules::Team::Teal?EFCObjectiveSide::Teal:EFCObjectiveSide::None;
}
Score::Team ToScoreTeam(EFCObjectiveSide T)
{
    return T==EFCObjectiveSide::Amber?Score::Team::Amber:
           T==EFCObjectiveSide::Teal?Score::Team::Teal:Score::Team::None;
}
EFCObjectiveSide ToWinner(Score::Outcome O)
{
    return O==Score::Outcome::Amber?EFCObjectiveSide::Amber:
           O==Score::Outcome::Teal?EFCObjectiveSide::Teal:EFCObjectiveSide::None;
}
}
UFCObjectiveLoopComponent::UFCObjectiveLoopComponent()
{
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.bStartWithTickEnabled=false;
}
void UFCObjectiveLoopComponent::BeginPlay(){Super::BeginPlay();if(bAutoStart)StartMatch();}
bool UFCObjectiveLoopComponent::PrepareParityMatch(const Score::MatchOptions& Options,int32 ClaimSeconds)
{
    if(ParityOptions.IsSet()||State.phase()!=fc_rules::Phase::Ready||!Options.valid()||ClaimSeconds<1||ClaimSeconds>3600)return false;
    ParityOptions=Options;
    CaptureSeconds=ClaimSeconds;
    TimeLimit=static_cast<int32>(Options.minutes*60u);
    ScoreGoal=static_cast<int32>(Options.scoreLimit);
    bAutoStart=false;
    return true;
}
bool UFCObjectiveLoopComponent::ConfigureObjectiveIncome(TConstArrayView<int32> Rates)
{
    if(State.phase()!=fc_rules::Phase::Ready || Rates.Num()<1 || Rates.Num()>fc_rules::MaxObjectives)return false;
    for(int32 Rate:Rates)if(Rate<1||Rate>FCSoloTreasury::MaxAuthoredZoneIncome)return false;
    ObjectiveIncome.Reset(Rates.Num());
    for(int32 Rate:Rates)ObjectiveIncome.Add(Rate);
    ObjectiveCount=Rates.Num();
    return true;
}
int32 UFCObjectiveLoopComponent::GetObjectiveIncome(int32 I) const
{
    if(I<0||I>=ObjectiveCount)return 0;
    return ObjectiveIncome.IsValidIndex(I)?ObjectiveIncome[I]:FCSoloTreasury::ZoneIncome(I+1);
}
bool UFCObjectiveLoopComponent::StartMatch()
{
    const bool bParity=ParityOptions.IsSet();
    // In parity, legacy State tracks marker ownership only. Its limits cannot be reached in this match.
    const fc_rules::Rules R{ObjectiveCount,CaptureSeconds,bParity?86400:TimeLimit,bParity?10000000:ScoreGoal,bParity};
    if(!State.start(R))return false;
    if(bParity&&!ParityScore.start(ParityOptions.GetValue())){State.reset();return false;}
    ++Epoch; Carry=0; ActiveCount=R.objectives;QueuedParityRemoval.Reset();
    SetComponentTickEnabled(true);
    OnClockChanged.Broadcast(0,GetSecondsRemaining(),0,0);
    return true;
}
void UFCObjectiveLoopComponent::ResetMatch()
{
    ++Epoch;
    State.reset();ParityScore.reset();QueuedParityRemoval.Reset();
    Carry=0; ActiveCount=0; SetComponentTickEnabled(false);
}
bool UFCObjectiveLoopComponent::RegisterParityToken(int32 Id,EFCObjectiveSide Side,int32 Value)
{
    return ParityOptions.IsSet()&&Id>0&&Value>=0&&Value<=Score::MaxAward&&
        ParityScore.register_token({static_cast<Score::Id>(Id),ToScoreTeam(Side),static_cast<uint16>(Value),true});
}
bool UFCObjectiveLoopComponent::CanRecordParityRemoval(int32 Id)const
{
    return Id>0&&IsParityDestruction()&&IsMatchRunning()&&QueuedParityRemoval.Num()<static_cast<int32>(Score::MaxTokens)&&
        !QueuedParityRemoval.Contains(Id)&&ParityScore.token_is_present(static_cast<Score::Id>(Id));
}
bool UFCObjectiveLoopComponent::RecordParityRemoval(int32 Id)
{
    if(!CanRecordParityRemoval(Id))return false;
    QueuedParityRemoval.Add(Id);
    return true;
}
bool UFCObjectiveLoopComponent::SetObjectivePresence(int32 I,bool A,bool T){return State.presence(I,A,T);}
EFCObjectiveSide UFCObjectiveLoopComponent::GetOwnerOfObjective(int32 I)const
{
    if(IsParityDestruction())return EFCObjectiveSide::None; // No positional scoring in this variant.
    return GetBoardControlOwner(I);
}
EFCObjectiveSide UFCObjectiveLoopComponent::GetBoardControlOwner(int32 I)const
{
    const auto* P=State.point(I);
    return P?ToSide(P->owner):EFCObjectiveSide::None;
}
int32 UFCObjectiveLoopComponent::GetCaptureProgressSeconds(int32 I)const
{
    return IsParityDestruction()?0:GetBoardControlProgress(I);
}
int32 UFCObjectiveLoopComponent::GetBoardControlProgress(int32 I) const
{
    const auto* P=State.point(I);
    return P?P->captureElapsed:0;
}
int32 UFCObjectiveLoopComponent::GetAmberScore()const{return ParityOptions.IsSet()?static_cast<int32>(ParityScore.snapshot().amberScore):State.amber();}
int32 UFCObjectiveLoopComponent::GetTealScore()const{return ParityOptions.IsSet()?static_cast<int32>(ParityScore.snapshot().tealScore):State.teal();}
int32 UFCObjectiveLoopComponent::GetSecondsRemaining()const
{
    if(!ParityOptions.IsSet())return State.remaining();
    const auto& S=ParityScore.snapshot();
    return S.phase==Score::Phase::Ready?static_cast<int32>(ParityOptions->minutes*60u):static_cast<int32>(S.remaining);
}
bool UFCObjectiveLoopComponent::IsMatchRunning()const
{
    return ParityOptions.IsSet()?ParityScore.snapshot().phase==Score::Phase::Running:State.phase()==fc_rules::Phase::Running;
}
void UFCObjectiveLoopComponent::TickComponent(float Dt,ELevelTick Ty,FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt,Ty,Fn);
    const auto* Game=ParityOptions.IsSet()?Cast<AFCOverviewGameMode>(GetOwner()):nullptr;
    ConsumeGameTime(Game?Game->SoloSeconds(Dt):Dt);
}
void UFCObjectiveLoopComponent::ConsumeGameTime(double Dt)
{
    if(!FMath::IsFinite(Dt)||Dt<=0||!IsMatchRunning())return;
    Carry+=Dt;
    const uint64 Before=Epoch;
    for(int32 N=0;N<64&&Carry>=1.0&&IsMatchRunning();++N)
    {
        Carry-=1.0;
        if(ParityOptions.IsSet()&&OnBeforeParitySecond)OnBeforeParitySecond();
        if(Epoch!=Before||!IsValid(this)||!IsMatchRunning())return;
        const auto D=State.second();
        Score::Step Full;
        const bool bParity=ParityOptions.IsSet();
        if(bParity)
        {
            Score::SecondInput Input;
            Input.ordinal=ParityScore.snapshot().elapsed+1;
            for(int32 I=0;I<ActiveCount;++I)
            {
                const auto* P=State.point(I);
                if(!P)continue;
                const bool bFresh=(D.changedOwners&(uint32(1)<<I))!=0;
                const bool bOwnPresent=(P->owner==fc_rules::Team::Amber&&P->amberPresent)||(P->owner==fc_rules::Team::Teal&&P->tealPresent);
                Input.markers.push_back({static_cast<Score::Id>(I+1),ToScoreTeam(GetOwnerOfObjective(I)),static_cast<std::uint16_t>(GetObjectiveIncome(I)),
                                         P->amberPresent&&P->tealPresent,bOwnPresent&&!bFresh});
            }
            for(const int32 Id:QueuedParityRemoval)Input.removedTokens.push_back(static_cast<Score::Id>(Id));
            Full=ParityScore.advance(Input);
            if(Full.status!=Score::StepStatus::Applied)
            {
                SetComponentTickEnabled(false);
                UE_LOG(LogTemp,Error,TEXT("FRONTLINE_SCORING_ABORT at logical step %u"),Input.ordinal);
                return;
            }
            if(IsParityDestruction() && Full.firstRemovals>0)
                UE_LOG(LogTemp,Display,TEXT("FRONTLINE_BOARD_SCORE step=%u removed=%u amberGain=%llu tealGain=%llu amber=%d teal=%d"),
                    Input.ordinal,Full.firstRemovals,static_cast<unsigned long long>(Full.amberGain),
                    static_cast<unsigned long long>(Full.tealGain),GetAmberScore(),GetTealScore());
            QueuedParityRemoval.Reset();
        }
        if(!IsParityDestruction())
        {
            for(int32 I=0;I<ActiveCount;++I)
            {
                if((D.changedOwners&(uint32(1)<<I))!=0)OnObjectiveCaptured.Broadcast(I,GetOwnerOfObjective(I));
                if(Epoch!=Before||!IsValid(this))return;
            }
        }
        const int32 Elapsed=bParity?static_cast<int32>(ParityScore.snapshot().elapsed):State.elapsed();
        OnClockChanged.Broadcast(Elapsed,GetSecondsRemaining(),GetAmberScore(),GetTealScore());
        if(Epoch!=Before||!IsValid(this))return;
        if(bParity&&Full.endedThisSecond)
        {
            const auto S=ParityScore.snapshot();
            SetComponentTickEnabled(false);Carry=0;
            const auto Why=S.reason==Score::EndReason::ScoreLimit?EFCObjectiveFinish::ScoreGoal:EFCObjectiveFinish::TimeLimit;
            UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SCORING_ENDED outcome=%d reason=%d amber=%d teal=%d"),
                static_cast<int32>(S.outcome),static_cast<int32>(S.reason),GetAmberScore(),GetTealScore());
            OnMatchFinished.Broadcast(ToWinner(S.outcome),Why);
            return;
        }
        if(!bParity&&D.finished)
        {
            SetComponentTickEnabled(false);Carry=0;
            const auto Why=State.ending()==fc_rules::End::ScoreGoal?EFCObjectiveFinish::ScoreGoal:EFCObjectiveFinish::TimeLimit;
            OnMatchFinished.Broadcast(ToSide(State.winner()),Why);
            return;
        }
    }
}
