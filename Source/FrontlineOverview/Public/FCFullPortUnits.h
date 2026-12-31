#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "UObject/SoftObjectPtr.h"
#include "FCFullPortOrders.h"
#include "FCFlight.h"
#include "FCUnitMotion.h"
#include "FCRustCosmeticMotion.h"
#include "FCBoardTravelArt.h"
#include "FCShilnaFootMotion.h"
#include "FCShilnaVehicleMotion.h"
#include "FCShilnaGroundVehiclePacing.h"
#include "FCShilnaDrivingRecovery.h"
#include <functional>
#include "FCSoloTokenSeats.h"
#include "FCBoardCombatRules.h"
#include "FCFullPortUnits.generated.h"
namespace FCMatch { class RuntimeDeck; }
class AHUD;
class APlayerController;
class UFCObjectiveLoopComponent;
class UMaterialInstanceDynamic;
struct FCVehicleWreckArt;
class USceneComponent;
class USphereComponent;
class UInstancedStaticMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EFCFullPortSide : uint8 { Player, Opponent };

UENUM(BlueprintType)
enum class EFCFullPortRole : uint8 { Scout, Guard, Carrier };

UENUM(BlueprintType)
enum class EFCFullPortFormation : uint8 { Grid, Row, Column };

enum class EFCFullPortInput : uint8 { Idle, SelectedOrDragging, InspectScene };
namespace FCOverviewMap { struct Rect; }

