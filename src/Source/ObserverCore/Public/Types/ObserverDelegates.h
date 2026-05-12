// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-004 — Define Shared Delegates
// File:  ObserverCore/Public/Types/ObserverDelegates.h
//
// 规则:
//   · DECLARE_DYNAMIC_MULTICAST_DELEGATE_* 系列宏，供 Blueprint 与 C++ 双向绑定
//   · 命名规范: FOn[Subject][Verb]
//   · 参数 >= 3 封装为 USTRUCT [G-08]
//     当前列表最大参数数为 2，所有 payload 均已在 ObserverStructs.h 定义的
//     结构体中完成打包，无需新增包装结构体。
//   · 规则 [G-15]: ObserverStructs.h 可 include 本文件；反向禁止——
//     本文件 include ObserverStructs.h，ObserverStructs.h 不得 include 本文件。
//   · 按系统分组，每组带 Owner / Consumer 注释
//
// 系统分布（共 31 个 Delegate）:
//   S01 × 6  |  S02 × 2  |  S03 × 6  |  S05 × 3  |  S06 × 3
//   S07 × 2  |  S08 × 5  |  S10 × 1  |  S11 × 3

#pragma once

#include "CoreMinimal.h"
#include "Types/ObserverStructs.h"
#include "ObserverDelegates.generated.h"

/**
 * UHT anchor — 空结构体，确保本文件被 UHT 扫描。
 * UBT 仅将包含 UCLASS/USTRUCT/UENUM 的头文件加入 UHT manifest，
 * 纯 DECLARE_DYNAMIC_MULTICAST_DELEGATE 文件不会被扫描，导致其他模块
 * 引用本文件中的 delegate 类型时 UHT 报 "Unrecognized type" 错误。
 */
USTRUCT()
struct FObserverDelegatesAnchor
{
    GENERATED_BODY()
};

// ============================================================
// S01 — Stealth Tracking System Delegates
// Owner:     UStealthTrackingSubsystem
// Consumers: S05 (GameFlow), S08 (HUD), S09 (Audio), S10 (Rating)
// ============================================================

