using UnrealBuildTool;

public class Unreal10th_CoverAssault : ModuleRules
{
    public Unreal10th_CoverAssault(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "UMG", "AIModule"
        });
        PrivateDependencyModuleNames.AddRange(new[] { "Slate", "SlateCore", "NavigationSystem", "Niagara" });
        if (Target.bBuildEditor)
            PrivateDependencyModuleNames.AddRange(new[] { "UnrealEd", "UMGEditor", "KismetCompiler", "AssetRegistry" });
    }
}
