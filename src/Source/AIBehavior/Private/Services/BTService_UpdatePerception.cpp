// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-030 — 行为树框架 (BT+Blackboard)
//        S-032 — AlertLevel 4 态状态机：集成 AlertStateMachineComponent 调用
// File:  AIBehavior/Private/Services/BTService_UpdatePerception.cpp

#include "Services/BTService_UpdatePerception.h"
#include "BBKeys.h"
#include "AlertStateMachineComponent.h"
#include "TargetCharacter.h"
#include "TargetAIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "AIController.h"

UBTService_UpdatePerception::UBTService_UpdatePerception()
{
    // 节点名称（BT 编辑器显示）
    NodeName = TEXT("Update Perception");

    // Tick 间隔: 0.05s = 20Hz (GDD §3.5.2 SVC_PerceptionUpdate / Story AC-6)
    // Interval = 基础间隔（秒），RandomDeviation = 随机抖动（0 = 固定间隔）
    Interval          = 0.05f;
    RandomDeviation   = 0.0f;

    // AlertLevel 衰减速率默认值（GDD §7.2）
    AlertDecayRate = 5.0f;

    // Service 挂载在根节点，始终活跃
    bNotifyBecomeRelevant = false;
    bNotifyCeaseRelevant  = false;
}

void UBTService_UpdatePerception::TickNode(
    UBehaviorTreeComponent& OwnerComp,
    uint8* NodeMemory,
    float DeltaSeconds)
{
    UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
    if (!BB)
    {
        return;
    }

    // -----------------------------------------------------------------------
    // [ADR-007] EC-01: 叙事锁定期间跳过所有感知更新，冻结 AlertLevel
    // UAlertStateMachineComponent::UpdateAlertLevel 内部也会检查 NarrativeLock，
    // 此处提前返回避免不必要的 Cast 开销
    // -----------------------------------------------------------------------
    if (BB->GetValueAsBool(FBBKeys::IsNarrativeLocked))
    {
        return;
    }

    // -----------------------------------------------------------------------
    // S-032: 驱动 UAlertStateMachineComponent::UpdateAlertLevel
    //
    // PerceptionScore 来源（优先级）:
    //   S-031 实现后: 从 UAIPerceptionComponent 读取刺激，由
    //                 FPerceptionScoreCalculator 计算综合 PerceptionScore
    //   骨架阶段（当前）: 从 Blackboard HasActiveStimulus 读取布尔值
    //                     有刺激时 PerceptionScore=1.0，无刺激时 PerceptionScore=0.0
    // -----------------------------------------------------------------------
    AAIController* OwnerController = OwnerComp.GetAIOwner();
    if (!OwnerController)
    {
        return;
    }

    ATargetAIController* TargetController =
        Cast<ATargetAIController>(OwnerController);
    if (!TargetController)
    {
        return;
    }

    APawn* ControlledPawn = TargetController->GetPawn();
    if (!ControlledPawn)
    {
        return;
    }

    ATargetCharacter* TargetChar = Cast<ATargetCharacter>(ControlledPawn);
    if (!TargetChar)
    {
        return;
    }

    UAlertStateMachineComponent* AlertSM = TargetChar->AlertStateMachineComponent;
    if (!AlertSM)
    {
        return;
    }

    // TODO(S-031): 从 TargetController->AIPerceptionComponent 读取最新刺激，
    //              用 FPerceptionScoreCalculator 计算精确 PerceptionScore。
    //              以下为 S-031 实现前的骨架行为（BB 布尔值映射）。
    const bool bHasStimulus  = BB->GetValueAsBool(FBBKeys::HasActiveStimulus);
    const float PerceptionScore = bHasStimulus ? 1.0f : 0.0f;

    // 驱动状态机（AlertLevel 累积/衰减 + 状态评估）
    AlertSM->UpdateAlertLevel(PerceptionScore, DeltaSeconds);
}

FString UBTService_UpdatePerception::GetStaticDescription() const
{
    return FString::Printf(
        TEXT("Tick: %.3fs | AlertDecay: %.1f/s\n[ADR-007] 叙事锁定期间冻结\n[S-032] 驱动 AlertStateMachineComponent"),
        Interval,
        AlertDecayRate);
}
