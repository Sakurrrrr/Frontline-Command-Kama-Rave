using UnrealBuildTool;
using System.Collections.Generic;
public class FrontlineCommandUEEditorTarget : TargetRules {
    public FrontlineCommandUEEditorTarget(TargetInfo Target) : base(Target) {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("FrontlineOverview");
    }
}
