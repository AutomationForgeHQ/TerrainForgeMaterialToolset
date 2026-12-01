using UnrealBuildTool;

public class TerrainForgeMaterialToolset : ModuleRules
{
	public TerrainForgeMaterialToolset(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "TerrainForgeMaterial", "ToolsetRegistry", "Landscape"
		});
		PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "AssetRegistry", "Json", "Projects" });
		if (Target.Version.MajorVersion > 5 || Target.Version.MinorVersion >= 9)
		{
			// 5.9 moved the tool call results into their own module (the tests read one).
			PrivateDependencyModuleNames.Add("AsyncFunctionResult");
		}
	}
}
