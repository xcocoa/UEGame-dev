// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-037 — DetectionLevel 核心公式 (7 因子乘法)
// File:  StealthSystem/Private/DetectionCalculator.h
//
// [设计原则] 纯数学计算类：
//   · 以构造函数注入 UStealthTrackingConfig 指针，避免每次调用传参
//   · 不继承任何 UE 基类，无 UObject / UCLASS / UPROPERTY 宏
//   · 所有单因子方法公开，便于单元测试独立覆盖
//   · Calculate() 是唯一入口，封装完整 7 因子乘法主公式
//
// 单位约定（与 UStealthTrackingConfig 保持一致）:
//   · FDetectionInput.Distance 单位：米 (m)，与 Config->D_proximity/D_max 等一致
//   · Config 中所有距离参数单位均为米（ToolTip 中有标注）
//
// 对应 GDD §4 各子公式：
//   §4.2  — F_distance   → CalcDistanceFactor()   [4 区间分段线性]
//   §4.4  — F_move       → CalcMoveFactor()        [查表: M_idle/walk/run/crouch/cover]
//   §4.5  — F_alert      → CalcAlertFactor()       [查表: A_routine/suspicious/searching/alert]
//   §4.6  — F_cover      → CalcCoverFactor()       [1 - EffectiveOcclusion]
//   §4.7  — F_crowd      → CalcCrowdFactor()       [Clamp + Run 惩罚 Lerp]
//   §4.1  — Δ Detection  → Calculate()             [主公式：7 因子乘法或衰减]
//   §EC-04 — Δt 钳位     → Calculate() 内部        [FMath::Min(dt, MaxDetectionDeltaTime)]
//
// [ADR-006] DetectionFloor 由 FDetectionInput.DetectionFloor 传入，
//           Calculate() 在最终 Clamp 后执行 Max(D_new, DetectionFloor)。

#pragma once

#include "CoreMinimal.h"
#include "Types/ObserverEnums.h"

// 前向声明，避免此头文件拉入 UObject 相关宏
class UStealthTrackingConfig;

// ============================================================================
// FDetectionInput — 单帧检测计算所需全量输入
// ============================================================================

/**
 * FDetectionInput
 *
 * 单帧内 FDetectionCalculator::Calculate() 所需的全量输入快照。
 * 由 UStealthTrackingSubsystem::Tick() 组装，从各系统接口读取后填入。
 *
 * 单位说明：
 *   · Distance          — 米 (m)，与 UStealthTrackingConfig 距离参数同单位
 *   · EffectiveOcclusion — 归一化遮蔽率 [0, 1]，来自 S06 CoverSystem
 *   · CrowdDensity       — 归一化人群密度 [0, 1]，来自 S06 CoverSystem
 *   · DetectionFloor     — 归一化下限 [0, 1]，由 S02 通过 SetDetectionFloor 注入 [ADR-006]
 *   · DeltaTime          — 原始帧时间（秒），Calculate() 内部会钳位到 MaxDetectionDeltaTime
 */
struct FDetectionInput
{
    /** 玩家与目标的距离（米），用于 F_distance 4 区间分段 */
    float Distance = 0.0f;

    /** 玩家在目标主视野中的水平夹角（度），当前由 Tick 预判断（FOV check 在外层） */
    float FOVAngle = 0.0f;

    /** 视线是否畅通：true = 无遮挡，走上升分支；false = 视线中断，走衰减分支 */
    bool bLineOfSight = false;

    /** 玩家当前移动状态，决定 F_move 查表结果 */
    EMovementState MovementState = EMovementState::MS_Walk;

    /** 目标 NPC 当前 AI 警觉状态，决定 F_alert 查表结果 */
    ETargetAIState TargetAIState = ETargetAIState::TAS_Routine;

    /** S06 计算出的综合遮蔽率 [0,1]；0 = 完全暴露，1 = 完全遮蔽 */
    float EffectiveOcclusion = 0.0f;

    /** S06 计算出的周围人群密度 [0,1]；0 = 无人群，1 = 密集人群 */
    float CrowdDensity = 0.0f;

