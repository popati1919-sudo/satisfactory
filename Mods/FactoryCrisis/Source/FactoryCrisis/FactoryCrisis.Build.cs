using UnrealBuildTool;
public class FactoryCrisis : ModuleRules {
    public FactoryCrisis(ReadOnlyTargetRules Target) : base(Target) {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new string[] {"Core","CoreUObject","Engine","Json"});
    }
}
