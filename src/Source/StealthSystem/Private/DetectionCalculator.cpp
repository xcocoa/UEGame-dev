// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-037 — DetectionLevel 核心公式 (7 因子乘法)
// File:  StealthSystem/Private/DetectionCalculator.cpp
//
// 实现 FDetectionCalculator — 7 因子乘法主公式与 5 个单因子方法。
//
// 公式来源：GDD §4（各子因子）+ §4.1（主公式）+ §EC-04（帧钳位）
//
// 与旧骨架（S-036）的差异：
//   · 旧版为全 static 方法类，每次调用需传入所有 Config 参数
//   · 新版为实例类，构造函数注入 Config 指针，方法签名更简洁，测试更易组合
//   · 旧版 CalculateDistanceFactor / CalculateCrowdFactor / CalculateDetectionDelta
//     已被 CalcDistanceFactor / CalcCrowdFactor / Calculate 取代
//
// 实现注意事项：
//   · Config 指针假设非空（调用方保证；Config==null 时 Tick 已提前 return）
//   · 所有浮点运算使用 FMath:: 系列函数确保平台一致性
//   · 距离单位：米（m），与 UStealthTrackingConfig 保持一致
//   · F_cover = 1 - EffectiveOcclusion（[C-BLOCK-03] 已确认公式方向）

#include "DetectionCalculator.h"
#include "StealthTrackingConfig.h"
#include "CoreMinimal.h"
#include "Math/UnrealMathUtility.h"

// ============================================================================
// 构造函数
// ============================================================================

FDetectionCalculator::FDetectionCalculator(const UStealthTrackingConfig* InConfig)
    : Config(InConfig)
{
    // Config 非空断言：调用方（Tick 入口）负责在 !Config 时提前 return
    check(Config != nullptr);
}

// ============================================================================
// Calculate — 7 因子乘法主公式
// ============================================================================

FDetectionOutput FDetectionCalculator::Calculate(
    float CurrentDetectionLevel,
    const FDetectionInput& Input) const
{
    // [EC-04] 帧时间钳位：防止暂停/断点/卡顿帧产生异常大 Δt
    const float dt = FMath::Min(Input.DeltaTime, Config->MaxDetectionDeltaTime);

    // ── 计算各单因子 ──────────────────────────────────────────────────────
    const float F_dist = CalcDistanceFactor(Input.Distance);
    const float F_mv   = CalcMoveFactor(Input.MovementState);
    const float F_al   = CalcAlertFactor(Input.TargetAIState);
    const float F_cv   = CalcCoverFactor(Input.EffectiveOcclusion);
    const float F_cr   = CalcCrowdFactor(Input.CrowdDensity, Input.MovementState);

    // ── 主公式：上升 vs 衰减 ──────────────────────────────────────────────
    float Delta;
    if (Input.bLineOfSight && F_dist > 0.0f)
    {
        // 视线畅通且距离有效 → 7 因子乘法上升
        // Δ = R_base × F_distance × F_move × F_alert × F_cover × F_crowd × dt
        Delta = Config->R_base
              * F_dist
              * F_mv
              * F_al
              * F_cv
              * F_cr
              * dt;
    }
    else
    {
        // 视线中断或目标超出最大视距 → 线性衰减
        // Δ = -R_recovery × dt
        Delta = -Config->R_recovery * dt;
    }

    // ── 应用增量并钳位 ────────────────────────────────────────────────────
    float D_new = FMath::Clamp(CurrentDetectionLevel + Delta, 0.0f, 1.0f);

    // [ADR-006] DetectionFloor：S02 注入的下限值
    // 确保 DetectionLevel 不低于当前 AI 状态对应的强制阈值
    D_new = FMath::Max(D_new, Input.DetectionFloor);

    // ── 组装输出（含中间因子，供测试与调试使用）──────────────────────────
    FDetectionOutput Out;
    Out.NewDetectionLevel = D_new;
    Out.DetectionDelta    = Delta;
    Out.F_distance        = F_dist;
    Out.F_move            = F_mv;
    Out.F_alert           = F_al;
    Out.F_cover           = F_cv;
    Out.F_crowd           = F_cr;

    return Out;
}

// ============================================================================
// CalcDistanceFactor — GDD §4.2 F_distance（4 区间分段线性）
// ============================================================================

