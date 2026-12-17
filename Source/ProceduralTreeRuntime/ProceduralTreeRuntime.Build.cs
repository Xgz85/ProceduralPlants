using UnrealBuildTool;

public class ProceduralTreeRuntime : ModuleRules
{
	public ProceduralTreeRuntime(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"RenderCore",
				"RHI",
				"Projects",
				"MeshDescription",
				"StaticMeshDescription",
				"PCG",
				"ProceduralMeshComponent",
				"Foliage",
				"Landscape",
				"PhysicsCore"
			}
		);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"Slate",
				"SlateCore"
			}
		);
	}
}
