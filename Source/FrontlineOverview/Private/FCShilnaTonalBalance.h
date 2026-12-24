#pragma once
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

// Presentation-only grade for Shilna Plus: soften the sunlit whites and fields
// without lowering exposure or moving the shadow floor. HDR output and the
// existing Unreal tone curve remain active and untouched.
namespace FCShilnaTonalBalance
{
constexpr float HighlightGain=.83f;
constexpr float HighlightStart=.44f;
constexpr float HighlightFull=1.10f;

inline void SetGrade(FPostProcessSettings& Settings)
{
    Settings.bOverride_ColorGainHighlights=true;
    Settings.ColorGainHighlights=FVector4(1.,1.,1.,HighlightGain);
    Settings.bOverride_ColorCorrectionHighlightsMin=true;
    Settings.ColorCorrectionHighlightsMin=HighlightStart;
    Settings.bOverride_ColorCorrectionHighlightsMax=true;
    Settings.ColorCorrectionHighlightsMax=HighlightFull;
}

inline bool Install(AActor* Owner)
{
    UWorld* World=IsValid(Owner)?Owner->GetWorld():nullptr;
    if(!World||World->GetNetMode()==NM_DedicatedServer)return false;
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("FCShilnaOriginalLighting")))return false;
#endif
    // A native volume is renderable even though the game mode itself is hidden.
    // Configure priority before world registration sorts the volumes.
    FActorSpawnParameters Params;
    Params.Name=TEXT("ShilnaSoftHighlights");
    Params.ObjectFlags|=RF_Transient;
    Params.Owner=Owner;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Params.CustomPreSpawnInitialization=[](AActor* A)
    {
        auto* Grade=CastChecked<APostProcessVolume>(A);
        Grade->Priority=1000.f;
        Grade->BlendWeight=1.f;
        Grade->bUnbound=true;
        Grade->bEnabled=true;
        SetGrade(Grade->Settings);
    };
    const auto* Grade=World->SpawnActor<APostProcessVolume>(Params);
    return IsValid(Grade)&&Grade->GetProperties().bIsEnabled;
}
}
