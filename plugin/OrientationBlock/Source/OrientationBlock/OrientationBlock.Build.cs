using UnrealBuildTool;

public class OrientationBlock : ModuleRules
{
    public OrientationBlock(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        bUseUnity = false;
        RuntimeDependencies.Add("$(PluginDir)/Resources/Icon128.png", StagedFileType.NonUFS);
        RuntimeDependencies.Add("$(PluginDir)/LICENSE.txt", StagedFileType.NonUFS);
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "FactoryGame", "SML", "InputCore" });
        PrivateDependencyModuleNames.AddRange(new[] { "AbstractInstance", "Slate", "SlateCore" });
    }
}
