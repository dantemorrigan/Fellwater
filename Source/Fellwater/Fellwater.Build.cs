using UnrealBuildTool;
using System.IO;

public class Fellwater : ModuleRules
{
	public Fellwater(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
		PrivateDependencyModuleNames.AddRange(new[] { "InputCore", "PhysicsCore", "RenderCore", "RHI", "Slate", "SlateCore", "MoviePlayer", "ProceduralMeshComponent" });
		// Keep the hand and flashlight credits readable alongside a packaged build.
		RuntimeDependencies.Add("$(ProjectDir)/ArtSource/Drive/Hands/SOURCES.md", StagedFileType.NonUFS);

		string Nvidia = Path.Combine(ModuleDirectory, "..", "..", "Plugins", "NVIDIA");
		bool HasStreamline = Target.Platform == UnrealTargetPlatform.Win64
			&& File.Exists(Path.Combine(Nvidia, "DLSS", "DLSS.uplugin"))
			&& File.Exists(Path.Combine(Nvidia, "StreamlineDLSSG", "StreamlineDLSSG.uplugin"))
			&& File.Exists(Path.Combine(Nvidia, "StreamlineReflex", "StreamlineReflex.uplugin"));
		PrivateDefinitions.Add("FELL_WITH_NVIDIA=" + (HasStreamline ? "1" : "0"));
		if (HasStreamline)
		{
			PrivateDependencyModuleNames.AddRange(new[] { "DLSSBlueprint", "StreamlineDLSSGBlueprint", "StreamlineReflexBlueprint" });
		}
	}
}
