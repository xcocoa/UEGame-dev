// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-030 — 行为树框架 (BT+Blackboard)
// File:  AIBehavior/Private/Decorators/BTDecorator_CheckAIState.cpp

#include "Decorators/BTDecorator_CheckAIState.h"
#include "BBKeys.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BehaviorTreeComponent.h"

UBTDecorator_CheckAIState::UBTDecorator_CheckAIState()
{
    // 节点在 BT 编辑器的显示名称
    NodeName = TEXT("Check AI State");

    // 默认检查 ROUTINE 状态；bCheckNarrativeLock 默认关闭
    RequiredAIState    = ETargetAIState::TAS_Routine;
    bCheckNarrativeLock = false;

    // 此 Decorator 仅在 BT Tick 时计算条件，不需要 Abort 观察（轮询模式）
    // 若要支持 Abort，将 FlowAbortMode 设置为 Self 或 LowerPriority
    bNotifyBecomeRelevant = false;
    bNotifyCeaseRelevant  = false;
}

bool UBTDecorator_CheckAIState::CalculateRawConditionValue(
    UBehaviorTreeComponent& OwnerComp,
    uint8* NodeMemory) const
{
    // 获取 Blackboard
    const UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
    if (!BB)
    {
        // Blackboard 未初始化时默认不满足条件（保守失败）
        return false;
    }

    // -----------------------------------------------------------------------
    // NarrativeLock 分支：检查 IsNarrativeLocked = true [ADR-007]
    // -----------------------------------------------------------------------
    if (bCheckNarrativeLock)
    {
        return BB->GetValueAsBool(FBBKeys::IsNarrativeLocked);
    }

    // -----------------------------------------------------------------------
    // 普通 AIState 分支：检查 AIState Int == RequiredAIState
    // -----------------------------------------------------------------------
    const int32 CurrentStateInt = BB->GetValueAsInt(FBBKeys::AIState);
    const int32 RequiredStateInt = static_cast<int32>(RequiredAIState);

    return (CurrentStateInt == RequiredStateInt);
}

FString UBTDecorator_CheckAIState::GetStaticDescription() const
{
    if (bCheckNarrativeLock)
    {
        return TEXT("IsNarrativeLocked == true");
    }

    // 枚举名称映射（不依赖 UEnum 反射，避免跨模块引用）
    const FString StateNames[] = {
        TEXT("Routine"),
        TEXT("Alert"),
        TEXT("Searching"),
        TEXT("Suspicious"),
    };

    const int32 StateIdx = static_cast<int32>(RequiredAIState);
    const FString StateName = (StateIdx >= 0 && StateIdx < 4)
        ? StateNames[StateIdx]
        : FString::Printf(TEXT("Unknown(%d)"), StateIdx);

    return FString::Printf(TEXT("AIState == %s"), *StateName);
}
