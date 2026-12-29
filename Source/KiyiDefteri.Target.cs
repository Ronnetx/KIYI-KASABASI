using UnrealBuildTool;

public class KiyiDefteriTarget : TargetRules
{
	public KiyiDefteriTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("KiyiDefteri");
	}
}
