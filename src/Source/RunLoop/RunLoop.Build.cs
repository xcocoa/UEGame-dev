// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-011 — RunLoop 模块骨架
// File:  RunLoop/RunLoop.Build.cs
//
// [ADR-005] RunLoop 是 PostInitSystems Step 2 的实现模块
// [ADR-004] 仅依赖 ObserverCore 共享类型，不跨模块引用其他游戏系统

using UnrealBuildTool;

public class RunLoop : ModuleRules
{
    public RunLoop(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "ObserverCore"
        });

        // PrivateDependencyModuleNames — 仅实现层使用的模块
        // 如需 DataAsset 编辑器支持，在 Editor 目标下添加 "UnrealEd"
        PrivateDependencyModuleNames.AddRange(new string[]
        {
            // 无额外私有依赖 — MVP 阶段保持最小化
        });

        // [ADR-004] 禁止添加其他游戏模块依赖（如 StealthTracking、Narrative 等）
        // RunLoop 通过 Delegate 广播与其他系统通信，不直接持有其引用
    }
}
