using System.IO; using UnrealBuildTool;

/// The body camera's picture. It has its own module because Unreal wants shaders to be known before the game starts.
public class HaldenLens : ModuleRules
{
	public HaldenLens(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.NoPCHs; bUseUnity = false; CppStandard = CppStandardVersion.Cpp20;
		PublicIncludePaths.Add(ModuleDirectory);
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
		PrivateDependencyModuleNames.AddRange(new string[] { "RenderCore", "RHI", "Renderer", "Projects" });
		// ScreenPass.h and PostProcessMaterialInputs.h sit in different folders in different versions of Unreal.
		foreach (string Dir in new string[] { "Private", "Internal" }) { string Path_ = Path.Combine(EngineDirectory, "Source", "Runtime", "Renderer", Dir); if (Directory.Exists(Path_)) PrivateIncludePaths.Add(Path_); }
	}
}
