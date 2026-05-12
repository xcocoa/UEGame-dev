// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-031 — AI 感知系统 (视觉+听觉+个人空间)
// File:  AIBehavior/Private/PerceptionScoreCalculator.h
//
// 纯 C++ 工具结构体 — 不依赖 UObject，可独立进行单元测试。
//
// 实现 GDD §4.1 全部感知得分公式：
//   · 公式 4.1.1  V_score = DF × M_vis × C_vis × ZoneFactor
//   · 公式 4.1.2  P_score = max(0, 1.0 - d/R_ps)
//   · 公式 4.1.3  A_score = HF × SI
//   · 综合公式    PerceptionScore = max(V_score, P_score) + A_score
//
// 三区域规则（GDD §3.3.1）:
//   MainFOV     : θ ≤ θ_fov           → ZoneFactor = 1.00
//   Peripheral  : θ_fov < θ ≤ θ_peri  → ZoneFactor = 0.35
//   RearBlind   : θ > θ_peri           → ZoneFactor = 0.00（仅听觉）
//   PersonalSpace: d < R_ps            → 绕过 FOV，强制检测
//
// [ADR-004] 本文件不 include 任何 StealthSystem / ObserverCore 头文件。
// [Control Manifest] AIBehavior 模块的私有纯计算头，不暴露给外部模块。

#pragma once

#include "CoreMinimal.h"

// ============================================================================
// EPerceptionZone — 玩家相对于 NPC 的视野区域分类 (GDD §3.3.1)
// ============================================================================

/**
 * 标识玩家落入的感知区域，决定视觉得分的 ZoneFactor。
 */
enum class EPerceptionZone : uint8
{
    /** 主视野区：θ ≤ θ_fov → ZoneFactor = 1.0 */
    MainFOV,

    /** 周边视觉区：θ_fov < θ ≤ θ_peri → ZoneFactor = 0.35 */
    Peripheral,

    /** 后方盲区：θ > θ_peri → ZoneFactor = 0.0，仅听觉有效 */
    RearBlind,

    /** 个人空间：d < R_ps → 强制最高感知，绕过 FOV 判断 */
    PersonalSpace
};

// ============================================================================
// FPerceptionInput — 单次感知得分计算的输入数据包 (GDD §4.1)
// ============================================================================

/**
 * 感知计算所需的全部输入。
 * 由调用方（ATargetAIController::OnTargetPerceptionUpdated）构建并传入。
 */
struct FPerceptionInput
{
    // -------------------------------------------------------------------------
    // 位置与朝向
    // -------------------------------------------------------------------------

    /** 玩家与 NPC 的欧氏距离（cm）。d >= 0 */
    float DistanceCm = 0.0f;

    /**
     * 玩家方向与 NPC 朝向之间的夹角（度）。
     * θ = 0 表示玩家在 NPC 正前方；θ = 180 表示正后方。
     * 范围 [0, 180]
     */
    float AngleDeg = 0.0f;

    // -------------------------------------------------------------------------
    // 当前 AIState 对应的感知参数（从 UDA_AIParameters 读取）
    // -------------------------------------------------------------------------

    /** 主视野半角（度）。来自 UDA_AIParameters::FOVHalfAngle_[State] */
    float FOVHalfAngle = 55.0f;

    /** 周边视觉半角（度）。来自 FOVHalfAngle × PeripheralZoneFactor */
    float PeripheralHalfAngle = 80.0f;

    /** 视觉感知有效距离（cm）。来自 UDA_AIParameters::VisualRange_[State] */
    float VisualRange = 1800.0f;

    /** 听觉感知半径（cm）。来自 UDA_AIParameters::HearingRadius_[State] */
    float HearingRange = 800.0f;

    /** 个人空间半径（cm）。来自 UDA_AIParameters::PersonalSpaceRadius */
    float PersonalSpaceRadius = 250.0f;

    // -------------------------------------------------------------------------
    // 玩家状态修正（由 S01 / 游戏层提供）
    // -------------------------------------------------------------------------

    /**
     * 玩家移动状态视觉修正 M_vis（GDD §4.1.1）:
     *   IDLE=0.5, CROUCH=0.3, WALK=1.0, RUN=1.8
     */
    float M_vis = 1.0f;

