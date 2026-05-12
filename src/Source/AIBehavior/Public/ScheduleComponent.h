// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-033 — 日程路线系统 (DataAsset 驱动)
//        S-035 — 叙事触发集成：SetActiveTriggerIDs / IsTriggerIDActive (AC-5)
// File:  AIBehavior/Public/ScheduleComponent.h
//
// UScheduleComponent — NPC 日程路线跟随组件
//
// 设计要点 (GDD §3.2.2):
//   · 由 ATargetCharacter 持有，通过 LoadSchedule() 注入 UDA_TargetSchedule
//   · StartFollowing() / PauseFollowing() / ResumeFollowing() 控制路线执行状态
//   · 每个路径点到达后执行 EWaypointBehavior，完成后 AdvanceToNextWaypoint()
//   · bIsLoopEnd = true 时 CurrentWaypointIndex 归零（GDD EC-07）
//   · NavMesh 移动失败：等待 3s 重试最多 3 次，仍失败则跳过到下一路径点（GDD §3.2.3）
//   · ALERT/SEARCHING 状态下强制使用 FAST_WALK（GDD §3.2.3）
//   · NarrativeTriggerID 非空时广播 OnNarrativeTriggerReached [ADR-002]
//
// 移动速度参考 (GDD §3.2.3):
//   WALK       = 120 cm/s（MaxWalkSpeed 常数）
//   FAST_WALK  = 180 cm/s（AlertMovementSpeed 常数）
//
// [ADR-005] 仅在 HandleEnvironmentReady 信号后调用 LoadSchedule/StartFollowing
// [G-16]    本文件不得 include AIBehavior 或 StealthSystem 以外的游戏模块头文件

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Types/ObserverEnums.h"       // ETargetAIState
#include "Types/ObserverDelegates.h"   // FOnNarrativeTriggerReached
#include "DA_TargetSchedule.h"         // UDA_TargetSchedule, FScheduleWaypoint, EWaypointBehavior
#include "ScheduleComponent.generated.h"

// ============================================================
// 委托声明
// ============================================================

/**
 * 到达路径点并开始执行行为时广播。
 * @param WaypointIndex  当前路径点索引（0-based）
 * @param Waypoint       当前路径点完整数据
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnWaypointReached,
    int32,                 WaypointIndex,
    FScheduleWaypoint,     Waypoint);

/**
 * 完成路线一次完整循环时广播（bIsLoopEnd 路径点行为执行完毕后）。
 * Consumer: 调试监控、叙事系统跟踪循环次数。
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnScheduleLoopCompleted);

// ============================================================
// 内部执行状态枚举
// ============================================================

UENUM(BlueprintType)
enum class EScheduleFollowState : uint8
{
    /** 未初始化 / 无有效日程 */
    Idle        UMETA(DisplayName = "Idle"),

    /** 正在向路径点移动 */
    Moving      UMETA(DisplayName = "Moving"),

    /** 正在执行路径点行为（PAUSE / LOOK_AROUND / NARRATIVE_WAIT / INTERACT） */
    Executing   UMETA(DisplayName = "Executing"),

    /** 外部调用 PauseFollowing() 后进入暂停，不移动不执行行为 */
    Paused      UMETA(DisplayName = "Paused"),
};

// ============================================================
// UScheduleComponent
// ============================================================

/**
 * UScheduleComponent
 *
 * NPC 日程路线跟随组件。由 ATargetCharacter 持有。
 *
 * 生命周期:
 *   1. ATargetCharacter::HandleEnvironmentReady() 调用 LoadSchedule(Schedule)
 *   2. LoadSchedule() 验证 DataAsset 并缓存，CurrentWaypointIndex = 0
 *   3. StartFollowing() 设置 FollowState = Moving，开始向第一个路径点移动
 *   4. 每帧 TickComponent() 检查到达状态并执行行为
 *   5. PauseFollowing() / ResumeFollowing() 供外部控制（叙事暂停 / 手动暂停）
 *
 * 注意：
 *   · NavMesh 移动通过 AController::MoveToLocation() 发起（AAIController 接口）
 *   · 接受者角色的 AController 必须是 ATargetAIController（继承 AAIController）
 *   · 所有者 Actor 必须是 ATargetCharacter（用于广播委托）
 */
UCLASS(ClassGroup = "AI", meta = (BlueprintSpawnableComponent,
    DisplayName = "Schedule Follower Component",
    ToolTip = "NPC 日程路线跟随组件；由 UDA_TargetSchedule 驱动；S-033 实现"))
