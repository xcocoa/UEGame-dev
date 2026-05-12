// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-011 — RunLoop Module Skeleton | S-015 — ObservationProgress 和 IntelBonus
// File:  RunLoop/Public/RunLoopConfig.h
//
// URunLoopConfig — DataAsset，持有 GameFlowSystem GDD 中定义的全部 8 个 Tuning Knobs。
// 设计约束:
//   · 所有调参值必须通过此 DataAsset 配置，禁止在代码中硬编码 [ADR-001, coding-standards]。
//   · 默认值与 meta 中的 ClampMin/ClampMax 与 GDD Tuning Knobs 表格一致。
//   · 修改此文件中的字段时需同步更新 GDD 相应章节。

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "RunLoopConfig.generated.h"

/**
 * URunLoopConfig
 *
 * DataAsset，集中存储 RunLoop 模块的所有运行时可调参数（Tuning Knobs）。
 * 默认资产路径: /Game/Data/RunLoop/DA_RunLoop_Default
 *
 * Owner:     RunLoop 模块 (S05 — GameFlowSystem)
 * Consumers: URunLoopManagerSubsystem（读取配置）, 关卡设计师（通过 DataAsset 编辑器调参）
 *
 * 加载优先级（由 URunLoopManagerSubsystem 实现三级回退）:
 *   1. 指定路径资产 DA_RunLoop_Default
 *   2. 在编辑器中赋值的 Config UPROPERTY
 *   3. CDO 默认值（此文件中的 C++ 默认值）
 */
UCLASS(BlueprintType)
class RUNLOOP_API URunLoopConfig : public UDataAsset
{
    GENERATED_BODY()

public:

    // ------------------------------------------------------------------
    // Tuning Knob #1: MinChapterCompletion
    // GDD 来源: GameFlowSystem — 章节解锁条件
    // 用途: 解锁下一章节所需最低通关次数。
    // ------------------------------------------------------------------