    /**
     * 遮挡修正 C_vis（GDD §4.1.1，由 S01 射线检测提供）:
     *   完全暴露=1.0, 部分遮挡=0.45, 完全遮挡=0.0, 人群掩护=0.3
     */
    float C_vis = 1.0f;

    /**
     * 声音强度 SI（GDD §4.1.3 / §3.3.3）:
     *   IDLE=0.0, CROUCH=0.05, WALK=0.25, RUN=1.0
     */
    float SoundIntensity = 0.0f;
};

// ============================================================================
// FPerceptionScores — 单次感知得分计算的输出数据包 (GDD §4.1)
// ============================================================================

/**
 * 感知计算的完整得分结果，包含各分项及综合总分。
 */
struct FPerceptionScores
{
    /** 视觉感知得分 V_score = DF × M_vis × C_vis × ZoneFactor (GDD §4.1.1) */
    float V_score = 0.0f;

    /** 个人空间得分 P_score = 1.0 - (d/R_ps) (GDD §4.1.2) */
    float P_score = 0.0f;

    /** 听觉感知得分 A_score = HF × SI (GDD §4.1.3) */
    float A_score = 0.0f;

    /**
     * 综合感知得分 Total = max(V_score, P_score) + A_score (GDD §4.1)
     * V_score 与 P_score 取最大（都属于"被察觉"，不叠加）。
     * A_score 独立叠加（可同时被看到和被听到）。
     */
    float Total = 0.0f;

    /** 玩家落入的感知区域（用于调试和 Blackboard 写入） */
    EPerceptionZone Zone = EPerceptionZone::RearBlind;
};

// ============================================================================
// FPerceptionScoreCalculator — 纯静态感知得分计算器 (GDD §4.1)
// ============================================================================

/**
 * 纯 C++ 静态计算工具。不持有状态，不依赖 UObject。
 *
 * 设计约束：
 *   - 所有方法为 static，方便单元测试（无需构造上下文对象）
 *   - 不调用 UE4 UAIPerceptionComponent 任何接口
 *   - 计算结果确定性：相同输入 → 相同输出（无随机、无时间依赖）
 *
 * [ADR-004] 此文件不 include StealthSystem 任何头文件。
 */
struct FPerceptionScoreCalculator
{
    /** 周边视觉区 ZoneFactor（GDD §3.3.1 表格）*/
    static constexpr float PERIPHERAL_ZONE_FACTOR = 0.35f;

    /** 浮点精度容差（UE4 单精度浮点） */
    static constexpr float FLOAT_TOLERANCE = 1e-5f;

    // -------------------------------------------------------------------------
    // 主入口：综合感知得分
    // -------------------------------------------------------------------------

    /**
     * 计算综合感知得分（GDD §4.1 完整公式）。
     *
     * @param In  感知输入数据包
     * @return    各分项及综合总分
     */
    static FPerceptionScores ComputePerceptionScore(const FPerceptionInput& In)
    {
        FPerceptionScores Out;

        // 1. 确定感知区域（PersonalSpace 优先判断）
        Out.Zone = DetermineZone(In);

        // 2. 视觉得分 V_score（GDD §4.1.1）
        Out.V_score = ComputeVScore(In, Out.Zone);

        // 3. 个人空间得分 P_score（GDD §4.1.2）
        Out.P_score = ComputePScore(In);

        // 4. 听觉得分 A_score（GDD §4.1.3）
        Out.A_score = ComputeAScore(In);

        // 5. 综合总分 = max(V_score, P_score) + A_score（GDD §4.1）
        Out.Total = FMath::Max(Out.V_score, Out.P_score) + Out.A_score;

        return Out;
    }

    // -------------------------------------------------------------------------
    // 区域判断
    // -------------------------------------------------------------------------

