using UnrealBuildTool;
public class HaldenWorksEditorTarget : TargetRules
{
	public HaldenWorksEditorTarget(TargetInfo Target) : base(Target) { Type = TargetType.Editor; DefaultBuildSettings = BuildSettingsVersion.Latest; IncludeOrderVersion = EngineIncludeOrderVersion.Latest; ExtraModuleNames.AddRange(new string[] { "HaldenLens", "HaldenWorks" }); }
}
