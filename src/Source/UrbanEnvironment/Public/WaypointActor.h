// WaypointActor.h
// S-023: AWaypointActor — NPC 巡逻路径点 Actor
// Story: S-023 | Epic: E-004 城市环境系统
//
// 设计要点：
//   - 关卡设计师在编辑器中直接放置 AWaypointActor 并配置 WaypointData 与 ScheduleID
//   - AUrbanLevelManager::CollectWaypoints() 在 BeginPlay 中扫描所有 AWaypointActor，
//     按 ScheduleID 分组、按 OrderIndex 排序后注入 WaypointRegistry
//   - 一个 ScheduleID 对应一条完整的 NPC 巡逻路线（例如 "NPC_Guard_A_DayPatrol"）
//   - OrderIndex 决定路径点在路线中的顺序（0-based，允许非连续值用于插入）
//
// 组件结构：
//   - USceneComponent (根组件) — WaypointData.Location 在 BeginPlay 中同步自 Actor 坐标
//   - UBillboardComponent (仅编辑器) — 可选，用于编辑器可视化
//
// 规则 [G-16]: 本文件不得 include AIBehavior 或 StealthSystem 头文件。
// ADR-004: FWaypointData 来自 ObserverStructs.h（ObserverCore 模块）

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ObserverStructs.h"            // FWaypointData (from ObserverCore)
#include "WaypointActor.generated.h"

// ============================================================
// AWaypointActor
// ============================================================

/**
 * AWaypointActor
 *
 * NPC 巡逻路径点，由关卡设计师在编辑器中放置。
 * 放置此 Actor 并设置 ScheduleID 即可定义一条完整的 NPC 巡逻路线。
 *
 * 使用流程：
 *   1. 在关卡编辑器中放置一组 AWaypointActor
 *   2. 为同一条路线的所有路点设置相同的 ScheduleID（如 "Guard_A_Day"）
 *   3. 通过 OrderIndex 指定路点在路线中的顺序（0, 1, 2, ...）
 *   4. 在 WaypointData 中配置 WaypointID、BehaviorID、StayDuration、NarrativeTriggerID
 *   5. AUrbanLevelManager::CollectWaypoints() 在 BeginPlay 自动收集并排序
 *
 * BeginPlay 行为：
 *   - 将 Actor 的世界坐标写入 WaypointData.Location（编辑器中移动路点位置即可）
 *   - 将自身注册到 AUrbanLevelManager 的 WaypointRegistry（若 Manager 已就绪）
 *
 * 编辑器可视化（仅 WITH_EDITORONLY_DATA）：
 *   - 绘制路点图标（Billboard）
 *   - 绘制路点序号标签（DrawDebugString）
 *   - 绘制同 ScheduleID 路点间的连接线（DrawDebugLine）
 */
UCLASS(BlueprintType, Blueprintable,
    meta = (DisplayName = "Waypoint Actor"))
class URBANENVIRONMENT_API AWaypointActor : public AActor
{
    GENERATED_BODY()

public:

    AWaypointActor();

    // ============================================================
    // AActor Lifecycle Overrides
    // ============================================================

    /**
     * BeginPlay:
     *   1. 将 Actor 世界坐标同步到 WaypointData.Location
     *   2. 将 WaypointData.WaypointID 补充为 Actor Name（若为 NAME_None）
     *   3. 日志记录注册信息
     *
     * 注意：不在此处直接注册到 AUrbanLevelManager，
     * 而是由 AUrbanLevelManager::CollectWaypoints() 主动扫描收集，
     * 保证注册顺序由 Manager 控制（避免初始化竞态）。
     */
    virtual void BeginPlay() override;

#if WITH_EDITOR
    /**
     * 编辑器中移动 Actor 时更新 WaypointData.Location 预览。
     * 仅影响编辑器可视化，不影响运行时行为。
     */
    virtual void PostEditMove(bool bFinished) override;
#endif // WITH_EDITOR

    // ============================================================
    // 路径点配置属性
    // ============================================================

    /**
     * 路径点数据。
     * 包含: WaypointID、BehaviorID、StayDuration、NarrativeTriggerID。
     * WaypointData.Location 在 BeginPlay 时由 Actor 世界坐标自动填充。
     *
     * ADR-004: FWaypointData 定义于 ObserverStructs.h（ObserverCore 模块）
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waypoint")
    FWaypointData WaypointData;

    /**
     * 路径点在 Schedule 路线中的顺序索引（0-based）。
     * AUrbanLevelManager::GetWaypointsForSchedule 按此值升序排列路点。
     * 允许非连续值（例如 0, 10, 20）以便后续插入中间路点而不需要重新编号。
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waypoint",
        meta = (ClampMin = "0", ToolTip = "路点在路线中的顺序（0-based）。同 ScheduleID 路点按此值升序排列。"))
    int32 OrderIndex = 0;

    /**
     * 路线 Schedule 标识符。
     * 同一条 NPC 巡逻路线上所有路点共用相同的 ScheduleID。
     * S-023 命名约定："{NPC_Name}_{TimeOfDay}_{RouteType}"
     *   例如："Guard_A_Day_Patrol", "Civilian_B_Night_Wander"
     *
     * 为 NAME_None 时此路点不会被 CollectWaypoints 收集（用于调试禁用）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Waypoint",
        meta = (ToolTip = "路线 ID。同一路线所有路点使用相同值。NAME_None 表示禁用此路点。"))
    FName ScheduleID = NAME_None;

    // ============================================================
    // 只读访问器（供 AUrbanLevelManager 和 S02 使用）
    // ============================================================

    /**
     * 获取运行时已填充世界坐标的 WaypointData 副本。
     * BeginPlay 完成前调用此函数将返回 Location = ZeroVector 的数据。
     */
    UFUNCTION(BlueprintPure, Category = "Waypoint")
    FWaypointData GetWaypointData() const { return WaypointData; }

    /** 路点所属的 Schedule ID */
    UFUNCTION(BlueprintPure, Category = "Waypoint")
    FName GetScheduleID() const { return ScheduleID; }

    /** 路点在路线中的顺序索引 */
    UFUNCTION(BlueprintPure, Category = "Waypoint")
    int32 GetOrderIndex() const { return OrderIndex; }

private:

    /**
     * 将 Actor 的世界坐标同步到 WaypointData.Location。
     * 由 BeginPlay 和 PostEditMove 调用。
     */
    void SyncLocationFromActorTransform();
};
