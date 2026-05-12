// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-047 — ScoringSystem 模块骨架
// File:  ScoringSystem/ScoringSystem.Build.cs
//
// [ADR-003] 评分权重/阈值通过 UScoringConfig (UDataAsset) 注入，禁止硬编码
// [ADR-004] 通过 Delegate 与 S01/S05 通信，不直接持有其引用
// [ADR-005] ScoringRatingSubsystem 是 PostInitSystems Step 5 (S10) 的实现模块

using UnrealBuildTool;

public class ScoringSystem : ModuleRules
{
    public ScoringSystem(ReadOnlyTargetRules Target) : base(Target)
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
        PrivateDependencyModuleNames.AddRange(new string[]
        {
            "StealthSystem",   // ScoringRatingSubsystem.cpp 读取 DetectionLevel 状态
            "RunLoop",         // ScoringRatingSubsystem.cpp 调用 OnRatingReceived 回调
        });

        // [ADR-004] 禁止添加其他游戏模块依赖（如 StealthSystem、RunLoop、Narrative 等）
        // ScoringSystem 通过订阅 Delegate 与其他系统通信，不直接持有模块引用
        // S05 回调通过 RunLoopManagerSubsystem::OnRatingReceived() 传递评分结果
    }
}
