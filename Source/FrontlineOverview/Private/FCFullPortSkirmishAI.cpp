#include "FCFullPortSkirmishAI.h"

#include "FCAIBindingPolicy.h"
#include "FCShilnaForestRuntime.h"
#include "FCFullPortUnits.h"
#include "FCLocalSession.h"
#include "FCObjectiveLoopComponent.h"
#include "Containers/StringConv.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/Package.h"

namespace
{
constexpr EFCFullPortSide AIRole = EFCFullPortSide::Opponent;
constexpr EFCFullPortSide HumanRole = EFCFullPortSide::Player;
const FName ObjectiveTag(TEXT("Frontline.Objective"));
const FName PatternTag(TEXT("Frontline.Objective.AI.PatternStep"));

const FCMatch::Config* LocalConfig(const UObject* Context)
{
    const auto* World = Context ? Context->GetWorld() : nullptr;
    if (!World || !World->IsGameWorld() || World->GetNetMode() != NM_Standalone) return nullptr;
    const auto* Session = UFCMatchSession::Find(Context);
    const auto* Config = Session ? Session->GetActive() : nullptr;
    if (!Config || !FCMatch::Valid(*Config)) return nullptr;

    // Ignore config carried across a different destination or an incidental editor world.
    const FString Map = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
    const FTCHARToUTF8 MapUTF8(*Map);
    const std::string_view Package(MapUTF8.Get(), MapUTF8.Length());
    return Package == FCMatch::Worlds[FCMatch::Index(Config->Map)].Package ? Config : nullptr;
}

int32 ContextKey(const FCMatch::Config& Config)
{
    return FCMatch::Index(Config.Map) | (FCMatch::Index(Config.Human) << 4) |
           (FCMatch::Index(Config.AI) << 8) | (FCMatch::Index(Config.Rule) << 12);
}

struct FAuthoredMarker
{
    TWeakObjectPtr<ATargetPoint> Actor;
    float Radius = 0.0f;
    bool bPatternStep = false;
};

bool GetRadius(const ATargetPoint& Actor, float& OutRadius)
{
    static const FString Prefix(TEXT("Frontline.Objective.RadiusCm."));
    bool bFound = false;
    for (const FName Tag : Actor.Tags)
    {
        const FString Text = Tag.ToString();
        if (!Text.StartsWith(Prefix, ESearchCase::CaseSensitive)) continue;
        if (bFound) return false;
        const FString Tail = Text.RightChop(Prefix.Len());
        if (Tail.IsEmpty() || Tail.Len() > 5) return false;
        int32 Value = 0;
        for (const auto C : Tail)
        {
            if (C < TEXT('0') || C > TEXT('9')) return false;
            Value = Value * 10 + (C - TEXT('0'));
        }
        if (Value < 20 || Value > 10000) return false;
        OutRadius = static_cast<float>(Value);
        bFound = true;
    }
    return bFound;
}

TArray<FAuthoredMarker> ReadMarkers(UWorld& World, int32 Count)
{
    TArray<FAuthoredMarker> Markers;
    Markers.SetNum(Count);
    TArray<int32> Mentions;
    Mentions.Init(0, Count);
    TArray<FName> IndexTags;
    IndexTags.Reserve(Count);
    for (int32 I = 0; I < Count; ++I)
        IndexTags.Add(FName(*FString::Printf(TEXT("Frontline.Objective.Index.%d"), I)));

    for (TActorIterator<ATargetPoint> It(&World); It; ++It)
    {
        ATargetPoint* Point = *It;
        if (!IsValid(Point) || !Point->ActorHasTag(ObjectiveTag)) continue;
        int32 Index = INDEX_NONE;
        bool bSingleIndex = true;
        for (int32 I = 0; I < Count; ++I)
        {
            if (!Point->ActorHasTag(IndexTags[I])) continue;
            ++Mentions[I];
            if (Index != INDEX_NONE) bSingleIndex = false;
            Index = I;
        }
        if (Index == INDEX_NONE || !bSingleIndex || Point->GetActorLocation().ContainsNaN()) continue;
        float Radius = 0.0f;
        if (!GetRadius(*Point, Radius)) continue;
        Markers[Index] = {TWeakObjectPtr<ATargetPoint>(Point), Radius, Point->ActorHasTag(PatternTag)};
    }

    // Refuse stale or ambiguous ObjectiveIndex definitions instead of picking an actor by iterator order.
    for (int32 I = 0; I < Count; ++I)
        if (Mentions[I] != 1) Markers[I] = FAuthoredMarker{};
    return Markers;
}

bool Available(const FAuthoredMarker& Entry, int32 Index, UFCFullPortRosterComponent& Roster,
               UFCObjectiveLoopComponent& Rules)
{
    const auto* Point = Entry.Actor.Get();
    if (!IsValid(Point) || Point->GetWorld() != Roster.GetWorld() ||
        Rules.GetOwnerOfObjective(Index) != EFCObjectiveSide::None) return false;
    const FVector Center = Point->GetActorLocation();
    return !Center.ContainsNaN() && (Rules.IsParityDestruction() || FCShilnaForestRuntime::CountKnownPlayerUnits(Roster, Center, Entry.Radius) == 0) &&
           Roster.CountSideInRadius(AIRole, Center, Entry.Radius) == 0;
}

using FQueue = FCFullPortOrder::Queue;
TMap<int32, FQueue> SnapshotPlayerQueues(const UFCFullPortRosterComponent& Roster)
{
    TMap<int32, FQueue> Queues;
    for (const auto* Unit : Roster.GetSideUnits(HumanRole))
        if (IsValid(Unit)) Queues.Add(Unit->GetUnitId(), Unit->GetMoveQueue());
    return Queues;
}

bool SameQueues(const TMap<int32, FQueue>& A, const TMap<int32, FQueue>& B)
{
    if (A.Num() != B.Num()) return false;
    for (const auto& Pair : A)
    {
        const auto* Other = B.Find(Pair.Key);
        if (!Other || Pair.Value.Count != Other->Count || Pair.Value.Following != Other->Following) return false;
        for (std::size_t I = 0; I < Pair.Value.Count; ++I)
        {
            const auto& Item = Pair.Value.Items[I];
            const auto& Ref = Other->Items[I];
            if (Item.Travel != Ref.Travel || Item.Pos.X != Ref.Pos.X || Item.Pos.Y != Ref.Pos.Y) return false;
        }
    }
    return true;
}
} // namespace

