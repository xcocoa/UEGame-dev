// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-002 — Define Shared Enums
// File:  ObserverCore/Public/Types/ObserverEnums.h
//
// 规则 [G-15]: 本文件不得 include 任何其他 Observer 头文件。
// 所有枚举均通过 UENUM(BlueprintType) 暴露给 Blueprint。

#pragma once

#include "CoreMinimal.h"
#include "ObserverEnums.generated.h"

// ---------------------------------------------------------------------------
// 1. ETrackingState
//    Owner: S01 (StealthTrackingSystem)
//    Consumers: S05 (GameFlowSystem), S08 (UISystem), S09 (EnvironmentSystem)
//    说明: 玩家当前被目标追踪的威胁等级状态。
// ---------------------------------------------------------------------------
UENUM(BlueprintType)
enum class ETrackingState : uint8
{
    TS_Safe         UMETA(DisplayName = "Safe"),
    TS_Caution      UMETA(DisplayName = "Caution"),
    TS_Danger       UMETA(DisplayName = "Danger"),
    TS_Detected     UMETA(DisplayName = "Detected"),
    TS_Lost         UMETA(DisplayName = "Lost")
};

// ---------------------------------------------------------------------------
// 2. EMissionFailReason
//    Owner: S01 (StealthTrackingSystem)
//    Consumers: S05 (GameFlowSystem), S08 (UISystem)
//    说明: 任务失败的具体原因，用于结算界面与日志记录。
// ---------------------------------------------------------------------------
UENUM(BlueprintType)
enum class EMissionFailReason : uint8
{
    MFR_Detected        UMETA(DisplayName = "Detected"),
    MFR_TargetLost      UMETA(DisplayName = "Target Lost"),
    MFR_NotAtScene      UMETA(DisplayName = "Not At Scene")
};

// ---------------------------------------------------------------------------
// 3. ETargetAIState
//    Owner: S02 (TargetAISystem)
//    Consumers: S01 (StealthTrackingSystem), S08 (UISystem)
//    说明: 目标 NPC 当前的 AI 行为状态。
// ---------------------------------------------------------------------------
UENUM(BlueprintType)
enum class ETargetAIState : uint8
{
    TAS_Routine         UMETA(DisplayName = "Routine"),
    TAS_Alert           UMETA(DisplayName = "Alert"),
    TAS_Searching       UMETA(DisplayName = "Searching"),
    TAS_Suspicious      UMETA(DisplayName = "Suspicious")
};

// ---------------------------------------------------------------------------
// 4. EChapterState
//    Owner: S05 (GameFlowSystem)
//    Consumers: S03 (NarrativeSystem), S08 (UISystem)
//    说明: 关卡/章节的解锁与完成进度。
//    重要 [ADR-004, C-BLOCK-05]: 所有"已完成"检查应使用 >= CS_Completed，
//    以确保 CS_Mastered 也被正确纳入"已完成"范围。
// ---------------------------------------------------------------------------
UENUM(BlueprintType)
enum class EChapterState : uint8
{
    CS_Locked           UMETA(DisplayName = "Locked"),
    CS_Available        UMETA(DisplayName = "Available"),
    CS_Completed        UMETA(DisplayName = "Completed"),
    CS_Mastered         UMETA(DisplayName = "Mastered")
};

// ---------------------------------------------------------------------------
// 5. ENarrativeNodeType
//    Owner: S03 (NarrativeSystem)
//    Consumers: S08 (UISystem)
//    说明: 叙事图中节点的类型，决定节点的处理与渲染方式。
// ---------------------------------------------------------------------------
UENUM(BlueprintType)
enum class ENarrativeNodeType : uint8
{
    NNT_Dialogue        UMETA(DisplayName = "Dialogue"),
    NNT_Choice          UMETA(DisplayName = "Choice"),
    NNT_Trigger         UMETA(DisplayName = "Trigger")
};

// ---------------------------------------------------------------------------
// 6. EGameMacroState
//    Owner: S05 (GameFlowSystem)
//    Consumers: S01, S02, S03, S08
//    说明: 游戏整体的宏观运行阶段，驱动各系统的激活/暂停逻辑。
// ---------------------------------------------------------------------------
UENUM(BlueprintType)
enum class EGameMacroState : uint8
{
    GMS_Lobby           UMETA(DisplayName = "Lobby"),
    GMS_RunActive       UMETA(DisplayName = "Run Active"),
    GMS_RunEnd          UMETA(DisplayName = "Run End"),
    GMS_Result          UMETA(DisplayName = "Result")
};

