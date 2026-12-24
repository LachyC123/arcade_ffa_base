using UnrealBuildTool;
public class HaldenWorksTarget : TargetRules
{
	public HaldenWorksTarget(TargetInfo Target) : base(Target) { Type = TargetType.Game; DefaultBuildSettings = BuildSettingsVersion.Latest; IncludeOrderVersion = EngineIncludeOrderVersion.Latest; ExtraModuleNames.AddRange(new string[] { "HaldenLens", "HaldenWorks" }); }
}
