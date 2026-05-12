// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-029 — AIBehavior 模块骨架 + ATargetCharacter
// File:  AIBehavior/Public/TargetAIController.h
//
// ATargetAIController — AAIController 子类，驱动 ATargetCharacter 的 AI 行为树逻辑
//
// 架构层次 (GDD §3.1):
//   ATargetCharacter
//   └── ATargetAIController (AutoPossessAI = PlacedInWorldOrSpawned)
//       ├── UBehaviorTreeComponent  — 执行 BT_TargetCharacter (5 优先级块)
//       ├── UBlackboardComponent    — BB_Target Blackboard
//       └── UAIPerceptionComponent  — Sight + Hearing Sense，参数跟随 AIState 动态切换
//
// [ADR-004] 依赖 ObserverCore 共享类型；不直接 include 其他游戏模块头文件
// [ADR-002] 通过 FOnTargetAlertStateChanged Delegate 向 S01 广播状态变化
// [ADR-003] 感知参数由 UDA_AIParameters 驱动，运行时动态更新到 UAIPerceptionComponent

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Perception/AIPerceptionTypes.h"  // FAIStimulus (UHT 需要完整类型定义)
#include "Types/ObserverEnums.h"
#include "Types/ObserverStructs.h"
#include "TargetAIController.generated.h"

class UBehaviorTreeComponent;
class UBlackboardComponent;
class UAIPerceptionComponent;
class UAISenseConfig_Sight;
class UAISenseConfig_Hearing;
class UDA_AIParameters;
class UBehaviorTree;

/**
 * ATargetAIController
 *
 * 目标 NPC 的 AI 控制器。持有行为树执行器、Blackboard 和感知系统，
 * 是 AIBehavior 模块 Behavior Tree 系统的入口点。
 *
 * 行为树优先级块 (BT_TargetCharacter，高→低，GDD Epic E-005 Scope):
 *   1. NarrativeLock   — 叙事锁定，最高优先级，感知暂停 [ADR-007]
 *   2. Suspicious      — SUSPICIOUS 状态行为
 *   3. Searching       — SEARCHING 状态搜索行为
 *   4. Alert           — ALERT 状态警戒行为
 *   5. Routine         — 日程跟随，默认行为
 *
 * 感知参数随 AIState 动态切换规则:
 *   每次 UAlertStateMachineComponent 广播 OnTargetAlertStateChanged 时，
 *   调用 UpdatePerceptionConfig(NewState) 将 UDA_AIParameters 对应状态参数
 *   写入 UAISenseConfig_Sight / UAISenseConfig_Hearing，并 RequestStimuliListenerUpdate()。
 */
UCLASS(BlueprintType, Blueprintable)
class AIBEHAVIOR_API ATargetAIController : public AAIController
{
    GENERATED_BODY()

public:

    ATargetAIController();

    // -----------------------------------------------------------------------
    // 核心 AI 组件（占位声明，S-030~S-035 填充实现）
    // -----------------------------------------------------------------------