UCLASS(BlueprintType)
class FRONTLINEOVERVIEW_API AFCFullPortUnit : public AActor
{
    GENERATED_BODY()
public:
    AFCFullPortUnit();
    virtual void Tick(float DeltaSeconds) override;
    void Configure(int32 InId, EFCFullPortSide InSide, EFCFullPortRole InRole, UStaticMesh* ImportedMesh);
    bool IssueMove(FVector2D Target, FCFullPortOrder::Pace Pace, bool bAppend, FCFullPortOrder::Bounds Bounds,const FCFullPortOrder::Point* FormationCenter=nullptr,const std::function<bool(FCFullPortOrder::Point)>& Free={});
    void BindBoardCard(int32 LocalId,int32 Group=INDEX_NONE) // Stable source identity; not live combat stats.
    {
        if(BoardCardId==INDEX_NONE){BoardCardId=LocalId;BoardCardGroup=Group;InitializeBoardCombat();}
    }
    void ConfigureFieldDepot();
    bool IsFieldDepot() const { return bFieldDepot; }
    int32 GetBoardCardId() const { return BoardCardId; }
    int32 GetBoardCardGroup() const { return BoardCardGroup; }
    bool IsIncludedTransportCompanion() const { return bIncludedTransportCompanion; }
    UFUNCTION(BlueprintCallable, Category="Frontline|Visuals") bool ApplyRustUnitAppearance(int32 Group,int32 LocalCard);
    UFUNCTION(BlueprintPure, Category="Frontline|Visuals") FString GetRustVisualPath() const { return RustVisualPath; }
    void Halt();
    void SetSelected(bool bValue);
    void SetSimulationPaused(bool bValue) { bSimulationPaused = bValue; }
    UFUNCTION(BlueprintPure, Category="Frontline|Units") int32 GetUnitId() const { return UnitId; }
    UFUNCTION(BlueprintPure, Category="Frontline|Units") EFCFullPortSide GetSide() const { return Side; }
    UFUNCTION(BlueprintPure, Category="Frontline|Units") EFCFullPortRole GetRole() const { return Role; }
    UFUNCTION(BlueprintPure, Category="Frontline|Units") bool HasMoveOrder() const { return Moves.Count != 0; }
    UFUNCTION(BlueprintPure, Category="Frontline|Units") bool IsMovementBlocked() const { return bBlocked; }
    UFUNCTION(BlueprintPure, Category="Frontline|Units") bool IsSelected() const { return bSelected; }
    bool HasNativeFootParts() const { return bRustFootPartsLoaded; }
    bool HasNativeRotorParts() const { return bRustRotorPartsLoaded; }
    TOptional<FVector> GetCombatPresentationSocket() const; // Cosmetic only; never used by damage/targeting.
    int32 GetCosmeticInfantryCount() const { return CosmeticSquadCount; } // Rendered people, not a gameplay stat.
    int32 GetNativeDecorativeWheelCount() const { return DecorativeWheels.Num(); }
    bool HasCameraDependentArt() const { return CascadeSlot>=0 || DecorativeWheels.Num()>0 || ShilnaDriveWheels.Num()>0 || CosmeticSquadCount>0; }
    void ApplyDecorativeDetailFromView(double Distance,bool bReduced);
    FVector GetSelectionAnchor() const;
    FTransform GetDeploymentMeshTransform(const UStaticMeshComponent& Component) const;
    bool IntersectShilnaCombatPresentation(FVector Origin,FVector Ray,double& OutDistance) const;
    void ConfigureShilnaPresentation(double PlaneZ);
    void RefreshShilnaPresentation(bool bForce=true);
    double GetShilnaGroundVisualOffset() const { return ShilnaGroundVisualOffset; }
    const FCFullPortOrder::Queue& GetMoveQueue() const { return Moves; }
    bool HasCombatStats() const { return BoardHealth.Exists(); }
    int32 GetCombatHP() const { return BoardHealth.DisplayHP(); }
    int32 GetMaxCombatHP() const { return BoardHealth.DisplayMax(); }
    int32 GetCombatArmor() const { return BoardHealth.ArmorPct; }
    TOptional<FVector2D> GetCombatPresentationDirection() const;
    // Visual-only events. LAN puppets are driven externally and must stay unticked.
    void PlayUnitAction(bool bService,bool bHasAim,double YawRadians);
    void PlayUnitHit();
    uint32 GetCombatPresentationPulse() const { return BoardCombatPulse; }
private:
    bool bFieldDepot=false;
    friend class UFCFullPortRosterComponent;
    friend class UFCShilnaCombatPresentationSubsystem;
    double NextTrail=0.,TrailDistance=0.;
#if !UE_BUILD_SHIPPING
    friend class FFCShilnaCombatLiveProof;
#endif
    void InitializeBoardCombat();
    void CancelBoardCombatFocus(bool bHaltApproach,bool bPreserveShotCue=false);
    FCBoardCombat::Health BoardHealth;
    TWeakObjectPtr<AFCFullPortUnit> BoardCombatFocus;
    double BoardCombatCooldown[3]{},BoardCombatDirectionSeconds=0.,BoardCombatApproachRetry=0.;
    FVector2D BoardCombatDirection=FVector2D::ZeroVector,BoardCombatApproachPoint=FVector2D::ZeroVector;
    uint32 BoardCombatPulse=0;
    bool bBoardCombatApproach=false,bIssuingBoardCombatApproach=false;
    void AdvanceUnitStep(float Dt);
    void AdvanceUnitSlice(float Dt,bool bPaceVehicle);
    UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> CollisionRoot;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> TerrainPresentation;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> ModelScalePivot;
    UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Art;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Model;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Ring;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> LeftFoot;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> RightFoot;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> RotorArt;
    UPROPERTY() TObjectPtr<UStaticMesh> FallbackScout;
    UPROPERTY() TObjectPtr<UStaticMesh> FallbackGuard;
    UPROPERTY() TObjectPtr<UStaticMesh> FallbackCarrier;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RingColor;
    FCFullPortOrder::Queue Moves;
    FCShilnaDrivingRecovery::State DriveRecovery;
    FCFlight::Orbit FlightCircle{};
    int32 FlightRole=INDEX_NONE;
    double FlightBank=0.;
    FCFullPortOrder::Bounds DriveBounds; double DriveTrafficRetry=0.,DriveTrafficLook=0.,DriveTrafficFollow=0.,DriveConvoyWait=0.;
    double DriveHeadingRadians=0.; // Game-state heading, independent of decorative model pose.
    FCRustCosmeticMotion::BlendState VisualMotion;
    FCBoardTravelArt::SnapshotTrack ReplicaTravelArt; // Client-owned render sample only.
    FCShilnaFootMotion::Clock ShilnaFootClock;
    FCShilnaFootMotion::Rig ShilnaFootRig; // Empty outside the field's split-foot model.
    double DesiredVisualYaw=0.0, CosmeticTravelMeters=0.0, CosmeticClock=0.0;
    int32 CosmeticGroundCard=INDEX_NONE,CosmeticFloatKind=INDEX_NONE;
    bool bCosmeticFootArt=false;
    bool bRustFootPartsLoaded=false;
    bool bRustRotorPartsLoaded=false;
    double RotorPhaseRadians=0.0;
    FVector SplitVisualOffset=FVector::ZeroVector;
    double SplitVisualScale=1.0;
    TOptional<FTransform> UnshrunkDeploymentBody;
    void ResetSplitVisualParts();
    bool ApplyNativeFootParts(int32 Group,int32 Local,const FBox& FullBounds);
    bool ApplyNativeRotorParts(int32 Group,int32 Local,const FBox& FullBounds);
    bool ApplyNativeDecorativeWheels(int32 Group,int32 Local,const FBox& FullBounds);
    void AdvanceDecorativeWheels();
    void ClearSquadArt();
    void BuildSquadArt(int32 Count,UStaticMesh* Whole,const FBox& Bounds);
    void SetSquadDetail(double Distance,bool bReduced);
    void UpdateSquadPose(double Dt,bool bForce=false);
    UPROPERTY(Transient) TArray<TObjectPtr<UInstancedStaticMeshComponent>> SquadArtBatches;
    TArray<FTransform> SquadMemberBases;
    int32 CosmeticSquadCount=0;
    bool SquadNear=false;
    double SquadUpdateDebt=0.,SquadFigureHeight=0.;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> DecorativeWheels;
    UPROPERTY(Transient) TObjectPtr<UStaticMesh> DecorativeCombinedMesh;
    UPROPERTY(Transient) TObjectPtr<UStaticMesh> DecorativeBodyMesh;
    bool bDetailedWheels=true,bWorldScaledShilnaWheels=false;
    double DecorativeWheelRadiusCm=0.,FieldWheelLastTravelCm=0.;
    int32 DecorativeWheelAxis=1,DecorativeWheelSpin=1;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> ShilnaSwivelArt;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> ShilnaDriveWheels;
    UPROPERTY(Transient) TObjectPtr<UStaticMesh> ShilnaDriveBody;
    UPROPERTY(Transient) TObjectPtr<UStaticMesh> ShilnaFarChassis;
    struct FShilnaWheelCosmetic { double Side,Radius,Angle; bool bSteers; };
    TArray<FShilnaWheelCosmetic> ShilnaWheelMotion;
    FCShilnaVehicleMotion::Drive ShilnaDrive;
    FCShilnaGroundVehiclePacing::Ramp ShilnaGroundVehicleRamp;
    FCShilnaVehicleMotion::Swivel ShilnaSwivel;
    FCUnitMotion::State UnitMotion{};
    double MotionSize=0.;
    int32 MotionClass=INDEX_NONE;
    FVector SwivelRest=FVector::ZeroVector;
    FVector ShilnaSocket=FVector::ZeroVector;
    double ShilnaDriveLength=0.;
    bool bShilnaFieldVehicle=false,bShilnaTracked=false,bShilnaDriveDetailed=false;
    int32 CascadeSlot=INDEX_NONE;
    bool bCascadeReady=false;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> CascadeBarrel;
    FVector BarrelRest=FVector::ZeroVector;
    FVector RotorHub=FVector::ZeroVector;
    void TryCascadeArt(double Distance,bool bReduced);
    void ResetShilnaVehicleArt();
    bool ApplyShilnaVehicleParts(int32 Slot,const FBox& FullBounds);
    void ApplyShilnaVehicleDetail(double Distance,bool bReduced);
    void AdvanceShilnaVehicleWheels(const FCShilnaVehicleMotion::Pose& Pose);
    void AdvanceShilnaSwivel(double Frame);
    bool HasVisualSettle() const;
    bool HasAmbientArtMotion() const { return FlightRole!=INDEX_NONE||bRustFootPartsLoaded||bRustRotorPartsLoaded||CosmeticFloatKind!=INDEX_NONE; }
    void AdvanceVisualFacing(float Dt,bool bMoving,bool bPaceVehicle=false);
    FString RustVisualPath;
    int32 BoardCardId=INDEX_NONE,BoardCardGroup=INDEX_NONE;
    bool bIncludedTransportCompanion=false; // Real board actor, not a second purchased or scored card.
    int32 UnitId=0;
    EFCFullPortSide Side=EFCFullPortSide::Player;
    EFCFullPortRole Role=EFCFullPortRole::Scout;
    bool bBlocked=false;
    bool bSelected=false;
    bool bSimulationPaused=false;
    friend struct FCLanReplicaArt; // Client-owned, cosmetic snapshot display only.
    bool BindRustVisualRig(int32 Group,int32 LocalCard);
    bool bShilnaTerrainPresentation=false,bShilnaGroundSampled=false;
    double ShilnaPresentationPlaneZ=0.,ShilnaGroundVisualOffset=0.;
    FVector2D ShilnaLastGroundXY=FVector2D::ZeroVector;
};

