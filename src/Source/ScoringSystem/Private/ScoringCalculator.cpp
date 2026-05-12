// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-048 — 评分公式+评级
// File:  ScoringSystem/Private/ScoringCalculator.cpp
//
// GDD 权威公式实现（以 design/gdd/scoring-rating-system.md 为准）:
//
//   StealthScore    = max(0, 100 - CautionCount×Penalty_Caution - DangerCount×Penalty_Danger)
//   EfficiencyScore = CLAMP(TargetDuration/ActualDuration × 100, 0, 100)
//   ExposureScore   = max(0, 100×(1 - ExposureTime/MaxExposureTimeSeconds))
//   PerfectBonus    = TotalPhaseCount==0 ? 100 : 100×PerfectPhaseCount/TotalPhaseCount
//   FinalScore      = W_s×Stealth + W_e×Efficiency + W_x×Exposure + W_p×Perfect
//
// 端到端示例验证（GDD §Examples）:
//   CautionCount=1, DangerCount=0, ActualDuration=280s, TargetDuration=300s,
//   ExposureTime=20s, MaxExposure=60s, PerfectPhase=2/3
//     → StealthScore    = max(0, 100 - 1×8.0 - 0×20.0)         = 92.0
//     → EfficiencyScore = CLAMP(300/280×100, 0, 100)            = 100.0  (上限钳制)
//     → ExposureScore   = max(0, 100×(1 - 20/60))               = 66.667
//     → PerfectBonus    = 100×2/3                               = 66.667
//     → FinalScore      = 0.45×92 + 0.25×100 + 0.20×66.667 + 0.10×66.667
//                       = 41.4 + 25.0 + 13.333 + 6.667 = 86.4  → A 级

#include "ScoringSystem/Private/ScoringCalculator.h"
#include "Math/UnrealMathUtility.h"

// ============================================================
// 构造器
// ============================================================

FScoringCalculator::FScoringCalculator(const UScoringConfig* InConfig)
    : Config(InConfig)
{
    // Config 必须有效 — 调用方（UScoringRatingSubsystem）负责保证
    checkf(Config != nullptr, TEXT("FScoringCalculator: Config 不能为空"));
}

// ============================================================
// 主计算入口
// ============================================================

FRatingData FScoringCalculator::CalculateRating(const FScoringInput& Input) const
{
    FRatingData Result;

    // --- 分项得分计算 ---
    const float StealthScore    = CalcStealthScore(Input.CautionEnterCount, Input.DangerEnterCount);
    const float EfficiencyScore = CalcEfficiencyScore(Input.TargetDurationSeconds, Input.ActualDurationSeconds);
    const float ExposureScore   = CalcExposureScore(Input.TotalExposureTimeSeconds, Config->MaxExposureTimeSeconds);
    const float PerfectBonus    = CalcPerfectBonus(Input.PerfectPhaseCount, Input.TotalPhaseCount);

    // --- 加权求和 ---
    const float FinalScore = Config->W_Stealth    * StealthScore
                           + Config->W_Efficiency * EfficiencyScore
                           + Config->W_Exposure   * ExposureScore
                           + Config->W_Perfect    * PerfectBonus;

    // --- 映射评级 ---
    const ERatingGrade Grade = MapScoreToGrade(FinalScore);

    // --- 填充结果 ---
    Result.Grade              = Grade;
    Result.FinalScore         = FinalScore;
    Result.StealthScore       = StealthScore;
    Result.EfficiencyScore    = EfficiencyScore;
    Result.ExposureScore      = ExposureScore;
    Result.PerfectBonus       = PerfectBonus;
    Result.CautionCount       = Input.CautionEnterCount;
    Result.DangerCount        = Input.DangerEnterCount;
    Result.ExposureTimeSeconds= Input.TotalExposureTimeSeconds;
    Result.DurationSeconds    = Input.ActualDurationSeconds;

    return Result;
}

// ============================================================
// 分项计算 — StealthScore
// ============================================================

