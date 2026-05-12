// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-030 — 行为树框架 (BT+Blackboard)
// File:  AIBehavior/Public/Decorators/BTDecorator_CheckAIState.h
//
// UBTDecorator_CheckAIState — 通用 AI 状态检查 Decorator
//
// 用途 (GDD §3.5.2):
//   挂载在 5 个优先级块的根 Selector 子节点上，仅当 Blackboard AIState 匹配
//   期望状态时该子树才允许执行。NarrativeLock 块通过 IsNarrativeLocked Key 判断。
//
// 配置方法:
//   · RequiredAIState   — 需要匹配的 ETargetAIState 值（编辑器下拉）
//   · bCheckNarrativeLock — true 时忽略 RequiredAIState，改为检查 IsNarrativeLocked=true
//
// [ADR-004] 不依赖任何其他游戏模块头文件

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "Types/ObserverEnums.h"
#include "BTDecorator_CheckAIState.generated.h"

/**
 * UBTDecorator_CheckAIState
 *
 * 检查 Blackboard 中 AIState (Int) 是否匹配 RequiredAIState。
 * 若 bCheckNarrativeLock = true，则改为检查 IsNarrativeLocked (Bool) = true，
 * 适用于最高优先级的 NarrativeLock 块。
 *
 * 返回值语义 (CalculateRawConditionValue):
 *   true  — 条件满足，BT 允许执行此子树
 *   false — 条件不满足，BT 跳过此子树并尝试下一个优先级
 *
 * 使用示例 (BT 编辑器):
 *   [Selector — Root]
 *   ├── [Decorator: CheckAIState(NarrativeLock=true)] → Sequence: NarrativeLock 行为
 *   ├── [Decorator: CheckAIState(Suspicious)]         → Sequence: Suspicious 行为
 *   ├── [Decorator: CheckAIState(Searching)]          → Sequence: Searching 行为
 *   ├── [Decorator: CheckAIState(Alert)]              → Sequence: Alert 行为
 *   └── [无 Decorator]                                → Sequence: Routine 日程跟随
 */
UCLASS(meta = (DisplayName = "Check AI State"))
class AIBEHAVIOR_API UBTDecorator_CheckAIState : public UBTDecorator
{
    GENERATED_BODY()

public:

    UBTDecorator_CheckAIState();

    // -----------------------------------------------------------------------
    // 配置参数（编辑器可见）
    // -----------------------------------------------------------------------

    /**
     * 需要匹配的 AI 状态。
     * 当 bCheckNarrativeLock = false 时，Blackboard AIState 值必须等于此枚举值才返回 true。
     * 对应关系：TAS_Routine=0, TAS_Alert=1, TAS_Searching=2, TAS_Suspicious=3
     */
    UPROPERTY(EditAnywhere, Category = "Condition",
        meta = (ToolTip = "需要匹配的 AI 状态；当 bCheckNarrativeLock=false 时生效"))
    ETargetAIState RequiredAIState;

    /**
     * 是否改为检查叙事锁定标志而非 AIState。
     * true  — 检查 Blackboard IsNarrativeLocked = true（用于 NarrativeLock 优先级块）
     * false — 检查 Blackboard AIState == RequiredAIState（用于其余 4 个优先级块）
     */
    UPROPERTY(EditAnywhere, Category = "Condition",
        meta = (ToolTip = "true 时检查 IsNarrativeLocked=true，适用于 NarrativeLock 最高优先级块 [ADR-007]"))
    bool bCheckNarrativeLock;

protected:

    /**
     * 核心条件计算（每次 BT Tick 时由引擎调用）。
     *
     * @param OwnerComp  拥有此 Decorator 的 BT 组件
     * @param NodeMemory 节点私有内存（此 Decorator 不使用）
     * @return           true = 条件满足，允许执行子树
     */
    virtual bool CalculateRawConditionValue(
        UBehaviorTreeComponent& OwnerComp,
        uint8* NodeMemory) const override;

    /**
     * 编辑器节点描述（在 BT 编辑器节点上显示的文字）。
     */
    virtual FString GetStaticDescription() const override;
};
