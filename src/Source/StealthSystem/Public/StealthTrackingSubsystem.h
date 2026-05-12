// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-036 — StealthSystem 模块骨架 + UStealthTrackingSubsystem
// File:  StealthSystem/Public/StealthTrackingSubsystem.h
//
// [ADR-001] UStealthTrackingSubsystem 实现为 UGameInstanceSubsystem
// [ADR-002] 6 个 Delegate 暴露给 Blueprint 和其他系统绑定
// [ADR-003] 所有检测参数通过 UStealthTrackingConfig DataAsset 注入
// [ADR-004] 所有共享类型（ETrackingState 等）来自 ObserverCore
// [ADR-005] PostInit Step 5：绑定 S03 IsNarrativeLocked 接口指针
// [ADR-006] DetectionFloor：S02 通过 HandleTargetAlertStateChanged 注入下限
// [ADR-007] Tick 顶部 NarrativeLock 守卫：锁定时冻结所有检测更新
//
// 数据所有权（GDD §6.3）:
//   DetectionLevel       — S01 独占写，其他系统只读
//   TrackingState        — S01 独占写，其他系统只读
//   SuspicionEvents      — S01 独占写，S10 只读
//   CoverPointOccupied   — S06 写，S01 读（通过接口）
//   TargetDistance       — S02 写，S01 读（通过接口）
//   LineOfSightBlocked   — S01 写（LOS 射线结果缓存）
//   LostTimer            — S01 独占写

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Types/ObserverEnums.h"
#include "Types/ObserverStructs.h"
#include "Types/ObserverDelegates.h"
#include "StealthTrackingConfig.h"
#include "StealthTrackingSubsystem.generated.h"

// [S-040] 前向声明：S02 / S06 跨模块依赖（禁止循环 include，只使用指针 [ADR-004]）
class ATargetCharacter;
class AUrbanLevelManager;

/**
 * UStealthTrackingSubsystem
 *
 * 潜行跟踪系统核心 Subsystem，作为 UGameInstanceSubsystem 由引擎自动管理生命周期。
 *
 * 职责：
 *   · 每帧计算 DetectionLevel（归一化 [0, 1]）并维护 ETrackingState 状态机
 *   · 通过 6 个 Delegate 向其他系统（HUD/Audio/Rating/GameFlow）广播状态变化
 *   · 从 UStealthTrackingConfig DataAsset 读取所有调参数值（禁止硬编码）
 *   · 响应 ADR-006 DetectionFloor 注入（S02 搜索状态同步）
 *   · 响应 ADR-007 NarrativeLock 协议（叙事锁定期间冻结检测）
 *
 * [ADR-001] UGameInstanceSubsystem 子类 — 引擎自动创建/销毁，无需手动注册
 */
