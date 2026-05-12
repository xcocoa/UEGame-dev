// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-047 — ScoringSystem 模块骨架 | S-048 — 评分公式+评级
// File:  ScoringSystem/Public/ScoringRatingSubsystem.h
//
// UScoringRatingSubsystem — UGameInstanceSubsystem，作为 S10 (RatingSystem) 的实现。
//
// 初始化流程 (ADR-005 Step 5):
//   · Initialize()    — 加载 ScoringConfig DataAsset，验证配置，输出启动日志
//   · PostInitialize()— 订阅 S01::OnSuspicionEvent / S05::OnRunStarted / S05::OnRunEnded
//     · 注意: Phase 1 Initialize() 禁止访问其他子系统（ADR-005）
//
// 数据流向:
//   · 订阅: S01 (OnSuspicionEvent) → 统计 CautionEnterCount / DangerEnterCount / ExposureTime
//   · 订阅: S05 (OnRunStarted)     → 重置 FCurrentRunMetrics，记录 MissionStartTime
//   · 订阅: S05 (OnRunEnded)       → 触发评分计算，回调 S05，广播 OnRatingCalculated
//
// 评分计算触发条件:
//   · ERunResult != RR_Success → 直接设定 RG_Fail，跳过公式计算
//   · ERunResult == RR_Success → 调用 ScoringCalculator::CalculateRating 完整计算
//
// 广播接收方:
//   · OnRatingCalculated → S05 (通过 RunLoopSubsystem->OnRatingReceived 直接回调)
//                        → S08 (UISystem — 结果界面，通过 Delegate 广播)
//   · OnRatingDataForSave → S11 (SaveSystem — 最佳评级持久化)

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Types/ObserverEnums.h"
#include "Types/ObserverStructs.h"
#include "Types/ObserverDelegates.h"
#include "ScoringConfig.h"
#include "ScoringRatingSubsystem.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogScoring, Log, All);

// ============================================================
// S10 专用广播委托（S11 存档接收方使用）
// ============================================================

/**
 * FOnRatingDataForSave
 * 评分数据持久化通知委托。
 * S10 在评分完成后广播，S11 接收并判断是否更新最佳评级。
 * Payload: FRatingData（完整评分结果）, FRunConfig（本次运行配置，含角色ID和章节索引）
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnRatingDataForSave,
    FRatingData,  RatingData,
    FRunConfig,   RunConfig
);

// ============================================================
// 运行时指标追踪结构体（仅 ScoringSystem 内部使用）
// ============================================================

/**
 * FCurrentRunMetrics
 *
 * 当前运行的实时指标快照，由 UScoringRatingSubsystem 在运行期间动态维护。
 * · OnRunStarted  → Reset() 清零
 * · OnSuspicionEvent → 更新 CautionEnterCount / DangerEnterCount / ExposureTime
 * · Tick          → 推进 TotalExposureTimeSeconds（当处于 Danger/Detected 状态时）
 * · OnRunEnded    → 传递给 ScoringCalculator 计算
 *
 * 此结构体不暴露给 Blueprint（内部实现细节，不做 USTRUCT(BlueprintType)）。
 */
struct FCurrentRunMetrics
{
    /** 进入 TS_Caution 状态的累计次数（每次 NewState==TS_Caution 触发时 +1） */
    int32 CautionEnterCount = 0;

    /** 进入 TS_Danger 状态的累计次数（每次 NewState==TS_Danger 触发时 +1） */
    int32 DangerEnterCount = 0;

    /** 处于 TS_Danger 或 TS_Detected 状态的累计时长（秒），由 Tick 累加 */
    float TotalExposureTimeSeconds = 0.0f;

    /** 运行开始时的游戏时间（秒），由 GetWorld()->GetTimeSeconds() 获取 */
    float MissionStartTime = 0.0f;

    /** 运行结束时的游戏时间（秒），由 OnRunEnded 写入 */
    float MissionEndTime = 0.0f;

    /** 本次运行的总阶段数（来自 FRunConfig.PhaseDefinitions.Num()） */
    int32 TotalPhaseCount = 0;

    /** 完美通过的阶段数（该阶段内 DangerEnterCount 增量 == 0）*/
    int32 PerfectPhaseCount = 0;

    /** 当前追踪状态（用于 Tick 判断是否处于暴露中）*/
    ETrackingState CurrentTrackingState = ETrackingState::TS_Safe;

