using UnrealBuildTool;

public class SynTex : ModuleRules
{
	public SynTex(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
		PrivateDependencyModuleNames.AddRange(new string[] { "GeometryCore", "ImageCore" });

		PublicIncludePaths.Add("SynTex");
	}
}
