#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

class AActor;
class UStaticMesh;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

// Pure display stamps. No dead unit actor, tick, overlap, nav obstacle, selection,
// team marker or gameplay state is retained. Each match/view owns its own canvas.
struct FCWreckStamp {
    int32 Id=0, Group=0, Local=0;
    FVector Floor=FVector::ZeroVector;
    double ArtYaw=0.;
};
struct FCVehicleWreckArt {
    static bool Eligible(int32 Group,int32 Local);
    bool Add(AActor& Owner,const FCWreckStamp& S);
    void Clear();
    // Solo-only: undiscovered wrecks have no render component, even when off screen.
    TArray<FCWreckStamp> Undiscovered;
    double NextSurvey=0.;
    int32 Count() const { return Drawn.Num(); }
    int32 Groups() const { return Buckets.Num(); }
    AActor* DisplayActor() const {return Canvas.Get();}
private:
    TWeakObjectPtr<AActor> Canvas;
    TWeakObjectPtr<UMaterialInstanceDynamic> Charred;
    TMap<TWeakObjectPtr<UStaticMesh>,TWeakObjectPtr<UInstancedStaticMeshComponent>> Buckets;
    TSet<int32> Drawn;
};