    /** S02 注入的 DetectionLevel 下限 [0,1] [ADR-006]；最终结果不得低于此值 */
    float DetectionFloor = 0.0f;

    /** 原始帧时间（秒）；Calculate() 内部钳位到 Config->MaxDetectionDeltaTime [EC-04] */
    float DeltaTime = 0.0f;
};

// ============================================================================
// FDetectionOutput — 单帧检测计算完整输出（含中间因子，供调试与测试使用）
// ============================================================================

/**
 * FDetectionOutput
 *
 * Calculate() 返回的完整结果，包含最终 DetectionLevel 与所有中间因子。
 * 中间因子（F_distance ~ F_crowd）暴露出来主要用于：
 *   · 单元测试逐因子验证
 *   · 调试 HUD 显示（S08 可视化各修正权重）
 *   · 设计师调参辅助（观察每帧各因子贡献）
 */
struct FDetectionOutput
{
    /** 本帧计算后的最终 DetectionLevel（已 Clamp [0,1] 并应用 DetectionFloor） */
    float NewDetectionLevel = 0.0f;

    /** 本帧 DetectionLevel 的净变化量（正值=上升，负值=衰减；未含 Floor 修正） */
    float DetectionDelta = 0.0f;

    /** GDD §4.2 — 距离修正因子 ∈ [0, K_proximity] */
    float F_distance = 0.0f;

    /** GDD §4.4 — 移动修正因子（查表：Idle/Walk/Run/Crouch/Cover） */
    float F_move = 0.0f;

    /** GDD §4.5 — AI 警觉修正因子（查表：Routine/Suspicious/Searching/Alert） */
    float F_alert = 0.0f;

    /** GDD §4.6 — 掩体遮蔽修正因子 = 1 - EffectiveOcclusion */
    float F_cover = 0.0f;

    /** GDD §4.7 — 人群遮蔽修正因子（含奔跑惩罚 Lerp） */
    float F_crowd = 0.0f;
};

// ============================================================================
// FDetectionCalculator — 7 因子检测公式核心计算类
// ============================================================================

/**
 * FDetectionCalculator
 *
 * 潜行检测系统 7 因子乘法核心数学计算类。
 * 不继承任何 UE 基类，通过构造函数注入 UStealthTrackingConfig 指针。
 *
 * 使用方式（由 UStealthTrackingSubsystem 持有实例）：
 * @code
 *   FDetectionCalculator Calculator(Config);
 *   FDetectionOutput Out = Calculator.Calculate(CurrentDetectionLevel, Input);
 * @endcode
 *
 * 测试方式（无需启动完整 Game 场景）：
 * @code
 *   UStealthTrackingConfig* Config = NewObject<UStealthTrackingConfig>(GetTransientPackage());
 *   FDetectionCalculator Calc(Config);
 *   float F = Calc.CalcDistanceFactor(5.0f); // 单因子测试
 * @endcode
 *
 * [ADR-003] 所有公式参数必须来自 UStealthTrackingConfig，禁止在此类中硬编码数值。
 */
class FDetectionCalculator
{
public:
    /**
     * 构造函数
     * @param InConfig  非空的 UStealthTrackingConfig 指针，Calculator 不持有所有权
     *                  调用方（UStealthTrackingSubsystem）负责确保 Config 生命周期
     */
    explicit FDetectionCalculator(const UStealthTrackingConfig* InConfig);

    // ========================================================================
    // 主公式入口
    // ========================================================================

    /**
     * Calculate
     *
     * 7 因子乘法主公式：一次性计算本帧 DetectionLevel 增量并更新。
     *
     * 上升分支（bLineOfSight == true && F_distance > 0）：
     *   Δ = R_base × F_distance × F_move × F_alert × F_cover × F_crowd × dt
     * 衰减分支（否则）：
     *   Δ = -R_recovery × dt
     *
     * 后处理：
     *   D_new = Clamp(CurrentDetectionLevel + Δ, 0, 1)
     *   D_new = Max(D_new, Input.DetectionFloor)  [ADR-006]
     *
     * [EC-04] dt = Min(Input.DeltaTime, Config->MaxDetectionDeltaTime) — 帧时间钳位
     *
     * @param CurrentDetectionLevel  当前 DetectionLevel [0, 1]
     * @param Input                  本帧全量输入快照
     * @return                       完整输出（含新 DetectionLevel 与所有中间因子）
     */
    FDetectionOutput Calculate(float CurrentDetectionLevel, const FDetectionInput& Input) const;