UCLASS(BlueprintType, ClassGroup=(Frontline), meta=(BlueprintSpawnableComponent))
class FRONTLINEOVERVIEW_API UFCFullPortRosterComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UFCFullPortRosterComponent();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    UFUNCTION(BlueprintCallable, Category="Frontline|Units") bool StartTaggedRoster();
    void DeferAutoRoster() { bAutoStartFullPortMaps=false; }
    bool StartSelectedRoster(FCMatch::RuntimeDeck& Deck,bool bPlayerTeal,int32 RivalGroup=INDEX_NONE);
    AFCFullPortUnit* DeployDeckReserve(FCMatch::RuntimeDeck& Deck);
    AFCFullPortUnit* DeployPurchasedCard(int32 Group,int32 Local,EFCFullPortSide Side=EFCFullPortSide::Player,int32 Entry=1);
    AFCFullPortUnit* DeployPurchasedCardAtShilnaEntrance(int32 Group,int32 Local,EFCFullPortSide Side,int32 Entry);
    bool SpawnSelectedReinforcementPair(int32 RiderLocal,int32 CarrierLocal,int32 Group,EFCFullPortSide Side,
        int32 Entry,bool bCapturedEntry,TFunctionRef<bool(AFCFullPortUnit*,AFCFullPortUnit*)> CommitRules,
        AFCFullPortUnit*& OutRider,AFCFullPortUnit*& OutCarrier);
    TOptional<FVector2D> SoloHomePoint() const { return bHasDeckSpawn?TOptional<FVector2D>(DeckSpawnXY):TOptional<FVector2D>(); }
    UFUNCTION(BlueprintCallable, Category="Frontline|Units") void SetPlayableArea(FVector2D Minimum, FVector2D Maximum, float FloorZ);
    UFUNCTION(BlueprintCallable, Category="Frontline|Units") AFCFullPortUnit* SpawnToken(EFCFullPortSide Side, EFCFullPortRole Role, FVector2D Position, float Yaw = 0);
    UFUNCTION(BlueprintPure, Category="Frontline|Units") bool IsScenarioActive() const { return bScenarioActive; }
    UFUNCTION(BlueprintPure, Category="Frontline|Units") int32 GetSelectedCount() const;
    UFUNCTION(BlueprintPure, Category="Frontline|Units") int32 CountSideInRadius(EFCFullPortSide Side, FVector Center, float Radius) const;
    int32 CountControlTokensInRadius(EFCFullPortSide Side,FVector Center,float Radius) const;
    int32 CountObjectiveFigures(EFCFullPortSide Side,bool bControlOnly,TFunctionRef<bool(const FVector&)> Inside) const;
    UFUNCTION(BlueprintPure, Category="Frontline|Units") TArray<AFCFullPortUnit*> GetSideUnits(EFCFullPortSide Side) const;
    UFUNCTION(BlueprintPure, Category="Frontline|Units") TArray<AFCFullPortUnit*> GetSelectedUnits() const;
    UFUNCTION(BlueprintCallable, Category="Frontline|Units") void SetFormation(EFCFullPortFormation InFormation) { Formation=InFormation; }
    UFUNCTION(BlueprintPure, Category="Frontline|Units") EFCFullPortFormation GetFormation() const { return Formation; }
    UFUNCTION(BlueprintCallable, Category="Frontline|Units") void SetOrdersInputSuppressed(bool bSuppressed);
    UFUNCTION(BlueprintCallable, Category="Frontline|Units") void SetSimulationPaused(bool bValue);
    UFUNCTION(BlueprintCallable, Category="Frontline|Units") int32 IssueSideMove(EFCFullPortSide Side, const TArray<AFCFullPortUnit*>& Group, FVector2D Target, bool bMarch=false, bool bAppend=false);
    UFUNCTION(BlueprintCallable, Category="Frontline|Units") int32 IssueSelectedMove(FVector2D Target, bool bMarch=false, bool bAppend=false);
    UFUNCTION(BlueprintCallable, Category="Frontline|Units") void HaltSelection();
    UFUNCTION(BlueprintCallable, Category="Frontline|Units") void SelectAllPlayerUnits();
    UFUNCTION(BlueprintCallable, Category="Frontline|Units") void ClearSelection();
    void FilterSelection(int32 Key,int32 Lowest,bool bSubtract,bool bWeakest);
    UFUNCTION(BlueprintCallable, Category="Frontline|Units") void StoreControlGroup(int32 Slot);
    UFUNCTION(BlueprintCallable, Category="Frontline|Units") void RecallControlGroup(int32 Slot);
    void BeginViewportSelection(FVector2D Position);
    void EndViewportSelection(APlayerController* Controller,FVector2D Position,bool bHasPointer,bool bAdd);
    bool CanAcceptLocalOrders() const { return bScenarioActive&&!bOrdersInputSuppressed&&!bPaused; }
    EFCFullPortInput HandleLocalInput(APlayerController* Controller);
    void DrawOrdersHUD(AHUD* HUD) const;
