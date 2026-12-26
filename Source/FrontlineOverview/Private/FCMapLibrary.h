#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "FCMapLibrary.generated.h"

class ACameraActor;
class SFCMapLibraryView;

namespace FCMapLibrary
{
    // Purely local exhibition mode. Uses the existing cooked board, never a match session.
    bool Open(UWorld* World);
}

UCLASS(Transient)
class AFCMapLibraryController final : public APlayerController
{
    GENERATED_BODY()
public:
    AFCMapLibraryController();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    void Fit();
    void Rotate(double XDegrees,double YDegrees);
    void Pan(double Right,double Forward);
    void Zoom(double Steps);
    void SwitchBoard(bool bAtnya);
    void ExitLibrary();
    bool IsAtnyaBoard() const;
    FString Status;
    bool IsChangingLevel() const { return bChangingLevel; }
private:
    void PlaceEye();
    void Travel(const FString& Package,bool bViewer);
    UPROPERTY(Transient) TObjectPtr<ACameraActor> LibraryViewCamera;
    TSharedPtr<SFCMapLibraryView> Surface;
    FVector2D Focus=FVector2D::ZeroVector;
    double Azimuth=90.,Elevation=62.,Distance=26000.,MaxDistance=70000.;
    bool bChangingLevel=false;
};

UCLASS(Transient)
class AFCMapLibraryMode final : public AGameModeBase
{
    GENERATED_BODY()
public:
    AFCMapLibraryMode();
};
