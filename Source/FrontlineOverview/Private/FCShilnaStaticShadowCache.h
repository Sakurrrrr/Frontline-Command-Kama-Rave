#pragma once
#include "Subsystems/WorldSubsystem.h"
#include "FCShilnaStaticShadowCache.generated.h"

// A map-local tagged shadow resolution budget when explicitly requested in HQ.
// Does not change shadow type/caching, geometry, illumination or render distances.
UCLASS()
class UFCShilnaStaticShadowCache final : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;
private:
    bool bOwnsDefaultOverride = false;
};