UCLASS()
class STEALTHSYSTEM_API UStealthTrackingSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    // ================================================================
    // UGameInstanceSubsystem 生命周期覆盖
    // ================================================================

    /**
     * Initialize
     * Subsystem 初始化入口（引擎在 GameInstance 初始化后自动调用）。
     * [ADR-005] Step 5：在此绑定 S03 NarrativeManager 接口指针缓存
     * [AC-6] 初始化完成后写入日志确认
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Deinitialize
     * Subsystem 销毁入口（引擎在 GameInstance 销毁时自动调用）。
     * 负责解绑所有 Delegate 监听，清空状态缓存。
     */
    virtual void Deinitialize() override;

    /**
     * Tick
     * 每帧更新检测逻辑。
     * [ADR-007] 顶部执行 NarrativeLock 守卫：锁定时立即 return，
     *           不更新 DetectionLevel / TrackingState / 不广播任何 Delegate。
     * [EC-04] 应用 MaxDetectionDeltaTime 钳位防止大帧跳变。
     *
     * @param DeltaTime  原始帧时间（秒），内部会被 MaxDetectionDeltaTime 钳位
     */
    void Tick(float DeltaTime);

    // ================================================================
    // 公开只读访问器（其他系统查询用，DetectionLevel 由 S01 独占写）
    // ================================================================

    /**
     * GetDetectionLevel
     * 返回当前归一化检测累积值 [0, 1]。
     * [GDD §6.3] 只读访问器 — 禁止外部系统修改此值
     */
    UFUNCTION(BlueprintPure, Category = "Stealth|Query")
    float GetDetectionLevel() const { return DetectionLevel; }

    /**
     * GetTrackingState
     * 返回当前跟踪状态枚举。
     * [GDD §6.3] 只读访问器 — 禁止外部系统修改此值
     */
    UFUNCTION(BlueprintPure, Category = "Stealth|Query")
    ETrackingState GetTrackingState() const { return CurrentTrackingState; }

    /**
     * IsNarrativeLocked
     * 查询当前是否处于叙事锁定状态（委托给缓存的 NarrativeManager）。
     * [ADR-007] 供其他需要感知叙事锁定状态的系统调用（如 S07 输入屏蔽）
     * @return true 表示当前叙事锁定生效，检测系统已冻结
     */
    UFUNCTION(BlueprintPure, Category = "Stealth|Query")
    bool IsNarrativeLocked() const;

    // ================================================================
    // ADR-006：DetectionFloor 注入接口（S02 → S01 同步）
    // ================================================================

    /**
     * SetDetectionFloor
     * S02 调用此方法注入 DetectionLevel 下限值。
     * S01 在每次 CalculateDetectionLevel() 后执行 D_final = Max(D_raw, DetectionFloor)。
     *
     * [ADR-006] 状态映射：
     *   TAS_Searching  → floor = Theta_caution (0.30)
     *   TAS_Suspicious → floor = Theta_danger  (0.60)
     *   TAS_Routine / TAS_Alert → floor = 0.0
     *
     * @param NewFloor  新的 DetectionLevel 下限值 [0, 1]
     */
    UFUNCTION(BlueprintCallable, Category = "Stealth|Sync")
    void SetDetectionFloor(float NewFloor);

    // ================================================================
    // ADR-007：叙事锁定控制接口（S03 NarrativeSystem → S01）
    // ================================================================

    /**
     * SetNarrativeLocked
     * 设置叙事锁定状态，由 S03 NarrativeSubsystem 在叙事序列开始/结束时调用。
     *
     * [ADR-007] 进入锁定时快照当前 DetectionLevel 到 FrozenDetectionLevel；
     *           解锁时恢复快照值，保证叙事期间的检测状态完全冻结。
     *
     * @param bLocked  true = 进入叙事锁定；false = 解除叙事锁定
     */
    UFUNCTION(BlueprintCallable, Category = "Stealth|NarrativeLock")
    void SetNarrativeLocked(bool bLocked);

    // ================================================================
    // S-038：5 态状态机公开接口
    // ================================================================

    /**
     * EvaluateTrackingState
     * 5 态状态机核心转换逻辑（纯函数，含滞后）。
     *
     * 转换规则（[GDD S01 §3.1][ADR-004]）：
     *   上升 — D >= theta_danger  → TS_Danger
     *          D >= theta_caution → TS_Caution
     *   下降（滞后）— 当前 Danger 时需 D < theta_danger - theta_hyst 才退到 Caution
     *                 当前 Caution 时需 D < theta_caution - theta_hyst 才退到 Safe
     *   终态 — TS_Detected / TS_Lost 原值返回（由外部逻辑管理）
     *
     * [AC-01][AC-02] 边界与滞后正确性由 tracking_state_machine_test.cpp 覆盖。
     *
     * @param D        当前 DetectionLevel [0, 1]
     * @param Current  当前 ETrackingState
     * @return         应转换到的新状态（未必发生实际跃迁）
     */
    UFUNCTION(BlueprintPure, Category = "Stealth|StateMachine")
    ETrackingState EvaluateTrackingState(float D, ETrackingState Current) const;

    /**
     * SetConfig
     * 注入 UStealthTrackingConfig 配置资产（测试与运行时均可调用）。
     * [ADR-003] 所有检测参数必须来自此配置，禁止硬编码
     * @param InConfig  配置资产指针（nullptr 时所有检测逻辑跳过）
     */
    UFUNCTION(BlueprintCallable, Category = "Stealth|Setup")
    void SetConfig(UStealthTrackingConfig* InConfig);

    /**
     * ActivateDetection
     * 激活检测循环，重置本次运行所有内部状态，并启动任务开始宽限期。
     * 通常由 S05 OnRunStarted 回调触发，也可在单元测试中直接调用。
     * @param InConfig  本次运行使用的配置资产（同时注入 Config）
     */
    UFUNCTION(BlueprintCallable, Category = "Stealth|Setup")
    void ActivateDetection(UStealthTrackingConfig* InConfig);

    /**
     * SetTargetDistanceMeters
     * 更新缓存的玩家与目标距离（米）。
     * 由 S02 TargetAISystem 每帧或按需调用，也供单元测试直接注入。
     * [GDD S01 §3.4] 用于 TS_Lost 进入/退出判断
     * @param DistanceMeters  距离（米），≥ 0
     */
    UFUNCTION(BlueprintCallable, Category = "Stealth|Sync")
    void SetTargetDistanceMeters(float DistanceMeters);

    /**
     * HandleNarrativeTriggerReached
     * 响应 S02 OnNarrativeTriggerReached 事件，判定任务成功或 NotAtScene 失败。
     *
     * [GDD S01 §3.11] 判定规则：
     *   · 非 LOST 且 TargetDistance <= D_observation_required → OnMissionSuccess
     *   · LOST 状态时 → OnMissionFailed(MFR_NotAtScene)
     *   · DETECTED 终态时忽略（已由 DETECTED 路径处理）
     *
     * [AC-07][AC-08] 任务结果正确触发
     * @param TriggerID  触发叙事事件的路径点 ID
     */
    UFUNCTION(BlueprintCallable, Category = "Stealth|MissionFlow")
    void HandleNarrativeTriggerReached(FName TriggerID);

    /**
     * GetSuspicionEvents
     * 只读访问本次运行的警觉事件历史（上升转换时追加）。
     * [GDD §6.3] S10 RatingSystem 在 RunEnded 时读取以计算 Caution/Danger 次数
     * @return  本次运行 SuspicionEvents 数组的 const 引用
     */
    const TArray<FSuspicionEventData>& GetSuspicionEvents() const { return SuspicionEvents; }

    /**
     * GetLostTimer
     * 返回当前 TS_Lost 状态已累积的计时器值（秒）。
     * [AC-04][AC-05] 供单元测试验证 LOST 超时与恢复行为
     */
    UFUNCTION(BlueprintPure, Category = "Stealth|Query")
    float GetLostTimer() const { return LostTimer; }

    /**
     * IsMissionEnded
     * 返回任务结束事件（OnMissionFailed / OnMissionSuccess）是否已广播。
     * [AC-03][AC-04][AC-07][AC-08] 单元测试通过此标志验证任务结局触发
     */
    UFUNCTION(BlueprintPure, Category = "Stealth|Query")
    bool IsMissionEnded() const { return bMissionEndBroadcast; }

    /**
     * GetLastMissionFailReason
     * 返回最后一次 OnMissionFailed 广播的失败原因。
     * 仅在 IsMissionEnded() == true 且非成功路径时有意义。
     * [AC-03][AC-04][AC-08] 单元测试区分 MFR_Detected / MFR_TargetLost / MFR_NotAtScene
     */
    UFUNCTION(BlueprintPure, Category = "Stealth|Query")
    EMissionFailReason GetLastMissionFailReason() const { return LastMissionFailReason; }

    // ================================================================
    // S01 Delegate 暴露（6 个，Blueprint 可绑定）
    // [ADR-002] 所有 Delegate 类型定义在 ObserverDelegates.h
    // [AC-3] 其他模块可通过 AddDynamic 绑定这些 Delegate
    // ================================================================

    /**
     * OnDetectionLevelChanged
     * 每帧 DetectionLevel 变化时广播（高频）。
     * Consumer: S08 HUD 仪表实时绑定 [NewLevel ∈ 0, 1]
     */
    UPROPERTY(BlueprintAssignable, Category = "Stealth|Delegates")
    FOnDetectionLevelChanged OnDetectionLevelChanged;

    /**
     * OnTrackingStateChanged
     * ETrackingState 枚举发生跃迁时广播。
     * Consumer: S08 颜色/晕影渲染切换；S09 音乐紧张度调整
     */
    UPROPERTY(BlueprintAssignable, Category = "Stealth|Delegates")
    FOnTrackingStateChanged OnTrackingStateChanged;

    /**
     * OnMissionFailed
     * 任务失败时广播（DetectionLevel = 1.0 或边界超时）。
     * Consumer: S05 触发 GMS_RunEnd；S08 显示失败界面
     */
    UPROPERTY(BlueprintAssignable, Category = "Stealth|Delegates")
    FOnMissionFailed OnMissionFailed;

    /**
     * OnMissionSuccess
     * 任务成功时广播（到达目标触发点且未被发现）。
     * Consumer: S05 触发 GMS_RunEnd；S10 进入结算计算
     */
    UPROPERTY(BlueprintAssignable, Category = "Stealth|Delegates")
    FOnMissionSuccess OnMissionSuccess;

    /**
     * OnNearDetection
     * DetectionLevel > 0.8 时广播（接近被完全发现的警告）。
     * Consumer: S09 触发心跳音效
     */
    UPROPERTY(BlueprintAssignable, Category = "Stealth|Delegates")
    FOnNearDetection OnNearDetection;

    /**
     * OnSuspicionEvent
     * 每次 TrackingState 跃迁时携带完整快照广播。
     * Consumer: S10 统计 Caution/Danger 触发次数与时间戳
     */
    UPROPERTY(BlueprintAssignable, Category = "Stealth|Delegates")
    FOnSuspicionEvent OnSuspicionEvent;

    // ================================================================
    // S-039：位置缓存注入接口（S02 / PlayerController 每帧调用）
    // ================================================================

    /**
     * SetTargetEyePosition
     * 更新缓存的目标眼睛世界坐标。
     * 由 S02 TargetAISystem 每帧写入，供 FOV 锥体和 LOS 射线计算使用。
     * [GDD S01 §3.3][GDD S01 §3.4]
     * @param Position  目标眼睛世界坐标（虚幻引擎单位，cm）
     */
    UFUNCTION(BlueprintCallable, Category = "Stealth|Sync")
    void SetTargetEyePosition(FVector Position);

    /**
     * SetTargetForwardVector
     * 更新缓存的目标前向单位向量（调用方无需预归一化，内部会归一化）。
     * 由 S02 TargetAISystem 每帧写入，供 FOV 水平夹角计算使用。
     * [GDD S01 §3.3]
     * @param Forward  目标前向向量（世界空间）
     */
    UFUNCTION(BlueprintCallable, Category = "Stealth|Sync")
    void SetTargetForwardVector(FVector Forward);

    /**
     * SetPlayerChestPosition
     * 更新缓存的玩家胸部世界坐标。
     * 由 PlayerController 每帧写入，供 FOV 锥体和 LOS 射线计算使用。
     * [GDD S01 §3.3][GDD S01 §3.4]
     * @param Position  玩家胸部世界坐标（虚幻引擎单位，cm）
     */
    UFUNCTION(BlueprintCallable, Category = "Stealth|Sync")
    void SetPlayerChestPosition(FVector Position);

    /**
     * SetCurrentMovementState
     * 更新缓存的玩家当前移动状态，供 FDetectionInput.MovementState 使用。
     * 由 PlayerController 每帧或状态变化时写入。
     * 同时影响 F_move 乘数和外围察觉（MS_Run 触发随机检测）。
     * [GDD S01 §4.4][GDD S01 §4.11]
     * @param State  玩家当前移动状态
     */
    UFUNCTION(BlueprintCallable, Category = "Stealth|Sync")
    void SetCurrentMovementState(EMovementState State);

    // ================================================================
    // S-039：FOV 公开查询接口（供单元测试及外部系统使用）
    // ================================================================

    /**
     * CalculateFOVAngle
     * 计算玩家相对于目标前向向量的水平夹角（度数）。
     * [GDD S01 §3.3][AC-1][AC-2]
     *
     * 算法：将 TargetForward 和 ToPlayer 向量均投影到水平面（零化 Z），
     *       归一化后求 arccos(dot product) 并转为度数。
     *
     * @param TargetPosition  目标眼睛世界坐标
     * @param TargetForward   目标前向向量（已归一化）
     * @param PlayerPosition  玩家胸部世界坐标
     * @return                水平夹角（度），范围 [0, 180]
     */
    UFUNCTION(BlueprintPure, Category = "Stealth|FOV")
    float CalculateFOVAngle(FVector TargetPosition, FVector TargetForward, FVector PlayerPosition) const;

    /**
     * CalculateVerticalAngle
     * 计算玩家相对于目标的垂直仰角（度数）。
     * [GDD S01 §3.3][AC-2]
     *
     * 算法：arctan(|ΔZ| / 水平距离)，当玩家正上/下方时返回 90°。
     *
     * @param TargetPosition  目标眼睛世界坐标
     * @param PlayerPosition  玩家胸部世界坐标
     * @return                垂直仰角（度），范围 [0, 90]
     */
    UFUNCTION(BlueprintPure, Category = "Stealth|FOV")
    float CalculateVerticalAngle(FVector TargetPosition, FVector PlayerPosition) const;

    /**
     * IsInFOVCone
     * 判断玩家是否处于目标的主视野锥体内（三条件 AND 联合判定）。
     * [GDD S01 §3.3][AC-1~AC-5]
     *
     * 三条件（全部满足才返回 true）：
     *   · 水平夹角 <= Config->Theta_fov         （默认 45° 半角）
     *   · 垂直仰角 <= Config->Theta_fov_vertical （默认 30° 半角）
     *   · 距离     <= Config->D_max              （默认 18m）
     *
     * @param HorizontalAngle  水平夹角（度），来自 CalculateFOVAngle()
     * @param VerticalAngle    垂直仰角（度），来自 CalculateVerticalAngle()
     * @param Distance         玩家与目标距离（米）
     * @return                 true = 在主视野锥体内
     */
    UFUNCTION(BlueprintPure, Category = "Stealth|FOV")
    bool IsInFOVCone(float HorizontalAngle, float VerticalAngle, float Distance) const;

    /**
     * GetCachedLOSResult
     * 返回最近一次 LOS 射线检测的缓存结果。
     * [GDD S01 §3.4][AC-6][AC-7] 供单元测试验证缓存机制行为
     * @return true = 视线畅通（无遮挡），false = 被遮挡或尚未检测
     */
    UFUNCTION(BlueprintPure, Category = "Stealth|Query")
    bool GetCachedLOSResult() const { return bCachedLOSResult; }

    /**
     * GetLOSCheckTimer
     * 返回 LOS 检测计时器当前累积值（秒）。
     * [AC-6] 供单元测试验证定时间隔行为
     */
    UFUNCTION(BlueprintPure, Category = "Stealth|Query")
    float GetLOSCheckTimer() const { return LOSCheckTimer; }

    /**
     * GetPeripheralCheckTimer
     * 返回外围察觉随机检测计时器当前累积值（秒）。
     * [AC-9] 供单元测试验证每秒触发逻辑
     */
    UFUNCTION(BlueprintPure, Category = "Stealth|Query")
    float GetPeripheralCheckTimer() const { return PeripheralCheckTimer; }

