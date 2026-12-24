#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SaveGame.h"
#include "FCMenuNative.generated.h"

class SFCMainMenu;

USTRUCT()
struct FFCMenuSavedSlot
{
    GENERATED_BODY()
    UPROPERTY(SaveGame) TArray<int32> ItemIds;
};

UCLASS()
class FRONTLINEOVERVIEW_API UFCMenuSyntheticSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY(SaveGame) int32 FormatVersion=1;
    UPROPERTY(SaveGame) TArray<FFCMenuSavedSlot> Rows;
    UPROPERTY(SaveGame) TArray<int32> Active;
    // Additive fields: older synthetic slot files load group 0 and no proof ID.
    UPROPERTY(SaveGame) int32 LastDeckGroup=0;
    UPROPERTY(SaveGame) FString ObservationProfileId;
};

UCLASS()
class FRONTLINEOVERVIEW_API AFCMainMenuController : public APlayerController
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    TSharedPtr<SFCMainMenu> Menu;
};

// Assign this mode only on the dedicated FrontlineMainMenu map.
UCLASS()
class FRONTLINEOVERVIEW_API AFCMainMenuGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AFCMainMenuGameMode();
};
