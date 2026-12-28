using UnrealBuildTool;

public class FellwaterEditorTarget : TargetRules
{
	public FellwaterEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("Fellwater");
		ExtraModuleNames.Add("FellwaterTools");
	}
}
