using UnrealBuildTool;

public class ProceduralTreeEditor : ModuleRules
{
	public ProceduralTreeEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"ProceduralTreeRuntime",
				"ProceduralMeshComponent",
				"MeshDescription",
				"StaticMeshDescription"
			}
		);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"Slate",
				"SlateCore",
				"InputCore",
				"EditorStyle",
				"UnrealEd",
				"PropertyEditor",
				"AssetTools",
				"AssetRegistry",
				"ToolMenus",
				"ContentBrowser",
				"LevelEditor",
				"MaterialEditor",
				"RenderCore",
				"RHI",
				"Projects",
				"ImageWrapper",
				"Landscape"
			}
		);
	}
}
