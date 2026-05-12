// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-030 — 行为树框架 (BT+Blackboard)
// File:  AIBehavior/Public/BehaviorTree/BTTask_Base.h
//
// UBTTask_Base — AIBehavior 模块所有 BT Task 的公共基类
//
// 功能:
//   · 提供便捷的辅助方法（GetBlackboard、GetAIController、GetTargetCharacter）
//   · 统一 LogTask 日志格式，方便调试追踪
//   · 所有 S-030+ Task 继承此基类，避免重复样板代码
//
// 继承关系:
//   UBTTask_Base : UBTTaskNode
//     └── UBTTask_FollowSchedule (S-030)
//     └── BTT_NarrativeIdleWait  (S-030)
//     └── BTT_MoveToWaypoint     (S-032)
//     └── ... 其他 Task (S-031+)
//
// [ADR-004] 不依赖任何其他游戏模块头文件
// [ADR-003] 不使用 hardcoded 值；所有参数来自 UDA_AIParameters

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_Base.generated.h"

class ATargetAIController;
class ATargetCharacter;
class UBlackboardComponent;

/**
 * UBTTask_Base
 *
 * AIBehavior 模块 BT Task 公共基类。
 * 提供统一的辅助方法以减少子类样板代码。
 *
 * 子类实现要求:
 *   · 必须实现 ExecuteTask() — 返回 EBTNodeResult::Succeeded / Failed / InProgress
 *   · 若使用 InProgress，必须在完成时调用 FinishLatentTask()
 *   · 使用 GetBB() / GetAIC() / GetTargetChar() 获取运行时对象
 */
UCLASS(Abstract)
class AIBEHAVIOR_API UBTTask_Base : public UBTTaskNode
{
    GENERATED_BODY()

public:

    UBTTask_Base();

protected:

    // -----------------------------------------------------------------------
    // 便捷辅助方法（供子类使用）
    // -----------------------------------------------------------------------

    /**
     * 获取与此 Task 关联的 BlackboardComponent。
     * @param OwnerComp  拥有此 Task 的 BT 组件
     * @return           BlackboardComponent 指针，失败返回 nullptr
     */
    UBlackboardComponent* GetBB(UBehaviorTreeComponent& OwnerComp) const;

    /**
     * 获取与此 Task 关联的 ATargetAIController。
     * @param OwnerComp  拥有此 Task 的 BT 组件
     * @return           ATargetAIController 指针，失败返回 nullptr
     */
    ATargetAIController* GetAIC(UBehaviorTreeComponent& OwnerComp) const;

    /**
     * 获取与此 Task 关联的 ATargetCharacter（被 AIC 控制的 Pawn）。
     * @param OwnerComp  拥有此 Task 的 BT 组件
     * @return           ATargetCharacter 指针，失败返回 nullptr
     */
    ATargetCharacter* GetTargetChar(UBehaviorTreeComponent& OwnerComp) const;

    /**
     * 结构化日志辅助（统一前缀格式）。
     * 输出: "[UBTTask_XXX] <ControllerName> — <Message>"
     *
     * @param OwnerComp  用于获取 Controller 名称
     * @param Message    日志消息
     */
    void LogTask(UBehaviorTreeComponent& OwnerComp, const FString& Message) const;
};
