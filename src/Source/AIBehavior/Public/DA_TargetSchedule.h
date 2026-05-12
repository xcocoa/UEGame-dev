// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-033 — 日程路线系统 (DataAsset 驱动)
// File:  AIBehavior/Public/DA_TargetSchedule.h
//
// UDA_TargetSchedule — NPC 日程路线 DataAsset
//
// 设计要点 (GDD §3.2.1):
//   · EWaypointBehavior / EMovementSpeed 枚举在本文件定义（AI 行为模块内聚）
//   · FScheduleWaypoint 含 WorldPosition —— DataAsset 直接存储世界坐标，
//     避免运行时跨模块查询 AWaypointActor（遵循 ADR-004 禁止跨游戏模块直接依赖）
//   · WaypointID(FName) 与 AWaypointActor.WaypointData.WaypointID 对应，
//     仅用于调试标识，不参与运行时路径查找
//   · bIsLoopEnd = true 的路径点触发 CurrentWaypointIndex 归零（GDD EC-07）
//   · NarrativeTriggerID 非空时广播 OnNarrativeTriggerReached（GDD §3.2.1, ADR-002）
//
// DataAsset 命名约定: DA_Schedule_{CharacterID}_Ch{ChapterIndex}_{TimeOfDay}
//   示例: DA_Schedule_Guard_A_Ch0_Day, DA_Schedule_Civilian_B_Ch1_Night
// 资产路径约定: /Game/Data/AI/Schedules/
//
// [ADR-003] 每角色每章节每时段一份资产，由 ATargetCharacter::HandleRunStarted 动态加载

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Types/ObserverEnums.h"     // ETimeOfDay (TOD_Day / TOD_Night)
#include "Types/ObserverStructs.h"   // FRunConfig — 用于 MatchesRunConfig() 验证
#include "DA_TargetSchedule.generated.h"

// ============================================================
// 枚举：EWaypointBehavior
// ============================================================

/**
 * 路径点到达后执行的行为类型 (GDD §3.2.1)
 *
 * 执行顺序:
 *   PASS_THROUGH      → 立即前往下一路径点（无停顿）
 *   PAUSE             → 原地停留 PauseDuration 秒后继续
 *   LOOK_AROUND       → 依次转向 LookDirections 中各方向（每方向停留 LookDurationPerDir 秒）后继续
 *   INTERACT_WITH_PROP→ 与场景道具交互（S-034 填充逻辑，当前占位）后继续
 *   NARRATIVE_WAIT    → 广播 NarrativeTriggerID，等待 S03 调用 ResumeFollowing() 后继续
 */
UENUM(BlueprintType)
enum class EWaypointBehavior : uint8
{
    /** 直接通过，不停留 */
    PASS_THROUGH        UMETA(DisplayName = "Pass Through"),

    /** 在路径点停留 PauseDuration 秒 (GDD EC-02: 合法范围 0.5 ~ 60.0 s) */
    PAUSE               UMETA(DisplayName = "Pause"),

    /** 依次转向 LookDirections 中各方向（Yaw 精度 ±5°），每方向停留 1 s (GDD §3.2.1) */
    LOOK_AROUND         UMETA(DisplayName = "Look Around"),

    /** 与场景道具交互（占位，S-034 填充逻辑） */
    INTERACT_WITH_PROP  UMETA(DisplayName = "Interact With Prop"),

    /**
     * 叙事等待：到达时广播 NarrativeTriggerID，
     * 等待 S03 NarrativeSubsystem 调用 UScheduleComponent::ResumeFollowing() 后继续。
     * NarrativeTriggerID 必须为非 NAME_None，否则退化为 PASS_THROUGH（GDD EC-?）
     */
    NARRATIVE_WAIT      UMETA(DisplayName = "Narrative Wait"),
};

// ============================================================
// 枚举：EMovementSpeed
// ============================================================

/**
 * NPC 移动速度档位 (GDD §3.2.3)
 * 具体速度值由 UAIBehaviorConfig 配置，此处为档位枚举：
 *   WALK      = 120 cm/s（常规巡逻）
 *   FAST_WALK = 180 cm/s（加速巡逻，ALERT/SEARCHING 状态自动切换至此档）
 */
UENUM(BlueprintType)
enum class EMovementSpeed : uint8
{
    /** 普通行走：120 cm/s (GDD §3.2.3) */
    WALK                UMETA(DisplayName = "Walk  120cm/s"),

    /** 快速行走：180 cm/s；ALERT / SEARCHING 状态下自动启用 (GDD §3.2.3) */
    FAST_WALK           UMETA(DisplayName = "Fast Walk  180cm/s"),
};

// ============================================================
// 结构体：FScheduleWaypoint
// ============================================================

/**
 * 单个路径点的完整配置数据 (GDD §3.2.1)
 *
 * 关卡设计师在 UDA_TargetSchedule 的 Waypoints 数组中填写此结构，
 * 配合 WorldPosition 字段直接存储世界坐标（无需运行时跨模块查询 AWaypointActor）。
 */
