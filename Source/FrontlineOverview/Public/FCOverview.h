#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/HUD.h"
#include "GameFramework/GameModeBase.h"
#include "FCViewMath.h"
#include "FCFullPortSkirmishAI.h"
#include "FCMatchRuntimeDeck.h"
#include "FCSoloShopView.h"
#include "FCFieldOrders.h"
#include "FCSoloSpeed.h"
#include "FCOverview.generated.h"
class USpringArmComponent;
class UCameraComponent;
class UStaticMeshComponent;
enum class EFCObjectiveSide : uint8; enum class EFCFullPortSide : uint8;
namespace FCShilnaReserve {enum class State;}
class UFCObjectiveLoopComponent;
class UFCFullPortRosterComponent;
class AFCFullPortUnit;
class UFCMatchSession;
class UTexture2D;

UCLASS()
class FRONTLINEOVERVIEW_API AFCOverviewPawn : public APawn {
    GENERATED_BODY()
public:
    TSharedPtr<struct FFCMeadow> Meadow;
    AFCOverviewPawn();
    virtual void Tick(float DeltaSeconds) override;
    virtual void BeginPlay() override;
    virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;
    UFUNCTION(BlueprintPure, Category="Frontline|Overview") FString GetInspection() const;
    UFUNCTION(BlueprintCallable, Category="Frontline|Overview") void ResetOverview();
    UFUNCTION(BlueprintPure, Category="Frontline|Overview") bool IsHelpVisible() const { return bShowHelp; }
    void ToggleMatchHelp(){ bShowHelp=!bShowHelp; }
    bool IsShilnaSceneryView() const { return ShilnaSceneryFocus.IsSet(); }
private:
    UPROPERTY() TObjectPtr<USpringArmComponent> Arm;
    UPROPERTY() TObjectPtr<UCameraComponent> Lens;
    TWeakObjectPtr<UStaticMeshComponent> Selected;
    FCView::Pose View;
    TOptional<FVector> ShilnaSceneryFocus;
    bool bShowHelp=true, bMinimapDragging=false;
    float WheelDetailPoll=0.0f;
    int32 SmokeFrame=0;
    bool bArmed=false, bMouseOrbit=false, bFullPortCameraFocused=false;
    void ApplyPose();
    void Pick(const FVector& Origin, const FVector& Dir);
    void Smoke();
    void TickFullPortSmoke();
    int32 FullPortSmokeStage=0, FullPortSmokeWaitTicks=0;
    double FullPortSmokeDeadline=0.0;
    TWeakObjectPtr<AFCFullPortUnit> SmokeUnit;
    FVector FullPortSmokeOrigin=FVector::ZeroVector;
};

UCLASS()
class FRONTLINEOVERVIEW_API AFCOverviewHUD : public AHUD {
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
private:
    UPROPERTY(Transient) TObjectPtr<UTexture2D> ShilnaAtlasTexture;
    bool bShilnaAtlasAttempted=false;
};

