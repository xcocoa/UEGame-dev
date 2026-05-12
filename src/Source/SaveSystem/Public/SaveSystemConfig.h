// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-010 — 自动存档和崩溃恢复
// File:  SaveSystem/Public/SaveSystemConfig.h
//
// USaveSystemConfig — 存档系统调参 DataAsset。
// 所有运行时可调参数通过此 DataAsset 注入，禁止在 SaveSystemSubsystem 中硬编码。
//
// 加载优先级（三级回退）:
//   1. 硬路径 /Game/Data/SaveSystem/DA_SaveSystem_Default
//   2. Config UPROPERTY 在编辑器中的赋值
//   3. CDO 默认值（USaveSystemConfig C++ 默认）
//
// 默认值设计原则:
//   · AutoSaveIntervalSeconds = 30s — 足够频繁但不影响性能
//   · MaxWriteRetries = 3, RetryDelaySeconds = 2.0s — 与历史静态常量一致，保持向后兼容

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SaveSystemConfig.generated.h"

/**
 * USaveSystemConfig
 *
 * 存档系统的数据驱动配置容器（DataAsset）。
 * USaveSystemSubsystem 在 PostInit() 中按三级优先级加载此 DataAsset，
 * 确保所有可调参数均通过外部资产控制，便于策划在不重编译的情况下调整。
 *
 * DataAsset 默认路径: /Game/Data/SaveSystem/DA_SaveSystem_Default
 *
 * 消费者: USaveSystemSubsystem（唯一消费者）
 */
UCLASS(BlueprintType)
class SAVESYSTEM_API USaveSystemConfig : public UDataAsset
{
    GENERATED_BODY()

public:

    // ==========================================================
    // AutoSave 分组
    // ==========================================================

    /**
     * 自动存档触发间隔（秒）。
     * StartAutoSaveTimer() 使用此值设置循环定时器。
     * 建议范围: 30s（短局游戏）~ 180s（长局游戏）。
     */
    UPROPERTY(EditAnywhere, Category = "AutoSave",
        meta = (ClampMin = "5", ClampMax = "300",
                ToolTip = "自动存档间隔（秒）"))
    float AutoSaveIntervalSeconds = 30.0f;

    // ==========================================================
    // Slots 分组
    // ==========================================================

    /**
     * 手动存档槽最大数量。
     * 当前实现仅支持 1 个手动槽（slot_manual_0）。
     * 保留此字段为未来多槽扩展预留扩展点。
     */
    UPROPERTY(EditAnywhere, Category = "Slots",
        meta = (ClampMin = "1", ClampMax = "10"))
    int32 MaxManualSlots = 1;

    // ==========================================================
    // Recovery 分组
    // ==========================================================

    /**
     * 是否启用崩溃恢复检测。
     * 禁用时 WasLastSessionCrash() 始终返回 false，
     * 可用于开发阶段关闭崩溃提示弹窗。
     */
    UPROPERTY(EditAnywhere, Category = "Recovery",
        meta = (ToolTip = "是否启用崩溃恢复"))
    bool bEnableCrashRecovery = true;

    // ==========================================================
    // Write 分组
    // ==========================================================

    /**
     * 写入失败时的最大重试次数。
     * 覆盖 SaveSystemSubsystem 内部静态常量 SaveRetryCount（默认 3）。
     */
    UPROPERTY(EditAnywhere, Category = "Write",
        meta = (ClampMin = "1", ClampMax = "5"))
    int32 MaxWriteRetries = 3;

    /**
     * 每次重试前的等待时间（秒）。
     * 覆盖 SaveSystemSubsystem 内部静态常量 SaveRetryDelaySeconds（默认 2.0s）。
     * 注意: 当前为同步 Sleep，TODO [E-003]: 迁移异步后移除此等待。
     */
    UPROPERTY(EditAnywhere, Category = "Write",
        meta = (ClampMin = "0.5", ClampMax = "10"))
    float RetryDelaySeconds = 2.0f;
};
