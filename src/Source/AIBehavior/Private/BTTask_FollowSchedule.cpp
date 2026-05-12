// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-033 — 日程路线系统 (DataAsset 驱动)
// File:  AIBehavior/Private/BTTask_FollowSchedule.cpp

#include "BTTask_FollowSchedule.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "AIController.h"
#include "TargetCharacter.h"
#include "ScheduleComponent.h"
#include "DA_TargetSchedule.h"

UBTTask_FollowSchedule::UBTTask_FollowSchedule()
{
    NodeName    = TEXT("Follow Schedule");
    bNotifyTick = true;

    // 默认 Blackboard 键名
    ScheduleKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_FollowSchedule, ScheduleKey),
                                UDA_TargetSchedule::StaticClass());
}

EBTNodeResult::Type UBTTask_FollowSchedule::ExecuteTask(UBehaviorTreeComponent& OwnerComp,
                                                         uint8* NodeMemory)
{
    UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
    if (!BB)
    {
        UE_LOG(LogTemp, Error,
            TEXT("[BTTask_FollowSchedule] ExecuteTask: 无 BlackboardComponent"));
        return EBTNodeResult::Failed;
    }

    // 从 Blackboard 读取 TargetSchedule
    UDA_TargetSchedule* Schedule = Cast<UDA_TargetSchedule>(
        BB->GetValueAsObject(ScheduleKey.SelectedKeyName));

    if (!Schedule || !Schedule->IsValidSchedule())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[BTTask_FollowSchedule] ExecuteTask: Blackboard 键 '%s' 无有效 Schedule"),
            *ScheduleKey.SelectedKeyName.ToString());
        return EBTNodeResult::Failed;
    }

    UScheduleComponent* ScheduleComp = GetScheduleComponent(OwnerComp);
    if (!ScheduleComp)
    {
        UE_LOG(LogTemp, Error,
            TEXT("[BTTask_FollowSchedule] ExecuteTask: 无法获取 UScheduleComponent"));
        return EBTNodeResult::Failed;
    }

    // 加载日程并开始跟随
    ScheduleComp->LoadSchedule(Schedule);
    ScheduleComp->StartFollowing();

    UE_LOG(LogTemp, Log,
        TEXT("[BTTask_FollowSchedule] ExecuteTask: 开始执行日程 '%s'"),
        *Schedule->GetName());

    // 返回 InProgress — Task 持续运行，由 BT Decorator 中断
    return EBTNodeResult::InProgress;
}

EBTNodeResult::Type UBTTask_FollowSchedule::AbortTask(UBehaviorTreeComponent& OwnerComp,
                                                        uint8* NodeMemory)
{
    UScheduleComponent* ScheduleComp = GetScheduleComponent(OwnerComp);
    if (ScheduleComp)
    {
        ScheduleComp->PauseFollowing();
        UE_LOG(LogTemp, Log,
            TEXT("[BTTask_FollowSchedule] AbortTask: 日程已暂停"));
    }
    return EBTNodeResult::Aborted;
}

void UBTTask_FollowSchedule::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory,
                                       float DeltaSeconds)
{
    UScheduleComponent* ScheduleComp = GetScheduleComponent(OwnerComp);
    if (!ScheduleComp)
    {
        FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
        return;
    }

    // 若 Schedule 组件进入 Idle（说明日程被清空或无效），Finish Failed
    if (ScheduleComp->GetFollowState() == EScheduleFollowState::Idle
        && !ScheduleComp->HasValidSchedule())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[BTTask_FollowSchedule] TickTask: ScheduleComponent Idle 且无有效日程，FinishFailed"));
        FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
        return;
    }

    // 正常执行中：Task 永远 InProgress，不主动 Finish
    // BT Decorator 或 NarrativeLock 块会在需要时中断此 Task
}

FString UBTTask_FollowSchedule::GetStaticDescription() const
{
    return FString::Printf(TEXT("Follow Schedule\nBlackboard Key: %s"),
        *ScheduleKey.SelectedKeyName.ToString());
}

UScheduleComponent* UBTTask_FollowSchedule::GetScheduleComponent(
    UBehaviorTreeComponent& OwnerComp) const
{
    AAIController* AIC = Cast<AAIController>(OwnerComp.GetOwner());
    if (!AIC) { return nullptr; }

    ATargetCharacter* TC = Cast<ATargetCharacter>(AIC->GetPawn());
    if (!TC)   { return nullptr; }

    return TC->ScheduleComponent;
}
