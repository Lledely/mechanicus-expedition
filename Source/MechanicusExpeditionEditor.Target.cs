using UnrealBuildTool;

public class MechanicusExpeditionEditorTarget : TargetRules
{
    public MechanicusExpeditionEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("MechanicusExpedition");
    }
}