USTRUCT(BlueprintType)
struct AIBEHAVIOR_API FScheduleWaypoint
{
    GENERATED_BODY()

    // ------------------------------------------------------------------
    // 路径点标识
    // ------------------------------------------------------------------

    /**
     * 路径点逻辑 ID，与对应 AWaypointActor.WaypointData.WaypointID 一致。
     * 仅用于调试标识和编辑器提示，运行时移动目标由 WorldPosition 决定。
     * NAME_None 表示匿名路径点（仅 WorldPosition 有效）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity",
        meta = (ToolTip = "调试用 ID，对应 AWaypointActor.WaypointData.WaypointID；运行时移动目标由 WorldPosition 决定"))
    FName WaypointID = NAME_None;

    /**
     * 路径点在世界中的坐标（厘米）。
     * 由关卡设计师填入（与 AWaypointActor 的位置对应），或由编辑器工具自动同步。
     * UScheduleComponent 使用此坐标作为 NavMesh 移动目标（GDD §3.2.3）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Position",
        meta = (ToolTip = "路径点世界坐标（cm）；作为 NavMesh 移动目标"))
    FVector WorldPosition = FVector::ZeroVector;

    // ------------------------------------------------------------------
    // 行为配置
    // ------------------------------------------------------------------

    /** 到达路径点后执行的行为类型 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior")
    EWaypointBehavior BehaviorType = EWaypointBehavior::PASS_THROUGH;

    /**
     * PAUSE 行为的停留时长（秒）。
     * 合法范围: [0.5, 60.0] (GDD EC-02)。
     * 仅 BehaviorType == PAUSE 时生效。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior",
        meta = (ClampMin = "0.5", ClampMax = "60.0", UIMin = "0.5", UIMax = "60.0",
                EditCondition = "BehaviorType == EWaypointBehavior::PAUSE",
                ToolTip = "PAUSE 行为停留时长（s）；范围 [0.5, 60.0]"))
    float PauseDuration = 2.0f;

    /**
     * LOOK_AROUND 行为的目标朝向序列（仅 Yaw 分量有效，Pitch/Roll 忽略）。
     * NPC 依次旋转到每个 Yaw 并停留 LookDurationPerDirection 秒，完成后继续。
     * 约束: Yaw 在 [-180, 180]；数组为空时退化为 PASS_THROUGH (GDD §3.2.1)。
     * 仅 BehaviorType == LOOK_AROUND 时生效。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior",
        meta = (EditCondition = "BehaviorType == EWaypointBehavior::LOOK_AROUND",
                ToolTip = "LOOK_AROUND 朝向序列（仅 Yaw 生效）；空数组时退化为 PASS_THROUGH"))
    TArray<FRotator> LookDirections;

    /**
     * LOOK_AROUND 每个方向的停留时长（秒）。
     * 默认 1.0s。合法范围: [0.1, 10.0]。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Behavior",
        meta = (ClampMin = "0.1", ClampMax = "10.0",
                EditCondition = "BehaviorType == EWaypointBehavior::LOOK_AROUND",
                ToolTip = "LOOK_AROUND 每方向停留时长（s）"))
    float LookDurationPerDirection = 1.0f;

    // ------------------------------------------------------------------
    // 移动配置
    // ------------------------------------------------------------------

    /**
     * 移动到此路径点时使用的速度档位。
     * ALERT/SEARCHING 状态下 UScheduleComponent 强制使用 FAST_WALK（GDD §3.2.3）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement",
        meta = (ToolTip = "移动速度档位；ALERT/SEARCHING 状态下忽略此值，自动切换 FAST_WALK"))
    EMovementSpeed MovementSpeed = EMovementSpeed::WALK;

    // ------------------------------------------------------------------
    // 叙事触发
    // ------------------------------------------------------------------

    /**
     * 叙事触发 ID（可选）。
     * 非 NAME_None 时：UScheduleComponent 到达此路径点并开始执行行为前，
     * 广播 ATargetCharacter::OnNarrativeTriggerReached(NarrativeTriggerID)。
     * Consumer: S03 NarrativeSubsystem 订阅以激活对应叙事节点 [ADR-002]。
     * BehaviorType == NARRATIVE_WAIT 时必须非 NAME_None，否则退化为 PASS_THROUGH。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Narrative",
        meta = (ToolTip = "叙事触发 ID；非空时广播 OnNarrativeTriggerReached；S03 订阅 [ADR-002]"))
    FName NarrativeTriggerID = NAME_None;

    // ------------------------------------------------------------------
    // 循环控制
    // ------------------------------------------------------------------

    /**
     * 是否为路线的循环末尾。
     * true 时：到达此路径点并完成行为后，CurrentWaypointIndex 归零 (GDD EC-07)。
     * 每条路线应恰好有一个 bIsLoopEnd = true 的路径点（通常为最后一个）。
     * false 时：正常推进到 CurrentWaypointIndex + 1。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loop",
        meta = (ToolTip = "true = 路线末尾，到达后 CurrentWaypointIndex 归零 (GDD EC-07)"))
    bool bIsLoopEnd = false;
};

// ============================================================
// UDA_TargetSchedule
// ============================================================

/**
 * UDA_TargetSchedule
 *
 * NPC 日程路线 DataAsset。每角色每章节每时段一份资产。[ADR-003]
 *
 * 资产命名约定:  DA_Schedule_{CharacterID}_Ch{ChapterIndex}_{TimeOfDay}
 *   示例: DA_Schedule_Guard_A_Ch0_Day
 * 资产路径约定: /Game/Data/AI/Schedules/
 *
 * 使用流程:
 *   1. 关卡设计师在此 DataAsset 的 Waypoints 数组中配置路径点（含 WorldPosition）
 *   2. ATargetCharacter::HandleRunStarted 根据 FRunConfig 动态加载对应资产
 *      加载路径: /Game/Data/AI/Schedules/DA_Schedule_{CharID}_Ch{N}_{TOD}
 *   3. ATargetCharacter::HandleEnvironmentReady 调用 UScheduleComponent::LoadSchedule()
 *   4. UScheduleComponent::StartFollowing() 开始路线跟随
 */
UCLASS(BlueprintType)
class AIBEHAVIOR_API UDA_TargetSchedule : public UDataAsset
{
    GENERATED_BODY()

public:

