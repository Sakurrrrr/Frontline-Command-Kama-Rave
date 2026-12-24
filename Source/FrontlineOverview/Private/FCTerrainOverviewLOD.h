#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FCTerrainOverviewLOD.generated.h"
class UStaticMeshComponent;

// Terrain bounds span the WHOLE map, so distance to the mesh centre is wrong
// for an RTS camera near a corner. Switch render LOD using actual eye height.
UCLASS()
class UFCTerrainOverviewLOD : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool DoesSupportWorldType(EWorldType::Type T) const override;
    virtual void OnWorldBeginPlay(UWorld& W) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual TStatId GetStatId() const override;
private:
    TWeakObjectPtr<UStaticMeshComponent> Terrain;
    TWeakObjectPtr<UStaticMeshComponent> EarthCut;
    double NextPollSeconds=0.;
    bool bTargetWorld=false;
    bool bFoundTerrain=false;
    bool bFar=false;
};

