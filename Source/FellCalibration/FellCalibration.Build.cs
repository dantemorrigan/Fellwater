using UnrealBuildTool;

public class FellCalibration : ModuleRules
{
	public FellCalibration(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.Add("Core");
		PrivateDependencyModuleNames.AddRange(new[] { "CoreUObject", "Engine", "Renderer", "RenderCore", "RHI" });
	}
}
