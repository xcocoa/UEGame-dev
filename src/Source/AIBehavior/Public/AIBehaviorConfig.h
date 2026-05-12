// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-029 — AIBehavior 模块骨架 + ATargetCharacter
// File:  AIBehavior/Public/AIBehaviorConfig.h
//
// 定义 AIBehavior 模块的两个 DataAsset 配置类：
//   · UDA_AIParameters  — GDD §7.1~7.4 全部可调参数（感知 / 状态机 / 行为 / 路人）
//   · UDA_TargetSchedule — GDD §3.2.1 角色日程配置（FScheduleWaypoint 数组）
//
// [ADR-003] 所有 UPROPERTY 必须含 Category、ClampMin/Max、ToolTip
// [ADR-003] 三级回退机制：指定路径 → 默认路径 → C++ CDO 默认值
// [ADR-004] 配套枚举 EWaypointBehavior / EMovementSpeed 定义于本文件（S02 私有，不进 ObserverCore）

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DA_TargetSchedule.h"       // FScheduleWaypoint, EWaypointBehavior, EMovementSpeed
#include "AIBehaviorConfig.generated.h"

// ============================================================
// EWaypointBehavior, EMovementSpeed, FScheduleWaypoint
// 全部定义在 DA_TargetSchedule.h (通过上方 #include 引入)
// ============================================================

// ============================================================
// UDA_AIParameters — AI 感知 / 状态机 / 行为 / 路人全量可调参数 (GDD §7.1~7.4)
// [ADR-003] DataAsset 驱动，三级回退：指定资产 → 默认资产 → CDO 默认值
// ============================================================
UCLASS(BlueprintType)
class AIBEHAVIOR_API UDA_AIParameters : public UDataAsset
{
    GENERATED_BODY()

public:

    // -----------------------------------------------------------------------
    // GDD §7.1 — 感知参数（Perception Parameters）
    // -----------------------------------------------------------------------