    /** 上一次已记录的阶段内 Danger 进入次数（用于阶段完美判断的差值比较） */
    int32 DangerCountAtPhaseStart = 0;

    /** 重置所有计数为初始状态（OnRunStarted 时调用） */
    void Reset()
    {
        CautionEnterCount        = 0;
        DangerEnterCount         = 0;
        TotalExposureTimeSeconds = 0.0f;
        MissionStartTime         = 0.0f;
        MissionEndTime           = 0.0f;
        TotalPhaseCount          = 0;
        PerfectPhaseCount        = 0;
        CurrentTrackingState     = ETrackingState::TS_Safe;
        DangerCountAtPhaseStart  = 0;
    }
};

/**
 * UScoringRatingSubsystem
 *
 * GameInstance 级子系统，作为 RatingSystem (S10) 的核心实现。
 * 生命周期由 UGameInstance 管理，随游戏实例创建/销毁。
 *
 * 关键职责：
 *   1. 订阅 S01/S05 的 Delegate，在运行期间收集指标
 *   2. 在 OnRunEnded 时触发评分计算（通过 ScoringCalculator 纯函数）
 *   3. 回调 S05 的 OnRatingReceived，并广播 OnRatingCalculated / OnRatingDataForSave
 *   4. 提供 GetLastRatingData 供 S08/S11 按需查询
 *
 * Owner:     S10 (RatingSystem)
 * Consumers: S05 (结算回调), S08 (结果界面), S11 (存档)
 */