    /**
     * 根据距离和角度判断玩家所处感知区域（GDD §3.3.1）。
     * PersonalSpace 优先：即使在后方盲区，d < R_ps 也为 PersonalSpace。
     */
    static EPerceptionZone DetermineZone(const FPerceptionInput& In)
    {
        // PersonalSpace 绕过所有 FOV 判断（GDD §3.3.4）
        if (In.DistanceCm < In.PersonalSpaceRadius)
        {
            return EPerceptionZone::PersonalSpace;
        }

        if (In.AngleDeg <= In.FOVHalfAngle)
        {
            return EPerceptionZone::MainFOV;
        }

        // 后方盲区定义：> 90°（GDD §3.3.1 表格中周边视觉上限为 90°）
        // 但实际周边视野半角由 PeripheralHalfAngle 参数决定
        if (In.AngleDeg <= In.PeripheralHalfAngle)
        {
            return EPerceptionZone::Peripheral;
        }

        return EPerceptionZone::RearBlind;
    }

    // -------------------------------------------------------------------------
    // 公式 4.1.1 — 视觉得分 V_score
    // -------------------------------------------------------------------------

    /**
     * V_score = DF × M_vis × C_vis × ZoneFactor (GDD §4.1.1)
     *
     * DF = max(0, 1.0 - sqrt(d / R_vis))   距离衰减（平方根，远距更宽容）
     * ZoneFactor: MainFOV=1.0, Peripheral=0.35, RearBlind/PersonalSpace=0.0
     *
     * PersonalSpace 区域：V_score = 0（P_score 负责，避免双重叠加）
     * RearBlind 区域：V_score = 0（后方无视觉）
     * 超出 VisualRange：V_score = 0
     */
    static float ComputeVScore(const FPerceptionInput& In, EPerceptionZone Zone)
    {
        // 超出视觉范围 → 无视觉感知
        if (In.DistanceCm > In.VisualRange)
        {
            return 0.0f;
        }

        float ZoneFactor = 0.0f;
        switch (Zone)
        {
            case EPerceptionZone::MainFOV:
                ZoneFactor = 1.0f;
                break;
            case EPerceptionZone::Peripheral:
                ZoneFactor = PERIPHERAL_ZONE_FACTOR;
                break;
            case EPerceptionZone::PersonalSpace:
                // 个人空间由 P_score 处理，V_score 不叠加
                return 0.0f;
            case EPerceptionZone::RearBlind:
            default:
                return 0.0f;
        }

        // 距离衰减因子 DF = max(0, 1.0 - sqrt(d / R_vis))
        const float DF = FMath::Max(
            0.0f,
            1.0f - FMath::Sqrt(In.DistanceCm / In.VisualRange)
        );

        return DF * In.M_vis * In.C_vis * ZoneFactor;
    }

    // -------------------------------------------------------------------------
    // 公式 4.1.2 — 个人空间得分 P_score
    // -------------------------------------------------------------------------

    /**
     * P_score = 1.0 - (d / R_ps)  当 d < R_ps 时 (GDD §4.1.2)
     * 否则 P_score = 0
     *
     * 无视 FOV 角度和遮挡修正（GDD §3.3.4：个人空间强制检测）
     */
    static float ComputePScore(const FPerceptionInput& In)
    {
        if (In.DistanceCm >= In.PersonalSpaceRadius)
        {
            return 0.0f;
        }

        // 线性衰减：越近得分越高，d=0 时 P_score=1.0
        return 1.0f - (In.DistanceCm / In.PersonalSpaceRadius);
    }

    // -------------------------------------------------------------------------
    // 公式 4.1.3 — 听觉得分 A_score
    // -------------------------------------------------------------------------

    /**
     * A_score = HF × SI  当 d ≤ R_hear 且 SI > 0 时 (GDD §4.1.3)
     * HF = 1.0 - (d / R_hear)  距离衰减（线性）
     * 否则 A_score = 0
     */
    static float ComputeAScore(const FPerceptionInput& In)
    {
        // SI = 0（静止）或超出听觉范围 → 无听觉感知
        if (In.SoundIntensity <= FLOAT_TOLERANCE || In.DistanceCm > In.HearingRange)
        {
            return 0.0f;
        }

        // 距离衰减因子 HF = 1.0 - (d / R_hear)，线性
        const float HF = 1.0f - (In.DistanceCm / In.HearingRange);

        return HF * In.SoundIntensity;
    }
};
