// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-030 — 行为树框架 (BT+Blackboard)
// File:  AIBehavior/Private/BehaviorTree/BTTask_Base.cpp

#include "BehaviorTree/BTTask_Base.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "AIController.h"
#include "TargetAIController.h"
#include "TargetCharacter.h"

UBTTask_Base::UBTTask_Base()
{
    // 默认不需要 Tick（子类若需要异步等待，设置 bNotifyTick = true）
    bNotifyTick          = false;
    bNotifyTaskFinished  = false;
    bCreateNodeInstance  = false;  // 共享节点实例（无状态基类）
}

UBlackboardComponent* UBTTask_Base::GetBB(UBehaviorTreeComponent& OwnerComp) const
{
    return OwnerComp.GetBlackboardComponent();
}

ATargetAIController* UBTTask_Base::GetAIC(UBehaviorTreeComponent& OwnerComp) const
{
    AAIController* AIC = OwnerComp.GetAIOwner();
    if (!AIC)
    {
        return nullptr;
    }
    return Cast<ATargetAIController>(AIC);
}

ATargetCharacter* UBTTask_Base::GetTargetChar(UBehaviorTreeComponent& OwnerComp) const
{
    ATargetAIController* AIC = GetAIC(OwnerComp);
    if (!AIC)
    {
        return nullptr;
    }
    return Cast<ATargetCharacter>(AIC->GetPawn());
}

void UBTTask_Base::LogTask(UBehaviorTreeComponent& OwnerComp, const FString& Message) const
{
    const AAIController* AIC = OwnerComp.GetAIOwner();
    const FString ControllerName = AIC ? AIC->GetName() : TEXT("(null)");

    UE_LOG(LogTemp, Log,
        TEXT("[%s] %s — %s"),
        *GetNodeName(),
        *ControllerName,
        *Message);
}