class AIBEHAVIOR_API UScheduleComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UScheduleComponent();

    // ============================================================
    // UActorComponent Lifecycle Overrides
    // ============================================================

    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
                               FActorComponentTickFunction* ThisTickFunction) override;

    // ============================================================
    // 公共控制接口
    // ============================================================

    /**
     * 加载日程数据。必须在 StartFollowing() 之前调用。
     * [ADR-005] 仅在 ATargetCharacter::HandleEnvironmentReady() 中调用。
     *
     * @param InSchedule  已加载的 UDA_TargetSchedule 资产（非空）
     */
    UFUNCTION(BlueprintCallable, Category = "Schedule")
    void LoadSchedule(UDA_TargetSchedule* InSchedule);

    /**
     * 开始执行日程路线跟随。
     * 前提: LoadSchedule() 已成功加载有效日程。
     * 效果: FollowState = Moving，开始向 CurrentWaypointIndex = 0 的路径点移动。
     */
    UFUNCTION(BlueprintCallable, Category = "Schedule")
    void StartFollowing();

    /**
     * 暂停路线跟随。
     * 效果: FollowState = Paused，停止移动，停止行为计时器。
     * Consumer: 叙事系统在叙事锁定期间调用，玩家脚本手动暂停。
     */
    UFUNCTION(BlueprintCallable, Category = "Schedule")
    void PauseFollowing();

    /**
     * 恢复路线跟随（从暂停状态恢复）。
     * 效果: 从暂停前的 CurrentWaypointIndex 继续，若已到达当前路径点则执行行为，
     *       否则重新开始移动。
     */
    UFUNCTION(BlueprintCallable, Category = "Schedule")
    void ResumeFollowing();

    /**
     * 重置路线到起始路径点（CurrentWaypointIndex = 0）。
     * [ADR-005] 章节切换时由 HandleRunStarted / HandleEnvironmentReady 触发 (GDD EC-09, AC-6)。
     */
    UFUNCTION(BlueprintCallable, Category = "Schedule")
    void ResetSchedule();

    // ============================================================
    // S-035: 叙事触发点 ID 过滤接口 [AC-5]
    // ============================================================

    /**
     * 设置本次运行中有效的叙事触发点 ID 集合。
     * [S-035/AC-5] 只有在此集合中的 TriggerID 才会广播 OnNarrativeTriggerReached。
     * Control Manifest: S03 在 OnRunStarted 之后通过此接口注入有效 ID 列表。
     *
     * 降级行为：传入空数组时（含默认初始状态），所有非空 TriggerID 均视为有效，
     *            确保 S03 未配置时的向后兼容性。
     *
     * @param InIDs  本次运行允许广播的 TriggerID 数组；空数组 = 全部有效（降级）。
     */
    UFUNCTION(BlueprintCallable, Category = "Schedule|Narrative")
    void SetActiveTriggerIDs(const TArray<FName>& InIDs);

    /**
     * 查询指定 TriggerID 是否在本次运行中有效。
     * [S-035/AC-5] 纯函数，供 BeginWaypointBehavior 内部过滤用，也可供测试直接调用。
     *
     * 规则：
     *   · TriggerID == NAME_None → 始终返回 false（NAME_None 不是有效触发 ID）
     *   · ActiveNarrativeTriggerIDs 为空 → 始终返回 true（降级：全部有效）
     *   · 否则检查 TriggerID 是否在 ActiveNarrativeTriggerIDs 中
     *
     * @param TriggerID  要检查的触发点名称
     * @return true = 该 ID 有效（允许广播）
     */
    UFUNCTION(BlueprintPure, Category = "Schedule|Narrative")
    bool IsTriggerIDActive(FName TriggerID) const;

    // ============================================================
    // 状态查询接口
    // ============================================================

    /** 当前执行状态 */
    UFUNCTION(BlueprintPure, Category = "Schedule|State")
    EScheduleFollowState GetFollowState() const { return FollowState; }

    /** 当前目标路径点索引 */
    UFUNCTION(BlueprintPure, Category = "Schedule|State")
    int32 GetCurrentWaypointIndex() const { return CurrentWaypointIndex; }

    /** 是否已加载有效日程 */
    UFUNCTION(BlueprintPure, Category = "Schedule|State")
    bool HasValidSchedule() const;

    /**
     * 获取当前路径点数据。
     * @param OutWaypoint 输出的路径点数据
     * @return true = 有有效日程且索引合法
     */
    UFUNCTION(BlueprintPure, Category = "Schedule|State")
    bool GetCurrentWaypoint(FScheduleWaypoint& OutWaypoint) const;

    // ============================================================
    // 委托实例
    // ============================================================

    /**
     * 到达路径点并开始执行行为时广播。
     * Consumer: 调试工具、测试代码、关卡事件监听。
     */
    UPROPERTY(BlueprintAssignable, Category = "Schedule|Events")
    FOnWaypointReached OnWaypointReached;

    /**
     * 完成路线完整循环时广播（bIsLoopEnd 路径点行为执行完毕后）。
     */
    UPROPERTY(BlueprintAssignable, Category = "Schedule|Events")
    FOnScheduleLoopCompleted OnScheduleLoopCompleted;

    // ============================================================
    // 移动速度常数（GDD §3.2.3）
    // ============================================================

    /** 普通行走速度：120 cm/s */
    static constexpr float WalkSpeed     = 120.0f;

    /** 快速行走速度：180 cm/s；ALERT/SEARCHING 状态自动切换 */
    static constexpr float FastWalkSpeed = 180.0f;

    /** NavMesh 移动失败重试间隔（秒） */
    static constexpr float NavRetryDelay = 3.0f;

    /** NavMesh 移动失败最大重试次数，超过后跳过路径点 */
    static constexpr int32 MaxNavRetries = 3;

    /** NavMesh 到达判定半径（cm）：角色与路径点的水平距离 ≤ 此值视为到达 */
    static constexpr float ArrivalTolerance = 60.0f;

    /** LOOK_AROUND 旋转精度容差（度）：当前 Yaw 与目标 Yaw 差值 ≤ 此值视为对齐 (GDD §3.2.1) */
    static constexpr float LookYawTolerance = 5.0f;