#if !UE_BUILD_SHIPPING
    bool GetShilnaUnitPlateForAudit(const APlayerController* PC,int32 Id,FVector2D& Center,FString* OutDrawnHealth=nullptr) const;
#endif
    void DrawDeploymentMinimap(AHUD* HUD,int32 W,int32 H) const;
    bool PlaceSelectedDeployment(APlayerController* PC,FVector2D Cursor);
    bool PlaceSelectedDeploymentAt(FVector2D P);
    bool IsSeatedFigure(const AFCFullPortUnit* U) const;
    bool CanProvideShilnaBoardSight(const AFCFullPortUnit* U) const;
    bool IsVisibleOnBoard(const AFCFullPortUnit* U) const;
    bool TryIssueSelectedAttack(AFCFullPortUnit* Enemy);
    void AdvanceBoardCombat(double Dt,UFCObjectiveLoopComponent* Rules);
    void AdvanceSoloSeats();
    bool GetSelectionCentroid(FVector& OutCenter) const;
private:
    UPROPERTY(EditAnywhere, Category="Frontline|Units") bool bAutoStartFullPortMaps=true;
    UPROPERTY(EditAnywhere, Category="Frontline|Units", meta=(ClampMin="1", ClampMax="24")) int32 TokensPerSide=6;
    UPROPERTY(EditAnywhere, Category="Frontline|Units", meta=(ClampMin="1.0")) double SlotSpacing=155.0;
    UPROPERTY(EditAnywhere, Category="Frontline|Units") TSoftObjectPtr<UStaticMesh> ScoutArt;
    UPROPERTY(EditAnywhere, Category="Frontline|Units") TSoftObjectPtr<UStaticMesh> GuardArt;
    UPROPERTY(EditAnywhere, Category="Frontline|Units") TSoftObjectPtr<UStaticMesh> CarrierArt;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMesh>> LoadedRoles;
    UPROPERTY(Transient) TArray<TObjectPtr<AFCFullPortUnit>> Units;
    friend class FFCSoloSeatRuntimeAudit;