    /**
     * 行为树执行组件。
     * 在 OnPossess 中调用 RunBehaviorTree(BehaviorTreeAsset) 启动。
     * BT_TargetCharacter 资产在 Blueprint 子类或 UDA_AIParameters 中指定。
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI|BehaviorTree",
        meta = (AllowPrivateAccess = "true",
                ToolTip = "行为树执行组件；OnPossess 中启动 BT_TargetCharacter"))
    UBehaviorTreeComponent* BehaviorTreeComponent;

    /**
     * Blackboard 数据组件。
     * 存储 BT 决策变量（目标位置、AIState、NarrativeLock 标志等）。
     * Key 名称常量见 BB_Target Blackboard 资产（S-030 实现）。
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI|BehaviorTree",
        meta = (AllowPrivateAccess = "true",
                ToolTip = "Blackboard 数据组件；存储 BT 决策变量，Key 定义见 BB_Target 资产"))
    UBlackboardComponent* BlackboardComponent;

    /**
     * AI 感知组件。
     * 配置 Sight Sense 和 Hearing Sense；参数随 AIState 动态更新。
     * 感知事件通过 OnTargetPerceptionUpdated 回调处理。
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI|Perception",
        meta = (AllowPrivateAccess = "true",
                ToolTip = "AI 感知组件；含 Sight + Hearing Sense，参数跟随 AIState 动态切换"))
    UAIPerceptionComponent* AIPerceptionComponent;

    // -----------------------------------------------------------------------
    // DataAsset 配置引用
    // -----------------------------------------------------------------------

    /**
     * AI 参数配置资产。
     * 由 ATargetCharacter 在 BeginPlay 时注入；本控制器在 OnPossess 后读取。
     * [ADR-003] 三级回退：ATargetCharacter 指定 → 默认路径 → CDO 默认值
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Config",
        meta = (ToolTip = "AI 全量参数配置资产；若为空则使用 CDO 默认值 [ADR-003]"))
    UDA_AIParameters* AIParameters;

    /**
     * 当前要运行的行为树资产。
     * 在 Blueprint 子类中赋值，或由 GameMode 在 RunStarted 时注入。
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|BehaviorTree",
        meta = (ToolTip = "目标角色的行为树资产（BT_TargetCharacter）"))
    UBehaviorTree* BehaviorTreeAsset;

    // -----------------------------------------------------------------------
    // 核心接口（占位，S-031~S-034 实现）
    // -----------------------------------------------------------------------

    /**
     * 根据新的 AIState 更新 UAISenseConfig_Sight 和 UAISenseConfig_Hearing 参数。
     * 每次 UAlertStateMachineComponent 广播状态变化时调用。
     * 更新完成后调用 RequestStimuliListenerUpdate() 使参数生效。
     *
     * @param NewState  新的 AI 行为状态
     */
    UFUNCTION(BlueprintCallable, Category = "AI|Perception")
    void UpdatePerceptionConfig(ETargetAIState NewState);

    /**
     * 返回当前感知参数快照（供 S01 StealthTracking 轮询）。
     * 暂用 UDA_AIParameters ROUTINE 默认值；S-031 实现状态同步后更新。
     *
     * @return 当前 AI 状态对应的感知参数
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "AI|Perception")
    FTargetPerceptionParams GetCurrentPerceptionParams() const;

    /**
     * 设置 Blackboard 中的 NarrativeLock 标志。
     * true 时 BT NarrativeLock 块获得最高优先级，感知系统暂停 [ADR-007]。
     *
     * @param bLocked  true = 进入叙事锁定，false = 解除叙事锁定
     */
    UFUNCTION(BlueprintCallable, Category = "AI|NarrativeLock")
    void SetNarrativeLock(bool bLocked);

    /**
     * 查询当前 NarrativeLock 状态（BB Key 读取）。
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "AI|NarrativeLock")
    bool IsNarrativeLocked() const;

protected:

    virtual void OnPossess(APawn* InPawn) override;
    virtual void OnUnPossess() override;
    virtual void BeginPlay() override;

private:

    // -----------------------------------------------------------------------
    // 感知配置占位（构造函数中初始化）
    // -----------------------------------------------------------------------

    /** Sight Sense 配置对象（UAISenseConfig_Sight）；OnPossess 后参数从 AIParameters 读取 */
    UAISenseConfig_Sight*   SightConfig;

    /** Hearing Sense 配置对象（UAISenseConfig_Hearing）；OnPossess 后参数从 AIParameters 读取 */
    UAISenseConfig_Hearing* HearingConfig;

    /** 缓存的当前 AIState（用于 GetCurrentPerceptionParams 快速返回） */
    ETargetAIState CachedAIState;

    // -----------------------------------------------------------------------
    // 感知事件回调（占位，S-031 实现感知逻辑）
    // -----------------------------------------------------------------------

    /**
     * UAIPerceptionComponent 感知事件回调。
     * 每当感知到或失去 Actor 时触发，驱动 AlertLevel 累积或衰减。
     *
     * @param Actor           被感知或失去的 Actor
     * @param Stimulus        感知刺激数据（类型、强度、位置等）
     */
    UFUNCTION()
    void OnTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus);
};
