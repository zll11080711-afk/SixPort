using UnrealBuildTool;
public class SixPort : ModuleRules
{
    public SixPort(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.NoPCHs;
        bUseUnity = false;
        PublicDependencyModuleNames.AddRange(new [] {"Core", "CoreUObject", "Engine", "FactoryGame", "SML"});
        PrivateDependencyModuleNames.AddRange(new [] {"Slate", "SlateCore", "InputCore", "UMG", "AssetRegistry", "RenderCore", "RHI", "DeveloperSettings", "AbstractInstance"});
    }
}
