#include "FCShilnaStaticShadowCache.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "UObject/Package.h"
#include "FCRevisionPerfABBA.inl"
#include "FCShilnaShadowProfile.h"
#if PLATFORM_WINDOWS
#include "DynamicRHI.h"
#include "RHIFeatureLevel.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#endif

#if PLATFORM_WINDOWS
namespace {
constexpr auto Layer=ECVF_SetByScalability; // UE 5.9: array priority with independent tags.
const FName ShilnaShadowTag(TEXT("Frontline.Shilna.PerformanceShadows"));
IConsoleVariable* FindStockShilnaShadowMap(UWorld& W)
{
    const FString Map=W.GetPackage()->GetName();
    if(W.WorldType!=EWorldType::Game||W.GetNetMode()==NM_DedicatedServer||
       (Map!=TEXT("/Game/Frontline/Maps/FullPort/ShilnaMatchPlus")&&
        Map!=TEXT("/Game/Frontline/Maps/FullPort/AtnyaMatch"))||
       RHIGetInterfaceType()!=ERHIInterfaceType::D3D12||GMaxRHIFeatureLevel!=ERHIFeatureLevel::SM6||
       !FCShilnaShadowProfile::WantsPerformance())return nullptr;
    // Historic offscreen QA owns its renderer state. The explicit two-map
    // capture switch opts a benchmark into the ordinary player path.
    const TCHAR* Cmd=FCommandLine::Get();
    if(FParse::Param(Cmd,TEXT("RenderOffScreen"))&&!FParse::Param(Cmd,TEXT("FCMapPerformanceCapture")))return nullptr;
    auto& M=IConsoleManager::Get();
    auto* Resolution=M.FindConsoleVariable(TEXT("r.Shadow.MaxCSMResolution"));
    const auto* VSM=M.FindConsoleVariable(TEXT("r.Shadow.Virtual.Enable"));
    const auto* Nanite=M.FindConsoleVariable(TEXT("r.Nanite"));
    const auto* Cache=M.FindConsoleVariable(TEXT("r.Shadow.CSMCaching"));
    const auto* ShadowDistance=M.FindConsoleVariable(TEXT("r.Shadow.DistanceScale"));
    if(!Resolution||!VSM||VSM->GetInt()!=0||!Nanite||Nanite->GetInt()!=1||
       !Cache||Cache->GetInt()!=0||!ShadowDistance||!FMath::IsNearlyEqual(ShadowDistance->GetFloat(),1.f)||
       Resolution->GetInt()!=2048)return nullptr;
    const auto Existing=Resolution->GetFlags() & ECVF_SetByMask;
    // In particular, never override .ini, device, menu custom settings or command-line values.
    return Existing==ECVF_SetByConstructor||Existing==ECVF_SetByScalability?Resolution:nullptr;
}
}
#endif

void UFCShilnaStaticShadowCache::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
#if PLATFORM_WINDOWS && !UE_BUILD_SHIPPING
    FCShilnaPerfTour::Start(InWorld);
#endif
#if PLATFORM_WINDOWS
    if(!bOwnsDefaultOverride)if(auto* C=FindStockShilnaShadowMap(InWorld))
    {
        // Append only our tag at the existing stock scalability priority. Prior
        // scalability/constructor history and higher overrides remain untouched.
        C->Set(1024,Layer,ShilnaShadowTag);
        bOwnsDefaultOverride=true;
        UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SHILNA_SHADOW_PROFILE requested=1024 effective=%d map=%s"),C->GetInt(),*InWorld.GetPackage()->GetName());
    }
#endif
}

void UFCShilnaStaticShadowCache::Deinitialize()
{
#if PLATFORM_WINDOWS && !UE_BUILD_SHIPPING
    FCShilnaPerfTour::End(GetWorld());
#endif
#if PLATFORM_WINDOWS
    if(bOwnsDefaultOverride)
    {
        if(auto* C=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.MaxCSMResolution")))
        {
            // Remove only this layer; do not force 2048 over a setting made by
            // the player since level load or over a stronger console override.
            C->Unset(Layer,ShilnaShadowTag);
            UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SHILNA_SHADOW_PROFILE released effective=%d"),C->GetInt());
        }
        bOwnsDefaultOverride=false;
    }
#endif
    Super::Deinitialize();
}