    /** 主视野半角 — ROUTINE 状态（度）GDD §3.3.2: 55° */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Perception|FOV",
        meta = (ClampMin = "0.0", ClampMax = "180.0",
                ToolTip = "ROUTINE 状态下的主视野半角（度）；超出此角进入周边视野区；GDD §3.3.2 = 55°"))
    float FOVHalfAngle_Routine = 55.0f;

    /** 主视野半角 — ALERT 状态（度）GDD §3.3.2: 70° */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Perception|FOV",
        meta = (ClampMin = "0.0", ClampMax = "180.0",
                ToolTip = "ALERT 状态下的主视野半角（度）；GDD §3.3.2 = 70°"))
    float FOVHalfAngle_Alert = 70.0f;

    /** 主视野半角 — SEARCHING 状态（度）GDD §3.3.2: 80° */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Perception|FOV",
        meta = (ClampMin = "0.0", ClampMax = "180.0",
                ToolTip = "SEARCHING 状态下的主视野半角（度）；GDD §3.3.2 = 80°"))
    float FOVHalfAngle_Searching = 80.0f;

    /** 主视野半角 — SUSPICIOUS 状态（度）GDD §3.3.2: 90° */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Perception|FOV",
        meta = (ClampMin = "0.0", ClampMax = "180.0",
                ToolTip = "SUSPICIOUS 状态下的主视野半角（度）；GDD §3.3.2 = 90°"))
    float FOVHalfAngle_Suspicious = 90.0f;

    /** 视觉感知距离 — ROUTINE 状态（cm） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Perception|Range",
        meta = (ClampMin = "0.0", ClampMax = "5000.0",
                ToolTip = "ROUTINE 状态视觉感知有效距离（cm），1800 cm = 18 m；GDD §7.1"))
    float VisualRange_Routine = 1800.0f;

    /** 视觉感知距离 — ALERT 状态（cm） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Perception|Range",
        meta = (ClampMin = "0.0", ClampMax = "5000.0",
                ToolTip = "ALERT 状态视觉感知有效距离（cm）；GDD §7.1"))
    float VisualRange_Alert = 2200.0f;

    /** 视觉感知距离 — SEARCHING 状态（cm） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Perception|Range",
        meta = (ClampMin = "0.0", ClampMax = "5000.0",
                ToolTip = "SEARCHING 状态视觉感知有效距离（cm）；GDD §7.1"))
    float VisualRange_Searching = 2500.0f;

    /** 视觉感知距离 — SUSPICIOUS 状态（cm）GDD §3.3.2: 2800cm */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Perception|Range",
        meta = (ClampMin = "0.0", ClampMax = "5000.0",
                ToolTip = "SUSPICIOUS 状态视觉感知有效距离（cm）；GDD §3.3.2 = 2800 cm"))
    float VisualRange_Suspicious = 2800.0f;

    /** 听觉感知半径 — ROUTINE 状态（cm） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Perception|Hearing",
        meta = (ClampMin = "0.0", ClampMax = "3000.0",
                ToolTip = "ROUTINE 状态听觉感知半径（cm），800 cm = 8 m；GDD §7.1"))
    float HearingRadius_Routine = 800.0f;

    /** 听觉感知半径 — ALERT 状态（cm） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Perception|Hearing",
        meta = (ClampMin = "0.0", ClampMax = "3000.0",
                ToolTip = "ALERT 状态听觉感知半径（cm）；GDD §7.1"))
    float HearingRadius_Alert = 1200.0f;

    /** 听觉感知半径 — SEARCHING 状态（cm）GDD §3.3.3: 1600cm */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Perception|Hearing",
        meta = (ClampMin = "0.0", ClampMax = "3000.0",
                ToolTip = "SEARCHING 状态听觉感知半径（cm）；GDD §3.3.3 = 1600 cm"))
    float HearingRadius_Searching = 1600.0f;

    /** 听觉感知半径 — SUSPICIOUS 状态（cm）GDD §3.3.3: 2000cm */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Perception|Hearing",
        meta = (ClampMin = "0.0", ClampMax = "3000.0",
                ToolTip = "SUSPICIOUS 状态听觉感知半径（cm）；GDD §3.3.3 = 2000 cm"))
    float HearingRadius_Suspicious = 2000.0f;

    /**
     * 个人空间半径（cm）。
     * 玩家进入此范围时强制切换到 TAS_Suspicious 状态。
     * Consumer: S01 FTargetPerceptionParams.PersonalSpaceRadius
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Perception|PersonalSpace",
        meta = (ClampMin = "50.0", ClampMax = "500.0",
                ToolTip = "个人空间半径（cm），进入即强制 SUSPICIOUS，250 cm = 2.5 m；GDD §7.1"))
    float PersonalSpaceRadius = 250.0f;

    /**
     * 周边视野因子（0-1）。
     * PeripheralHalfAngle = FOVHalfAngle * PeripheralZoneFactor。
     * Consumer: S01 FTargetPerceptionParams.PeripheralHalfAngle 计算
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Perception|FOV",
        meta = (ClampMin = "1.0", ClampMax = "4.0",
                ToolTip = "周边视野扩展因子；PeripheralHalfAngle = FOVHalfAngle × PeripheralZoneFactor；GDD §7.1"))
    float PeripheralZoneFactor = 1.78f;

    // -----------------------------------------------------------------------
    // GDD §7.2 — 状态机参数（Alert State Machine Parameters）
    // -----------------------------------------------------------------------

    /** 从 ROUTINE 切换到 ALERT 所需的 AlertLevel 阈值 [0,1] */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|StateMachine|Threshold",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "AlertLevel 超过此值时从 ROUTINE 切换到 ALERT；GDD §7.2"))
    float AlertThreshold_ToAlert = 0.4f;

    /** 从 ALERT 切换到 SEARCHING 所需的 AlertLevel 阈值 [0,1] */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|StateMachine|Threshold",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "AlertLevel 超过此值时从 ALERT 切换到 SEARCHING；GDD §7.2"))
    float AlertThreshold_ToSearching = 0.7f;

    /** 从 SEARCHING 切换到 SUSPICIOUS 所需的 AlertLevel 阈值 [0,1] */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|StateMachine|Threshold",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "AlertLevel 超过此值时从 SEARCHING 切换到 SUSPICIOUS；GDD §7.2"))
    float AlertThreshold_ToSuspicious = 0.9f;

    /**
     * AlertLevel 滞后（Hysteresis）防抖值。
     * 状态切换后，AlertLevel 需下降至 (切换阈值 - AlertDecayHysteresis) 才能回退。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|StateMachine|Hysteresis",
        meta = (ClampMin = "0.0", ClampMax = "0.5",
                ToolTip = "状态切换滞后防抖值；回退阈值 = 切换阈值 - AlertDecayHysteresis；GDD §7.2"))
    float AlertDecayHysteresis = 0.1f;

    /** AlertLevel 基础累积速率（/s，ROUTINE 状态下检测到玩家时） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|StateMachine|Rates",
        meta = (ClampMin = "0.0", ClampMax = "5.0",
                ToolTip = "ROUTINE 状态下 AlertLevel 基础累积速率（/s）；GDD §7.2"))
    float BaseAccumulationRate = 0.15f;

    /** AlertLevel 基础衰减速率（/s，脱离感知范围后） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|StateMachine|Rates",
        meta = (ClampMin = "0.0", ClampMax = "5.0",
                ToolTip = "脱离感知范围后 AlertLevel 衰减速率（/s）；GDD §7.2"))
    float BaseDecayRate = 0.08f;

    /** ROUTINE 状态下的 AlertLevel 累积灵敏度倍率 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|StateMachine|Sensitivity",
        meta = (ClampMin = "0.1", ClampMax = "10.0",
                ToolTip = "ROUTINE 状态下 AlertLevel 累积速率乘数；GDD §7.2"))
    float AlertSensitivity_Routine = 1.0f;

    /** ALERT 状态下的 AlertLevel 累积灵敏度倍率 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|StateMachine|Sensitivity",
        meta = (ClampMin = "0.1", ClampMax = "10.0",
                ToolTip = "ALERT 状态下 AlertLevel 累积速率乘数（更敏感）；GDD §7.2"))
    float AlertSensitivity_Alert = 1.5f;

    /** SEARCHING 状态下的 AlertLevel 累积灵敏度倍率 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|StateMachine|Sensitivity",
        meta = (ClampMin = "0.1", ClampMax = "10.0",
                ToolTip = "SEARCHING 状态下 AlertLevel 累积速率乘数；GDD §7.2"))
    float AlertSensitivity_Searching = 2.0f;

    /** SUSPICIOUS 状态下的 AlertLevel 累积灵敏度倍率 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|StateMachine|Sensitivity",
        meta = (ClampMin = "0.1", ClampMax = "10.0",
                ToolTip = "SUSPICIOUS 状态下 AlertLevel 累积速率乘数（最高）；GDD §7.2"))
    float AlertSensitivity_Suspicious = 3.0f;

    /** ALERT 状态下的衰减速率乘数（更慢衰减） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|StateMachine|Rates",
        meta = (ClampMin = "0.0", ClampMax = "2.0",
                ToolTip = "ALERT 状态下衰减速率乘数；DecayRate = BaseDecayRate × DecayMultiplier_Alert；GDD §7.2"))
    float DecayMultiplier_Alert = 0.5f;

    /** SEARCHING 状态下的衰减速率乘数 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|StateMachine|Rates",
        meta = (ClampMin = "0.0", ClampMax = "2.0",
                ToolTip = "SEARCHING 状态下衰减速率乘数；GDD §7.2"))
    float DecayMultiplier_Searching = 0.3f;

    /** SUSPICIOUS 状态下的衰减速率乘数（最慢衰减，几乎不衰减） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|StateMachine|Rates",
        meta = (ClampMin = "0.0", ClampMax = "2.0",
                ToolTip = "SUSPICIOUS 状态下衰减速率乘数；GDD §7.2"))
    float DecayMultiplier_Suspicious = 0.1f;

    /** ALERT 状态最短驻留时间（秒），防止快速回弹 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|StateMachine|Duration",
        meta = (ClampMin = "0.0", ClampMax = "30.0",
                ToolTip = "进入 ALERT 后最少维持时长（秒）；防止 AlertLevel 快速下降导致频繁闪烁；GDD §7.2"))
    float MinStateDuration_Alert = 3.0f;

    /** SEARCHING 状态最短驻留时间（秒） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|StateMachine|Duration",
        meta = (ClampMin = "0.0", ClampMax = "60.0",
                ToolTip = "进入 SEARCHING 后最少维持时长（秒）；GDD §7.2"))
    float MinStateDuration_Searching = 8.0f;

    /** SUSPICIOUS 状态最短驻留时间（秒） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|StateMachine|Duration",
        meta = (ClampMin = "0.0", ClampMax = "60.0",
                ToolTip = "进入 SUSPICIOUS 后最少维持时长（秒）；GDD §7.2"))
    float MinStateDuration_Suspicious = 5.0f;

    /**
     * 从 SUSPICIOUS 切换到 ALERT 所需的确认时间（秒）。
     * 玩家必须在 SUSPICIOUS 视野内持续暴露 ConfirmationTime 秒才触发。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|StateMachine|Duration",
        meta = (ClampMin = "0.0", ClampMax = "10.0",
                ToolTip = "SUSPICIOUS 升级为 ALERT 所需持续暴露时间（秒）；GDD §7.2"))
    float ConfirmationTime = 1.5f;

    // -----------------------------------------------------------------------
    // GDD §7.3 — 行为参数（Behavior Parameters）
    // -----------------------------------------------------------------------

    /** NPC 自然转头的最短间隔时间（秒） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Behavior|Glance",
        meta = (ClampMin = "0.5", ClampMax = "30.0",
                ToolTip = "NPC ROUTINE 巡逻时自然转头的最短间隔（秒）；GDD §7.3"))
    float NaturalGlanceInterval_Min = 3.0f;

    /** NPC 自然转头的最长间隔时间（秒） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Behavior|Glance",
        meta = (ClampMin = "1.0", ClampMax = "60.0",
                ToolTip = "NPC ROUTINE 巡逻时自然转头的最长间隔（秒）；GDD §7.3"))
    float NaturalGlanceInterval_Max = 8.0f;

    /**
     * ALERT 状态驻留时间（秒）。
     * 在此时间内如未再次检测到刺激，AlertLevel 开始衰减。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Behavior|Duration",
        meta = (ClampMin = "0.0", ClampMax = "60.0",
                ToolTip = "ALERT 状态下无刺激时的驻留时间（秒）；GDD §7.3"))
    float AlertResidenceTime = 10.0f;

    /** SEARCHING 状态下在最后已知位置的等待时间（秒） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Behavior|Duration",
        meta = (ClampMin = "0.0", ClampMax = "60.0",
                ToolTip = "SEARCHING 状态下 NPC 在末知位置的等待时间（秒）；GDD §7.3"))
    float SearchWaitTime = 5.0f;

    /** SEARCHING 状态下搜索半径（cm） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Behavior|Search",
        meta = (ClampMin = "100.0", ClampMax = "2000.0",
                ToolTip = "SEARCHING 状态下 NavMesh 采样搜索半径（cm）；GDD §7.3"))
    float SearchRadius = 800.0f;

    /** ROUTINE 状态下的步行速度（cm/s） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Behavior|Speed",
        meta = (ClampMin = "50.0", ClampMax = "500.0",
                ToolTip = "ROUTINE 状态下 NPC 步行速度（cm/s）；GDD §7.3 WalkSpeed_Normal"))
    float WalkSpeed_Normal = 120.0f;

    /** ALERT 状态下的步行速度（cm/s） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Behavior|Speed",
        meta = (ClampMin = "50.0", ClampMax = "600.0",
                ToolTip = "ALERT 状态下 NPC 步行速度（cm/s）；GDD §7.3 WalkSpeed_Alert"))
    float WalkSpeed_Alert = 180.0f;

    /** SUSPICIOUS 状态下的步行速度（cm/s） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Behavior|Speed",
        meta = (ClampMin = "50.0", ClampMax = "600.0",
                ToolTip = "SUSPICIOUS 状态下 NPC 步行速度（cm/s）；GDD §7.3 WalkSpeed_Suspicious"))
    float WalkSpeed_Suspicious = 150.0f;

    // -----------------------------------------------------------------------
    // GDD §7.4 — 路人 NPC 参数（Crowd NPC Parameters）
    // -----------------------------------------------------------------------

    /**
     * 场景内并发 Crowd NPC 最大数量。
     * 超出上限的请求由 ADetourCrowdAIController 排队等待。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Crowd",
        meta = (ClampMin = "0", ClampMax = "100",
                ToolTip = "并发 Crowd NPC 数量上限；超出时新请求排队；GDD §7.4"))
    int32 MaxCrowdAgents = 30;

    /** Crowd NPC 步行速度（cm/s） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Crowd",
        meta = (ClampMin = "50.0", ClampMax = "300.0",
                ToolTip = "路人 NPC 步行速度（cm/s）；GDD §7.4"))
    float CrowdWalkSpeed = 100.0f;

    /** 路人中静止站立比例 [0,1]（与 SittingAgentRatio 相加 <= 1） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Crowd",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "路人中随机静止站立的比例 [0,1]；与 SittingAgentRatio 之和 <= 1；GDD §7.4"))
    float StandingAgentRatio = 0.3f;

    /** 路人中坐下比例 [0,1] */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Crowd",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "路人中随机坐下的比例 [0,1]；与 StandingAgentRatio 之和 <= 1；GDD §7.4"))
    float SittingAgentRatio = 0.2f;

    /** 站立路人的最短驻留时长（秒） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Crowd",
        meta = (ClampMin = "1.0", ClampMax = "300.0",
                ToolTip = "静止站立路人的最短驻留时长（秒）；GDD §7.4"))
    float StandingDuration_Min = 5.0f;

    /** 站立路人的最长驻留时长（秒） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Crowd",
        meta = (ClampMin = "1.0", ClampMax = "600.0",
                ToolTip = "静止站立路人的最长驻留时长（秒）；GDD §7.4"))
    float StandingDuration_Max = 30.0f;

    /**
     * Crowd NPC LOD 距离（cm）。
     * 超过此距离的路人 NPC 切换到低精度 LOD（减少 Tick 频率）。
     * GDD §7.4: LOD at 1500 cm。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Crowd",
        meta = (ClampMin = "500.0", ClampMax = "5000.0",
                ToolTip = "Crowd NPC 切换低精度 LOD 的距离阈值（cm），1500 cm = 15 m；GDD §7.4"))
    float CrowdLODDistance = 1500.0f;
};

// ============================================================
// UDA_TargetSchedule — 完整定义在 DA_TargetSchedule.h
// 通过顶部 #include "DA_TargetSchedule.h" 引入
// ============================================================
