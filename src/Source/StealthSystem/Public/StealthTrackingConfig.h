// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-036 — StealthSystem 模块骨架 + UStealthTrackingSubsystem
// File:  StealthSystem/Public/StealthTrackingConfig.h
//
// [ADR-003] 所有检测参数集中于此 DataAsset — 禁止在 .cpp 中硬编码调参常量
// [GDD S01 §7.1] UPROPERTY 字段完整映射，含默认值、ClampMin/Max、ToolTip
// [GDD S01 §7.2] 5 个预设资产路径常量
//
// 使用方法:
//   在 Editor 中创建 UStealthTrackingConfig DataAsset 实例，
//   并将路径传入 UStealthTrackingSubsystem::Initialize() 或通过
//   UStealthTrackingSubsystem::SetConfig() 在运行时热切换配置。

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "StealthTrackingConfig.generated.h"

/**
 * UStealthTrackingConfig
 *
 * 潜行跟踪系统的全量参数配置 DataAsset。
 * 所有检测公式所需的数值均在此定义，供设计师通过 Editor 调整，
 * 运行时由 UStealthTrackingSubsystem 读取。
 *
 * [ADR-003] 此类是 StealthSystem 唯一合法的参数来源。
 * [GDD S01 §7.1] 所有字段与 GDD 变量名保持一致以便交叉参考。
 */
UCLASS(BlueprintType, Blueprintable)
class STEALTHSYSTEM_API UStealthTrackingConfig : public UDataAsset
{
    GENERATED_BODY()

public:
    // ----------------------------------------------------------------
    // 检测速率 Detection Rates
    // GDD §4.1 — 检测累积核心参数
    // ----------------------------------------------------------------