float FScoringCalculator::CalcStealthScore(int32 CautionCount, int32 DangerCount) const
{
    // GDD: StealthScore = max(0, 100 - CautionCount×Penalty_Caution - DangerCount×Penalty_Danger)
    const float RawScore = 100.0f
        - static_cast<float>(CautionCount) * Config->Penalty_Caution
        - static_cast<float>(DangerCount)  * Config->Penalty_Danger;

    return FMath::Max(0.0f, RawScore);
}

// ============================================================
// 分项计算 — EfficiencyScore
// ============================================================

float FScoringCalculator::CalcEfficiencyScore(float TargetDurationSeconds, float ActualDurationSeconds) const
{
    // 防零除：实际时长过短（包括负值）时直接返回 0
    if (ActualDurationSeconds <= KINDA_SMALL_NUMBER)
    {
        return 0.0f;
    }

    // GDD: EfficiencyScore = CLAMP(TargetDuration/ActualDuration × 100, 0, 100)
    // 上限 = 100（快于目标时间不加分）
    const float RawScore = (TargetDurationSeconds / ActualDurationSeconds) * 100.0f;
    return FMath::Clamp(RawScore, 0.0f, 100.0f);
}

// ============================================================
// 分项计算 — ExposureScore
// ============================================================

float FScoringCalculator::CalcExposureScore(float TotalExposureTimeSeconds, float MaxExposureTimeSeconds) const
{
    // 防零除：MaxExposureTimeSeconds 过小（配置错误）时直接返回 0
    if (MaxExposureTimeSeconds <= KINDA_SMALL_NUMBER)
    {
        return 0.0f;
    }

    // GDD: ExposureScore = max(0, 100×(1 - TotalExposureTime/MaxExposureTimeSeconds))
    const float ExposureRatio = TotalExposureTimeSeconds / MaxExposureTimeSeconds;
    return FMath::Max(0.0f, 100.0f * (1.0f - ExposureRatio));
}

// ============================================================
// 分项计算 — PerfectBonus
// ============================================================

float FScoringCalculator::CalcPerfectBonus(int32 PerfectPhaseCount, int32 TotalPhaseCount) const
{
    // GDD: TotalPhaseCount==0 时视为全程完美（无阶段定义的关卡安全回退）
    if (TotalPhaseCount == 0)
    {
        return 100.0f;
    }

    // GDD: PerfectBonus = 100 × PerfectPhaseCount / TotalPhaseCount
    // 钳制 PerfectPhaseCount 在 [0, TotalPhaseCount] 范围（防御性处理）
    const int32 ClampedPerfect = FMath::Clamp(PerfectPhaseCount, 0, TotalPhaseCount);
    return 100.0f * static_cast<float>(ClampedPerfect) / static_cast<float>(TotalPhaseCount);
}

// ============================================================
// 评级映射 — MapScoreToGrade
// ============================================================

ERatingGrade FScoringCalculator::MapScoreToGrade(float FinalScore) const
{
    // GDD: 使用 >= 含阈值规则，加 KINDA_SMALL_NUMBER 处理浮点精度问题
    // 例：FinalScore = 89.9999...（实际计算应得90）→ 加容差后 >= 90 → RG_S
    if (FinalScore + KINDA_SMALL_NUMBER >= Config->Threshold_S)
    {
        return ERatingGrade::RG_S;
    }
    if (FinalScore + KINDA_SMALL_NUMBER >= Config->Threshold_A)
    {
        return ERatingGrade::RG_A;
    }
    if (FinalScore + KINDA_SMALL_NUMBER >= Config->Threshold_B)
    {
        return ERatingGrade::RG_B;
    }
    if (FinalScore + KINDA_SMALL_NUMBER >= Config->Threshold_C)
    {
        return ERatingGrade::RG_C;
    }

    // 分数低于 C 阈值（在成功运行的情况下的极端低分场景）
    return ERatingGrade::RG_Fail;
}
