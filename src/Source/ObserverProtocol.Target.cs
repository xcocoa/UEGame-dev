// ObserverProtocol.Target.cs
// Game target for Observer Protocol

using UnrealBuildTool;
using System.Collections.Generic;

public class ObserverProtocolTarget : TargetRules
{
    public ObserverProtocolTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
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
