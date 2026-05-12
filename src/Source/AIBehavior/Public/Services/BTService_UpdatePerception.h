// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-030 — 行为树框架 (BT+Blackboard)
// File:  AIBehavior/Public/Services/BTService_UpdatePerception.h
//
// UBTService_UpdatePerception — 感知参数同步 Service (SVC_PerceptionUpdate)
//
// 功能 (GDD §3.5.2):
//   · 每 Interval 秒（默认 0.05s = 20Hz）执行一次
//   · 将当前感知状态（HasActiveStimulus / LastStimulusLocation）从 AIController
//     同步到 Blackboard
//   · 叙事锁定期间（IsNarrativeLocked = true）跳过所有更新 [ADR-007 EC-01]
//   · S-031 实现后：从 UAIPerceptionComponent 读取刺激，累积 AlertLevel
//
// Tick 间隔: 0.05s (GDD §3.5.2 SVC_PerceptionUpdate，Story AC-6)
//
// [ADR-007] EC-01: 叙事锁定期间此 Service 不累积 AlertLevel，冻结感知状态
// [ADR-004] 不依赖任何其他游戏模块头文件

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BTService_UpdatePerception.generated.h"

/**
 * UBTService_UpdatePerception (SVC_PerceptionUpdate)
 *
 * 挂载在 BT 根 Selector 节点上，全程运行（不受优先级块限制）。
 * 每 0.05s 将感知系统状态写入 Blackboard，供 Task / Decorator 决策使用。
 *
 * Blackboard 写入列表:
 *   HasActiveStimulus    (Bool)   — 当前帧是否有活跃刺激
 *   LastStimulusLocation (Vector) — 最近刺激世界坐标（仅 HasActiveStimulus=true 时更新）
 *
 * 骨架阶段 (S-030): 仅写入初始化默认值，等待 S-031 填充真实感知逻辑。
 * S-031 完成后:
 *   · 从 UAIPerceptionComponent 读取最新刺激数据
 *   · 调用 AlertStateMachine 更新 AlertLevel
 *   · 将 TargetActor 写入 Blackboard（ALERT 状态下的玩家引用）
 */
UCLASS(meta = (DisplayName = "Update Perception"))
class AIBEHAVIOR_API UBTService_UpdatePerception : public UBTService
{
    GENERATED_BODY()

public:

    UBTService_UpdatePerception();

    // -----------------------------------------------------------------------
    // 配置参数
    // -----------------------------------------------------------------------

    /**
     * AlertLevel 每帧的衰减速率（单位：/秒）。
     * 当无活跃刺激时，AlertLevel 以此速率线性衰减。
     * 骨架阶段：参数预留，S-031 填充衰减逻辑。
     * 安全范围: [1.0, 20.0] /秒 (GDD §7.2 调参旋钮)
     */
    UPROPERTY(EditAnywhere, Category = "Perception",
        meta = (ClampMin = "1.0", ClampMax = "20.0",
                ToolTip = "无刺激时 AlertLevel 衰减速率 (/秒)；GDD §7.2"))
    float AlertDecayRate;

protected:

    /**
     * BT Service 核心 Tick（引擎每 Interval 秒调用一次）。
     *
     * @param OwnerComp  持有此 Service 的 BT 组件
     * @param NodeMemory 节点私有内存（此 Service 不使用）
     * @param DeltaSeconds 自上次 Tick 的时间间隔（秒）
     */
    virtual void TickNode(
        UBehaviorTreeComponent& OwnerComp,
        uint8* NodeMemory,
        float DeltaSeconds) override;

    /**
     * 编辑器节点描述。
     */
    virtual FString GetStaticDescription() const override;
};
