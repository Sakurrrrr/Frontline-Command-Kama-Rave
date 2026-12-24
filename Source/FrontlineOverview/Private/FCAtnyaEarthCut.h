#pragma once
#include "CoreMinimal.h"
class UWorld;
class UStaticMeshComponent;

namespace FCAtnyaEarthCut
{
    // One non-playable render component. Pass the real installed terrain; build
    // both edge LODs once, not while subsequently scrolling the camera.
    UStaticMeshComponent* Create(UWorld& World, UStaticMeshComponent& Terrain);
}
