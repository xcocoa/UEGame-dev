// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-047 — ScoringSystem 模块骨架
// File:  ScoringSystem/Private/ScoringConfig.cpp
//
// UScoringConfig 运行时/编辑器验证逻辑实现。

#include "ScoringSystem/Public/ScoringConfig.h"
#include "Math/UnrealMathUtility.h"

DEFINE_LOG_CATEGORY(LogScoringConfig);

// ============================================================
// 运行时验证
// ============================================================

bool UScoringConfig::IsWeightSumValid() const
{
    const float Sum = W_Stealth + W_Efficiency + W_Exposure + W_Perfect;
    return FMath::IsNearlyEqual(Sum, 1.0f, 0.001f);
}

bool UScoringConfig::AreThresholdsValid() const
{
    return Threshold_S > Threshold_A &&
           Threshold_A > Threshold_B &&
           Threshold_B > Threshold_C &&
           Threshold_C >= 0.0f;
}

// ============================================================
// 编辑器验证（仅 WITH_EDITOR）
// ============================================================

#if WITH_EDITOR
void UScoringConfig::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
    Super::PostEditChangeProperty(PropertyChangedEvent);

    if (!IsWeightSumValid())
    {
        const float Sum = W_Stealth + W_Efficiency + W_Exposure + W_Perfect;
        UE_LOG(LogScoringConfig, Warning,
            TEXT("[ScoringConfig] 权重之和 = %.4f（应为 1.0 ± 0.001）。"
                 "W_s=%.2f W_e=%.2f W_x=%.2f W_p=%.2f"),
            Sum, W_Stealth, W_Efficiency, W_Exposure, W_Perfect);
    }

    if (!AreThresholdsValid())
    {
        UE_LOG(LogScoringConfig, Error,
            TEXT("[ScoringConfig] 评级阈值违反 S>A>B>C 约束: "
                 "S=%.0f A=%.0f B=%.0f C=%.0f"),
            Threshold_S, Threshold_A, Threshold_B, Threshold_C);
    }
}
#endif
