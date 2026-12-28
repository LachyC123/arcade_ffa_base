using System; using System.Reflection; using UnrealBuildTool;

public class HaldenWorks : ModuleRules
{
	public HaldenWorks(ReadOnlyTargetRules Target) : base(Target)
	{
		// Core/ is plain C++ that knows nothing about Unreal, so it is compiled without Unreal's shared headers and one file at a time.
		PCHUsage = PCHUsageMode.NoPCHs; bUseUnity = false; CppStandard = CppStandardVersion.Cpp20;
		PublicIncludePaths.Add(ModuleDirectory);
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "AudioMixer" });
		PrivateDependencyModuleNames.AddRange(new string[] { "HaldenLens", "RenderCore", "RHI", "Slate", "SlateCore", "PhysicsCore", "GeometryCore", "GeometryFramework" });
		Quiet(this, "ShadowVariableWarningLevel"); Quiet(this, "UnsafeTypeCastWarningLevel");
	}

	/// These settings have moved between versions of Unreal, so they are looked for instead of named.
	static void Quiet(object Rules, string Name)
	{
		foreach (object On in new object[] { Rules, Rules.GetType().GetProperty("CppCompileWarningSettings")?.GetValue(Rules) })
		{
			if (On == null) continue; PropertyInfo P = On.GetType().GetProperty(Name); FieldInfo F = On.GetType().GetField(Name);
			try { if (P != null && P.CanWrite) P.SetValue(On, Enum.Parse(Nullable.GetUnderlyingType(P.PropertyType) ?? P.PropertyType, "Off")); else if (F != null) F.SetValue(On, Enum.Parse(Nullable.GetUnderlyingType(F.FieldType) ?? F.FieldType, "Off")); } catch (Exception) { }
		}
	}
}
