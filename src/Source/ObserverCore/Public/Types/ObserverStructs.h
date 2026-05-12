// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-003 — Define Shared Structs
// File:  ObserverCore/Public/Types/ObserverStructs.h
//
// 规则 [G-15]: 本文件可引用 ObserverEnums.h，不得 include ObserverDelegates.h。
// 所有结构体均通过 USTRUCT(BlueprintType) 暴露给 Blueprint。
// 所有 UPROPERTY 字段均带合理默认值。

#pragma once

#include "CoreMinimal.h"
#include "Types/ObserverEnums.h"
#include "ObserverStructs.generated.h"

// ============================================================
// S01 相关结构体
// ============================================================

/**
 * FSuspicionEventData
 * 警觉事件数据包 — 每次 TrackingState 变化时广播。
 * Owner: S01 (StealthTrackingSystem)
 * Consumers: S10 (RatingSystem — 评分统计), S09 (EnvironmentSystem — 音频触发)
 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FSuspicionEventData
{
    GENERATED_BODY()

    /** 状态变化前的追踪等级 */
    UPROPERTY(BlueprintReadOnly, Category = "Stealth")
    ETrackingState PreviousState = ETrackingState::TS_Safe;

    /** 状态变化后的追踪等级 */
    UPROPERTY(BlueprintReadOnly, Category = "Stealth")
    ETrackingState NewState = ETrackingState::TS_Safe;

    /** 当前原始检测累积值 [0, 1]，归一化后的 D 值 */
    UPROPERTY(BlueprintReadOnly, Category = "Stealth",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "归一化检测值 [0,1]，1.0 = 完全暴露"))
    float DetectionLevel = 0.0f;

    /** 事件发生时的游戏时间戳（秒，相对于运行开始） */
    UPROPERTY(BlueprintReadOnly, Category = "Stealth",
        meta = (ClampMin = "0.0", ToolTip = "游戏运行时间戳（秒）"))
    float Timestamp = 0.0f;
};

// ============================================================
// S02 相关结构体
// ============================================================

/**
 * FTargetPerceptionParams
 * AI 感知参数快照 — S01 查询以进行同步检测计算。
 * Owner: S02 (TargetAISystem)
 * Consumers: S01 (StealthTrackingSystem — 检测公式输入)
 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FTargetPerceptionParams
{
    GENERATED_BODY()

    /** 主视野半角（度），对应精确注意力范围 */
    UPROPERTY(BlueprintReadOnly, Category = "AI|Perception",
        meta = (ClampMin = "0", ClampMax = "180",
                ToolTip = "主视野半角（度），超出此角度进入周边视野区域"))
    float FOVHalfAngle = 45.0f;

    /** 周边视野半角（度），对应余光感知范围 */
    UPROPERTY(BlueprintReadOnly, Category = "AI|Perception",
        meta = (ClampMin = "0", ClampMax = "180",
                ToolTip = "周边视野半角（度），此范围内检测速率降低"))
    float PeripheralHalfAngle = 80.0f;

    /** 视觉感知有效距离（cm），超出此距离不产生视觉检测 */
    UPROPERTY(BlueprintReadOnly, Category = "AI|Perception",
        meta = (ClampMin = "0",
                ToolTip = "视觉感知距离（cm），1800 cm ≈ 18 m"))
    float VisualRange = 1800.0f;

    /** 听觉感知半径（cm），全向检测噪声事件 */
    UPROPERTY(BlueprintReadOnly, Category = "AI|Perception",
        meta = (ClampMin = "0",
                ToolTip = "听觉感知半径（cm），800 cm ≈ 8 m"))
    float HearingRadius = 800.0f;

    /** 个人空间半径（cm），进入即强制触发 Detected */
    UPROPERTY(BlueprintReadOnly, Category = "AI|Perception",
        meta = (ClampMin = "0",
                ToolTip = "个人空间半径（cm），进入即强制检测；250 cm ≈ 2.5 m"))
    float PersonalSpaceRadius = 250.0f;
};

