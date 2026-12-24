#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FCObjectiveRules.h"
#include "scoring_parity.hpp"
#include "Templates/Function.h"
#include "FCObjectiveLoopComponent.generated.h"

UENUM(BlueprintType)
enum class EFCObjectiveSide : uint8 { None, Amber, Teal };
UENUM(BlueprintType)
enum class EFCObjectiveFinish : uint8 { None, ScoreGoal, TimeLimit };

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FFCRulesTick, int32, Elapsed, int32, Remaining, int32, AmberScore, int32, TealScore);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFCRulesFlip, int32, ObjectiveIndex, EFCObjectiveSide, NewOwner);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFCRulesEnd, EFCObjectiveSide, Winner, EFCObjectiveFinish, Reason);

// A game-only clock, not a network authority or save format.
UCLASS(ClassGroup=(Frontline), meta=(BlueprintSpawnableComponent))
class FRONTLINEOVERVIEW_API UFCObjectiveLoopComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UFCObjectiveLoopComponent();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Frontline|Objectives") bool bAutoStart = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Frontline|Objectives", meta=(ClampMin="1",ClampMax="32")) int32 ObjectiveCount = 3;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Frontline|Objectives", meta=(ClampMin="1",ClampMax="3600")) int32 CaptureSeconds = 3;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Frontline|Objectives", meta=(ClampMin="1",ClampMax="86400")) int32 TimeLimit = 180;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Frontline|Objectives", meta=(ClampMin="1",ClampMax="10000000")) int32 ScoreGoal = 100;
    UPROPERTY(BlueprintAssignable, Category="Frontline|Objectives") FFCRulesTick OnClockChanged;
    UPROPERTY(BlueprintAssignable, Category="Frontline|Objectives") FFCRulesFlip OnObjectiveCaptured;
    UPROPERTY(BlueprintAssignable, Category="Frontline|Objectives") FFCRulesEnd OnMatchFinished;
    bool PrepareParityMatch(const fc::scoring_parity::MatchOptions& Options,int32 ClaimSeconds);
    bool ConfigureObjectiveIncome(TConstArrayView<int32> Rates);
    int32 GetObjectiveIncome(int32 I) const;
    const fc::scoring_parity::MatchOptions* GetParityOptions() const { return ParityOptions.IsSet()?&ParityOptions.GetValue():nullptr; }
    bool IsParityReady() const { return ParityOptions.IsSet()&&ParityScore.snapshot().phase==fc::scoring_parity::Phase::Ready; }
    bool IsParityDestruction() const { return ParityOptions.IsSet()&&ParityOptions.GetValue().mode==fc::scoring_parity::Mode::Destruction; }
    bool RegisterParityToken(int32 Id,EFCObjectiveSide Side,int32 Value);
    bool CanRecordParityRemoval(int32 Id) const;
    bool RecordParityRemoval(int32 Id);
    void SetBeforeParitySecond(TFunction<void()> Callback) { OnBeforeParitySecond=MoveTemp(Callback); }
    UFUNCTION(BlueprintCallable, Category="Frontline|Objectives") bool StartMatch();
    UFUNCTION(BlueprintCallable, Category="Frontline|Objectives") void ResetMatch();
    UFUNCTION(BlueprintCallable, Category="Frontline|Objectives") bool SetObjectivePresence(int32 ObjectiveIndex, bool bAmber, bool bTeal);

    UFUNCTION(BlueprintPure, Category="Frontline|Objectives") EFCObjectiveSide GetOwnerOfObjective(int32 ObjectiveIndex) const;
    EFCObjectiveSide GetBoardControlOwner(int32 ObjectiveIndex) const;
    int32 GetBoardControlProgress(int32 ObjectiveIndex) const;
    UFUNCTION(BlueprintPure, Category="Frontline|Objectives") int32 GetCaptureProgressSeconds(int32 ObjectiveIndex) const;
    UFUNCTION(BlueprintPure, Category="Frontline|Objectives") int32 GetAmberScore() const;
    UFUNCTION(BlueprintPure, Category="Frontline|Objectives") int32 GetTealScore() const;
    UFUNCTION(BlueprintPure, Category="Frontline|Objectives") int32 GetSecondsRemaining() const;
    UFUNCTION(BlueprintPure, Category="Frontline|Objectives") bool IsMatchRunning() const;

    // Read the same logical clock used by OnClockChanged, only after the final step.
    int32 FinishedSeconds() const
    {
        if(ParityOptions.IsSet())
        {
            const auto& Final = ParityScore.snapshot();
            return Final.phase==fc::scoring_parity::Phase::Finished ? static_cast<int32>(Final.elapsed) : INDEX_NONE;
        }
        return State.phase()==fc_rules::Phase::Finished ? State.elapsed() : INDEX_NONE;
    }

    bool TryFinalLosses(int32& OutAmber, int32& OutTeal) const
    {
        unsigned A=0, T=0;
        if(!IsParityDestruction() || !ParityScore.final_losses(A,T)) return false;
        OutAmber=static_cast<int32>(A);
        OutTeal=static_cast<int32>(T);
        return true;
    }

    bool TryFinalOwnership(int32& OutAmber, int32& OutTeal) const
    {
        if(FinishedSeconds()<=0 || IsParityDestruction() || ActiveCount<=0) return false;
        int32 AmberCount=0, TealCount=0;
        for(int32 I=0; I<ActiveCount; ++I)
        {
            if(!State.point(I)) return false;
            const auto Side=GetOwnerOfObjective(I);
            if(Side==EFCObjectiveSide::Amber) ++AmberCount;
            else if(Side==EFCObjectiveSide::Teal) ++TealCount;
        }
        OutAmber=AmberCount;
        OutTeal=TealCount;
        return true;
    }
protected:
    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFn) override;
private:
    friend class FFCObjectiveRulesAdapterSmoke;
    friend class FFCSoloMatchFlowAudit;
    friend class FFCShilnaMatchEndProbe;
#if !UE_BUILD_SHIPPING
    friend class FFCShilnaCombatLiveProof;
#endif
    void ConsumeGameTime(double Delta);
    fc_rules::Match State;
    TOptional<fc::scoring_parity::MatchOptions> ParityOptions;
    fc::scoring_parity::Match ParityScore;
    TArray<int32> QueuedParityRemoval;
    TArray<int32> ObjectiveIncome;
    TFunction<void()> OnBeforeParitySecond;
    double Carry = 0.0;
    int32 ActiveCount = 0;
    uint64 Epoch = 0;
};