private:

    // ============================================================
    // 内部状态
    // ============================================================

    /** 当前加载的日程资产（可空，空时 FollowState = Idle） */
    UPROPERTY()
    UDA_TargetSchedule* CurrentSchedule;

    /** 当前执行状态机状态 */
    EScheduleFollowState FollowState = EScheduleFollowState::Idle;

    /** 当前目标路径点索引（0-based，[0, Schedule.Waypoints.Num()-1]） */
    int32 CurrentWaypointIndex = 0;

    /** PAUSE 行为已积累的时间（秒） */
    float PauseTimer = 0.0f;

    /** LOOK_AROUND 当前方向序列索引 */
    int32 LookDirIndex = 0;

    /** LOOK_AROUND 当前方向已停留时间（秒） */
    float LookTimer = 0.0f;

    /** 当前 NavMesh 移动已重试次数 */
    int32 NavRetryCount = 0;

    /** NavMesh 失败后等待重试的计时器 */
    float NavRetryTimer = 0.0f;

    /** 是否正在等待 NavMesh 重试（NavRetryTimer > 0） */
    bool bWaitingNavRetry = false;

    // ============================================================
    // S-035: 叙事触发点 ID 过滤状态 [AC-5]
    // ============================================================

    /**
     * 本次运行中有效的叙事触发 ID 集合。
     * 空集合 = 降级模式（全部非空 ID 有效），向后兼容 S03 未配置的情况。
     * 由 SetActiveTriggerIDs() 填充；IsTriggerIDActive() 查询。
     */
    TSet<FName> ActiveNarrativeTriggerIDs;

    // ============================================================
    // 内部方法
    // ============================================================

    /**
     * 向 CurrentWaypointIndex 对应的路径点发起 NavMesh 移动。
     * 根据 AI 状态选择移动速度（ALERT/SEARCHING → FAST_WALK）。
     */
    void MoveToCurrentWaypoint();

    /**
     * 检查 Actor 是否已到达当前路径点（水平距离 ≤ ArrivalTolerance）。
     * @return true = 已到达
     */
    bool HasArrivedAtCurrentWaypoint() const;

    /**
     * 到达路径点后，开始执行 BehaviorType 对应的行为。
     * 广播 OnWaypointReached 委托和 OnNarrativeTriggerReached（若 NarrativeTriggerID 非空）。
     * FollowState 切换为 Executing。
     */
    void BeginWaypointBehavior();

    /**
     * 每帧推进当前路径点的行为逻辑（PAUSE 计时 / LOOK_AROUND 旋转 / 等）。
     * 行为完成后调用 FinishWaypointBehavior()。
     * @param DeltaTime  帧时间（秒）
     */
    void TickWaypointBehavior(float DeltaTime);

    /**
     * 当前路径点行为完成，推进到下一路径点或归零（bIsLoopEnd）。
     * 重置 PauseTimer / LookDirIndex / LookTimer 等执行状态。
     * 广播 OnScheduleLoopCompleted（若当前路径点 bIsLoopEnd = true）。
     */
    void FinishWaypointBehavior();

    /**
     * 将 CurrentWaypointIndex 推进到下一个（或归零）并开始移动。
     * @param bCurrentIsLoopEnd  若 true 则归零，否则 +1
     */
    void AdvanceToNextWaypoint(bool bCurrentIsLoopEnd);

    /**
     * 根据当前 AI 状态获取实际使用的移动速度（cm/s）。
     * ALERT / SEARCHING → FastWalkSpeed；其他 → WalkSpeed 或路径点配置。
     * @param WaypointSpeed  路径点配置的速度档位
     * @return 实际移动速度（cm/s）
     */
    float ResolveMovementSpeed(EMovementSpeed WaypointSpeed) const;

    /**
     * 通过所有者的 AAIController 发起 MoveToLocation 请求。
     * @param TargetLocation  目标世界坐标
     * @param Speed           移动速度（cm/s），通过设置 MaxWalkSpeed 实现
     * @return true = 请求成功发出（不代表最终到达）
     */
    bool RequestNavMoveTo(const FVector& TargetLocation, float Speed);

    /**
     * 停止当前 NavMesh 移动（调用 AAIController::StopMovement()）。
     */
    void StopNavMovement();

    /**
     * 平滑旋转 Actor 到目标 Yaw（每帧调用）。
     * @param TargetYaw  目标偏航角（度）
     * @param DeltaTime  帧时间
     * @return true = 已到达目标 Yaw（差值 ≤ LookYawTolerance）
     */
    bool RotateTowardsYaw(float TargetYaw, float DeltaTime);
};
