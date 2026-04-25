using UnrealBuildTool;

public class UE5Tool2TexEditor : ModuleRules
{
    public UE5Tool2TexEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(
            new[]
            {
                "Core",
                "CoreUObject",
                "Engine",
                "Slate",
                "SlateCore"
            });

        PrivateDependencyModuleNames.AddRange(
            new[]
            {
                "ApplicationCore",
                "AssetRegistry",
                "AssetTools",
                "ContentBrowser",
                "EditorFramework",
                "InputCore",
                "Json",
                "LevelEditor",
                "MaterialEditor",
                "Projects",
                "PropertyEditor",
                "PythonScriptPlugin",
                "ToolMenus",
                "UnrealEd"
            });
    }
}
