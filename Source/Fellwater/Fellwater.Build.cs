using UnrealBuildTool;

public class Fellwater : ModuleRules
{
	public Fellwater(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
		PrivateDependencyModuleNames.AddRange(new[] { "InputCore", "PhysicsCore", "RenderCore", "RHI", "Slate", "SlateCore" });
	}
}