UCLASS()
class SCORINGSYSTEM_API UScoringRatingSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ------------------------------------------------------------------
    // UGameInstanceSubsystem Interface
    // ------------------------------------------------------------------

    /**
     * Phase 1 初始化：加载 UScoringConfig DataAsset，验证配置合法性，输出启动日志。
     * [ADR-005] 此阶段禁止访问其他子系统。
     */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /**
     * Phase 2 初始化：订阅 S01 / S05 的运行事件 Delegate。
     * 此阶段其他子系统均已完成 Phase 1 初始化，可安全获取引用。
     */
    void PostInitialize();

    /**
     * 反初始化：解绑所有 Delegate，清理运行状态。
     */
    virtual void Deinitialize() override;

    // ------------------------------------------------------------------
    // 公开查询 API
    // ------------------------------------------------------------------

    /**
     * 获取最近一次运行的完整评分结果。
     * 仅在 OnRatingCalculated 广播之后调用才能获取有效数据。
     * 游戏开始时返回默认构造的 FRatingData（Grade=RG_Fail, 所有得分=0）。
     *
     * @return 最近一次运行的 FRatingData 只读引用
     */
    UFUNCTION(BlueprintPure, Category = "Scoring|Query")
    const FRatingData& GetLastRatingData() const { return LastRatingData; }

    /**
     * 是否已完成至少一次评分计算（初始为 false）。
     * S08 结果界面可用此标志判断数据是否有效。
     */
    UFUNCTION(BlueprintPure, Category = "Scoring|Query")
    bool HasRatingData() const { return bHasRatingData; }

    // ------------------------------------------------------------------
    // 委托成员（供外部系统绑定）
    // ------------------------------------------------------------------

    /**
     * 评分计算全部完成时广播（携带完整评分结果）。
     * Consumer: S05（通过 OnRatingReceived 直接回调，与此委托并行），
     *           S08 （结果界面渲染）。
     * 注意: S05 通过 RunLoopSubsystem->OnRatingReceived(RatingData) 直接回调，
     *       而非订阅本委托。本委托面向 S08 等其他消费方。
     */
    UPROPERTY(BlueprintAssignable, Category = "Scoring|Delegates")
    FOnRatingCalculated OnRatingCalculated;

    /**
     * 评分完成后携带完整运行配置广播，供 S11 判断是否更新最佳评级。
     * Consumer: S11 (SaveSystem)
     */
    UPROPERTY(BlueprintAssignable, Category = "Scoring|Delegates")
    FOnRatingDataForSave OnRatingDataForSave;

    // ------------------------------------------------------------------
    // DataAsset（运行时调参配置）
    // ------------------------------------------------------------------

    /**
     * ScoringSystem Tuning Knobs DataAsset。
     * 三级回退加载（见 Initialize 实现）:
     *   1. /Game/Data/Scoring/DA_Scoring_Default（硬路径）
     *   2. 此 UPROPERTY 在编辑器中的赋值
     *   3. CDO 默认值（UScoringConfig C++ 默认）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scoring|Config",
        meta = (ToolTip = "评分调参 DataAsset；留空则自动回退至默认路径或 CDO 默认值"))
    UScoringConfig* Config = nullptr;

private:

    // ------------------------------------------------------------------
    // Delegate 处理函数
    // ------------------------------------------------------------------

    /**
     * 处理 S01 的警觉事件（OnSuspicionEvent 绑定目标）。
     * · NewState == TS_Caution → CautionEnterCount++
     * · NewState == TS_Danger  → DangerEnterCount++
     * · 更新 CurrentTrackingState（用于 Tick 暴露时长累加）
     *
     * @param EventData  警觉事件数据（PreviousState, NewState, DetectionLevel, Timestamp）
     */
    UFUNCTION()
    void HandleSuspicionEvent(FSuspicionEventData EventData);

    /**
     * 处理 S05 的运行开始事件（OnRunStarted 绑定目标）。
     * · 重置 CurrentMetrics
     * · 记录 MissionStartTime
     * · 初始化 TotalPhaseCount（来自 Config.PhaseDefinitions.Num()）
     *
     * @param Config  本次运行配置（含 TargetDurationSeconds, PhaseDefinitions）
     */
    UFUNCTION()
    void HandleRunStarted(FRunConfig InConfig);

    /**
     * 处理 S05 的运行结束事件（OnRunEnded 绑定目标）。
     * · 记录 MissionEndTime
     * · 若 Result != RR_Success → 构建 RG_Fail 结果，跳过公式计算
     * · 若 Result == RR_Success → 调用 PerformRatingCalculation(Config)
     * · 最终通过 BroadcastRatingResult 广播结果
     *
     * @param Result  运行结果（RR_Success / RR_Fail / RR_Abandoned）
     * @param Config  最终运行配置快照
     */
    UFUNCTION()
    void HandleRunEnded(ERunResult Result, FRunConfig InConfig);

    // ------------------------------------------------------------------
    // 评分计算核心流程（私有）
    // ------------------------------------------------------------------

    /**
     * 触发完整的评分公式计算（仅 RR_Success 路径调用）。
     * 内部调用 FScoringCalculator::CalculateRating(Metrics, RunConfig, ScoringConfig)。
     *
     * @param RunConfig  本次运行的最终配置快照（含 TargetDurationSeconds）
     */
    void PerformRatingCalculation(const FRunConfig& RunConfig);

    /**
     * 广播最终评分结果，同时执行以下三步：
     *   1. 缓存到 LastRatingData，设置 bHasRatingData = true
     *   2. 通过 RunLoopSubsystem->OnRatingReceived(RatingData) 直接回调 S05（Step 4a）
     *   3. 广播 OnRatingCalculated（通知 S08 等订阅方）
     *   4. 广播 OnRatingDataForSave（通知 S11 持久化）
     *
     * @param RatingData  计算完成的评分结果
     * @param RunConfig   本次运行配置（供 S11 识别角色和章节）
     */
    void BroadcastRatingResult(const FRatingData& RatingData, const FRunConfig& RunConfig);

    // ------------------------------------------------------------------
    // 私有工具方法
    // ------------------------------------------------------------------

    /**
     * 尝试按三级优先级加载 UScoringConfig DataAsset。
     * 优先级: 硬路径资产 → Config UPROPERTY → CDO 默认值（返回 nullptr 时使用 CDO）
     */
    void LoadConfigAsset();

    // ------------------------------------------------------------------
    // 私有状态
    // ------------------------------------------------------------------

    /** 当前运行的实时指标快照（OnRunStarted 时重置） */
    FCurrentRunMetrics CurrentMetrics;

    /** 最近一次运行的评分结果缓存 */
    FRatingData LastRatingData;

    /** 本次运行的配置快照（OnRunStarted 时写入，供 HandleRunEnded 使用） */
    FRunConfig ActiveRunConfig;

    /** 是否已完成至少一次评分计算 */
    bool bHasRatingData = false;

    /** 运行是否进行中（防止重复触发结算） */
    bool bRunActive = false;
};
