// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-047 — ScoringSystem 模块骨架
// File:  ScoringSystem/Public/ScoringConfig.h
//
// UScoringConfig — UDataAsset，通过依赖注入方式向 UScoringRatingSubsystem 提供
// 所有评分权重、评级阈值和惩罚参数。
//
// [ADR-003] 禁止在代码中硬编码评分参数。所有 Tuning Knobs 必须来自本 DataAsset。
// 默认资产路径: /Game/Data/Scoring/DA_Scoring_Default
//
// 验证钩子:
//   · PostEditChangeProperty 检查权重之和是否接近 1.0（编辑器时警告）
//   · 阈值必须满足 S_Threshold > A_Threshold > B_Threshold > C_Threshold

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ScoringConfig.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogScoringConfig, Log, All);

/**
 * UScoringConfig
 *
 * 评分系统调参 DataAsset。
 * 所有数值通过此 Asset 注入，禁止在 ScoringRatingSubsystem 或 ScoringCalculator
 * 中出现任何魔法数字。
 *
 * Owner:     S10 (ScoringSystem)
 * Configure: /Game/Data/Scoring/DA_Scoring_Default
 *
 * --- Tuning Knobs 安全范围 ---
 *   权重 (W_*):           合法范围 [0.0, 1.0]，四项之和应 ≈ 1.0（±0.001 容差）
 *   评级阈值 (Threshold): 合法范围 [0, 100]，必须满足 S > A > B > C
 *   惩罚系数 (Penalty_*): 合法范围 [0.0, 100.0]
 *   MaxExposureTimeSeconds: 合法范围 [10.0, 600.0]（秒）
 */
UCLASS(BlueprintType)
class SCORINGSYSTEM_API UScoringConfig : public UDataAsset
{
    GENERATED_BODY()

public:

    // ===========================================================
    // 评分权重（W_* 系列）— 四项之和必须 = 1.0
    // ===========================================================