UCLASS()
class FRONTLINEOVERVIEW_API AFCOverviewGameMode : public AGameModeBase {
    GENERATED_BODY()
public:
    AFCOverviewGameMode();
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void InitGame(const FString& MapName,const FString& Options,FString& ErrorMessage) override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    UFCFullPortRosterComponent* GetFullPortRoster() const { return FullPortRoster.Get(); }
    bool IsAtnya() const { return bAtnya; }
    bool IsShilnaCompact() const { return bShilnaCompact; }
    bool IsShilnaScaled() const { return bShilnaScaled; }
    bool UsesShilnaSourceCover() const { return bShilnaPlus; }
    bool IsShilnaRev2() const { return bShilnaRev2; }
    bool UsesReadableShilnaUnits() const { return bShilnaRev2||bShilnaPlus; }
    bool TraceShilnaTerrain(const FVector& Start,const FVector& End,FVector& OutPoint) const;
    bool SampleShilnaTerrain(double X,double Y,double& OutZ) const;
    int32 GetRegisteredFullPortObjectiveCount() const;
    int32 GetExpectedFullPortObjectiveCount() const;
    bool UsesShilnaAuthoredObjectiveAreas() const { return bShilnaPlus&&UsesSelectedParity(); }
    bool ContainsFullPortGoal(int32 I,const FVector& Location) const;
    TConstArrayView<FVector> GetSoloMapMarkerOutline(int32 I) const;
    bool ProbeFullPortPresenceRoundTrip();
    void ToggleFullPortPause();
    bool ConfirmSelectedReady();
    bool CanConfirmSoloReady() const;
    bool IsSoloDeploymentPhase() const;
    bool AllowsSoloBoardOrders() const;
    bool DeploySelectedReserve();
    int32 ReserveGroup() const { return ParityConfig.IsSet()?ParityConfig->DeckGroup:INDEX_NONE; }
    int32 ReadyAircraft(int32 Id) const { return SoloAirfield.Count(Id); }
    int32 ReadyAircraftTotal() const { return SoloAirfield.Total(); }
    bool LaunchAircraft(int32 Id);
    bool PurchaseSoloShopCard(int32 Local);
    int32 GetSoloIncludedTransportLocal(int32 Rider) const;
    TArray<int32> GetSoloInfantryTransportChoices(int32 Rider) const;
    bool PurchaseSoloInfantryBundle(int32 Rider,int32 Carrier=INDEX_NONE);
    bool SetSoloReserveEntry(int32 Entry);
    int32 GetSoloReserveEntry() const;
    int32 GetSoloReserveEntryCount() const;
    FText GetSoloReserveEntryLabel(int32 Entry) const;
    bool CanSetSoloReserveEntry(int32 Entry) const;
    bool UsesCapturedShilnaEntrances() const;
    bool CanUseShilnaReinforcementEntry(EFCFullPortSide Side,int32 Entry) const;
    bool PurchaseSoloQuickSlot(int32 Slot);
    std::optional<FCSoloShop::View> GetSoloShopView() const;
    std::optional<FCSoloShop::Tile> GetSoloShopTile(int32 Local) const;
    bool IsSoloShopAvailable() const;
    int32 GetSoloShopBalance() const;
    int32 GetSoloShopIncome() const;
    FString GetSoloShopCardLabel(int32 Local) const;
    bool CanCycleSoloSpeed() const;
    bool CanRunShilnaCombat() const;
    void CycleSoloSpeed();
    FString SoloSpeedLabel() const;
    double SoloSeconds(double Delta) const;
    bool UsesSelectedParity() const { return ParityConfig.IsSet(); }
    bool HasPassedFullPortAISmoke() const { return SkirmishAI.HasPassedSmoke(); }
    UFUNCTION(BlueprintPure, Category="Frontline|Objectives") FString GetScoreboard() const;
    FString GetNextReservePreview() const;
    FCMatch::World GetSoloMap() const { return ParityConfig.IsSet()?ParityConfig->Map:FCMatch::World::AlderQuay; }
    EFCObjectiveSide GetSoloMapMarkerOwner(int32 I) const;
    bool IsSoloMapMarkerContested(int32 I) const;
    int32 GetSoloMapMarkerProgress(int32 I) const;
    FString GetSoloMapMarkerCaption(int32 I) const;
    bool GetSoloMapMarkerGeometry(int32 I,FVector& Center,float& Radius) const;
    UFUNCTION(BlueprintPure, Category="Frontline|Objectives") FString GetObjectiveLegend() const;
    void CycleObjective(int32 Index);
    void RestartObjectives();
    bool ProbeObjectives();
private:
    UPROPERTY(VisibleAnywhere, Category="Frontline|Objectives") TObjectPtr<UFCObjectiveLoopComponent> Rules;
    UPROPERTY(VisibleAnywhere, Category="Frontline|FullPort") TObjectPtr<UFCFullPortRosterComponent> FullPortRoster;
    bool bShilnaCompact=false;
    bool bShilnaScaled=false;
    bool bShilnaRev2=false;
    bool bShilnaPlus=false;
    bool bAtnya=false;
    mutable TWeakObjectPtr<UStaticMeshComponent> ShilnaGround;
    // A transient or invalid relief component must not rescan the entire level per height sample.
    // Lives on this game mode only; streamed-in/re-registered ground is retried in real time.
    mutable double NextReliefBindAttempt=0.;
    mutable FName LastReliefBindIssue=NAME_None;
    static constexpr int32 MaxBoardObjectives=15;
    TWeakObjectPtr<AActor> FullPortGoals[MaxBoardObjectives];
    float FullPortGoalRadii[MaxBoardObjectives]={600.f,600.f,600.f};
    double ShilnaGoalGroundZ[MaxBoardObjectives]={};
    TArray<FVector> ShilnaObjectiveOutlines[MaxBoardObjectives];
    bool InstallShilnaObjectiveAreas();
    int32 CountFullPortGoalPresence(int32 I,EFCFullPortSide Side,bool bControlOnly) const;
    float FullPortPoll=0.f;
    FCSoloSpeed::Clock SoloClock;
    bool bFullPortPaused=false;
    FFCFullPortSkirmishAI SkirmishAI;
    TOptional<FCMatch::Config> ParityConfig;
    FCMatch::RuntimeDeck SelectedDeck;
    TArray<int32> BoardCardAwards;
    FCSoloTreasury::State SoloTreasury;
    bool bSoloTreasuryReady=false;
    int32 SoloReserveEntry=1;
    int32 SoloCapturedReserveEntry=INDEX_NONE; // Runtime-only explicit battlefield choice, separate from deployment lanes.
    int32 GetChosenShilnaReinforcementEntry(bool bCheckLive) const;
    FCShilnaReserve::State GetShilnaReserveStatus(EFCFullPortSide Side,int32 Entry,bool bCheckLive) const;
    TMap<int32,FString> SoloShopLabels;
    FCMenu::Items SoloShopCards;
    FCFieldOrders::Airfield SoloAirfield;
    bool bRivalDeployed=false;
    void BuyRivalOpening();
    friend class FFCSoloShopRuntimeAudit;
    friend class FFCSoloSeatRuntimeAudit;
    friend class FFCSoloMatchFlowAudit;
#if !UE_BUILD_SHIPPING
    friend class FFCShilnaCombatLiveProof;
#endif
    bool ConfirmSelectedReadyWithSession(UFCMatchSession* Session);
    bool PrepareSoloTreasury(FCSoloTreasury::State& Candidate);
    void AdvanceSoloTreasury(float Dt);
    void TryRivalReserve();
    bool IsSoloIncludedCarrierAvailable(FCSoloTreasury::Side Shelf,int32 Rider,int32 Carrier) const;
    bool DeploySoloIncludedPair(int32 Group,int32 Rider,int32 Carrier,EFCFullPortSide Side,
        int32 Entry,bool bCapturedEntry,TFunctionRef<bool(AFCFullPortUnit*)> PrepareRider);
    int32 RivalReserveClock=0,RivalReserveCursor=0,RivalReserveMillis=0;
    double TreasuryFractionMillis=0.0;
    bool RegisterBoardToken(AFCFullPortUnit* Token,EFCObjectiveSide Side);
    int32 NeutralContestSeconds[MaxBoardObjectives]={};
    int32 NeutralContestLoser[MaxBoardObjectives]={-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1};
    bool bParityRequested=false;
    void ResolveNeutralContestSecond();
    bool RefreshFullPortPresence();
    void RefreshSoloBoardPresentation();
    uint8 DemoPresence[MaxBoardObjectives]={};
public:
    virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
};
