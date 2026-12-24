#pragma once

#include "CoreMinimal.h"

class UFCFullPortRosterComponent;
class UFCObjectiveLoopComponent;
class UObject;
namespace FCMatch {struct Config;}

struct FFCFullPortSkirmishReport
{
    uint32 Decision = 0;
    int32 Requested = 0;
    int32 Accepted = 0;
    int32 FirstTokenId = 0;
    int32 FirstMarkerIndex = INDEX_NONE;
    int32 HumanColour = INDEX_NONE; // 0 = Amber, 1 = Teal.
    int32 DifficultyIndex = INDEX_NONE; // 0 Easy, 1 Normal, 2 Hard.
    bool bNativeQueuesMatch = false;
    bool bHumanQueuesUnchanged = false;
};

// An owned value for AFCOverviewGameMode, not a reflected actor or an authority of its own.
class FRONTLINEOVERVIEW_API FFCFullPortSkirmishAI
{
public:
    void ResetForNewMatch(uint64 InSeed = 0x46524f4e544c494eULL);
    void Advance(double DeltaSeconds, UFCFullPortRosterComponent* Roster,
                 UFCObjectiveLoopComponent* Rules, bool bGamePaused);
    const FFCFullPortSkirmishReport& GetLastReport() const { return LastReport; }
    bool HasPassedSmoke() const { return bSmokePassed; }

    // Role stays Player/Opponent even when the chosen Player colour is Teal.
    static void ResolvePresence(const UObject* WorldContext, bool bPlayerRole, bool bOpponentRole,
                                bool& bAmber, bool& bTeal);

private:
    friend class FFCSoloMatchFlowAudit;
    void AdvanceWithConfig(double DeltaSeconds,UFCFullPortRosterComponent* Roster,UFCObjectiveLoopComponent* Rules,
        bool bGamePaused,const FCMatch::Config* Config);
    TMap<int32, int32> ActiveAssignments; // UnitId -> authored zero-based ObjectiveIndex.
    FFCFullPortSkirmishReport LastReport;
    double Carry = 0.0;
    uint64 Seed = 0x46524f4e544c494eULL;
    uint32 NextDecision = 0;
    int32 ConfigKey = INDEX_NONE;
    bool bSmokeReported = false;
    bool bSmokePassed = false;
};

