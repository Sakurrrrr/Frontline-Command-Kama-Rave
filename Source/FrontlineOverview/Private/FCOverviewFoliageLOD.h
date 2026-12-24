#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FCOverviewFoliageLOD.generated.h"

class AStaticMeshActor;
class UHierarchicalInstancedStaticMeshComponent;
struct FStreamableHandle;

// Render-only wide-view replacement. Actor tags + mesh IDs + instance counts are
// verified against the baking manifest before a single original can be hidden.
UCLASS()
class UFCOverviewFoliageLOD final : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    void OnWorldBeginPlay(UWorld& W) override;
    void Tick(float DeltaSeconds) override;
    void Deinitialize() override;
    TStatId GetStatId() const override;
    bool IsTickableWhenPaused() const override { return true; }
    bool DoesSupportWorldType(EWorldType::Type T) const override;
private:
    void OnMeshReady();
    TArray<TWeakObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Originals;
    TWeakObjectPtr<AStaticMeshActor> ProxyActor;
    FSoftObjectPath ProxyPath;
    TSharedPtr<FStreamableHandle> Request;
    double GroundTopZ=0.,NextPollTime=0.;
    int32 HiddenCount=0;
    bool bAtnya=false,bValid=false,bTargetFar=false,bGroundTopFound=false;
};

