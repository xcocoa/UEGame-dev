// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-047 — ScoringSystem 模块骨架 | S-048 — 评分公式+评级
// File:  ScoringSystem/Private/ScoringCalculator.h
//
// FScoringCalculator — 纯数学类，不持有任何 UObject 引用，仅接收值类型输入并返回结果。
// 无副作用、无状态，100% 可由自动化测试直接构造并调用。
//
// GDD 公式 (权威版本):
//   StealthScore    = max(0, 100 - CautionEnterCount×8.0 - DangerEnterCount×20.0)
//   EfficiencyScore = CLAMP(TargetDuration/ActualDuration × 100, 0, 100)
//   ExposureScore   = max(0, 100×(1 - TotalExposureTime/MaxExposureTimeSeconds))
//   PerfectBonus    = TotalPhaseCount==0 ? 100 : 100×PerfectPhaseCount/TotalPhaseCount
//   FinalScore      = W_s×Stealth + W_e×Efficiency + W_x×Exposure + W_p×Perfect
//
// 评级规则 (GDD 权威，含 KINDA_SMALL_NUMBER 浮点容差):
//   FinalScore + KINDA_SMALL_NUMBER >= Threshold_S → RG_S
//   FinalScore + KINDA_SMALL_NUMBER >= Threshold_A → RG_A
//   FinalScore + KINDA_SMALL_NUMBER >= Threshold_B → RG_B
//   FinalScore + KINDA_SMALL_NUMBER >= Threshold_C → RG_C
//   否则                                           → RG_Fail
//
// 注意: RG_Fail 由调用方（ScoringRatingSubsystem）根据 ERunResult 决定，
//       此处的 Fail 评级仅用于分数过低时（成功运行但分数 < C 阈值的极端情况）。

#pragma once

#include "CoreMinimal.h"
#include "Types/ObserverEnums.h"
#include "Types/ObserverStructs.h"
#include "ScoringConfig.h"

// ============================================================
// 计算器输入结构体
// ============================================================

/**
 * FScoringInput
 *
 * CalculateRating 的所有输入参数集合，由 UScoringRatingSubsystem 从
 * FCurrentRunMetrics 和 FRunConfig 构建后传入计算器。
 * 为纯数据结构，不继承 UObject，不需要 USTRUCT 反射。
 */
struct FScoringInput
{
    /** 进入 TS_Caution 状态的累计次数 */
    int32 CautionEnterCount = 0;

    /** 进入 TS_Danger 状态的累计次数 */
    int32 DangerEnterCount = 0;

    /** 处于 TS_Danger 或 TS_Detected 状态的累计时长（秒） */
    float TotalExposureTimeSeconds = 0.0f;

    /** 本次运行的实际总时长（秒）= MissionEndTime - MissionStartTime */
    float ActualDurationSeconds = 0.0f;

    /** 目标完成时长（秒），来自 FRunConfig.TargetDurationSeconds */
    float TargetDurationSeconds = 300.0f;

    /** 本次运行的总阶段数（来自 FRunConfig.PhaseDefinitions.Num()） */
    int32 TotalPhaseCount = 0;

    /** 完美通过的阶段数（该阶段内 DangerEnterCount 增量 == 0）*/
    int32 PerfectPhaseCount = 0;
};

// ============================================================
// 纯数学计算器
// ============================================================

/**
 * FScoringCalculator
 *
 * 评分公式纯计算类。持有 UScoringConfig 指针（只读），提供无副作用的静态/成员计算方法。
 *
 * 使用方式（自动化测试或生产代码均相同）:
 * @code
 *   UScoringConfig* Config = NewObject<UScoringConfig>(GetTransientPackage());
 *   FScoringCalculator Calc(Config);
 *   FScoringInput Input = { ... };
 *   FRatingData Result = Calc.CalculateRating(Input);
 * @endcode
 *
 * 所有计算均在 Game Thread 调用。
 */
class SCORINGSYSTEM_API FScoringCalculator
{
public:

    /**
     * 构造计算器，绑定配置。
     * @param InConfig  UScoringConfig DataAsset 指针（必须有效，生命周期由 UGameInstance 保证）
     */
    explicit FScoringCalculator(const UScoringConfig* InConfig);

