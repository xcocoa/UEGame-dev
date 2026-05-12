// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-017 — InputCamera 模块骨架 + 输入映射
// File:  InputCamera/InputCamera.Build.cs

using UnrealBuildTool;

public class InputCamera : ModuleRules
{
    public InputCamera(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "InputCore",
            "ObserverCore"
        });

        // InputComponent 所在模块（UE 4.26 中随 Engine 分发，无需单独列出）
        // 若日后升级至 5.x 需拆出 "EnhancedInput" 依赖

        PrivateDependencyModuleNames.AddRange(new string[]
        {
            // 暂无私有依赖；占位留存，便于后续扩展
        });
    }
}
