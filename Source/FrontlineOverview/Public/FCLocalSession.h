#pragma once
#include "CoreMinimal.h"
#include "FCMatchContract.h"
#include "FCObjectiveLoopComponent.h"
#include "GameFramework/PlayerController.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UObject/SoftObjectPath.h"
#include "FCReserveCameraInput.h"
#include "FCLocalSession.generated.h"

class SWidget;
class UStaticMeshComponent;
class AFCMainMenuController;

// Exists across local OpenLevel travel, never persisted or replicated.
UCLASS()
class FRONTLINEOVERVIEW_API UFCMatchSession : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    static UFCMatchSession* Find(const UObject* WorldContext);
    const FCMatch::Config& GetPreferred() const { return State.Preferred(); }
    bool HasPreferredFromLaunch() const { return State.HasPreferredFromLaunch(); }
    const FCMatch::Config* GetActive() const { return State.Active() ? &State.Active()->Options : nullptr; }
    const FCMatch::Receipt* GetActiveReceipt() const { return State.Active(); }
    const FCMatch::DeckSnapshot* GetActiveDeck() const { return State.Active() ? &State.Active()->Deck : nullptr; }
    bool StartLocal(APlayerController* PC,const FCMatch::Config& C,const FCMatch::DeckSnapshot& Deck);
    // Call using actual facts from constructed runtime, never the source receipt itself.
    bool ConfirmMatchApplied(const FCMatch::Config& RuntimeOptions,const FCMatch::DeckSnapshot& RuntimeDeck) const;
    bool IsOptionsStateCleared() const { return State.Cleared(); }
    // Call before Super::InitGame / components' BeginPlay; empty options are a direct/default map launch.
    bool EnterWorld(UWorld* World,const FString& LocalOptions);
    void ApplyActiveObjectivePreset(UFCObjectiveLoopComponent* ObjectiveLoop) const;
    bool ReturnToHQ(APlayerController* PC);
    bool ReplayLocal(APlayerController* PC);
    bool ClaimHQSmoke(){if(bHQSmokeAlreadyRan)return false;bHQSmokeAlreadyRan=true;return true;}
private:
    friend class FFCSoloAuthoredRouteAudit;
    friend class FFCSoloMatchFlowAudit;
    FCMatch::SessionState State;
    bool bHQSmokeAlreadyRan = false;
};

// Optional replacement player controller for local match maps only.
UCLASS()
class FRONTLINEOVERVIEW_API AFCLocalNavigationController : public APlayerController
{
    GENERATED_BODY()
public:
    virtual void SetupInputComponent() override;
    virtual bool InputKey(const FInputKeyEventArgs& Args) override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

    UFUNCTION(BlueprintCallable,Category="Frontline|Navigation") void ToggleLocalPause();
    UFUNCTION(BlueprintCallable,Category="Frontline|Navigation") void ShowLocalResult(EFCObjectiveSide Winner,EFCObjectiveFinish Reason);
    UFUNCTION(BlueprintCallable,Category="Frontline|Navigation") bool ReturnToFrontlineHQ();
    bool ReplaySoloMatch();
    void CloseSoloShop(bool bRestoreInput=true);
    bool WantsSoloFps() const { return bShowSoloFps; }
    bool ReadSoloShopCamera(FCReserveCamera::Frame& Out);
    TSharedPtr<struct FFCWingHUD> WingHUD;
    bool AllowsSoloBoardCamera() const { return !Overlay.IsValid()&&!ShopOverlay.IsValid()&&!bFinished; }
    bool WantsReducedSoloArt() const { return bSoloDetailLow; }
    int32 GetPreferredShopTab() const { return PreferredShopTab; }
    void SetPreferredShopTab(int32 Index) { PreferredShopTab=Index; }
private:
    friend class FFCShilnaMatchEndProbe;
    TSharedPtr<SWidget> ShopOverlay;
    void OpenSoloShop();
    TSharedPtr<SWidget> Overlay;
    TWeakObjectPtr<UFCObjectiveLoopComponent> Rules;
    bool bFinished=false;
    bool bShowSoloFps=false;
    int32 PreferredShopTab=INDEX_NONE;
    TArray<TWeakObjectPtr<AActor>> DetailHiddenActors;
    bool bSoloDetailLow=false;
    TArray<TPair<TWeakObjectPtr<UStaticMeshComponent>,FSoftObjectPath>> DetailOriginalTerrain;
    void ToggleSoloDetail();
    void OpenOverlay(TSharedRef<SWidget> Panel);
    void CloseOverlay();
};