private:
    // ================================================================
    // S01 独占数据（GDD §6.3）
    // ================================================================

    /**
     * DetectionLevel — 归一化检测累积值 [0, 1]
     * [GDD §6.3] S01 独占写入，其他系统通过 GetDetectionLevel() 只读。
     * [AC-5] 初始值 = 0.0f
     */
    UPROPERTY()
    float DetectionLevel = 0.0f;

    /**
     * CurrentTrackingState — 当前跟踪状态
     * [GDD §6.3] S01 独占写入，其他系统通过 GetTrackingState() 只读。
     * [AC-5] 初始值 = ETrackingState::TS_Safe
     */
    UPROPERTY()
    ETrackingState CurrentTrackingState = ETrackingState::TS_Safe;

    /**
     * SuspicionEvents — 本次运行的警觉事件历史
     * [GDD §6.3] S01 独占写入（每次状态跃迁 Append）；S10 在 RunEnded 时读取。
     */
    UPROPERTY()
    TArray<FSuspicionEventData> SuspicionEvents;

    /**
     * LostTimer — TS_LOST 状态计时器（秒）
     * 进入 TS_LOST 后开始累加，超过 T_lost_grace 则广播 MissionFailed。
     * [GDD §6.3] S01 独占写入
     */
    float LostTimer = 0.0f;

    /**
     * bDetectionUpdateActive — 检测更新激活标志
     * false 时 Tick 中跳过所有检测计算（用于 RunEnded 后或初始化前）。
     */
    bool bDetectionUpdateActive = false;

    /**
     * bLineOfSightBlocked — 视线是否被遮挡（LOS 射线缓存）
     * [GDD §6.3] 由 S01 的 LOS 检测逻辑写入；以 LOS_CheckInterval 间隔更新。
     */
    bool bLineOfSightBlocked = false;

    /**
     * LOSCheckTimer — 视线检测计时器（秒）
     * 累积 DeltaTime，达到 LOS_CheckInterval 时执行新一轮 LOS 射线检测。
     */
    float LOSCheckTimer = 0.0f;

    // ================================================================
    // ADR-006：DetectionFloor（S02 注入的检测下限）
    // ================================================================

    /**
     * DetectionFloor — S02 注入的 DetectionLevel 下限值 [0, 1]
     * [ADR-006] S02 的 HandleTargetAlertStateChanged 通过 SetDetectionFloor() 更新。
     * 每帧计算：D_final = FMath::Max(D_raw, DetectionFloor)
     * 重置时机：OnRunStarted → 0.0；OnRunEnded → 0.0；NarrativeLock 期间保持不变。
     */
    float DetectionFloor = 0.0f;

    // ================================================================
    // ADR-007：NarrativeManager 缓存指针
    // ================================================================

    /**
     * CachedNarrativeManager — 缓存的 UNarrativeSubsystem 弱引用
     * [ADR-007] 在 Initialize() 中获取并缓存，避免每帧 GetSubsystem<> 查找开销。
     * 使用 TWeakObjectPtr 防止悬空指针，访问前需先调用 IsValid()。
     *
     * TODO(S-037): 在 Initialize() 中绑定 UNarrativeSubsystem 引用
     *              当前为 nullptr 占位，NarrativeLock 检查在 IsNarrativeLocked() 中短路。
     */
    TWeakObjectPtr<UObject> CachedNarrativeManager;

    // ================================================================
    // S-040 新增：S02/S06 弱引用缓存
    // ================================================================

    /**
     * CachedTargetCharacter — 缓存的 ATargetCharacter 弱引用 [S-040]
     * [ADR-006] Initialize() 中通过 UGameplayStatics::GetActorOfClass() 发现并缓存。
     * 用于：订阅 OnTargetAlertStateChanged Delegate；读取 GetCurrentAIState()；查询 IsNarrativeLocked()。
     * TWeakObjectPtr 防悬空，访问前须调用 GetCachedTargetCharacter() 辅助（含 IsValid 检查）。
     */
    TWeakObjectPtr<ATargetCharacter> CachedTargetCharacter;

    /**
     * CachedLevelManager — 缓存的 AUrbanLevelManager 弱引用 [S-040]
     * [ADR-005] Initialize() 中通过 UGameplayStatics::GetActorOfClass() 发现并缓存。
     * 用于：QueryCoverOcclusion()、QueryCrowdDensity()、CheckLineOfSight() 三个 S06 查询。
     * TWeakObjectPtr 防悬空，访问前须调用 GetCachedLevelManager() 辅助（含 IsValid 检查）。
     */
    TWeakObjectPtr<AUrbanLevelManager> CachedLevelManager;

    // ================================================================
    // ADR-007：叙事锁定运行时状态
    // ================================================================

    /**
     * bNarrativeLocked — 当前叙事锁定标志 [ADR-007]
     * true 时 Tick() 顶部守卫立即返回，DetectionLevel 完全冻结。
     * 由 SetNarrativeLocked() 写入；也可通过 CachedTargetCharacter->IsNarrativeLocked() 同步。
     */
    bool bNarrativeLocked = false;

    /**
     * FrozenDetectionLevel — 叙事锁定进入时快照的 DetectionLevel [ADR-007]
     * SetNarrativeLocked(true) 时写入当前 DetectionLevel 快照；
     * SetNarrativeLocked(false) 时恢复此值到 DetectionLevel，保证叙事期间完全冻结。
     */
    float FrozenDetectionLevel = 0.0f;

    // ================================================================
    // 配置 DataAsset 引用
    // ================================================================

    /**
     * Config — 当前使用的检测参数配置
     * [ADR-003] 通过 Initialize() 或 SetConfig() 注入；Tick 时读取此对象的参数。
     * 如果 Config == nullptr，所有检测逻辑跳过（安全降级）。
     */
    UPROPERTY()
    UStealthTrackingConfig* Config = nullptr;

    // ================================================================
    // S-038 新增私有状态
    // ================================================================

    /**
     * TargetDistanceMeters — 当前缓存的目标距离（米）
     * 由 SetTargetDistanceMeters() 注入；用于 TS_Lost 进入/退出判断。
     * [GDD §3.4] S02 每帧或按需写入，S01 读取
     */
    float TargetDistanceMeters = 0.0f;

    /**
     * bNearDetectionBroadcast — OnNearDetection 已广播标志
     * 防止 DetectionLevel 持续 > 0.8 时重复广播 OnNearDetection 事件。
     * 重置时机：DetectionLevel 跌回 <= 0.8 时归 false；ActivateDetection() 时归 false。
     */
    bool bNearDetectionBroadcast = false;

    /**
     * bMissionEndBroadcast — 任务结束事件已广播标志
     * OnMissionFailed 或 OnMissionSuccess 广播后置 true，防止重复广播。
     * [AC-03][AC-04][AC-07][AC-08] 单元测试通过此标志验证任务结局
     */
    bool bMissionEndBroadcast = false;

    /**
     * LastMissionFailReason — 最后一次 OnMissionFailed 广播的失败原因
     * 仅在 bMissionEndBroadcast == true 且为失败路径时有意义。
     * [AC-03][AC-04][AC-08] 单元测试区分不同失败原因
     */
    EMissionFailReason LastMissionFailReason = EMissionFailReason::MFR_Detected;

    /**
     * bGracePeriodActive — 任务开始宽限期激活标志
     * ActivateDetection() 后启动；宽限期内 Tick 跳过所有检测计算。
     * [GDD §EC-07] 给玩家定位时间，防止一开局就触发警觉
     */
    bool bGracePeriodActive = false;

    /**
     * GracePeriodTimer — 宽限期已消耗时间（秒）
     * 累积 DeltaTime；达到 Config->MissionStartGracePeriod 时 bGracePeriodActive = false。
     */
    float GracePeriodTimer = 0.0f;

    // ================================================================
    // ADR-006：S02 AlertState 变化处理器
    // ================================================================

    /**
     * HandleTargetAlertStateChanged
     * 绑定到 S02 OnTargetAlertStateChanged Delegate。
     * 根据 NewState 更新 DetectionFloor：
     *   TAS_Searching  → DetectionFloor = Config->Theta_caution
     *   TAS_Suspicious → DetectionFloor = Config->Theta_danger
     *   其余           → DetectionFloor = 0.0f
     *
     * [ADR-006] 此为 S01 响应 S02 状态变化的唯一入口
     */
    UFUNCTION()
    void HandleTargetAlertStateChanged(ETargetAIState NewState);

    // ================================================================
    // S-039 新增私有状态（FOV + LOS 位置/朝向缓存）
    // ================================================================

    /**
     * CachedTargetEyePosition — 目标眼睛世界坐标缓存（cm）
     * 由 SetTargetEyePosition() 每帧写入。
     * 用于 CalculateFOVAngle()、CalculateVerticalAngle() 和 CheckLineOfSight()。
     */
    FVector CachedTargetEyePosition = FVector::ZeroVector;

    /**
     * CachedTargetForwardVector — 目标前向单位向量缓存
     * 由 SetTargetForwardVector() 每帧写入，内部已归一化。
     * 用于 CalculateFOVAngle() 水平夹角计算。
     */
    FVector CachedTargetForwardVector = FVector::ForwardVector;

    /**
     * CachedPlayerChestPosition — 玩家胸部世界坐标缓存（cm）
     * 由 SetPlayerChestPosition() 每帧写入。
     * 用于 CalculateFOVAngle()、CalculateVerticalAngle() 和 CheckLineOfSight()。
     */
    FVector CachedPlayerChestPosition = FVector::ZeroVector;

    /**
     * CachedMovementState — 玩家当前移动状态缓存
     * 由 SetCurrentMovementState() 写入。
     * 供 Tick 中 FDetectionInput.MovementState 和 UpdatePeripheralDetection() 使用。
     */
    EMovementState CachedMovementState = EMovementState::MS_Walk;

    /**
     * bCachedLOSResult — LOS 射线检测结果缓存
     * true = 视线畅通（无遮挡），false = 被遮挡。
     * 以 LOS_CheckInterval 间隔更新，帧间使用缓存值。
     * [GDD S01 §3.4]
     */
    bool bCachedLOSResult = false;

    /**
     * PeripheralCheckTimer — 外围察觉随机检测计时器（秒）
     * 累积 DeltaTime，达到 1.0s 时执行一次 P_peripheral 随机检测。
     * [GDD S01 §4.11]
     */
    float PeripheralCheckTimer = 0.0f;

    // ================================================================
    // S-039 私有函数：LOS 射线检测
    // ================================================================

    /**
     * CheckLineOfSight
     * 执行一次 LineTraceSingleByChannel(ECC_Visibility) 视线射线检测。
     * 射线从 TargetEyePosition 到 PlayerChestPosition，
     * 忽略目标自身 Actor、玩家自身 Actor 及路人 NPC。
     *
     * [GDD S01 §3.4][ADR-005] S-040 集成前直接执行 LineTrace，
     *                          集成后改为通过 S06 AUrbanLevelManager::IsLineOfSightBlocked() 调用。
     * TODO(S-040): 替换为 S06 AUrbanLevelManager::IsLineOfSightBlocked() 接口调用
     *
     * @param TargetEyePosition    目标眼睛世界坐标（cm，UE 单位）
     * @param PlayerChestPosition  玩家胸部世界坐标（cm，UE 单位）
     * @return true = 视线畅通（未命中实体遮挡），false = 被实体遮挡
     */
    bool CheckLineOfSight(FVector TargetEyePosition, FVector PlayerChestPosition) const;

    /**
     * UpdateLOSCache
     * 定时器驱动的 LOS 缓存更新：累积 DeltaTime，
     * 达到 Config->LOS_CheckInterval 时调用 CheckLineOfSight() 并更新 bCachedLOSResult。
     * 由 Tick() 在完成钳位后调用，替换原有简单计时器逻辑。
     * [GDD S01 §3.4][AC-8]
     *
     * @param DeltaTime  已钳位的帧时间（ClampedDT）
     */
    void UpdateLOSCache(float DeltaTime);

    // ================================================================
    // S-039 私有函数：外围察觉
    // ================================================================

    /**
     * UpdatePeripheralDetection
     * 外围察觉随机检测逻辑（§4.11）。
     * 条件：FOV 外 且 d < D_proximity 且 MovementState == MS_Run。
     * 每秒执行一次随机检测：P_check = P_peripheral_base × (1 - d/D_proximity) × F_alert。
     * 命中时：DetectionLevel += R_peripheral_burst，广播 OnSuspicionEvent。
     * [GDD S01 §4.11][AC-9]
     *
     * @param DeltaTime   已钳位的帧时间（ClampedDT）
     * @param bInFOVCone  玩家当前是否在主视野锥体内
     * @param Distance    玩家与目标距离（米）
     * @param MoveState   玩家当前移动状态
     * @param AIState     目标当前 AI 状态（用于 F_alert 查表）
     */
    void UpdatePeripheralDetection(float DeltaTime, bool bInFOVCone, float Distance,
        EMovementState MoveState, ETargetAIState AIState);

    // ================================================================
    // S-039 私有函数：S06 接口存根查询
    // ================================================================

    /**
     * QueryCoverOcclusion
     * 查询 S06 CoverSystem 获取玩家当前位置的综合遮蔽率 [0, 1]。
     * TODO(S-040): 替换为 S06 AUrbanLevelManager::GetCoverOcclusion(PlayerPos) 调用
     * [ADR-005][GDD §4.6]
     *
     * @param PlayerPos  玩家胸部世界坐标（cm）
     * @return  综合遮蔽率 [0, 1]；0 = 完全暴露，1 = 完全遮蔽
     */
    float QueryCoverOcclusion(FVector PlayerPos) const;

    /**
     * QueryCrowdDensity
     * 查询 S06 CrowdSystem 获取玩家当前位置的周围人群密度 [0, 1]。
     * TODO(S-040): 替换为 S06 AUrbanLevelManager::GetCrowdDensity(PlayerPos) 调用
     * [ADR-005][GDD §4.7]
     *
     * @param PlayerPos  玩家胸部世界坐标（cm）
     * @return  人群密度 [0, 1]；0 = 无人群，1 = 密集人群
     */
    float QueryCrowdDensity(FVector PlayerPos) const;

    // ================================================================
    // S-040 私有辅助：弱引用懒加载（含 IsValid 检查）
    // ================================================================

    /**
     * GetCachedTargetCharacter
     * 获取有效的 ATargetCharacter 弱引用，若缓存失效则通过 GameplayStatics 重新发现。
     * [ADR-006] S02 委托绑定/解绑、GetCurrentAIState()、IsNarrativeLocked() 均通过此辅助访问。
     * @return 有效指针或 nullptr（无 World / 未找到时）
     */
    ATargetCharacter* GetCachedTargetCharacter() const;

    /**
     * GetCachedLevelManager
     * 获取有效的 AUrbanLevelManager 弱引用，若缓存失效则通过 GameplayStatics 重新发现。
     * [ADR-005] QueryCoverOcclusion / QueryCrowdDensity / CheckLineOfSight 通过此辅助访问。
     * @return 有效指针或 nullptr（无 World / 未找到时）
     */
    AUrbanLevelManager* GetCachedLevelManager() const;
};