/**
 * FTargetIndicatorData
 * HUD 目标指示器数据 — 每帧由 S02 更新并推送给 UI 层。
 * Owner: S02 (TargetAISystem)
 * Consumers: S08 (UISystem — HUD 目标指示渲染)
 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FTargetIndicatorData
{
    GENERATED_BODY()

    /** 目标当前是否处于屏幕可见范围内 */
    UPROPERTY(BlueprintReadOnly, Category = "AI|Indicator")
    bool bTargetVisible = false;

    /** 目标在屏幕上的归一化坐标（[0,1] 范围，原点左上角） */
    UPROPERTY(BlueprintReadOnly, Category = "AI|Indicator",
        meta = (ToolTip = "屏幕归一化坐标，bIsOffScreen 为 true 时表示箭头方向"))
    FVector2D ScreenPosition = FVector2D::ZeroVector;

    /** 玩家与目标之间的世界距离（cm） */
    UPROPERTY(BlueprintReadOnly, Category = "AI|Indicator",
        meta = (ClampMin = "0",
                ToolTip = "与目标的世界距离（cm）"))
    float Distance = 0.0f;

    /** 目标是否超出屏幕边界（true 时 ScreenPosition 表示边缘箭头方向） */
    UPROPERTY(BlueprintReadOnly, Category = "AI|Indicator",
        meta = (ToolTip = "true 时 ScreenPosition 为屏幕边缘方向，渲染场外指示箭头"))
    bool bIsOffScreen = false;
};

// ============================================================
// S05 相关结构体
// ============================================================

/**
 * FPhaseDefinition
 * 单个运行阶段的定义 — 存储于 FRunConfig.PhaseDefinitions。
 * Owner: S05 (GameFlowSystem)
 * Consumers: S10 (RatingSystem — 阶段进度追踪)
 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FPhaseDefinition
{
    GENERATED_BODY()

    /** 阶段的唯一名称标识（如 "Phase_Infiltration"） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RunLoop|Phase",
        meta = (ToolTip = "阶段名称标识，在单次运行内唯一"))
    FName PhaseID;

    /** 触发该阶段所需距离阈值（cm），相对于关卡原点或前一触发点 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RunLoop|Phase",
        meta = (ClampMin = "0",
                ToolTip = "阶段开始距离阈值（cm）"))
    float TriggerDistance = 0.0f;
};

/**
 * FRunConfig
 * 运行配置 — RunLoop 在每次运行开始时构建并通过委托广播。
 * Owner: S05 (GameFlowSystem)
 * Consumers: S01 (检测修正), S02 (AI 参数), S03 (叙事分支),
 *            S06 (掩体/路径点初始化), S10 (效率评分基准)
 *
 * [C-BLOCK-02 resolved] 已包含 TimeOfDay, TargetDurationSeconds,
 *                        PhaseDefinitions, AreaID 四个补充字段。
 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FRunConfig
{
    GENERATED_BODY()

    /** 本次运行使用的角色 ID（对应角色数据表主键） */
    UPROPERTY(BlueprintReadOnly, Category = "RunLoop",
        meta = (ToolTip = "角色数据表主键，空 FName 表示未初始化"))
    FName CharacterID;

    /** 章节索引（0-based） */
    UPROPERTY(BlueprintReadOnly, Category = "RunLoop",
        meta = (ClampMin = "0",
                ToolTip = "章节索引，0-based"))
    int32 ChapterIndex = 0;

    /** 关卡时间段，影响光照遮蔽与 AI 巡逻路线 */
    UPROPERTY(BlueprintReadOnly, Category = "RunLoop",
        meta = (ToolTip = "关卡时间段，S06 与 S09 据此切换配置"))
    ETimeOfDay TimeOfDay = ETimeOfDay::TOD_Day;

    /** 目标完成时长（秒），S10 效率评分的时间基准 */
    UPROPERTY(BlueprintReadOnly, Category = "RunLoop",
        meta = (ClampMin = "30", ClampMax = "1800",
                ToolTip = "目标完成时长（秒）；实际时长 <= 此值时效率满分"))
    float TargetDurationSeconds = 300.0f;

    /** 本次运行的阶段序列定义 */
    UPROPERTY(BlueprintReadOnly, Category = "RunLoop",
        meta = (ToolTip = "按触发顺序排列的阶段定义数组"))
    TArray<FPhaseDefinition> PhaseDefinitions;

    /** 关卡区域 ID（对应区域数据表主键） */
    UPROPERTY(BlueprintReadOnly, Category = "RunLoop",
        meta = (ToolTip = "区域数据表主键，S06 据此加载掩体与路径点"))
    FName AreaID;

    /**
     * 情报优势修正系数 [0, 1]。
     * 玩家通过前期观察积累额外侦察后，此值 > 0，
     * S01 检测公式以 (1 - IntelBonusModifier * K) 缩放检测速率。
     */
    UPROPERTY(BlueprintReadOnly, Category = "RunLoop",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "情报优势修正系数，0 = 无加成，1 = 最大加成"))
    float IntelBonusModifier = 0.0f;

    /** 本关卡的第几次尝试（1-based），连续失败次数上报给 S03 */
    UPROPERTY(BlueprintReadOnly, Category = "RunLoop",
        meta = (ClampMin = "1",
                ToolTip = "尝试次数（1-based），用于叙事难度自适应"))
    int32 RunAttemptNumber = 1;

    /**
     * 运行开始时的观察进度快照 [0, 100]。
     * S10 结算时以此为参考，避免重复奖励已有进度。
     */
    UPROPERTY(BlueprintReadOnly, Category = "RunLoop",
        meta = (ClampMin = "0.0", ClampMax = "100.0",
                ToolTip = "运行开始时的全局观察进度快照（百分比）"))
    float ObservationProgressSnapshot = 0.0f;
};