#if !UE_BUILD_SHIPPING
    friend class FFCShilnaCombatLiveProof;
#endif
    bool CanUnitJoinBoardCombat(const AFCFullPortUnit* U) const;
    bool BoardUnitKnownTo(const AFCFullPortUnit& Target,EFCFullPortSide Observing) const;
    void RemoveCombatCasualty(AFCFullPortUnit* U);
    TSharedPtr<FCVehicleWreckArt> WreckScenery;
    double BoardCombatCarry=0.;
    bool RequestSoloBoarding(AFCFullPortUnit* Rider,AFCFullPortUnit* Carrier);
    AFCFullPortUnit* CreateConfiguredToken(EFCFullPortSide Side,EFCFullPortRole Role,FVector2D Pos,float Yaw,
        int32 Id,bool bProvisional);
    bool SpawnReinforcementPairAt(int32 RiderLocal,int32 CarrierLocal,int32 Group,EFCFullPortSide Side,
        FVector2D Pos,float Yaw,TOptional<int32> SetupEntry,
        TFunctionRef<bool(AFCFullPortUnit*,AFCFullPortUnit*)> CommitRules,
        AFCFullPortUnit*& OutRider,AFCFullPortUnit*& OutCarrier);
    TOptional<FVector2D> FindShilnaEntranceSpawn(EFCFullPortSide Side,int32 Entry,float& OutYaw) const;
    bool bStagingReinforcementPair=false;
    bool TryReleaseOpponentCompanion(AFCFullPortUnit* Carrier);
    double NextOpponentSeatReleaseAt=-1.;
    FCSoloTokenSeats::State SoloSeats;
    TMap<int32,TWeakObjectPtr<AFCFullPortUnit>> SoloSeatActors;
    bool SoloSeatMode() const;
    FCSoloTokenSeats::Point SeatBoardPoint(const FVector& V) const;
    FVector2D SeatWorldPoint(FCSoloTokenSeats::Point P) const;
    bool TryBoardAtCursor(APlayerController* PC,FVector2D Cursor);
    void UnloadSelectedSeats();
    void ApplySeatEvents(const FCSoloTokenSeats::Events& Events);

    // Source-authored neighborhood occupancy, scoped to the local Shilna Plus board.
    bool bShilnaHomesActive=false;
    TMap<int32,int32> HomePending,HomeOccupied;
    TMap<int32,FVector2D> HomeDoors;
    mutable int32 HomeHover=INDEX_NONE;mutable double HomeHoverAt=-1.;
    FString HomeMessage;double HomeMessageUntil=-1.;
    int32 PickHome(APlayerController* PC,FVector2D Cursor,bool bOccupiedLabels) const;
    bool OrderHome(int32 House);void AdvanceHomes();bool LeaveSelectedHomes();
    int32 PickOccupiedHomeBadge(APlayerController* PC,FVector2D Cursor) const;
    bool SelectOccupiedHome(APlayerController* PC,FVector2D Cursor,bool bBadgeOnly=false);
    void DrawHousing(AHUD* HUD,APlayerController* PC,int32 W,int32 H) const;
    void AppendHousingPlateReservations(APlayerController* PC,int32 W,int32 H,TFunctionRef<void(double,double,double,double)> Add) const;
    void HomeNotice(const FString& S);