    /**
     * 解锁下一章节所需的最低通关次数。
     * S05 在 Chapter Unlocked 判断时使用此值作为阈值。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RunLoop|Progression",
        meta = (ClampMin = "1", ClampMax = "5",
                ToolTip = "解锁下一章节所需最低通关次数 [1, 5]"))
    int32 MinChapterCompletion = 1;

    // ------------------------------------------------------------------
    // Tuning Knob #2: ObservationProgressPerTrigger
    // GDD 来源: GameFlowSystem — 观察进度系统
    // 用途: 每次观察触发点激活时增加的观察进度量（百分比）。
    // ------------------------------------------------------------------

    /**
     * 每次触发观察点时累积的观察进度（百分比）。
     * 与 ObservationProgressThreshold 配合决定何时获得情报加成。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RunLoop|Observation",
        meta = (ClampMin = "5.0", ClampMax = "50.0",
                ToolTip = "每次观察触发点增加的进度量（百分比）[5, 50]"))
    float ObservationProgressPerTrigger = 15.0f;

    // ------------------------------------------------------------------
    // Tuning Knob #3: ObservationProgressThreshold
    // GDD 来源: GameFlowSystem — 情报加成解锁阈值
    // 用途: 观察进度累积到此阈值时激活 IntelBonusModifier 加成。
    // ------------------------------------------------------------------

    /**
     * 激活情报加成所需的观察进度阈值（百分比）。
     * 达到此值后，FRunConfig.IntelBonusModifier 将被应用于检测公式。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RunLoop|Observation",
        meta = (ClampMin = "10.0", ClampMax = "100.0",
                ToolTip = "激活情报加成的观察进度阈值（百分比）"))
    float ObservationProgressThreshold = 100.0f;

    // ------------------------------------------------------------------
    // Tuning Knob #4: IntelBonusModifier
    // GDD 来源: GameFlowSystem — 情报优势修正
    // 用途: 达到观察阈值后，对 S01 检测速率应用的缩减修正系数。
    // ------------------------------------------------------------------

    /**
     * 情报优势修正系数，填入 FRunConfig.IntelBonusModifier。
     * S01 检测公式: detection_rate *= (1 - IntelBonusModifier)
     * 0 = 无加成; 0.5 = 检测速率减半（上限）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RunLoop|Observation",
        meta = (ClampMin = "0.0", ClampMax = "0.5",
                ToolTip = "情报优势修正系数 [0, 0.5]；S01 使用此值缩减检测速率"))
    float IntelBonusModifier = 0.15f;

    // ------------------------------------------------------------------
    // Tuning Knob #4b: ObservationSuccessBonus
    // GDD 来源: GameFlowSystem — S-015 成功运行额外观察进度奖励
    // 用途: 运行成功时（结算 Step 5c）额外奖励的观察进度（百分比）。
    //       与 ObservationProgressPerTrigger 分开配置，允许独立调整奖励力度。
    // ------------------------------------------------------------------

    /**
     * 成功完成运行时，结算 Step 5c 额外累加的观察进度（百分比）。
     * 仅 ERunResult::RR_Success 时生效；Fail / Abandoned 不增加进度。
     * 上限截断至 100.0f（ObservationProgressThreshold）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RunLoop|Observation",
        meta = (ClampMin = "0.0", ClampMax = "50.0",
                ToolTip = "成功运行额外奖励的观察进度(百分比)[0,50]; 与ObservationProgressPerTrigger叠加推进情报加成解锁"))
    float ObservationSuccessBonus = 25.0f;

    // ------------------------------------------------------------------
    // Tuning Knob #5: MaxRunAttempts
    // GDD 来源: GameFlowSystem — 连续失败上限
    // 用途: 单章节最大允许尝试次数（超出后触发难度自适应叙事分支）。
    // ------------------------------------------------------------------

    /**
     * 单章节最大允许尝试次数（含失败和放弃）。
     * 超出后 S03 将评估难度自适应叙事分支。
     * 99 为游戏上限（实际无限制）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RunLoop|Difficulty",
        meta = (ClampMin = "1", ClampMax = "99",
                ToolTip = "单章节最大尝试次数 [1, 99]；超出后触发叙事难度自适应"))
    int32 MaxRunAttempts = 99;

    // ------------------------------------------------------------------
    // Tuning Knob #6: AutoSaveIntervalSeconds
    // GDD 来源: GameFlowSystem — 自动存档策略
    // 用途: 运行中自动触发存档的时间间隔。
    // ------------------------------------------------------------------

    /**
     * 运行中自动存档时间间隔（秒）。
     * S11 SaveSystem 定时调用；过短影响性能，过长增加进度丢失风险。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RunLoop|SaveSystem",
        meta = (ClampMin = "10.0", ClampMax = "120.0",
                ToolTip = "自动存档时间间隔（秒）[10, 120]"))
    float AutoSaveIntervalSeconds = 30.0f;

    // ------------------------------------------------------------------
    // Tuning Knob #7: RunStartGracePeriodSeconds
    // GDD 来源: GameFlowSystem — 运行开始保护期
    // 用途: 运行开始后的短暂无敌/无检测保护期（避免加载帧导致误判）。
    // ------------------------------------------------------------------

    /**
     * 运行开始后的检测豁免保护期（秒）。
     * 在此时间内 S01 暂停检测计算，防止关卡加载或过场动画期间误触发失败。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RunLoop|Timing",
        meta = (ClampMin = "0.0", ClampMax = "5.0",
                ToolTip = "运行开始检测豁免保护期（秒）[0, 5]"))
    float RunStartGracePeriodSeconds = 2.0f;

    // ------------------------------------------------------------------
    // Tuning Knob #8: AbandonConfirmTimeSeconds
    // GDD 来源: GameFlowSystem — 放弃确认交互
    // 用途: 玩家按下放弃键后，需持续按住的确认时间（防止误操作）。
    // ------------------------------------------------------------------

    /**
     * 放弃运行所需的按键持续时间（秒）。
     * 玩家需连续按住放弃键达此时长才触发 RequestEndRun(ERunResult::RR_Abandoned)。
     * 防止误触发，同时提供视觉进度反馈。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RunLoop|UX",
        meta = (ClampMin = "1.0", ClampMax = "10.0",
                ToolTip = "放弃运行确认按键持续时间（秒）[1, 10]"))
    float AbandonConfirmTimeSeconds = 3.0f;
};