/**
 * FLobbyMenuData
 * 大厅菜单数据快照 — S08 读取以渲染章节选择界面。
 * Owner: S05 (GameFlowSystem)
 * Consumers: S08 (UISystem — 大厅/章节选择界面)
 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FLobbyMenuData
{
    GENERATED_BODY()

    /** 当前已解锁的角色 ID 列表 */
    UPROPERTY(BlueprintReadOnly, Category = "RunLoop|Lobby",
        meta = (ToolTip = "已解锁的角色 ID 数组，用于大厅角色选择"))
    TArray<FName> AvailableCharacters;

    /** 各角色每章节的章节状态 — 使用非反射 TMap（UHT 不支持嵌套容器） */
    TMap<FName, TArray<EChapterState>> ChapterStates;

    /** 各角色每章节的历史最佳评级 — 使用非反射 TMap */
    TMap<FName, TArray<ERatingGrade>> BestRatings;
};

/**
 * FUnlockData
 * 解锁通知数据 — S05 在触发解锁条件后广播。
 * Owner: S05 (GameFlowSystem)
 * Consumers: S04 (InventorySystem — 装备解锁), S08 (UISystem — 解锁提示弹窗)
 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FUnlockData
{
    GENERATED_BODY()

    /** 解锁记录的唯一 ID（用于去重与持久化） */
    UPROPERTY(BlueprintReadOnly, Category = "RunLoop|Unlock",
        meta = (ToolTip = "解锁记录唯一 ID，持久化时用于去重检查"))
    FName UnlockID;

    /**
     * 解锁内容类型标识（字符串枚举）。
     * 合法值: "Area" | "Character" | "Costume" | "Ability"
     */
    UPROPERTY(BlueprintReadOnly, Category = "RunLoop|Unlock",
        meta = (ToolTip = "解锁类型: Area / Character / Costume / Ability"))
    FName UnlockType;

    /** 解锁的具体内容 ID（对应各自数据表主键） */
    UPROPERTY(BlueprintReadOnly, Category = "RunLoop|Unlock",
        meta = (ToolTip = "被解锁内容的数据表主键"))
    FName ContentID;
};

// ============================================================
// S06 相关结构体
// ============================================================