    // ------------------------------------------------------------------
    // 资产标识
    // ------------------------------------------------------------------

    /**
     * 此日程对应的角色 ID，应与 FRunConfig.CharacterID 匹配。
     * 运行时由 MatchesRunConfig() 校验一致性（不一致则警告）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity",
        meta = (ToolTip = "对应角色 ID；应与 FRunConfig.CharacterID 一致"))
    FName CharacterID = NAME_None;

    /**
     * 此日程对应的章节索引，应与 FRunConfig.ChapterIndex 匹配。
     * 0-based，对应游戏章节编号。范围 [0, N)。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity",
        meta = (ClampMin = "0", ToolTip = "对应章节索引（0-based）；应与 FRunConfig.ChapterIndex 一致"))
    int32 ChapterIndex = 0;

    /**
     * 此日程对应的时段（白天 / 夜晚）。
     * 应与 FRunConfig.TimeOfDay 匹配。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity",
        meta = (ToolTip = "对应时段；应与 FRunConfig.TimeOfDay 一致"))
    ETimeOfDay TimeOfDay = ETimeOfDay::TOD_Day;

    // ------------------------------------------------------------------
    // 路线数据
    // ------------------------------------------------------------------

    /**
     * 路径点数组（有序，0-based）。
     * UScheduleComponent 按数组顺序依次移动到各路径点。
     *
     * 约束:
     *   · 至少 1 个路径点（IsValidSchedule() 检验）
     *   · 建议 3 ~ 10 个路径点构成完整巡逻路线
     *   · 恰好有 1 个路径点的 bIsLoopEnd = true（通常为最后一个）
     *   · 每个路径点的 WorldPosition 必须在 NavMesh 可达区域内
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Route",
        meta = (ToolTip = "路径点数组（有序）；至少 1 个；末尾路径点 bIsLoopEnd = true"))
    TArray<FScheduleWaypoint> Waypoints;

    // ------------------------------------------------------------------
    // 工具方法
    // ------------------------------------------------------------------

    /**
     * 检查此资产是否与指定 RunConfig 匹配（三项全部一致）。
     * @param Config  当前运行配置
     * @return true = CharacterID / ChapterIndex / TimeOfDay 三项全部匹配
     */
    UFUNCTION(BlueprintPure, Category = "Schedule|Validation")
    bool MatchesRunConfig(const FRunConfig& Config) const
    {
        return CharacterID == Config.CharacterID
            && ChapterIndex == Config.ChapterIndex
            && TimeOfDay    == Config.TimeOfDay;
    }

    /**
     * 检查路径点数组是否有效（Num >= 1）。
     * @return true = Waypoints.Num() >= 1
     */
    UFUNCTION(BlueprintPure, Category = "Schedule|Validation")
    bool IsValidSchedule() const
    {
        return Waypoints.Num() > 0;
    }

    /**
     * 获取指定索引处的路径点（边界检查）。
     * @param Index   路径点索引（0-based）
     * @param OutWaypoint  输出的路径点数据
     * @return true = 索引合法，OutWaypoint 已填充
     */
    UFUNCTION(BlueprintPure, Category = "Schedule|Data")
    bool GetWaypointAt(int32 Index, FScheduleWaypoint& OutWaypoint) const
    {
        if (!Waypoints.IsValidIndex(Index))
        {
            return false;
        }
        OutWaypoint = Waypoints[Index];
        return true;
    }

    /**
     * 获取路径点总数。
     * @return Waypoints.Num()
     */
    UFUNCTION(BlueprintPure, Category = "Schedule|Data")
    int32 GetWaypointCount() const { return Waypoints.Num(); }
};
