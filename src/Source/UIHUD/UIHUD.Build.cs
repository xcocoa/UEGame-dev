// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-049 — UIHUD 模块骨架 + 屏幕状态机
// File:  UIHUD/UIHUD.Build.cs
//
// [ADR-002] UIHUD 作为 Presentation 层唯一允许订阅高层事件的模块
// [ADR-003] DA_UIHUDConfig DataAsset 存储所有 UI 参数
// [ADR-005] UIHUD PostInit Step 6（最后初始化）
// [TR-S08-002] 纯展示架构，零游戏逻辑
//
// 依赖约束:
//   - 允许: Core / CoreUObject / Engine / ObserverCore / UMG / Slate / SlateCore
//   - 禁止: StealthSystem / AIBehavior / NarrativeSystem 等游戏逻辑模块 [AC-11]

using UnrealBuildTool;

public class UIHUD : ModuleRules
{
    public UIHUD(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "ObserverCore",  // 共享枚举/结构体/委托 [ADR-004]
            "UMG",           // UUserWidget 及 UMG 控件系统
            "Slate",         // Slate 渲染层
            "SlateCore"      // Slate 核心类型
        });

        PrivateDependencyModuleNames.AddRange(new string[]
        {
            // 无私有游戏模块依赖 — Presentation 层通过委托通信 [TR-S08-002]
        });

        // [AC-11] 明确禁止添加以下游戏逻辑模块:
        //   StealthSystem / AIBehavior / NarrativeSystem / RunLoop
        //   SaveSystem / InputCamera / UrbanEnvironment
        // 所有跨系统通信通过 ObserverCore 中定义的动态多播委托完成
    }
}
