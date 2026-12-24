#pragma once
#include "FCShilnaExposureMath.h"
#include "Camera/CameraTypes.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace FCShilnaExposureView
{
    // Candidate is opt-in until matching real-render A/B clears. Promote this one policy switch only after review.
    inline constexpr bool UseProductionExposureV2=false;
    inline bool Enabled()
    {
#if !UE_BUILD_SHIPPING
        static const bool bOld=FParse::Param(FCommandLine::Get(),TEXT("FCShilnaLegacyExposure"))||
                               FParse::Param(FCommandLine::Get(),TEXT("FCShilnaOriginalLighting"));
        static const bool bExplicitV2=FParse::Param(FCommandLine::Get(),TEXT("FCShilnaExposureV2"));
        return !bOld&&(bExplicitV2||UseProductionExposureV2);
#else
        return UseProductionExposureV2;
#endif
    }

    // Only the exact Shilna game mode invokes this once, for existing movable sun lights
    // whose *additive* shaft bloom really was enabled. Occlusion, sun intensity, atmospheric
    // scattering, shadow detail and all other lights stay intact. Current source states are logged.
    inline void LimitAdditiveSunShafts(UWorld& World)
    {
        const bool bActive=Enabled();
#if !UE_BUILD_SHIPPING
        if(FParse::Param(FCommandLine::Get(),TEXT("FCShilnaExposureAudit")))
            UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SHILNA_EXPOSURE_POLICY active=%d production_default=%d"),bActive?1:0,UseProductionExposureV2?1:0);
#endif
        if(!bActive)return;
        int Seen=0,InitiallyEnabled=0,Suppressed=0;
        for(TActorIterator<ADirectionalLight> I(&World);I;++I)
        {
            auto* Sun=Cast<UDirectionalLightComponent>(I->GetLightComponent());
            if(!Sun||Sun->Mobility!=EComponentMobility::Movable)continue;
            ++Seen;
            if(!Sun->bEnableLightShaftBloom)continue;
            ++InitiallyEnabled;Sun->SetEnableLightShaftBloom(false);
            Suppressed+=!Sun->bEnableLightShaftBloom?1:0;
        }
        UE_LOG(LogTemp,Display,TEXT("FRONTLINE_SHILNA_GLARE_SUN directional=%d prior_additive_shafts=%d hardened=%d intensity_unchanged=1 occlusion_unchanged=1"),
               Seen,InitiallyEnabled,Suppressed);
    }

    inline FCShilnaExposureMath::Vec P(FVector V){return {V.X,V.Y,V.Z};}
    inline bool IsEdgeCandidate(const FMinimalViewInfo& V)
    {
        return Enabled()&&FCShilnaExposureMath::PotentialOutside(P(V.Location),P(V.Rotation.Vector()));
    }
    inline FCShilnaExposureMath::Decision Apply(FMinimalViewInfo& V,double GroundZ,double ActualAspect)
    {
        if(!IsEdgeCandidate(V))return {};
        const FRotationMatrix Axes(V.Rotation);
        const auto D=FCShilnaExposureMath::Choose({P(V.Location),P(Axes.GetUnitAxis(EAxis::X)),
               P(Axes.GetUnitAxis(EAxis::Y)),P(Axes.GetUnitAxis(EAxis::Z)),V.FOV,ActualAspect,GroundZ});
        if(D.Strength<.005)return D;
        const auto W=static_cast<float>(D.Strength);
        auto& S=V.PostProcessSettings;
        S.bOverride_AutoExposureLowPercent=true;S.AutoExposureLowPercent=static_cast<float>(D.Low);
        S.bOverride_AutoExposureHighPercent=true;S.AutoExposureHighPercent=static_cast<float>(D.High);
        // Avoid adding a separate Local Exposure/blur pass or altering scene-wide EV bias.
        // This only limits bloom around strong emitters in the same over-edge view.
        S.bOverride_BloomIntensity=true;S.BloomIntensity=FMath::Lerp(.675f,.32f,W);
        S.bOverride_BloomThreshold=true;S.BloomThreshold=FMath::Lerp(-1.f,1.1f,W);
        return D;
    }
}
