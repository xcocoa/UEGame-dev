// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-005 — UObserverGameInstance 和 PostInitSystems()
// File:  ObserverCore/Public/ObserverGameInstance.h
//
// [ADR-001] 所有持久化系统作为 UGameInstanceSubsystem 挂载
// [ADR-005] PostInitSystems 按固定顺序初始化

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Types/ObserverStructs.h"
#include "ObserverGameInstance.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogObserverInit, Log, All);

/**
 * UObserverGameInstance
 *
 * 游戏入口点。负责:
 * 1. 验证所有 UGameInstanceSubsystem 已创建
 * 2. 执行两阶段初始化的 Phase 2 (PostInitSystems)
 *
 * [ADR-001] 所有持久化系统作为 UGameInstanceSubsystem 挂载
 * [ADR-005] PostInitSystems 按固定顺序初始化
 *
 * 使用方法:
 *   在 Project Settings -> Maps & Modes -> Game Instance Class 中
 *   将此类设置为游戏实例类。
 */
UCLASS()
class OBSERVERCORE_API UObserverGameInstance : public UGameInstance
{
    GENERATED_BODY()

public:
    /** UGameInstance override — Phase 2 初始化入口 */
    virtual void Init() override;

protected:
    /**
     * PostInitSystems
     * Phase 2 有序初始化 [ADR-005]
     *
     * 调用时机: UGameInstance::Init() 完成（Phase 1）后立即执行
     * 执行顺序:
     *   Step 1: S11 (SaveSystem)        — 最先，其他系统依赖存档数据
     *   Step 2: S05 (RunLoop)           — 依赖 S11 存档数据
     *   Step 3: S03 (Narrative)         — 依赖 S05 章节状态
     *   Step 4: S10 (Scoring/Rating)    — 依赖 S05 运行配置
     *   Step 5: S01 (StealthTracking)   — 依赖 S05 运行配置
     *   Step 6: S08 (UI/HUD)            — 最后，依赖所有系统数据
     *
     * [AC-2] 每步记录带耗时的日志
     * [AC-4] TODO 占位符在对应 Epic 实现时替换为实际调用
     */
    void PostInitSystems();

    /**
     * ValidateSubsystemsCreated
     *
     * 验证所有必需的 GameInstanceSubsystem 已被 UE4 创建。
     * UE4 在 UGameInstance::Init() 调用 Super::Init() 时
     * 自动创建所有已注册的 UGameInstanceSubsystem 实例。
     *
     * [AC-3] 检查 5 个必需子系统（S11/S05/S03/S10/S01）
     *         S08 使用 Widget 而非 Subsystem，延迟验证
     *
     * @return true  所有必需子系统均已就绪
     * @return false 一个或多个子系统缺失（将记录 Error 日志）
     */
    bool ValidateSubsystemsCreated() const;
};
