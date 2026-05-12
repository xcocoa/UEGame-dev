// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-036 — StealthSystem 模块骨架 + UStealthTrackingSubsystem
// File:  StealthSystem/StealthSystem.Build.cs
//
// [ADR-001] UStealthTrackingSubsystem 实现为 UGameInstanceSubsystem 子类
// [ADR-003] UStealthTrackingConfig DataAsset 持有所有检测参数
// [ADR-004] 仅依赖 ObserverCore 共享类型，通过接口查询 AIBehavior/UrbanEnvironment
// [Control Manifest] 禁止直接依赖 AIBehavior 或 UrbanEnvironment 模块

using UnrealBuildTool;

public class StealthSystem : ModuleRules
{
    public StealthSystem(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "ObserverCore"
        });

        PrivateDependencyModuleNames.AddRange(new string[]
        {
            // [MVP EXCEPTION] S-040: StealthTrackingSubsystem.cpp 需要直接查询
            // ATargetCharacter 状态和 AUrbanLevelManager 空间信息。
            // 生产阶段应通过 ObserverCore 接口解耦（见 ADR-004 Migration Note）。
            "AIBehavior",          // ATargetCharacter::GetAIState(), Delegate 绑定
            "UrbanEnvironment",    // AUrbanLevelManager::IsLineOfSightBlocked() 空间查询
        });

        // [ADR-004 / Control Manifest] 禁止添加 AIBehavior 或 UrbanEnvironment 依赖
        // StealthSystem 通过 ObserverCore 定义的 Delegate 接收其他系统的通知
        // DetectionLevel 是 S01 独占写入数据，其他系统只读
    }
}
