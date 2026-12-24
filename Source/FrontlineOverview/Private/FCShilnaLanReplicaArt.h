#pragma once
#include "CoreMinimal.h"

class APlayerController;
class UStaticMeshComponent;

// A local-only projection of an already filtered replicated snapshot. No RPC, order,
// authoritative unit, collision, nav or autonomous Actor tick is produced.
struct FCLanReplicaArt
{
    static UStaticMeshComponent* Update(APlayerController& Viewer,UStaticMeshComponent* Previous,
        int32 PieceId,int32 Group,int32 LocalCard,FVector2D SnapshotXY,double SnapshotYawDegrees,
        bool bAir,bool bMatchRunning,float DeltaSeconds,TFunctionRef<FVector(double,double)> Ground);
    static void Remove(UStaticMeshComponent* Previous);
};