    // ------------------------------------------------------------------
    // 主计算入口
    // ------------------------------------------------------------------

    /**
     * 根据 FScoringInput 计算完整的 FRatingData（4 维得分 + 评级）。
     *
     * 调用前置条件：Config 非空（构造时已传入）
     * 调用方职责：
     *   · 仅在 ERunResult == RR_Success 时调用本函数
     *   · 非 RR_Success 时由 UScoringRatingSubsystem 直接设置 RG_Fail
     *
     * @param Input  评分输入（由 FCurrentRunMetrics + FRunConfig 构建）
     * @return       FRatingData（Grade, FinalScore, 所有分项, 统计数据）
     */
    FRatingData CalculateRating(const FScoringInput& Input) const;

    // ------------------------------------------------------------------
    // 分项计算方法（供测试独立验证）
    // ------------------------------------------------------------------

    /**
     * 计算潜行得分。
     * 公式: max(0, 100 - CautionCount×Penalty_Caution - DangerCount×Penalty_Danger)
     *
     * @param CautionCount  进入 TS_Caution 的累计次数
     * @param DangerCount   进入 TS_Danger 的累计次数
     * @return              [0, 100] 范围内的潜行得分
     */
    float CalcStealthScore(int32 CautionCount, int32 DangerCount) const;

    /**
     * 计算效率得分。
     * 公式: CLAMP(TargetDuration / ActualDuration × 100, 0, 100)
     * 特殊处理: ActualDuration <= KINDA_SMALL_NUMBER 时返回 0（防零除）
     * 上限钳制: 快于目标时间不加分（上限=100）
     *
     * @param TargetDurationSeconds  目标完成时长（秒）
     * @param ActualDurationSeconds  实际用时（秒），必须 > 0
     * @return                       [0, 100] 范围内的效率得分
     */
    float CalcEfficiencyScore(float TargetDurationSeconds, float ActualDurationSeconds) const;

    /**
     * 计算暴露得分。
     * 公式: max(0, 100 × (1 - TotalExposureTime / MaxExposureTimeSeconds))
     * 特殊处理: MaxExposureTimeSeconds <= KINDA_SMALL_NUMBER 时返回 0（防零除）
     *
     * @param TotalExposureTimeSeconds  处于 Danger/Detected 状态的累计时长（秒）
     * @param MaxExposureTimeSeconds    配置中的暴露归零线（秒）
     * @return                          [0, 100] 范围内的暴露得分
     */
    float CalcExposureScore(float TotalExposureTimeSeconds, float MaxExposureTimeSeconds) const;

    /**
     * 计算完美阶段奖励。
     * 公式: TotalPhaseCount == 0 ? 100 : 100 × PerfectPhaseCount / TotalPhaseCount
     * 特殊处理: TotalPhaseCount == 0 时视为全程完美，返回 100（无阶段定义场景的安全回退）
     *
     * @param PerfectPhaseCount  完美通过的阶段数（该阶段内 DangerEnterCount 增量 == 0）
     * @param TotalPhaseCount    本次运行的总阶段数（来自 FRunConfig.PhaseDefinitions.Num()）
     * @return                   [0, 100] 范围内的完美奖励分
     */
    float CalcPerfectBonus(int32 PerfectPhaseCount, int32 TotalPhaseCount) const;

    /**
     * 根据 FinalScore 映射 ERatingGrade（含 KINDA_SMALL_NUMBER 浮点容差）。
     *
     * 阈值比较逻辑（使用 >= 含阈值规则）:
     *   FinalScore + KINDA_SMALL_NUMBER >= Config->Threshold_S → RG_S
     *   FinalScore + KINDA_SMALL_NUMBER >= Config->Threshold_A → RG_A
     *   FinalScore + KINDA_SMALL_NUMBER >= Config->Threshold_B → RG_B
     *   FinalScore + KINDA_SMALL_NUMBER >= Config->Threshold_C → RG_C
     *   否则                                                   → RG_Fail
     *
     * @param FinalScore  加权综合得分 [0, 100]
     * @return            对应的 ERatingGrade 枚举
     */
    ERatingGrade MapScoreToGrade(float FinalScore) const;

private:

    /** 调参配置（只读，指针有效性由调用方保证） */
    const UScoringConfig* Config = nullptr;
};
