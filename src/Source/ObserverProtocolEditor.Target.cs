// ObserverProtocolEditor.Target.cs
// Editor target for Observer Protocol

using UnrealBuildTool;
using System.Collections.Generic;

public class ObserverProtocolEditorTarget : TargetRules
{
    public ObserverProtocolEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V2;
        ExtraModuleNames.AddRange(new string[]
        {
            "ObserverCore",
            "SaveSystem",
            "RunLoop",
            "InputCamera",
            "UrbanEnvironment",
            "AIBehavior",
            "StealthSystem",
            "NarrativeSystem",
            "ScoringSystem",
            "UIHUD",
            "PrototypeRuntime"
        });
    }
}
