using UnrealBuildTool;
public class FrontlineOverview : ModuleRules {
    public FrontlineOverview(ReadOnlyTargetRules Target) : base(Target) {
        PCHUsage = PCHUsageMode.NoPCHs;
        PrivateDependencyModuleNames.Add("ApplicationCore");
        PrivateDependencyModuleNames.Add("ShilnaAudio");
        PrivateDependencyModuleNames.AddRange(new[] { "MeshDescription", "StaticMeshDescription", "GeometryCore", "GeometryFramework" });
        if (Target.Platform == UnrealTargetPlatform.Win64) {
            PrivateDependencyModuleNames.Add("RHI");
            PublicSystemLibraries.Add("comdlg32.lib");
            PublicSystemLibraries.Add("iphlpapi.lib");
        }
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "Slate", "SlateCore" });
    }
}
