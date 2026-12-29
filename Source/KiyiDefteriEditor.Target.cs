using UnrealBuildTool;

public class KiyiDefteriEditorTarget : TargetRules
{
	public KiyiDefteriEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("KiyiDefteri");
	}
}