#if !UE_BUILD_SHIPPING
    int32 HomeAuditStep=0,HomeAuditHouse=INDEX_NONE;bool HomeAuditChecks=false;double HomeAuditStart=0.;
    TWeakObjectPtr<AFCFullPortUnit> HomeAuditUnit;TSet<int32> HomeAuditPrevSelected;
    void AdvanceHomeAudit();
#endif

    TSet<int32> Selected;
    TSet<int32> ControlGroups[5];
    FCFullPortOrder::Bounds MoveArea{{-5900,-4650},{5900,4650}};
    EFCFullPortFormation Formation=EFCFullPortFormation::Grid;
    FVector2D DragBegin=FVector2D::ZeroVector, DragNow=FVector2D::ZeroVector;
    float PlaneZ=0.f;
    int32 NextUnitId=1;
    bool bScenarioActive=false;
    bool bDrag=false;
    EFCFullPortInput ViewportSelectionEvent=EFCFullPortInput::Idle;
    bool bOrdersInputSuppressed=false;
    bool bPaused=false;
    bool bRolesResolved=false;
    bool UsesShilnaUnitPlates(const APlayerController* PC) const;
    void DrawShilnaUnitPlates(AHUD* HUD,APlayerController* PC,int32 W,int32 H,bool bPlayerAmber,
        const FCOverviewMap::Rect* Reserved,int32 ReservedCount) const;
    bool ShilnaUnitPlateCacheCurrent(const APlayerController* PC) const;
    AFCFullPortUnit* PickShilnaVisibleEnemy(APlayerController* PC,FVector2D Cursor,bool& bFromPlate) const;
    bool HandleShilnaAttackClick(APlayerController* PC,FVector2D Cursor);
    void DrawShilnaAttackNotice(AHUD* HUD,int32 W,int32 H,const FCOverviewMap::Rect* Reserved,int32 ReservedCount) const;
    double ShilnaAttackNoticeUntil=-1.;
    bool ShilnaAttackNoticeAccepted=false;
    int32 PickShilnaUnitPlate(const APlayerController* PC,FVector2D Position) const;
    struct FShilnaUnitPlateHit
    {
        TWeakObjectPtr<AFCFullPortUnit> Unit;
        FVector2D TopLeft,Size;
#if !UE_BUILD_SHIPPING
        FString DrawnHealth;
#endif
    };
    mutable TArray<FShilnaUnitPlateHit,TInlineAllocator<40>> ShilnaUnitPlateHits;
    mutable TWeakObjectPtr<APlayerController> ShilnaUnitPlateView;
    mutable uint64 ShilnaUnitPlateFrame=0;
    mutable int32 ShilnaUnitPlateWidth=0,ShilnaUnitPlateHeight=0;
    bool ProjectUnit(const APlayerController* Controller, const AFCFullPortUnit* Unit, FVector2D& Point) const;
    bool CursorToGround(const APlayerController* Controller, FVector2D Mouse, FVector2D& Point) const;
    bool ApplyScreenSelection(APlayerController* Controller, FVector2D A, FVector2D B, bool bAdd);
    void RefreshSelection();
    void ResolveRoleArt();
    bool StartRosterInternal(FCMatch::RuntimeDeck* Deck,bool bPlayerTeal,int32 RivalGroup=INDEX_NONE);
    FCFullPortOrder::Bounds DeploymentZone(EFCFullPortSide Side) const;
    bool CanPlaceDuringDeployment(FVector2D P,FVector Extent,EFCFullPortSide Side,
        TConstArrayView<AFCFullPortUnit*> Ignored={},bool bKeepEntrancesFree=false) const;
    bool CanPlaceInDeploymentZone(FVector2D P,FVector Extent,FCFullPortOrder::Bounds Zone,
        TConstArrayView<AFCFullPortUnit*> Ignored,bool bKeepEntrancesFree) const;
    void DrawDeployment(AHUD* HUD,APlayerController* PC,int32 W,int32 H) const;
    mutable TArray<FVector> DeploymentOutline;
    double DeploymentReminderUntil=-1.;
    TOptional<FVector2D> FindFreeDeckSpawn(EFCFullPortSide Side=EFCFullPortSide::Player,int32 Entry=1,AFCFullPortUnit* Profile=nullptr) const;
    bool bHasDeckSpawn=false;
    FVector2D DeckSpawnXY=FVector2D::ZeroVector;
    float DeckSpawnYaw=0.f;
    FVector2D RivalDeckSpawnXY=FVector2D::ZeroVector;
    float RivalDeckSpawnYaw=0.f;
};
