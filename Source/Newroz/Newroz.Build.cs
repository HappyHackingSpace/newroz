using UnrealBuildTool;

public class Newroz : ModuleRules
{
	public Newroz(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "AIModule", "AssetRegistry", "Json", "UMG", "Slate", "SlateCore", "Landscape" });
	}
}
