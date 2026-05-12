// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// PrototypeRuntime — 可玩原型模块（潜行跟踪游戏）

using UnrealBuildTool;

public class PrototypeRuntime : ModuleRules
{
    public PrototypeRuntime(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "NavigationSystem",
            "AIModule",
            "InputCore",
            "UMG",
            "InputCamera"   // AObserverPlayerCharacter / AObserverPlayerController
        });

        PrivateDependencyModuleNames.AddRange(new string[]
        {
        });
    }
}