/**
 * FCoverPointData
 * 掩体点数据 — S06 运行时维护，S01 查询以计算遮蔽修正。
 * Owner: S06 (CoverSystem)
 * Consumers: S01 (StealthTrackingSystem — F_cover 计算),
 *            S07 (MovementSystem — 掩体吸附)
 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FCoverPointData
{
    GENERATED_BODY()

    /** 掩体点的世界坐标 */
    UPROPERTY(BlueprintReadOnly, Category = "Environment|Cover",
        meta = (ToolTip = "掩体点世界坐标"))
    FVector Location = FVector::ZeroVector;

    /** 掩体物理类型，决定遮蔽扇区与姿态限制 */
    UPROPERTY(BlueprintReadOnly, Category = "Environment|Cover",
        meta = (ToolTip = "掩体类型，影响遮蔽效果与可用动作集"))
    ECoverType CoverType = ECoverType::CT_FullWall;

    /** 遮蔽主方向法线（归一化向量），表示掩体对外屏障方向 */
    UPROPERTY(BlueprintReadOnly, Category = "Environment|Cover",
        meta = (ToolTip = "遮蔽方向法线（归一化），由此方向来的视线被遮蔽"))
    FVector CoverDirection = FVector::ForwardVector;

    /** 遮蔽有效扇区半角（度），以 CoverDirection 为轴对称 */
    UPROPERTY(BlueprintReadOnly, Category = "Environment|Cover",
        meta = (ClampMin = "0", ClampMax = "180",
                ToolTip = "遮蔽扇区半角（度），AI 在此扇区内的视线被阻断"))
    float ArcHalfAngle = 90.0f;

    /**
     * 有效遮蔽率 [0, 1]。
     * S01 检测公式: F_cover = 1.0 - EffectiveOcclusion
     * 1.0 = 完全遮蔽（零暴露修正）; 0.0 = 无遮蔽效果
     */
    UPROPERTY(BlueprintReadOnly, Category = "Environment|Cover",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "有效遮蔽率 [0,1]，S01 使用 F_cover = 1.0 - EffectiveOcclusion"))
    float EffectiveOcclusion = 1.0f;

    /** 当前是否已被玩家或 NPC 占用 */
    UPROPERTY(BlueprintReadOnly, Category = "Environment|Cover",
        meta = (ToolTip = "true = 已占用，S07 吸附系统跳过此点"))
    bool bOccupied = false;
};

