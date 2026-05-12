// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-006 — SaveSystem 模块骨架
// File:  SaveSystem/SaveSystem.Build.cs
//
// 模块依赖:
//   · Core, CoreUObject, Engine  — UE4 基础层
//   · ObserverCore               — FProgressSaveData, FNarrativeSaveData,
//                                  FOnSaveCorrupted / FOnSaveComplete / FOnLoadComplete
//
// [ADR-001] SaveSystem 作为 UGameInstanceSubsystem 挂载，生命周期由 GameInstance 管理
// [ADR-004] 只能依赖 ObserverCore；禁止直接依赖其他游戏模块
//           跨系统通信通过 ISaveDataProvider 接口实现，不 include 其他系统头文件
// [ADR-005] PostInit() Step 1 — 最先初始化，其他所有子系统依赖存档数据

using UnrealBuildTool;

public class SaveSystem : ModuleRules
{
    public SaveSystem(ReadOnlyTargetRules Target) : base(Target)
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
            "RunLoop",  // SaveSystemSubsystem.cpp 可选获取 RunLoopManagerSubsystem (PostInit 防御性)
        });
    }
}
