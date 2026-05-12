// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-030 — 行为树框架 (BT+Blackboard)
// File:  AIBehavior/Public/BBKeys.h
//
// BB_Target Blackboard Key 名称常量（GDD §3.5.1 权威定义）
//
// 规则:
//   · 所有 BT Task / Decorator / Service 以及 ATargetAIController 均通过此处
//     定义的常量访问 Blackboard，禁止在代码中出现裸字符串 Key 名称。
//   · Key 名称必须与编辑器中 BB_Target 资产的 Key 名称严格一致（大小写敏感）。
//
// [ADR-004] 不依赖任何其他游戏模块头文件

#pragma once

#include "CoreMinimal.h"

/**
 * BB_Target Blackboard Key 常量 (GDD §3.5.1)
 *
 * BB Key 列表（共 8 个）:
 *   AIState              — Int      当前 ETargetAIState 枚举值（int32 存储）
 *   AlertLevel           — Float    当前警觉度 [0.0, 100.0]
 *   CurrentWaypointIndex — Int      当前巡逻路径点索引
 *   LastStimulusLocation — Vector   最近一次感知刺激的世界坐标
 *   HasActiveStimulus    — Bool     当前是否有活跃刺激（Sight/Hearing）
 *   SearchRotationIndex  — Int      SEARCHING 状态环视旋转索引
 *   TargetActor          — Object   玩家 Pawn 引用（ALERT/SEARCHING 时有效）
 *   IsNarrativeLocked    — Bool     叙事锁定标志 [ADR-007]
 */
namespace FBBKeys
{
    /** 当前 AIState（Int，存储 ETargetAIState 枚举值）。
     *  对应枚举: TAS_Routine=0, TAS_Alert=1, TAS_Searching=2, TAS_Suspicious=3 */
    static const FName AIState(TEXT("AIState"));

    /** 当前警觉度 Float [0.0, 100.0]。
     *  阈值: 0→25 = Routine, 25→75 = Suspicious, 75→90 = Searching, 90→100 = Alert */
    static const FName AlertLevel(TEXT("AlertLevel"));

    /** 当前巡逻路径点索引（Int）。
     *  UScheduleComponent (S-032) 写入；BTTask_FollowSchedule 读取以获取目标路径点 */
    static const FName CurrentWaypointIndex(TEXT("CurrentWaypointIndex"));

    /** 最近感知刺激位置（Vector，世界坐标 cm）。
     *  OnTargetPerceptionUpdated 更新；BTT_FaceLastStimulusLocation 读取 */
    static const FName LastStimulusLocation(TEXT("LastStimulusLocation"));

    /** 是否存在活跃刺激（Bool）。
     *  true = 当前帧内有 Sight/Hearing 刺激正在感知中 */
    static const FName HasActiveStimulus(TEXT("HasActiveStimulus"));

    /** SEARCHING 状态环视索引（Int）。
     *  BTT_SearchRotation 读写；每次旋转到下一个方向后 +1 */
    static const FName SearchRotationIndex(TEXT("SearchRotationIndex"));

    /** 玩家 Actor 引用（Object/UObject*）。
     *  ALERT 阶段由感知系统写入；ROUTINE 下清空为 nullptr */
    static const FName TargetActor(TEXT("TargetActor"));

    /** 叙事锁定标志（Bool）[ADR-007]。
     *  true 时 NarrativeLock 优先级块激活，AI 感知暂停，AlertLevel 冻结 */
    static const FName IsNarrativeLocked(TEXT("IsNarrativeLocked"));
}