    // ========================================================================
    // 单因子计算方法（公开用于单元测试直接验证）
    // ========================================================================

    /**
     * CalcDistanceFactor — GDD §4.2 F_distance
     *
     * 4 区间分段线性函数：
     *   d ≤ D_proximity                    → K_proximity   （近身高倍速）
     *   D_proximity < d ≤ D_optimal_max    → 1.0           （最优检测区）
     *   D_optimal_max < d ≤ D_max         → Lerp(1→0)     （远距线性衰减）
     *   d > D_max                          → 0.0           （超出最大视距）
     *
     * @param Distance  玩家与目标距离（米），与 Config 距离参数同单位
     * @return          F_distance ∈ [0, K_proximity]
     */
    float CalcDistanceFactor(float Distance) const;

    /**
     * CalcMoveFactor — GDD §4.4 F_move
     *
     * 查表映射（来自 Config->M_idle/walk/run/crouch/cover）：
     *   MS_Idle   → M_idle   (默认 0.70)
     *   MS_Walk   → M_walk   (默认 1.00)
     *   MS_Run    → M_run    (默认 1.80)
     *   MS_Crouch → M_crouch (默认 0.50)
     *   MS_Cover  → M_cover  (默认 0.20)
     *
     * @param State  玩家当前移动状态
     * @return       F_move 乘数
     */
    float CalcMoveFactor(EMovementState State) const;

    /**
     * CalcAlertFactor — GDD §4.5 F_alert
     *
     * 查表映射（来自 Config->A_* 字段，值由低到高对应威胁程度递增）：
     *   TAS_Routine    → A_routine    (默认 1.00 — 常规巡逻)
     *   TAS_Suspicious → A_suspicious (默认 1.50 — 已感到异常)
     *   TAS_Searching  → A_searching  (默认 2.00 — 主动搜寻)
     *   TAS_Alert      → A_alert      (默认 2.50 — 最高戒备)
     *
     * @param State  目标 NPC 当前 AI 警觉状态
     * @return       F_alert 乘数
     */
    float CalcAlertFactor(ETargetAIState State) const;

    /**
     * CalcCoverFactor — GDD §4.6 F_cover [C-BLOCK-03 resolved]
     *
     * F_cover = 1.0 - EffectiveOcclusion
     *   EffectiveOcclusion = 0  → F_cover = 1.0（完全暴露）
     *   EffectiveOcclusion = 1  → F_cover = 0.0（完全遮蔽）
     *
     * @param EffectiveOcclusion  S06 综合遮蔽率 [0, 1]
     * @return                    F_cover ∈ [0, 1]
     */
    float CalcCoverFactor(float EffectiveOcclusion) const;

    /**
     * CalcCrowdFactor — GDD §4.7 F_crowd
     *
     * 基础值（Density=0 时人群不遮蔽，=1 时最大遮蔽）：
     *   F_crowd_raw = Clamp(1.0 - Density × K_crowd_max, K_crowd_min, 1.0)
     *
     * 奔跑惩罚（在人群中奔跑会削弱遮蔽效果）：
     *   if (State == MS_Run):
     *       F_crowd = Lerp(F_crowd_raw, 1.0, CrowdRunPenalty)
     *
     * @param Density  周围人群密度 [0, 1]
     * @param State    玩家当前移动状态（仅 MS_Run 触发惩罚 Lerp）
     * @return         F_crowd ∈ [K_crowd_min, 1.0]
     */
    float CalcCrowdFactor(float Density, EMovementState State) const;

private:
    /** 注入的配置参数指针，生命周期由 UStealthTrackingSubsystem 管理 */
    const UStealthTrackingConfig* Config;
};
