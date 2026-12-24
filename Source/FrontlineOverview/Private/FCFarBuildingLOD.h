#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FCFarBuildingLOD.generated.h"

class UStaticMeshComponent;
class UDynamicMeshComponent;
class UMaterialInterface;
struct FCFarBuildWork;
UCLASS()
class UFCFarBuildingLOD final : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    bool DoesSupportWorldType(EWorldType::Type T) const override;
    void OnWorldBeginPlay(UWorld& W) override;
    TStatId GetStatId() const override;
    void Tick(float DeltaSeconds) override;
    void Deinitialize() override;
private:
    TSharedPtr<FCFarBuildWork, ESPMode::ThreadSafe> Build;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Originals;
    UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInterface>> Palette;
    TArray<TWeakObjectPtr<UDynamicMeshComponent>> Tiles;
    TWeakObjectPtr<AActor> Holder;
    int32 NextTile=0,ShownTiles=0,HiddenOriginals=0;
    double TerrainTop=0.,NextPoll=0.;
    bool bReady=false,bWantFar=false;
};
