#pragma once
#include "CoreGlobals.h"
#include "Misc/ConfigCacheIni.h"

namespace FCShilnaShadowProfile {
inline constexpr TCHAR Section[]=TEXT("Frontline.Shilna.Graphics");
inline constexpr TCHAR Key[]=TEXT("PerformanceShadows");

// Prefer the measured lower-cost CSM atlas for both match maps. Keep the
// original settings key so players who explicitly chose quality retain it;
// higher-priority renderer overrides and nonstandard render paths still win.
inline constexpr bool DefaultPerformance=true;
inline bool WantsPerformance() {
    bool Value=DefaultPerformance;
    if(GConfig&&!GGameUserSettingsIni.IsEmpty())GConfig->GetBool(Section,Key,Value,GGameUserSettingsIni);
    return Value;
}
inline void SavePreference(bool Performance) {
    if(!GConfig||GGameUserSettingsIni.IsEmpty())return;
    GConfig->SetBool(Section,Key,Performance,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}
}
