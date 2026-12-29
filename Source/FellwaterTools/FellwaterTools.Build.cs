using UnrealBuildTool;

public class FellwaterTools : ModuleRules
{
    public FellwaterTools(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
        PrivateDependencyModuleNames.AddRange(new[] {
            "MeshDescription", "StaticMeshDescription", "MeshConversion", "AssetRegistry",
            "ImageCore", "PhysicsCore", "UnrealEd", "Fellwater"
        });
    }
}