/**
 * FWaypointData
 * AI 路径点数据 — S06 管理巡逻路线，S02 消费以驱动 NPC 移动。
 * Owner: S06 (CoverSystem / EnvironmentSystem)
 * Consumers: S02 (TargetAISystem — NPC 巡逻行为树)
 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FWaypointData
{
    GENERATED_BODY()

    /** 路径点的世界坐标 */
    UPROPERTY(BlueprintReadOnly, Category = "Environment|Waypoint",
        meta = (ToolTip = "路径点世界坐标"))
    FVector Location = FVector::ZeroVector;

    /** 路径点唯一标识 */
    UPROPERTY(BlueprintReadOnly, Category = "Environment|Waypoint",
        meta = (ToolTip = "路径点唯一标识，在关卡内唯一"))
    FName WaypointID;

    /** 到达此路径点时触发的行为 ID（对应行为树 Key） */
    UPROPERTY(BlueprintReadOnly, Category = "Environment|Waypoint",
        meta = (ToolTip = "到达时触发的行为树行为 ID，空 = 仅路过"))
    FName BehaviorID;

    /** 停留时间（秒）；0 表示路过不停，立即移向下一点 */
    UPROPERTY(BlueprintReadOnly, Category = "Environment|Waypoint",
        meta = (ClampMin = "0",
                ToolTip = "停留时间（秒），0 = 路过不停，>0 = 原地等待指定时长"))
    float StayDuration = 0.0f;

    /**
     * 叙事触发 ID；空 FName 表示非叙事路径点。
     * 非空时 S03 将在 NPC 到达此点时评估对应叙事节点。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Environment|Waypoint",
        meta = (ToolTip = "叙事触发 ID，空 = 无叙事事件；非空时 S03 评估对应节点"))
    FName NarrativeTriggerID;
};

// ============================================================
// S10 相关结构体
// ============================================================

/**
 * FRatingData
 * 评分结果 — S10 在 GMS_RunEnd 阶段计算完成后广播。
 * Owner: S10 (RatingSystem)
 * Consumers: S05 (GameFlowSystem — 解锁条件判断),
 *            S08 (UISystem — 结果界面渲染),
 *            S11 (SaveSystem — 最佳评级持久化)
 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FRatingData
{
    GENERATED_BODY()

    /** 综合评级，默认 RG_Fail 防止未初始化时误判 */
    UPROPERTY(BlueprintReadOnly, Category = "Scoring",
        meta = (ToolTip = "综合评级；默认 RG_Fail，由 S10 在结算完成后覆写"))
    ERatingGrade Grade = ERatingGrade::RG_Fail;

    /** 加权综合得分 [0, 100] */
    UPROPERTY(BlueprintReadOnly, Category = "Scoring",
        meta = (ClampMin = "0.0", ClampMax = "100.0",
                ToolTip = "加权综合得分 = StealthScore×0.4 + EfficiencyScore×0.3 + ExposureScore×0.3 + PerfectBonus"))
    float FinalScore = 0.0f;

    /** 潜行分项得分 [0, 100]；基于 Caution/Danger 触发次数 */
    UPROPERTY(BlueprintReadOnly, Category = "Scoring|Detail",
        meta = (ClampMin = "0.0", ClampMax = "100.0",
                ToolTip = "潜行分项得分，Caution/Danger 次数越少越高"))
    float StealthScore = 0.0f;

    /** 效率分项得分 [0, 100]；基于实际时长 vs TargetDurationSeconds */
    UPROPERTY(BlueprintReadOnly, Category = "Scoring|Detail",
        meta = (ClampMin = "0.0", ClampMax = "100.0",
                ToolTip = "效率分项得分，实际时长 <= TargetDurationSeconds 时满分"))
    float EfficiencyScore = 0.0f;

    /** 暴露分项得分 [0, 100]；基于总暴露时长 ExposureTimeSeconds */
    UPROPERTY(BlueprintReadOnly, Category = "Scoring|Detail",
        meta = (ClampMin = "0.0", ClampMax = "100.0",
                ToolTip = "暴露分项得分，ExposureTimeSeconds 越短越高"))
    float ExposureScore = 0.0f;

    /** 完美通关奖励加分 [0, 100]；仅在零 Danger 且零暴露时叠加 */
    UPROPERTY(BlueprintReadOnly, Category = "Scoring|Detail",
        meta = (ClampMin = "0.0", ClampMax = "100.0",
                ToolTip = "完美通关加分；条件: DangerCount == 0 && ExposureTimeSeconds == 0"))
    float PerfectBonus = 0.0f;

    /** 运行期间进入 TS_Caution 状态的总次数 */
    UPROPERTY(BlueprintReadOnly, Category = "Scoring|Stats",
        meta = (ClampMin = "0",
                ToolTip = "进入 TS_Caution 的累计次数"))
    int32 CautionCount = 0;

    /** 运行期间进入 TS_Danger 状态的总次数 */
    UPROPERTY(BlueprintReadOnly, Category = "Scoring|Stats",
        meta = (ClampMin = "0",
                ToolTip = "进入 TS_Danger 的累计次数；>0 则 PerfectBonus 清零"))
    int32 DangerCount = 0;

    /** 处于 TS_Danger 或 TS_Detected 状态的累计时长（秒） */
    UPROPERTY(BlueprintReadOnly, Category = "Scoring|Stats",
        meta = (ClampMin = "0.0",
                ToolTip = "暴露累计时长（秒），>0 则 PerfectBonus 清零"))
    float ExposureTimeSeconds = 0.0f;

    /** 本次运行的实际总时长（秒），用于效率得分计算 */
    UPROPERTY(BlueprintReadOnly, Category = "Scoring|Stats",
        meta = (ClampMin = "0.0",
                ToolTip = "本次运行实际时长（秒）"))
    float DurationSeconds = 0.0f;
};

// ============================================================
// S11 相关结构体
// ============================================================