// ---------------------------------------------------------------------------
// 7. ERunResult
//    Owner: S05 (GameFlowSystem)
//    Consumers: S03 (NarrativeSystem), S10 (RatingSystem), S08 (UISystem)
//    说明: 单次潜行任务的最终结果，用于结算与成就判定。
// ---------------------------------------------------------------------------
UENUM(BlueprintType)
enum class ERunResult : uint8
{
    RR_Success          UMETA(DisplayName = "Success"),
    RR_Fail             UMETA(DisplayName = "Fail"),
    RR_Abandoned        UMETA(DisplayName = "Abandoned")
};

// ---------------------------------------------------------------------------
// 8. ETimeOfDay
//    Owner: S05 via RunConfig (GameFlowSystem)
//    Consumers: S06 (CoverSystem), S09 (EnvironmentSystem)
//    说明: 关卡时间段，影响光照、阴影遮蔽及 AI 巡逻路线。
// ---------------------------------------------------------------------------
UENUM(BlueprintType)
enum class ETimeOfDay : uint8
{
    TOD_Day             UMETA(DisplayName = "Day"),
    TOD_Night           UMETA(DisplayName = "Night")
};

// ---------------------------------------------------------------------------
// 9. ECoverType
//    Owner: S06 (CoverSystem)
//    Consumers: S01 (StealthTrackingSystem)
//    说明: 掩体的物理与视觉类型，决定遮蔽效果计算方式。
// ---------------------------------------------------------------------------
UENUM(BlueprintType)
enum class ECoverType : uint8
{
    CT_FullWall         UMETA(DisplayName = "Full Wall"),
    CT_HalfWall         UMETA(DisplayName = "Half Wall"),
    CT_Pillar           UMETA(DisplayName = "Pillar"),
    CT_Corner           UMETA(DisplayName = "Corner"),
    CT_Vehicle          UMETA(DisplayName = "Vehicle"),
    CT_ShadowZone       UMETA(DisplayName = "Shadow Zone")
};

// ---------------------------------------------------------------------------
// 10. EMovementState
//     Owner: S07 (MovementSystem)
//     Consumers: S01 (StealthTrackingSystem), S09 (EnvironmentSystem)
//     说明: 玩家角色当前的移动姿态，影响噪声产生与视觉暴露计算。
// ---------------------------------------------------------------------------
UENUM(BlueprintType)
enum class EMovementState : uint8
{
    MS_Idle             UMETA(DisplayName = "Idle"),
    MS_Walk             UMETA(DisplayName = "Walk"),
    MS_Run              UMETA(DisplayName = "Run"),
    MS_Crouch           UMETA(DisplayName = "Crouch"),
    MS_Cover            UMETA(DisplayName = "Cover")
};

// ---------------------------------------------------------------------------
// 11. EScreenState
//     Owner: S08 (UISystem)
//     Consumers: S07 (MovementSystem)
//     说明: 当前激活的 UI 屏幕/界面层，用于屏蔽不合时宜的输入响应。
// ---------------------------------------------------------------------------
UENUM(BlueprintType)
enum class EScreenState : uint8
{
    SS_Lobby            UMETA(DisplayName = "Lobby"),
    SS_HudActive        UMETA(DisplayName = "HUD Active"),
    SS_Dialogue         UMETA(DisplayName = "Dialogue"),
    SS_Choice           UMETA(DisplayName = "Choice"),
    SS_Result           UMETA(DisplayName = "Result")
};

// ---------------------------------------------------------------------------
// 12. ERatingGrade
//     Owner: S10 (RatingSystem)
//     Consumers: S05 (GameFlowSystem), S08 (UISystem), S03 (NarrativeSystem)
//     说明: 任务结算后玩家获得的综合评级，影响解锁条件与叙事分支。
// ---------------------------------------------------------------------------
UENUM(BlueprintType)
enum class ERatingGrade : uint8
{
    RG_S                UMETA(DisplayName = "S"),
    RG_A                UMETA(DisplayName = "A"),
    RG_B                UMETA(DisplayName = "B"),
    RG_C                UMETA(DisplayName = "C"),
    RG_Fail             UMETA(DisplayName = "Fail")
};
