using UnrealBuildTool;

public class OrientationBlockEditor : ModuleRules
{
    public OrientationBlockEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        bUseUnity = false;
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "FactoryGame", "SML", "OrientationBlock", "UnrealEd",
            "AssetRegistry", "Kismet", "MeshDescription", "StaticMeshDescription", "PhysicsCore"
        });
    }
}