/**
 * FProgressSaveData
 * 全局进度存档数据 — S11 负责持久化读写，S05 在运行时访问。
 * Owner: S11 (SaveSystem — 持久化层) / S05 (GameFlowSystem — 运行时层)
 * Consumers: S05 (章节解锁判断), S08 (大厅进度展示)
 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FProgressSaveData
{
    GENERATED_BODY()

    /**
     * 各角色每章节的通关次数。
     * Key: CharacterID | Value: per-chapter 完成次数数组（下标 = 章节索引）
     * 注意: UHT 不支持嵌套容器，移除 UPROPERTY 标记。序列化通过 USaveGame 自动处理。
     */
    TMap<FName, TArray<int32>> CompletionCounts;

    /**
     * 各角色每章节的历史最佳评级。
     * Key: CharacterID | Value: per-chapter ERatingGrade 数组
     */
    TMap<FName, TArray<ERatingGrade>> BestRatings;

    /** 跨角色的全局观察进度 [0, 100]，累计玩家的侦察收集量 */
    UPROPERTY(BlueprintReadOnly, Category = "Save|Progress",
        meta = (ClampMin = "0.0", ClampMax = "100.0",
                ToolTip = "全局观察进度（百分比），影响 IntelBonusModifier 上限"))
    float ObservationProgress = 0.0f;

    /**
     * 各角色每章节的章节状态。
     * Key: CharacterID | Value: per-chapter EChapterState 数组
     */
    TMap<FName, TArray<EChapterState>> ChapterStates;

    /** 所有角色的历史总运行次数（含失败与放弃） */
    UPROPERTY(BlueprintReadOnly, Category = "Save|Progress",
        meta = (ClampMin = "0",
                ToolTip = "历史总运行次数（含失败和放弃）"))
    int32 TotalRunCount = 0;

    /** 所有角色的历史成功通关次数 */
    UPROPERTY(BlueprintReadOnly, Category = "Save|Progress",
        meta = (ClampMin = "0",
                ToolTip = "历史成功通关次数，TotalSuccessCount <= TotalRunCount"))
    int32 TotalSuccessCount = 0;

    /** 所有角色的累计游玩时长（秒） */
    UPROPERTY(BlueprintReadOnly, Category = "Save|Progress",
        meta = (ClampMin = "0.0",
                ToolTip = "累计游玩时长（秒），含失败运行"))
    float TotalPlayTimeSeconds = 0.0f;

    /**
     * 存档数据版本号，用于向前兼容迁移。
     * 当存档结构变更时递增，旧版存档由 S11 的迁移逻辑升级。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Save|Progress",
        meta = (ClampMin = "1",
                ToolTip = "存档版本号（1-based）；结构变更时递增，S11 负责版本迁移"))
    int32 SaveVersion = 1;
};

/**
 * FNarrativeSaveData
 * 叙事存档数据 — S11 负责持久化，S03 在运行时读写。
 * Owner: S11 (SaveSystem — 持久化层) / S03 (NarrativeSystem — 运行时层)
 * Consumers: S03 (叙事节点状态恢复与跨运行持久化标记)
 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FNarrativeSaveData
{
    GENERATED_BODY()

    /**
     * 跨运行永久叙事标记。
     * Key: FlagID | Value: 标记当前值（true/false）
     */
    UPROPERTY(BlueprintReadOnly, Category = "Save|Narrative",
        meta = (ToolTip = "持久叙事标记（FlagID -> bool），跨运行保留，影响对话分支"))
    TMap<FName, bool> PersistentFlags;

    /**
     * 已触达的叙事节点 ID 集合（跨运行永久保留）。
     * S03 据此跳过重复播放的非关键对话。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Save|Narrative",
        meta = (ToolTip = "已见叙事节点 ID 集合，跨运行累积；S03 用于跳过重复内容"))
    TSet<FName> SeenNodeIDs;

    /**
     * 各选择节点在最后一次成功运行中的玩家选择。
     * Key: ChoiceNodeID | Value: 最后成功运行选择的选项 ID
     */
    UPROPERTY(BlueprintReadOnly, Category = "Save|Narrative",
        meta = (ToolTip = "ChoiceNodeID -> 最后成功运行的选择 ID，S03 用于叙事规范化"))
    TMap<FName, FName> CanonicalChoices;

    /**
     * 角色间关系状态映射。
     * Key: 关系键（如 "Player_NPC_A"）| Value: 关系状态 ID（如 "Friendly"）
     */
    UPROPERTY(BlueprintReadOnly, Category = "Save|Narrative",
        meta = (ToolTip = "关系键（如 Player_NPC_A）-> 关系状态 ID；影响对话语气与分支"))
    TMap<FName, FName> CharacterRelationships;
};