/**
 * FOnDetectionLevelChanged
 * 被发现度数值变化（高频，每帧可能广播）。
 * Consumer: S08 HUD 仪表实时绑定 [NewLevel ∈ 0, 1]。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnDetectionLevelChanged,
    float, NewLevel
);

/**
 * FOnTrackingStateChanged
 * 跟踪状态枚举变化（状态机跃迁时广播）。
 * Consumer: S08 颜色/晕影渲染切换；S09 音乐紧张度调整。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnTrackingStateChanged,
    ETrackingState, OldState,
    ETrackingState, NewState
);

/**
 * FOnMissionFailed
 * 任务失败事件（DetectionLevel 达到 1.0 或 BoundaryTimeout）。
 * Consumer: S05 触发 GMS_RunEnd 流程；S08 显示失败界面。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnMissionFailed,
    EMissionFailReason, Reason
);

/**
 * FOnMissionSuccess
 * 任务成功事件（目标触发点到达且未被发现）。
 * Consumer: S05 触发 GMS_RunEnd 流程；S10 进入结算计算。
 * [TriggerID: 触发成功的叙事/任务节点 ID; DetectionLevel: 结束时的暴露值]
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnMissionSuccess,
    FName,  TriggerID,
    float,  DetectionLevel
);

/**
 * FOnNearDetection
 * 接近被发现阈值警告（DetectionLevel > 0.8 时广播）。
 * Consumer: S09 触发心跳音效。
 * 注: 无参数，消费者自行查询当前 DetectionLevel。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnNearDetection);

/**
 * FOnSuspicionEvent
 * 警觉事件通知（每次 TrackingState 跃迁时携带完整快照）。
 * Consumer: S10 RatingSystem 统计 Caution/Danger 次数与时间戳。
 * Payload: FSuspicionEventData（PreviousState, NewState, DetectionLevel, Timestamp）。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnSuspicionEvent,
    FSuspicionEventData, EventData
);

// ============================================================
// S02 — Character AI Behavior System Delegates
// Owner:     AIBehavior 模块（UTargetAISubsystem / ABehaviorController）
// Consumers: S01 (检测公式), S03 (叙事触发)
// ============================================================

/**
 * FOnTargetAlertStateChanged
 * 目标 NPC AI 行为状态变化。
 * Consumer: S01 以 NewState 计算 F_alert 修正因子。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnTargetAlertStateChanged,
    ETargetAIState, NewState
);

/**
 * FOnNarrativeTriggerReached
 * 目标 NPC 抵达携带叙事触发 ID 的路径点。
 * Consumer: S03 UNarrativeSubsystem 激活对应对话节点。
 * [TriggerID 对应 FWaypointData.NarrativeTriggerID]
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnNarrativeTriggerReached,
    FName, TriggerID
);

// ============================================================
// S03 — Branching Narrative System Delegates
// Owner:     UNarrativeSubsystem
// Consumers: S05 (章节解锁), S08 (UI 面板显示), S09 (语音播放)
// ============================================================

/**
 * FOnDialogueStart
 * 新对话节点开始播放。
 * Consumer: S08 显示 DialoguePanel 并暂停玩家输入。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnDialogueStart,
    FName, NodeID
);

/**
 * FOnChoiceRequired
 * 分支对话需要玩家选择选项。
 * Consumer: S08 显示 ChoicePanel 并列出可选项。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnChoiceRequired,
    FName, NodeID
);

/**
 * FOnChapterUnlocked
 * 新章节解锁（首次满足前置条件时广播）。
 * Consumer: S05 更新 ChapterAvailability；S08 显示解锁提示。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnChapterUnlocked,
    FName,  CharacterID,
    int32,  ChapterIndex
);

/**
 * FOnChapterCompleted
 * 章节通关完成（ERunResult::RR_Success 且叙事节点结算完毕）。
 * Consumer: S05 触发结算流程；S10 进入评分计算。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnChapterCompleted,
    FName,  CharacterID,
    int32,  ChapterIndex
);

/**
 * FOnEndingUnlocked
 * 角色特定结局条件满足，解锁结局。
 * Consumer: S05 更新持久化状态；S08 显示结局解锁提示。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnEndingUnlocked,
    FName, CharacterID,
    FName, EndingID
);

/**
 * FOnVoiceLineTrigger
 * 叙事节点请求播放特定语音。
 * Consumer: S09 AudioSubsystem 加载并播放对应语音资产。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnVoiceLineTrigger,
    FName, LineID
);

// ============================================================
// S05 — Run Loop Management Delegates
// Owner:     URunLoopSubsystem
// Consumers: 所有系统（RunStarted 触发初始化，RunEnded 触发结算）
// ============================================================

/**
 * FOnRunStarted
 * 新运行周期开始，携带完整运行配置。
 * Consumer: 所有系统读取 FRunConfig 完成本次运行的参数初始化。
 * Payload: FRunConfig（CharacterID, ChapterIndex, TimeOfDay, PhaseDefinitions, …）。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnRunStarted,
    FRunConfig, Config
);

/**
 * FOnRunEnded
 * 运行周期结束（成功、失败或放弃）。
 * Consumer: S03 叙事结算分支；S10 触发评分计算。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnRunEnded,
    ERunResult, Result,
    FRunConfig,  Config
);

/**
 * FOnUnlockTriggered
 * 解锁条件满足，通知各消费系统处理解锁内容。
 * Consumer: S04 InventorySystem 装备解锁；S08 显示解锁提示弹窗。
 * Payload: FUnlockData（UnlockID, UnlockType, ContentID）。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnUnlockTriggered,
    FUnlockData, Data
);

// ============================================================
// S06 — Urban Environment System Delegates
// Owner:     AUrbanLevelManager
// Consumers: S09 (环境音效), S01 (光照遮蔽修正)
// ============================================================

/**
 * FOnTimeOfDaySet
 * 关卡时间段切换（关卡加载完成后广播一次）。
 * Consumer: S09 切换昼夜环境音轨；S01 重算光照遮蔽修正系数。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnTimeOfDaySet,
    ETimeOfDay, NewTimeOfDay
);

/**
 * FOnPlayerExitMissionBoundary
 * 玩家离开任务边界，开始离场倒计时。
 * Consumer: S01 启动边界超时计时器；S08 显示边界警告 UI。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPlayerExitMissionBoundary);

/**
 * FOnMissionBoundaryFailed
 * 边界超时倒计时归零，判定任务失败。
 * Consumer: S01 广播 FOnMissionFailed(MFR_NotAtScene)。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMissionBoundaryFailed);

// ============================================================
// S07 — Input & Camera System Delegates
// Owner:     InputCamera 模块（UMovementComponent / UCameraController）
// Consumers: S01 (F_move 修正因子), S09 (脚步音效)
// ============================================================

/**
 * FOnMovementStateChanged
 * 玩家移动姿态枚举变化（Idle/Walk/Run/Crouch/Cover）。
 * Consumer: S01 以 NewState 更新 F_move 检测修正；S09 切换脚步音效层。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnMovementStateChanged,
    EMovementState, OldState,
    EMovementState, NewState
);

/**
 * FOnDodgeTriggered
 * 玩家执行闪躲动作。
 * Consumer: S09 触发闪躲动作音效。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDodgeTriggered);

// ============================================================
// S08 — UI/HUD System Delegates
// Owner:     UIHUD 模块（UHUDWidget / UDialogueWidget）
// Consumers: S03 (叙事流程推进), S05 (返回大厅流程), S07 (输入屏蔽)
// ============================================================

/**
 * FOnDialogueFinished
 * 当前对话序列播放完毕（玩家点击继续或自动推进）。
 * Consumer: S03 推进叙事图至下一节点。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDialogueFinished);

/**
 * FOnChoiceSelected
 * 玩家在 ChoicePanel 中选择了一个选项。
 * Consumer: S03 记录选择并跳转到对应叙事分支。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnChoiceSelected,
    FName, OptionID
);

/**
 * FOnUIStateChanged
 * UI 整体开关状态变化（任意覆盖型面板打开或关闭时广播）。
 * Consumer: S07 根据 bIsOpen 屏蔽或恢复玩家输入响应。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnUIStateChanged,
    bool, bIsOpen
);

/**
 * FOnResultDismissed
 * 玩家在结果界面点击"确认/继续"，关闭结果界面。
 * Consumer: S05 收到通知后切换回 GMS_Lobby 状态。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnResultDismissed);

/**
 * FOnResultScreenReady
 * 结果界面完成动画并处于可交互状态。
 * Consumer: S05 确认 RUN_END 流程推进条件满足，解锁后续逻辑。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnResultScreenReady);

// ============================================================
// S10 — Scoring & Rating System Delegates
// Owner:     UScoringRatingSubsystem
// Consumers: S05 (解锁条件判断), S08 (结果界面渲染), S11 (最佳评级持久化)
// ============================================================

/**
 * FOnRatingCalculated
 * 本次运行的评分计算全部完成，携带完整评分结果。
 * Consumer: S05 检查解锁条件；S08 填充结果界面数据。
 * Payload: FRatingData（Grade, FinalScore, 分项得分, 统计数据）。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnRatingCalculated,
    FRatingData, RatingData
);

// ============================================================
// S11 — Save System Delegates
// Owner:     USaveSystemSubsystem
// Consumers: S08 (存档状态通知)
// NOTE: S11 delegates (FOnSaveCorrupted, FOnSaveComplete, FOnLoadComplete)
//       are declared locally in SaveSystemSubsystem.h for UHT cross-module
//       compatibility. See SaveSystem/Public/SaveSystemSubsystem.h.
// ============================================================