    /**
     * 潜行分项权重。
     * 影响最终得分中 StealthScore 的占比。
     * 安全范围: [0.0, 1.0]  默认: 0.45
     * GDD: W_s = 0.45
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scoring|Weights",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "潜行分项权重 W_s，GDD默认 0.45；四权重之和需 = 1.0"))
    float W_Stealth = 0.45f;

    /**
     * 效率分项权重。
     * 影响最终得分中 EfficiencyScore 的占比。
     * 安全范围: [0.0, 1.0]  默认: 0.25
     * GDD: W_e = 0.25
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scoring|Weights",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "效率分项权重 W_e，GDD默认 0.25；四权重之和需 = 1.0"))
    float W_Efficiency = 0.25f;

    /**
     * 暴露分项权重。
     * 影响最终得分中 ExposureScore 的占比。
     * 安全范围: [0.0, 1.0]  默认: 0.20
     * GDD: W_x = 0.20
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scoring|Weights",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "暴露分项权重 W_x，GDD默认 0.20；四权重之和需 = 1.0"))
    float W_Exposure = 0.20f;

    /**
     * 完美阶段奖励权重。
     * 影响最终得分中 PerfectBonus 的占比。
     * 安全范围: [0.0, 1.0]  默认: 0.10
     * GDD: W_p = 0.10
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scoring|Weights",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "完美阶段奖励权重 W_p，GDD默认 0.10；四权重之和需 = 1.0"))
    float W_Perfect = 0.10f;

    // ===========================================================
    // 评级阈值（Threshold 系列）— 必须满足 S > A > B > C >= 0
    // ===========================================================

    /**
     * S 级阈值（含）。
     * FinalScore >= S_Threshold 时评定为 S 级。
     * 安全范围: [0, 100]  默认: 90
     * GDD: S ≥ 90
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scoring|Thresholds",
        meta = (ClampMin = "0", ClampMax = "100",
                ToolTip = "S级阈值，FinalScore >= 此值时评为S级；GDD默认 90"))
    float Threshold_S = 90.0f;

    /**
     * A 级阈值（含）。
     * Threshold_S > FinalScore >= Threshold_A 时评定为 A 级。
     * 安全范围: [0, 100]  默认: 75
     * GDD: A ≥ 75
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scoring|Thresholds",
        meta = (ClampMin = "0", ClampMax = "100",
                ToolTip = "A级阈值，FinalScore >= 此值时评为A级；GDD默认 75"))
    float Threshold_A = 75.0f;

    /**
     * B 级阈值（含）。
     * Threshold_A > FinalScore >= Threshold_B 时评定为 B 级。
     * 安全范围: [0, 100]  默认: 55
     * GDD: B ≥ 55
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scoring|Thresholds",
        meta = (ClampMin = "0", ClampMax = "100",
                ToolTip = "B级阈值，FinalScore >= 此值时评为B级；GDD默认 55"))
    float Threshold_B = 55.0f;

    /**
     * C 级阈值（含）。
     * Threshold_B > FinalScore >= Threshold_C 时评定为 C 级。
     * FinalScore < Threshold_C 时评定为 Fail（但 Fail 优先由 ERunResult 判断）。
     * 安全范围: [0, 100]  默认: 30
     * GDD: C ≥ 30
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scoring|Thresholds",
        meta = (ClampMin = "0", ClampMax = "100",
                ToolTip = "C级阈值，FinalScore >= 此值时评为C级；GDD默认 30"))
    float Threshold_C = 30.0f;

    // ===========================================================
    // 潜行惩罚系数（Stealth Score 惩罚）
    // ===========================================================

    /**
     * 每次进入 TS_Caution 状态的扣分量。
     * StealthScore -= CautionEnterCount × Penalty_Caution
     * 安全范围: [0.0, 100.0]  默认: 8.0
     * GDD: Caution 惩罚 = 8.0
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scoring|StealthPenalty",
        meta = (ClampMin = "0.0", ClampMax = "100.0",
                ToolTip = "每次进入Caution的扣分量；GDD默认 8.0"))
    float Penalty_Caution = 8.0f;

    /**
     * 每次进入 TS_Danger 状态的扣分量。
     * StealthScore -= DangerEnterCount × Penalty_Danger
     * 安全范围: [0.0, 100.0]  默认: 20.0
     * GDD: Danger 惩罚 = 20.0
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scoring|StealthPenalty",
        meta = (ClampMin = "0.0", ClampMax = "100.0",
                ToolTip = "每次进入Danger的扣分量；GDD默认 20.0"))
    float Penalty_Danger = 20.0f;

    // ===========================================================
    // 暴露时长参数（Exposure Score）
    // ===========================================================

    /**
     * 暴露时长满分上限（秒）。
     * ExposureScore = max(0, 100 × (1 - TotalExposureTime / MaxExposureTimeSeconds))
     * TotalExposureTime >= MaxExposureTimeSeconds 时 ExposureScore = 0。
     * 安全范围: [10.0, 600.0]  默认: 60.0
     * GDD: MaxExposureTimeSeconds = 60s
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scoring|ExposureParams",
        meta = (ClampMin = "10.0", ClampMax = "600.0",
                ToolTip = "暴露时长归零线（秒）；TotalExposureTime >= 此值时ExposureScore=0；GDD默认 60.0"))
    float MaxExposureTimeSeconds = 60.0f;

    // ===========================================================
    // 编辑器验证（仅 Editor 构建时有效）
    // ===========================================================

#if WITH_EDITOR
    /**
     * 编辑器中修改属性时触发验证逻辑。
     * 若权重之和不在 [1.0 ± 0.001] 范围内，输出警告日志。
     * 若阈值不满足 S > A > B > C 的单调递减约束，输出错误日志。
     */
    virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

    /**
     * 运行时验证：检查权重之和是否接近 1.0。
     * 返回 true 表示配置合法；false 时 ScoringRatingSubsystem::Initialize 输出 Warning。
     */
    bool IsWeightSumValid() const;

    /**
     * 运行时验证：检查阈值是否满足 S > A > B > C 的单调递减约束。
     * 返回 true 表示配置合法。
     */
    bool AreThresholdsValid() const;
};
