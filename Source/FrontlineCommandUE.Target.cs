using UnrealBuildTool;
using System.Collections.Generic;
public class FrontlineCommandUETarget : TargetRules {
    public FrontlineCommandUETarget(TargetInfo Target) : base(Target) {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("FrontlineOverview");
    }
}
