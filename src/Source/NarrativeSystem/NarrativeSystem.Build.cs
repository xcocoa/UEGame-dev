// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-042 — NarrativeSystem 模块骨架 + UNarrativeSubsystem
// File:  NarrativeSystem/NarrativeSystem.Build.cs
//
// [ADR-005] NarrativeSystem 是 PostInitSystems 的实现模块之一
// [ADR-004] 通过 Delegate 与 S02/S05/S08/S09/S11 通信，不直接持有其引用
//           唯一例外：依赖 ObserverCore 共享类型（FNarrativeSaveData 等）
// [S03 GDD §6.1] 叙事数据以 JSON 格式存储，通过 Json + JsonUtilities 模块解析

using UnrealBuildTool;

public class NarrativeSystem : ModuleRules
{
    public NarrativeSystem(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "ObserverCore",   // FNarrativeSaveData、FRunConfig 等共享类型
            "Json",           // JSON 叙事数据文件解析
            "JsonUtilities"   // FJsonObjectConverter — 将 JSON 映射到 UStruct
        });

        // PrivateDependencyModuleNames — 仅实现层使用的模块
        PrivateDependencyModuleNames.AddRange(new string[]
        {
            // 无额外私有依赖 — MVP 阶段保持最小化
            // 如需 DataAsset 编辑器支持，在 Editor 目标下添加 "UnrealEd"
        });

        // [ADR-004] 禁止添加其他游戏模块依赖（如 RunLoop、SaveSystem、AIBehavior 等）
        // NarrativeSystem 通过 Delegate 广播与其他系统通信，不直接持有其引用
    }
}
