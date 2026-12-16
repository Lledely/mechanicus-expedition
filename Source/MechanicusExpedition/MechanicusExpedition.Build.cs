using UnrealBuildTool;

public class MechanicusExpedition : ModuleRules
{
    public MechanicusExpedition(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "RenderCore" });
    }
}
