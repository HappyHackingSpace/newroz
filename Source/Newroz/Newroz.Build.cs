using UnrealBuildTool;

public class Newroz : ModuleRules
{
	public Newroz(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// Each file is compiled on its own: in a unity build the file-local helpers of unrelated files share one
		// scope, so two pull requests that each compile can break the build once both are merged
		bUseUnity = false;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "AIModule", "AssetRegistry", "Json", "UMG", "Slate", "SlateCore", "Landscape", "RenderCore" });
		PrivateDependencyModuleNames.Add("ProceduralMeshComponent");
		PrivateDependencyModuleNames.Add("AnimationCore");
	}
}
