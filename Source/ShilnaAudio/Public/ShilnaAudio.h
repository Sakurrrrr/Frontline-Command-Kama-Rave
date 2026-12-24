#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Subsystems/WorldSubsystem.h"
#include "ShilnaAudio.generated.h"

class UAudioComponent;
class USoundWave;
struct FStreamableHandle;

UCLASS(BlueprintType)
class SHILNAAUDIO_API UShilnaAudioBank final : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Shilna")
    TArray<TSoftObjectPtr<USoundWave>> Waves;
};

// Game thread only. No target, team or hidden endpoint is retained by the mixer.
struct FShilnaMotorSample
{
    int32 Id;
    bool bTracked;
    double TravelMeters;
    FVector Site;
};

UCLASS()
class SHILNAAUDIO_API UShilnaAudioSubsystem final : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual bool IsTickable() const override;
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual TStatId GetStatId() const override;
    virtual void Tick(float DeltaTime) override;
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;
    // Game thread. A preference never enables the subsystem.
    static int32 GetEffectsPercent();
    static void SetEffectsPercent(int32 Percent);
    static bool SaveEffectsPercent(int32 ExpectedPercent);
    void SetMatchAudible(bool bActive);
    bool NeedsMotorSample();
    void Motors(const TArray<FShilnaMotorSample>& Visible);
    void Forget(int32 Id);
    void CombatCue(bool bOriginVisible,bool bImpactVisible,const TOptional<FVector>& VisibleOrigin,
                   const TOptional<FVector>& VisibleArmor);
private:
    struct FSlot
    {
        int32 Id=INDEX_NONE;
        double LastTravel=0., LastMotion=0., SwitchAt=0.;
        bool bTracked=false, bMoving=false, bPrimed=false;
    };
    struct FBag { TArray<int32> Left; int32 Last=INDEX_NONE; };
    struct FRecent { FVector Site=FVector::ZeroVector; double Time=-1.; int32 Group=INDEX_NONE; };
    FSlot Slots[4];
    FRecent Recent[14];
    FBag Shots,Hits;
    FRandomStream Random{738531};
    double NextSample=0.;
    bool bAudible=false,bMatchRequested=false,bAssetsReady=false,bAudit=false;
    int32 MotionOwner[2]={INDEX_NONE,INDEX_NONE};
    int32 Cues[4]={}, Peak=0, PeakLoops=0, Retired=0, Mutes=0, Drops=0, Starts=0, Stops=0;
    int32 ShotsPlayed=0, ArmorPlayed=0;
    double NextAudit=0.;
    void Fail(const TCHAR* What);
    void RecordPeak();
    void Audit(const TCHAR* Phase);
    void UpdateAudible();
    void RefreshEffects();
    int32 EffectsPercent=100;
    TArray<float> BaseGains;
    TSharedPtr<FStreamableHandle> BankLoad, WaveLoad;
    UPROPERTY(Transient)
    TObjectPtr<UShilnaAudioBank> Bank;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UAudioComponent>> Voices;
    USoundWave* Wave(int32 Index) const;
    UAudioComponent* Voice(int32 Index);
    void Silence();
    void Retire(int32 Slot);
    void Loop(int32 Slot,const FVector& Site,bool bMoving);
    void OneShot(int32 First,int32 Count,int32 Group,const FVector& Site,FBag* Bag=nullptr,int32 Owner=INDEX_NONE);
};