    /**
     * R_base — 基础检测速率 [0, 1]/秒
     * 在主视野内、视线畅通、距离最优时的每秒 DetectionLevel 增量。
     * 安全范围: [0.05, 0.80]；默认值 0.30（正常难度）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Rates",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "基础检测速率 [0,1]/s；视野内视线畅通最优距离时的每秒增量"))
    float R_base = 0.30f;

    /**
     * R_recovery — 恢复速率 [0, 1]/秒
     * 视线中断后 DetectionLevel 每秒下降量（正值表示衰减）。
     * 安全范围: [0.05, 0.50]；默认值 0.15
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Rates",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "视线中断后的每秒恢复（衰减）速率 [0,1]/s"))
    float R_recovery = 0.15f;

    // ----------------------------------------------------------------
    // 距离参数 Distance Parameters
    // GDD §4.2 — F_distance 距离修正因子所需参数
    // ----------------------------------------------------------------

    /**
     * D_proximity — 近身半径（米）
     * 玩家距目标 <= D_proximity 时，F_distance = K_proximity（极高检测速率）。
     * 安全范围: [1.0, 5.0]；默认值 2.0
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Distance",
        meta = (ClampMin = "0.5", ClampMax = "10.0",
                ToolTip = "近身半径（米）；距目标 <= 此值时 F_distance = K_proximity"))
    float D_proximity = 2.0f;

    /**
     * D_optimal_max — 最优检测距离上限（米）
     * D_proximity < d <= D_optimal_max 时，F_distance = 1.0（标准检测）。
     * 安全范围: [3.0, 15.0]；默认值 8.0
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Distance",
        meta = (ClampMin = "1.0", ClampMax = "20.0",
                ToolTip = "最优检测距离上限（米）；此范围内 F_distance = 1.0"))
    float D_optimal_max = 8.0f;

    /**
     * D_max — 最大视觉检测距离（米）
     * d > D_max 时，主视野检测不发生（F_distance = 0，FOV 判定不通过）。
     * 安全范围: [10.0, 30.0]；默认值 18.0
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Distance",
        meta = (ClampMin = "5.0", ClampMax = "50.0",
                ToolTip = "最大视觉检测距离（米）；超出此距离 FOV 检测不发生"))
    float D_max = 18.0f;

    /**
     * D_lost — 跟丢距离（米）
     * TS_LOST 状态下，玩家距目标 > D_lost 时，视为永久跟丢（触发任务失败）。
     * 安全范围: [20.0, 80.0]；默认值 35.0
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Distance",
        meta = (ClampMin = "10.0", ClampMax = "100.0",
                ToolTip = "跟丢距离（米）；TS_LOST 且距离 > 此值时触发 MFR_TargetLost"))
    float D_lost = 35.0f;

    /**
     * D_observation_required — 观察任务所需最大距离（米）
     * 玩家必须在此距离内才能完成观察阶段目标（行动前侦察模式专用）。
     * 安全范围: [10.0, 40.0]；默认值 20.0
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Distance",
        meta = (ClampMin = "5.0", ClampMax = "50.0",
                ToolTip = "观察任务所需最大距离（米）；超出此距离不计入有效观察"))
    float D_observation_required = 20.0f;

    /**
     * K_proximity — 近身检测倍率
     * d <= D_proximity 时应用于 R_base 的乘数（模拟无法忽视的近身存在感）。
     * 安全范围: [1.5, 6.0]；默认值 3.0
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Distance",
        meta = (ClampMin = "1.0", ClampMax = "10.0",
                ToolTip = "近身检测倍率；d <= D_proximity 时 F_distance = K_proximity"))
    float K_proximity = 3.0f;

    // ----------------------------------------------------------------
    // 视野角度 FOV Parameters
    // GDD §4.3 — F_fov 视野修正因子所需参数
    // ----------------------------------------------------------------

    /**
     * Theta_fov — 主视野半角（度）
     * 以目标→玩家方向为轴，夹角 <= Theta_fov 时在主视野内（F_fov = 1.0）。
     * 安全范围: [30.0, 90.0]；默认值 45.0（主视野，即 90° 全角）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|FOV",
        meta = (ClampMin = "10.0", ClampMax = "90.0",
                ToolTip = "主视野半角（度）；夹角 <= 此值时 F_fov = 1.0"))
    float Theta_fov = 45.0f;

    /**
     * Theta_fov_vertical — 垂直视野半角（度）
     * 垂直方向同样需满足此角度限制才进入有效视野范围。
     * 安全范围: [20.0, 60.0]；默认值 30.0
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|FOV",
        meta = (ClampMin = "10.0", ClampMax = "90.0",
                ToolTip = "垂直视野半角（度）；垂直夹角超出此值则不在有效视野内"))
    float Theta_fov_vertical = 30.0f;

    // ----------------------------------------------------------------
    // 移动修正因子 Movement Modifiers
    // GDD §4.4 — F_move 移动状态修正因子
    // ----------------------------------------------------------------

    /**
     * M_idle — 静止时移动修正 [0, 2]
     * EMovementState::MS_Idle 时应用于检测速率的乘数。
     * 安全范围: [0.3, 1.0]；默认值 0.70
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Movement",
        meta = (ClampMin = "0.0", ClampMax = "3.0",
                ToolTip = "静止状态移动修正乘数；降低时减少静止暴露"))
    float M_idle = 0.70f;

    /**
     * M_walk — 步行时移动修正 [0, 2]
     * EMovementState::MS_Walk 时的检测速率乘数（基准 1.0）。
     * 安全范围: [0.8, 1.2]；默认值 1.00
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Movement",
        meta = (ClampMin = "0.0", ClampMax = "3.0",
                ToolTip = "步行状态移动修正乘数；基准值 1.0"))
    float M_walk = 1.00f;

    /**
     * M_run — 奔跑时移动修正 [0, 3]
     * EMovementState::MS_Run 时的检测速率乘数（奔跑产生明显动静）。
     * 安全范围: [1.2, 2.5]；默认值 1.80
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Movement",
        meta = (ClampMin = "0.0", ClampMax = "5.0",
                ToolTip = "奔跑状态移动修正乘数；奔跑显著提高被发现风险"))
    float M_run = 1.80f;

    /**
     * M_crouch — 蹲伏时移动修正 [0, 1]
     * EMovementState::MS_Crouch 时的检测速率乘数（蹲行降低暴露）。
     * 安全范围: [0.2, 0.8]；默认值 0.50
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Movement",
        meta = (ClampMin = "0.0", ClampMax = "2.0",
                ToolTip = "蹲伏状态移动修正乘数；有效降低暴露风险"))
    float M_crouch = 0.50f;

    /**
     * M_cover — 掩体后移动修正 [0, 1]
     * EMovementState::MS_Cover 时的检测速率乘数（掩体提供最大遮蔽）。
     * 安全范围: [0.05, 0.40]；默认值 0.20
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Movement",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "掩体后移动修正乘数；配合 F_cover 提供最大遮蔽保护"))
    float M_cover = 0.20f;

    // ----------------------------------------------------------------
    // AI 警觉修正因子 Alert Modifiers
    // GDD §4.5 — F_alert AI 警觉状态修正因子
    // ----------------------------------------------------------------

    /**
     * A_routine — 常规巡逻警觉修正 [0.5, 2.0]
     * ETargetAIState::TAS_Routine 时的检测速率乘数（放松状态）。
     * 安全范围: [0.5, 1.5]；默认值 1.00
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Alert",
        meta = (ClampMin = "0.1", ClampMax = "5.0",
                ToolTip = "常规巡逻 AI 警觉修正乘数；基准值 1.0"))
    float A_routine = 1.00f;

    /**
     * A_suspicious — 疑心警觉修正 [1.0, 3.0]
     * ETargetAIState::TAS_Suspicious 时的乘数（已注意到异常，更加警惕）。
     * 安全范围: [1.0, 2.0]；默认值 1.50
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Alert",
        meta = (ClampMin = "0.5", ClampMax = "5.0",
                ToolTip = "疑心状态 AI 警觉修正乘数；NPC 已感到异常"))
    float A_suspicious = 1.50f;

    /**
     * A_searching — 搜寻警觉修正 [1.5, 4.0]
     * ETargetAIState::TAS_Searching 时的乘数（主动搜索玩家）。
     * 安全范围: [1.5, 3.0]；默认值 2.00
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Alert",
        meta = (ClampMin = "1.0", ClampMax = "5.0",
                ToolTip = "搜寻状态 AI 警觉修正乘数；NPC 正在主动寻找玩家"))
    float A_searching = 2.00f;

    /**
     * A_alert — 高度警觉修正 [2.0, 5.0]
     * ETargetAIState::TAS_Alert 时的乘数（极度专注，最高检测效率）。
     * 安全范围: [2.0, 4.0]；默认值 2.50
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Alert",
        meta = (ClampMin = "1.0", ClampMax = "6.0",
                ToolTip = "高度警觉状态 AI 修正乘数；NPC 处于最高戒备状态"))
    float A_alert = 2.50f;

    // ----------------------------------------------------------------
    // 掩体修正因子 Cover Modifiers
    // GDD §4.6 — F_cover 掩体遮蔽修正因子
    // ----------------------------------------------------------------

    /**
     * C_partial_stand — 站立时半遮蔽修正 [0, 1]
     * 当玩家处于 CT_HalfWall/CT_Pillar 且未蹲下时的掩体效果。
     * 安全范围: [0.5, 1.0]；默认值 0.80（仍有 80% 检测速率）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Cover",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "站立时半遮蔽修正；低于全遮蔽，玩家仍有 80% 检测速率"))
    float C_partial_stand = 0.80f;

    /**
     * CoverTransitionTime — 掩体进出过渡时间（秒）
     * 玩家进入/离开掩体状态时，遮蔽效果的线性插值时长。
     * 安全范围: [0.1, 1.0]；默认值 0.30
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Cover",
        meta = (ClampMin = "0.0", ClampMax = "2.0",
                ToolTip = "掩体进出过渡时间（秒）；避免遮蔽效果突变"))
    float CoverTransitionTime = 0.30f;

    // ----------------------------------------------------------------
    // 人群修正因子 Crowd Modifiers
    // GDD §4.7 — F_crowd 人群遮蔽修正因子
    // ----------------------------------------------------------------

    /**
     * K_crowd_max — 人群最大遮蔽修正 [0, 1]
     * 玩家完全融入人群时，检测速率的最大衰减倍率（越低越隐蔽）。
     * 安全范围: [0.3, 0.9]；默认值 0.70（人群中检测速率降至 70%）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Crowd",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "人群最大遮蔽修正；玩家完全融入人群时的检测速率上限"))
    float K_crowd_max = 0.70f;

    /**
     * K_crowd_min — 人群最小遮蔽修正 [0, K_crowd_max]
     * 即使身处人群，玩家仍保有的最低检测速率修正（不可完全消失）。
     * 安全范围: [0.1, 0.5]；默认值 0.30
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Crowd",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "人群最小遮蔽修正；人群中的检测速率下限，防止完全隐身"))
    float K_crowd_min = 0.30f;

    /**
     * CrowdRunPenalty — 人群中奔跑惩罚修正 [0, 1]
     * 在人群中奔跑时，人群遮蔽效果被此系数削减（引起注意）。
     * 安全范围: [0.2, 0.8]；默认值 0.50
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Crowd",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "人群中奔跑惩罚；削减人群遮蔽效果，模拟奔跑引起注意"))
    float CrowdRunPenalty = 0.50f;

    // ----------------------------------------------------------------
    // 状态跃迁阈值 State Transition Thresholds
    // GDD §3.2 — 5 状态机跃迁边界值
    // ----------------------------------------------------------------

    /**
     * Theta_caution — 进入 TS_Caution 的 DetectionLevel 下阈值 [0, 1]
     * DetectionLevel >= Theta_caution 且 < Theta_danger 时进入 TS_Caution。
     * 安全范围: [0.15, 0.50]；默认值 0.30
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Thresholds",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "TS_Caution 进入阈值 [0,1]；DetectionLevel >= 此值时进入 Caution"))
    float Theta_caution = 0.30f;

    /**
     * Theta_danger — 进入 TS_Danger 的 DetectionLevel 下阈值 [0, 1]
     * DetectionLevel >= Theta_danger 时进入 TS_Danger（高危状态）。
     * 安全范围: [0.45, 0.80]；默认值 0.60
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Thresholds",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "TS_Danger 进入阈值 [0,1]；DetectionLevel >= 此值时进入 Danger"))
    float Theta_danger = 0.60f;

    /**
     * Theta_hysteresis — 状态迟滞偏移量 [0, 0.2]
     * 从高危状态退出时，退出阈值 = 进入阈值 - Theta_hysteresis，防止状态抖动。
     * 安全范围: [0.02, 0.15]；默认值 0.05
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Thresholds",
        meta = (ClampMin = "0.0", ClampMax = "0.3",
                ToolTip = "状态迟滞偏移；退出阈值 = 进入阈值 - 此值，防止高频状态抖动"))
    float Theta_hysteresis = 0.05f;

    // ----------------------------------------------------------------
    // TS_LOST 参数 Lost State Parameters
    // GDD §3.4 — 跟丢状态计时与退出条件
    // ----------------------------------------------------------------

    /**
     * T_lost_grace — 跟丢宽限时间（秒）
     * 进入 TS_LOST 后，玩家必须在此时间内重新建立视线，否则任务失败。
     * 安全范围: [10.0, 120.0]；默认值 30.0
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Lost",
        meta = (ClampMin = "5.0", ClampMax = "300.0",
                ToolTip = "跟丢宽限时间（秒）；超时且未重建视线则触发 MFR_TargetLost"))
    float T_lost_grace = 30.0f;

    // ----------------------------------------------------------------
    // 周边视野 Peripheral Vision Parameters
    // GDD §4.8 — 余光感知修正（周边视野区域检测速率降低）
    // ----------------------------------------------------------------

    /**
     * P_peripheral_base — 周边视野基础检测修正 [0, 1]
     * 玩家在目标周边视野（非主视野）范围内时，F_fov 的替代修正值。
     * 安全范围: [0.05, 0.30]；默认值 0.15
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Peripheral",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "周边视野检测修正 [0,1]；周边视野内 F_fov = 此值（低于主视野）"))
    float P_peripheral_base = 0.15f;

    /**
     * R_peripheral_burst — 周边视野突发检测增量 [0, 0.5]
     * 玩家在周边视野内快速移动（MS_Run）时，叠加的额外检测速率。
     * 安全范围: [0.05, 0.30]；默认值 0.15
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Peripheral",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "周边视野奔跑突发检测增量；奔跑时额外增加周边视野检测速率"))
    float R_peripheral_burst = 0.15f;

    // ----------------------------------------------------------------
    // 任务开始宽限 Mission Start Grace
    // GDD §EC-07 — 任务开始后短暂无检测窗口
    // ----------------------------------------------------------------

    /**
     * MissionStartGracePeriod — 任务开始宽限期（秒）
     * 运行开始后的此时间窗口内，检测系统不启动（给玩家定位时间）。
     * 安全范围: [0.5, 10.0]；默认值 2.0
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Mission",
        meta = (ClampMin = "0.0", ClampMax = "30.0",
                ToolTip = "任务开始宽限期（秒）；此期间检测系统不工作，给玩家定位时间"))
    float MissionStartGracePeriod = 2.0f;

    // ----------------------------------------------------------------
    // 性能 / 帧率保护 Performance & Frame Protection
    // GDD §EC-04 — 大帧时间钳位防利用
    // ----------------------------------------------------------------

    /**
     * LOS_CheckInterval — 视线检测间隔（秒）
     * Tick 时视线射线投射的更新频率（避免每帧投射）。
     * 安全范围: [0.05, 0.30]；默认值 0.10（每 100ms 检测一次）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Performance",
        meta = (ClampMin = "0.016", ClampMax = "1.0",
                ToolTip = "视线检测间隔（秒）；减小提升精度，增大改善性能"))
    float LOS_CheckInterval = 0.10f;

    /**
     * MaxDetectionDeltaTime — 最大有效帧时间（秒）
     * 单帧 DeltaTime 超过此值时，检测计算使用此值代替，防止卡顿帧导致检测跳变。
     * [EC-04] 防止玩家通过暂停/恢复游戏产生巨大 Δt 来利用检测跳变
     * 安全范围: [0.05, 0.20]；默认值 0.10
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Performance",
        meta = (ClampMin = "0.016", ClampMax = "1.0",
                ToolTip = "最大有效帧时间（秒）；防止大 DeltaTime 帧导致检测值突变"))
    float MaxDetectionDeltaTime = 0.10f;

public:
    // ----------------------------------------------------------------
    // 预设 DataAsset 资产路径常量（GDD §7.2）
    // 供编辑器加载器和单元测试引用，不参与运行时逻辑
    // ----------------------------------------------------------------

    /** DA_Stealth_Day_Tutorial — 教程难度（慢检测、长宽限） */
    static const FString Preset_DayTutorial;

    /** DA_Stealth_Day_Normal — 正常白天难度（所有默认值） */
    static const FString Preset_DayNormal;

    /** DA_Stealth_Night_Normal — 夜间难度（视野缩短、人群效果降低） */
    static const FString Preset_NightNormal;

    /** DA_Stealth_Dusk — 黄昏难度（介于昼夜之间） */
    static const FString Preset_Dusk;

    /** DA_Stealth_Day_Hard — 硬核白天难度（快检测、短宽限） */
    static const FString Preset_DayHard;
};