float FDetectionCalculator::CalcDistanceFactor(float Distance) const
{
    // 区间 1：近身区 [0, D_proximity] → K_proximity 高倍速
    if (Distance <= Config->D_proximity)
    {
        return Config->K_proximity;
    }

    // 区间 2：最优检测区 (D_proximity, D_optimal_max] → 1.0 标准检测
    if (Distance <= Config->D_optimal_max)
    {
        return 1.0f;
    }

    // 区间 3：线性衰减区 (D_optimal_max, D_max] → 从 1.0 线性降至 0.0
    if (Distance <= Config->D_max)
    {
        return FMath::Lerp(
            1.0f,
            0.0f,
            (Distance - Config->D_optimal_max) / (Config->D_max - Config->D_optimal_max)
        );
    }

    // 区间 4：超出最大视距 → 0.0（检测不发生）
    return 0.0f;
}

// ============================================================================
// CalcMoveFactor — GDD §4.4 F_move（查表）
// ============================================================================

float FDetectionCalculator::CalcMoveFactor(EMovementState State) const
{
    switch (State)
    {
    case EMovementState::MS_Idle:   return Config->M_idle;    // 默认 0.70
    case EMovementState::MS_Walk:   return Config->M_walk;    // 默认 1.00
    case EMovementState::MS_Run:    return Config->M_run;     // 默认 1.80
    case EMovementState::MS_Crouch: return Config->M_crouch;  // 默认 0.50
    case EMovementState::MS_Cover:  return Config->M_cover;   // 默认 0.20
    default:
        // 安全降级：未知状态回退到步行基准值
        return Config->M_walk;
    }
}

// ============================================================================
// CalcAlertFactor — GDD §4.5 F_alert（查表）
// ============================================================================

float FDetectionCalculator::CalcAlertFactor(ETargetAIState State) const
{
    switch (State)
    {
    case ETargetAIState::TAS_Routine:    return Config->A_routine;    // 默认 1.00
    case ETargetAIState::TAS_Suspicious: return Config->A_suspicious; // 默认 1.50
    case ETargetAIState::TAS_Searching:  return Config->A_searching;  // 默认 2.00
    case ETargetAIState::TAS_Alert:      return Config->A_alert;      // 默认 2.50
    default:
        // 安全降级：未知状态回退到常规巡逻
        return Config->A_routine;
    }
}

// ============================================================================
// CalcCoverFactor — GDD §4.6 F_cover [C-BLOCK-03 resolved]
// ============================================================================

float FDetectionCalculator::CalcCoverFactor(float EffectiveOcclusion) const
{
    // F_cover = 1.0 - EffectiveOcclusion
    //   EffectiveOcclusion = 0 → 完全暴露 → F_cover = 1.0（检测不受遮蔽衰减）
    //   EffectiveOcclusion = 1 → 完全遮蔽 → F_cover = 0.0（检测被完全阻断）
    //
    // 注意：不显式 Clamp 输入，依赖 S06 保证 EffectiveOcclusion ∈ [0,1]
    return 1.0f - EffectiveOcclusion;
}

// ============================================================================
// CalcCrowdFactor — GDD §4.7 F_crowd（Clamp 基础值 + 奔跑惩罚 Lerp）
// ============================================================================

float FDetectionCalculator::CalcCrowdFactor(float Density, EMovementState State) const
{
    // 基础值：Density=0 → 无遮蔽(1.0)；Density=1 → 最大遮蔽(1 - K_crowd_max)
    // 公式：F_crowd_raw = 1.0 - Density × K_crowd_max
    // 再 Clamp 到 [K_crowd_min, 1.0] 防止超出合法范围
    const float F_crowd_raw = FMath::Clamp(
        1.0f - Density * Config->K_crowd_max,
        Config->K_crowd_min,
        1.0f
    );

    // 奔跑惩罚：在人群中奔跑会让人群遮蔽效果向 1.0 (无遮蔽) 方向偏移
    // CrowdRunPenalty = 0.5 → Lerp(raw, 1.0, 0.5) → 削减一半人群保护
    if (State == EMovementState::MS_Run)
    {
        return FMath::Lerp(F_crowd_raw, 1.0f, Config->CrowdRunPenalty);
    }

    return F_crowd_raw;
}
