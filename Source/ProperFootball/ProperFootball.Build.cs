using UnrealBuildTool;

public class ProperFootball : ModuleRules
{
	public ProperFootball(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bUseUnity = false;   // v0.15: every file on its own (unity regrouping let one file's helpers clash with another's)
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "Json", "ImageWrapper", "RenderCore", "RHI", "Slate", "SlateCore", "ApplicationCore"
		});

		// Everything the game reads from disk at run time lives under GameData/ (generated) or ArtSource/Packs/ (the owner's packs).
		// NonUFS = loose files next to the pak at the same relative path, read through FPaths::ProjectDir().
		RuntimeDependencies.Add("$(ProjectDir)/GameData/...", StagedFileType.NonUFS);
		// PakData/ goes INSIDE the pak, never as loose files: effects whose licence allows them only built into the game
		RuntimeDependencies.Add("$(ProjectDir)/PakData/...", StagedFileType.UFS);
		RuntimeDependencies.Add("$(ProjectDir)/ArtSource/Packs/R08_Final_93_Club_Stadiums_4K/Goals/...", StagedFileType.NonUFS);
		RuntimeDependencies.Add("$(ProjectDir)/ArtSource/Packs/R08_Final_93_Club_Stadiums_4K/Projection.json", StagedFileType.NonUFS);
		RuntimeDependencies.Add("$(ProjectDir)/ArtSource/Packs/R08_Final_93_Club_Stadiums_4K/Gameplay_Scale.json", StagedFileType.NonUFS);
	}
}
