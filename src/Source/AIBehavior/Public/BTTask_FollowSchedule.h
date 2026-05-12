// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-033 — 日程路线系统 (DataAsset 驱动)
// File:  AIBehavior/Public/BTTask_FollowSchedule.h
//
// UBTTask_FollowSchedule — 行为树任务：日程路线跟随
//
// 设计要点 (GDD §3.5.2):
//   · 继承 UBTTask_BlackboardBase，从 Blackboard 读取 UDA_TargetSchedule 引用
//   · ExecuteTask: 加载日程 → 调用 UScheduleComponent::LoadSchedule + StartFollowing
//     返回 InProgress（持续执行，不立即完成）
//   · TickTask: 检查 UScheduleComponent::GetFollowState()，
//     仅当外部条件（NarrativeLock / 章节切换）终止时调用 FinishLatentTask
//   · AbortTask: 调用 PauseFollowing() 停止移动
//   · NarrativeTriggerID 广播由 UScheduleComponent 内部处理，不在此层重复处理
//   · 设计意图：此 Task 长期运行（永不主动 Finish），
//     由 BT Decorator（NarrativeLock / ForceAbort）中断

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Tasks/BTTask_BlackboardBase.h"
#include "BTTask_FollowSchedule.generated.h"

/**
 * UBTTask_FollowSchedule
 *
 * 行为树任务：启动并持续监控 UScheduleComponent 的路线跟随。
 *
 * Blackboard 键配置:
 *   · ScheduleKey (UObject / UDA_TargetSchedule): 当前应执行的日程资产引用。
 *     ATargetCharacter 的 HandleRunStarted + HandleEnvironmentReady 在环境就绪后写入此键。
 *
 * 执行流程:
 *   1. ExecuteTask: 从 Blackboard 读取 TargetSchedule，调用 UScheduleComponent::LoadSchedule,
 *      再调用 UScheduleComponent::StartFollowing，返回 InProgress
 *   2. TickTask: 检查 FollowState，若发现 Schedule 失效则 Finish Fail；否则继续
 *   3. AbortTask: 调用 PauseFollowing()，停止移动
 *
 * 注意：Task 本身不会主动 Finish（永远 InProgress），
 *       BT Decorator（Priority Abort）负责在适当时机中断此 Task。
 */
UCLASS(meta = (DisplayName = "Follow Schedule"))
class AIBEHAVIOR_API UBTTask_FollowSchedule : public UBTTask_BlackboardBase
{
    GENERATED_BODY()

public:

    UBTTask_FollowSchedule();

    // ============================================================
    // UBTTask_BlackboardBase Overrides
    // ============================================================

    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp,
                                            uint8* NodeMemory) override;

    virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp,
                                          uint8* NodeMemory) override;

    virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory,
                          float DeltaSeconds) override;

    virtual FString GetStaticDescription() const override;

    // ============================================================
    // 配置属性
    // ============================================================

    /**
     * Blackboard 键名：指向 UDA_TargetSchedule 的 UObject 引用。
     * ATargetCharacter::HandleEnvironmentReady 在环境就绪后将 TargetSchedule 写入此键。
     * 默认键名: "TargetSchedule"
     */
    UPROPERTY(EditAnywhere, Category = "Blackboard")
    FBlackboardKeySelector ScheduleKey;

private:

    /**
     * 从 OwnerComp 获取所有者 ATargetCharacter 的 UScheduleComponent。
     * @param OwnerComp  当前行为树组件
     * @return 有效的 UScheduleComponent*，或 nullptr
     */
    class UScheduleComponent* GetScheduleComponent(UBehaviorTreeComponent& OwnerComp) const;
};