void FFCFullPortSkirmishAI::ResetForNewMatch(uint64 InSeed)
{
    Seed = InSeed;
    ActiveAssignments.Reset();
    LastReport = {};
    Carry = 0.0;
    NextDecision = 0;
    ConfigKey = INDEX_NONE;
    bSmokeReported = false;
    bSmokePassed = false;
}

void FFCFullPortSkirmishAI::ResolvePresence(const UObject* WorldContext, bool bPlayerRole, bool bOpponentRole,
                                          bool& bAmber, bool& bTeal)
{
    const auto* Config = LocalConfig(WorldContext);
    const auto Human = Config ? Config->Human : FCMatch::Side::Amber;
    const auto Presence = fc::board_ai::ue_binding::ToObjectivePresence(Human, bPlayerRole, bOpponentRole);
    bAmber = Presence.amber;
    bTeal = Presence.teal;
}

void FFCFullPortSkirmishAI::Advance(double DeltaSeconds, UFCFullPortRosterComponent* Roster,
                                  UFCObjectiveLoopComponent* Rules, bool bGamePaused)
{
    if(!IsInGameThread()||!IsValid(Roster))return;
    AdvanceWithConfig(DeltaSeconds,Roster,Rules,bGamePaused,LocalConfig(Roster));
}

void FFCFullPortSkirmishAI::AdvanceWithConfig(double DeltaSeconds,UFCFullPortRosterComponent* Roster,
    UFCObjectiveLoopComponent* Rules,bool bGamePaused,const FCMatch::Config* Config)
{
    if (!IsInGameThread() || !IsValid(Roster) || !IsValid(Rules)) return;
    UWorld* World = Roster->GetWorld();
    if (!World || !World->IsGameWorld() || World->GetNetMode()!=NM_Standalone || Rules->GetWorld() != World || !IsValid(Roster->GetOwner()) ||
        !Roster->GetOwner()->HasAuthority() || !Roster->IsScenarioActive() || !Rules->IsMatchRunning() ||
        bGamePaused || UGameplayStatics::IsGamePaused(World) || !FMath::IsFinite(DeltaSeconds) ||
        DeltaSeconds <= 0.0) return;

    if (!Config||!FCMatch::Valid(*Config)) return;
    const auto Policy = fc::board_ai::ue_binding::Select(*Config);
    if (!Policy.valid) return;
    const int32 ThisConfig = ContextKey(*Config);
    if (ConfigKey != ThisConfig)
    {
        const uint64 CurrentSeed = Seed;
        ResetForNewMatch(CurrentSeed);
        ConfigKey = ThisConfig;
    }
    Carry += DeltaSeconds;
    if (Carry < Policy.intervalSeconds) return;
    // Never queue several decisions to "catch up" after a loading stall.
    Carry = 0.0;

    const int32 Count = FMath::Clamp(Rules->ObjectiveCount, 1, 32);
    const auto Markers = ReadMarkers(*World, Count);
    const auto Units = Roster->GetSideUnits(AIRole);
    namespace AI = fc::board_ai;
    AI::TurnInput Input;
    Input.seed = Seed;
    Input.turn = NextDecision++;
    Input.difficulty = Policy.difficulty;
    Input.rule = Policy.rule;
    Input.maxActions = static_cast<uint8>(Policy.maxActions);

    for (int32 I = 0; I < Count; ++I)
    {
        const auto& Marker = Markers[I];
        if (!Marker.Actor.IsValid()) continue;
        const bool bOpen = Available(Marker, I, *Roster, *Rules);
        Input.markers.push_back({static_cast<AI::Id>(I + 1), 0,
            bOpen ? AI::MarkerState::Open : AI::MarkerState::Reserved, 1, Marker.bPatternStep});
    }
    // This integration is for existing roster units only; no symbolic arrival lanes/options are fed in.
    TMap<int32, TWeakObjectPtr<AFCFullPortUnit>> ById;
    TMap<int32, int32> Retain;
    for (auto* Unit : Units)
    {
        if (!IsValid(Unit) || Unit->IsFieldDepot() || Unit->GetSide() != AIRole || Unit->GetUnitId() <= 0) continue;
        const int32 Id = Unit->GetUnitId();
        ById.Add(Id, TWeakObjectPtr<AFCFullPortUnit>(Unit));
        const int32* Existing = ActiveAssignments.Find(Id);
        AI::Id Marker = 0;
        const bool bReady = !Unit->HasMoveOrder() && !Unit->IsMovementBlocked();
        if (Existing && Unit->HasMoveOrder() && !Unit->IsMovementBlocked() &&
            Markers.IsValidIndex(*Existing) && Markers[*Existing].Actor.IsValid())
        {
            Retain.Add(Id, *Existing);
            Marker = static_cast<AI::Id>(*Existing + 1);
        }
        Input.tokens.push_back({static_cast<AI::Id>(Id), 0, Marker, bReady});
    }
    ActiveAssignments = MoveTemp(Retain);

    const auto Plan = AI::PlanTurn(Input);
    LastReport = {};
    LastReport.Decision = Input.turn;
    LastReport.HumanColour = FCMatch::Index(Config->Human);
    LastReport.DifficultyIndex = FCMatch::AIDifficultyIndex(Config->AI);
    LastReport.bNativeQueuesMatch = true;
    if (Plan.status != AI::PlanStatus::Ok) return;

    const bool bSmoke = FParse::Param(FCommandLine::Get(), TEXT("FCFullPortAISmoke"));
    const auto Before = SnapshotPlayerQueues(*Roster);
    for (const auto& Action : Plan.actions)
    {
        if (Action.kind != AI::ActionKind::AssignMarker) continue;
        ++LastReport.Requested;
        if (Action.markerId == 0 || Action.markerId > static_cast<AI::Id>(Count)) continue;
        const int32 Index = static_cast<int32>(Action.markerId - 1);
        const int32 Id = static_cast<int32>(Action.tokenId);
        const auto* Ptr = ById.Find(Id);
        auto* Unit = Ptr ? Ptr->Get() : nullptr;
        auto* Point = Markers[Index].Actor.Get();
        if (!IsValid(Unit) || !IsValid(Point) || Unit->GetSide() != AIRole ||
            Unit->HasMoveOrder() || Unit->IsMovementBlocked() || !Rules->IsMatchRunning() ||
            !Available(Markers[Index], Index, *Roster, *Rules)) continue;

        const FVector Center = Point->GetActorLocation();
        TArray<AFCFullPortUnit*> Group;
        Group.Add(Unit);
        if (Roster->IssueSideMove(AIRole, Group, FVector2D(Center.X, Center.Y), false, false) != 1) continue;

        ActiveAssignments.Add(Id, Index);
        ++LastReport.Accepted;
        const auto& Queue = Unit->GetMoveQueue();
        LastReport.bNativeQueuesMatch &= Queue.Count == 1 && Queue.Items[0].Travel == FCFullPortOrder::Pace::Move &&
            FMath::IsNearlyEqual(Queue.Items[0].Pos.X, Center.X, 0.5) &&
            FMath::IsNearlyEqual(Queue.Items[0].Pos.Y, Center.Y, 0.5);
        if (LastReport.FirstTokenId == 0)
        {
            LastReport.FirstTokenId = Id;
            LastReport.FirstMarkerIndex = Index;
        }
    }
    LastReport.bHumanQueuesUnchanged = SameQueues(Before, SnapshotPlayerQueues(*Roster));

    if (bSmoke && !bSmokeReported && LastReport.Requested > 0)
    {
        bSmokeReported = true;
        bSmokePassed = LastReport.Accepted == LastReport.Requested &&
            LastReport.bNativeQueuesMatch && LastReport.bHumanQueuesUnchanged;
        UE_LOG(LogTemp, Display,
            TEXT("FRONTLINE_SKIRMISH_AI_ENGINE_%s human=%d difficulty=%d requested=%d accepted=%d token=%d marker=%d"),
            bSmokePassed ? TEXT("PASS") : TEXT("FAIL"), LastReport.HumanColour, LastReport.DifficultyIndex,
            LastReport.Requested, LastReport.Accepted, LastReport.FirstTokenId, LastReport.FirstMarkerIndex);
    }
}
