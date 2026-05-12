# ADR-007: Narrative Lock Protocol

## Status

Accepted

## Date

2026-04-29

## Last Verified

2026-04-29

## Decision Makers

Technical Director (solo review)

## Summary

当叙事系统（S03）触发对话或选择节点时，潜行检测（S01）和 AI 感知（S02）必须暂停，
否则玩家在阅读对话时可能被检测/任务失败。本 ADR 定义了 Narrative Lock 的精确语义：
S03 通过 `IsNarrativeLocked()` 全局查询接口控制锁定状态，S01 冻结 DetectionLevel，
S02 暂停感知更新和 AlertLevel 变化，解决架构文档中标识的 X-BLOCK-01 阻塞问题。

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Unreal Engine 4.26.2 (Prototype) / Unreal Engine 5.7 (Production) |
| **Domain** | Core (Gameplay Systems) |
| **Knowledge Risk** | LOW -- 纯游戏逻辑，不依赖特定引擎 API |
| **References Consulted** | `docs/architecture/architecture.md` Section 4 (S01, S02, S03), Section 5.5, Section 8 (TR-S01-011, TR-S02-008) |
| **Post-Cutoff APIs Used** | None |
| **Verification Required** | 集成测试验证锁定/解锁时序在所有叙事节点类型下行为正确 |

> **Note**: 此 ADR 是纯逻辑协议，不依赖 UE4/UE5 特定 API。
> 引擎迁移不影响此决策。

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | ADR-004 (ObserverCore) -- IsNarrativeLocked 接口在 ObserverCore 中声明；ADR-005 (Initialization Order) -- S03 PostInit 在 S01 之后，保证 S01 可绑定；ADR-006 (Dual Detection Sync) -- DetectionFloor 在锁定期间冻结 |
| **Enables** | S03 Dialogue/Choice 节点实现；S01/S02 的 Tick 逻辑中的锁定守卫代码 |
| **Blocks** | S03 叙事节点执行流程实现；S01 Tick 中的冻结逻辑实现；S02 Behavior Tree 中的 NarrativeLock 优先级块 |
| **Ordering Note** | 在 ADR-006 之后实施（ADR-006 定义了 DetectionFloor，本 ADR 定义 DetectionFloor 在锁定期间的行为） |

## Context

### Problem Statement

游戏核心循环中，玩家需要跟踪目标并观察其行为。当目标到达叙事触发路径点时，
S03 触发对话场景（DialogueNode 或 ChoiceNode）。在对话期间：

- 玩家需要阅读对话文本、做出选择
- 玩家的注意力从"潜行游戏"转移到"叙事体验"
- 如果此时 S01 继续计算 DetectionLevel，玩家可能在阅读对话时被检测
- 如果 S02 的 AI 继续感知更新，目标可能在对话期间改变 AlertLevel

**X-BLOCK-01**: 在 GDD Cross-Review 中被标识为跨系统阻塞问题。三个系统（S01、S02、S03）
必须就"对话期间的行为"达成精确协议。

### Current State

- S01 GDD Edge Case EC-11 定义了"DetectionLevel freeze during narrative lock"
- S02 GDD TR-S02-008 定义了"IsNarrativeLocked pauses SVC_PerceptionUpdate"
- S03 GDD 定义了叙事节点执行流程
- 但三者之间缺少统一的协议文档：锁定的精确时机、解锁的恢复行为、边界情况

### Constraints

- S03 是 Feature Layer，S01/S02 是 Core Layer——S03 不能直接调用 S01/S02 的函数
  （违反层级方向规则）
- 锁定/解锁必须原子性（不能在"半锁定"状态下运行一帧）
- 锁定不能导致 NPC 行为异常（目标不能在对话期间穿墙或瞬移）
- 解锁后系统必须平滑恢复（不能出现 DetectionLevel 突变或 AI 突然改变行为）
- 对话可以被嵌套（一个 DialogueNode 链中包含多个节点），锁定必须覆盖整个链

### Requirements

- 当 S03 激活 DialogueNode 或 ChoiceNode 时，设置全局 NarrativeLocked = true
- 当整个叙事节点链完成时，设置 NarrativeLocked = false
- S01 在 NarrativeLocked = true 期间冻结 DetectionLevel（不增不减）
- S02 在 NarrativeLocked = true 期间暂停 UAIPerceptionComponent 更新，冻结 AlertLevel
- S02 Behavior Tree 的 NarrativeLock 优先级块成为最高优先级
- 解锁时 S01/S02 从冻结值恢复，不重置为 0

## Decision

采用**全局查询接口 (Global Query Interface)**模式：S03 设置 `bIsNarrativeLocked` 标记，
S01 和 S02 在各自的 Tick 中通过 `S03->IsNarrativeLocked()` 查询此标记并据此决定行为。
同时 S03 广播 `OnNarrativeLockChanged` Delegate 用于非 Tick 系统（如 S09 音频）的响应。

### Architecture

```
S03 (NarrativeSystem)                S01 (StealthSystem)
+---------------------------+        +----------------------------+
|                           |        |                            |
| bIsNarrativeLocked        |<-------| 每帧查询:                  |
|   = false (default)       |  query | IsNarrativeLocked()?       |
|                           |        |   true  -> 冻结 D          |
| ActivateNode(NodeID)      |        |   false -> 正常计算         |
|   if Dialogue/Choice:     |        |                            |
|     bIsNarrativeLocked    |        | 冻结语义:                   |
|       = true              |        |   D_frozen = D_current     |
|     broadcast Lock event  |        |   不调用 formula            |
|                           |        |   不更新 TrackingState      |
| CompleteNodeChain()       |        |   不触发 Delegate           |
|   bIsNarrativeLocked      |        |                            |
|     = false               |        | 解锁语义:                   |
|   broadcast Unlock event  |        |   D 从 D_frozen 恢复       |
|                           |        |   正常 Tick 继续            |
+---------------------------+        +----------------------------+
         |
         | query                     S02 (AIBehavior)
         |                           +----------------------------+
         |                           |                            |
         +-------------------------->| 每帧查询:                  |
                                     | IsNarrativeLocked()?       |
                                     |   true  -> 冻结 AlertLevel |
                                     |           暂停感知更新      |
                                     |           BT NarrativeLock |
                                     |           优先级块激活       |
                                     |   false -> 正常 Tick        |
                                     |                            |
                                     | BT 优先级 (高->低):         |
                                     |   [1] NarrativeLock ★      |
                                     |   [2] Suspicious           |
                                     |   [3] Searching            |
                                     |   [4] Alert                |
                                     |   [5] Routine              |
                                     +----------------------------+


时序图 (典型对话场景):

帧 N:   S02 到达触发路径点 -> OnNarrativeTriggerReached(TriggerID)
帧 N:   S03 收到事件 -> ActivateNode(DialogueNode_001)
帧 N:   S03 设置 bIsNarrativeLocked = true
帧 N:   S03 广播 OnNarrativeLockChanged(true)
帧 N+1: S01 Tick -> IsNarrativeLocked()=true -> 冻结 DetectionLevel
帧 N+1: S02 Tick -> IsNarrativeLocked()=true -> 冻结 AlertLevel, 暂停感知
帧 N+1: S02 BT  -> NarrativeLock 节点激活 -> 目标播放对话动画
帧 N+1: S08 显示 DialoguePanel

         ... 玩家阅读对话 / 做出选择 ...

帧 M:   S08 -> OnDialogueFinished/OnChoiceSelected
帧 M:   S03 处理结果 -> 检查是否有后续节点
帧 M:   如有后续节点: 锁定保持，激活下一个节点
帧 M:   如无后续节点: CompleteNodeChain()
帧 M:   S03 设置 bIsNarrativeLocked = false
帧 M:   S03 广播 OnNarrativeLockChanged(false)
帧 M+1: S01 Tick -> IsNarrativeLocked()=false -> 从 D_frozen 恢复正常计算
帧 M+1: S02 Tick -> IsNarrativeLocked()=false -> 恢复感知更新
帧 M+1: S02 BT  -> NarrativeLock 节点失活 -> 目标恢复正常行为
```

### Key Interfaces

```cpp
// ================================================================
// S03 UNarrativeManager -- 锁定状态的唯一所有者
// ================================================================

class UNarrativeManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    /**
     * 全局查询接口: 叙事是否处于锁定状态。
     * S01 和 S02 在各自的 Tick 中调用此函数。
     *
     * 性能: O(1) bool 读取，每帧调用安全。
     * 线程安全: 仅在 GameThread 上读写（UE4 Tick 全在 GameThread）。
     */
    UFUNCTION(BlueprintCallable, BlueprintPure)
    bool IsNarrativeLocked() const { return bIsNarrativeLocked; }

    /**
     * 锁定状态变化事件。
     * 非 Tick 系统（S09 Audio, S08 UI）通过此 Delegate 响应锁定变化。
     * S01/S02 不应绑定此 Delegate（它们使用 Tick 查询，更精确）。
     */
    UPROPERTY(BlueprintAssignable)
    FOnNarrativeLockChanged OnNarrativeLockChanged;
    // Delegate 签名: void(bool bIsLocked)

private:
    /** 叙事锁定标记。仅由 S03 内部逻辑修改。 */
    bool bIsNarrativeLocked = false;

    /**
     * 设置锁定状态。仅在以下时机调用:
     * - ActivateNode() 激活 Dialogue/Choice 节点时: SetLocked(true)
     * - CompleteNodeChain() 节点链结束时: SetLocked(false)
     */
    void SetNarrativeLocked(bool bLocked);
};

// ================================================================
// SetNarrativeLocked 实现
// ================================================================

void UNarrativeManager::SetNarrativeLocked(bool bLocked)
{
    if (bIsNarrativeLocked == bLocked)
    {
        return;  // 幂等：重复设置不触发事件
    }

    bIsNarrativeLocked = bLocked;
    OnNarrativeLockChanged.Broadcast(bLocked);

    UE_LOG(LogNarrative, Log,
        TEXT("NarrativeLock %s (ActiveNode: %s)"),
        bLocked ? TEXT("ENGAGED") : TEXT("RELEASED"),
        *GetCurrentNodeID().ToString());
}

// ================================================================
// S01 UStealthTrackingSubsystem -- 冻结行为
// ================================================================

void UStealthTrackingSubsystem::TickDetection(float DeltaTime)
{
    // Guard: 叙事锁定期间跳过所有检测逻辑
    auto* NarrativeMgr = GetGameInstance()->
        GetSubsystem<UNarrativeManager>();

    if (NarrativeMgr && NarrativeMgr->IsNarrativeLocked())
    {
        // 冻结: 不更新 DetectionLevel, 不更新 TrackingState
        // 不触发任何 Delegate (OnDetectionLevelChanged 等)
        // DetectionLevel 保持在锁定瞬间的值
        // DetectionFloor (ADR-006) 值保持不变
        // LOS 缓存保持不变（不发射新射线）
        return;
    }

    // 正常检测计算路径...
    float D_raw = CalculateRawDetection(DeltaTime);
    float D_final = FMath::Max(D_raw, DetectionFloor);
    D_final = FMath::Clamp(D_final, 0.0f, 1.0f);
    UpdateDetectionLevel(D_final);
    UpdateTrackingState(D_final);
}

// ================================================================
// S02 AIController_Target -- 冻结行为
// ================================================================

// Behavior Tree Service: SVC_PerceptionUpdate
void USVC_PerceptionUpdate::TickNode(
    UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory,
    float DeltaSeconds)
{
    auto* NarrativeMgr = GetWorld()->GetGameInstance()->
        GetSubsystem<UNarrativeManager>();

    if (NarrativeMgr && NarrativeMgr->IsNarrativeLocked())
    {
        // 冻结: 不更新 Blackboard 中的感知数据
        // UAIPerceptionComponent 仍在运行（引擎级），
        // 但 BT Service 不拉取新数据 -> AI 行为不变化
        return;
    }

    // 正常感知更新: 从 UAIPerceptionComponent 读取最新数据
    // 写入 Blackboard...
}

// AlertStateMachineComponent -- 冻结行为
void UAlertStateMachineComponent::TickComponent(
    float DeltaTime, ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    auto* NarrativeMgr = GetWorld()->GetGameInstance()->
        GetSubsystem<UNarrativeManager>();

    if (NarrativeMgr && NarrativeMgr->IsNarrativeLocked())
    {
        // 冻结: AlertLevel 不变化, 状态不转换
        // OnTargetAlertStateChanged 不触发
        // -> ADR-006 DetectionFloor 不变化（因为无状态变化事件）
        return;
    }

    // 正常 AlertLevel 更新和状态转换...
}

// Behavior Tree -- NarrativeLock 优先级块
// BT_TargetCharacter.uasset 结构:
//
// Root
// +-- Selector
//     +-- [1] Sequence: NarrativeLock (最高优先级)
//     |   +-- Decorator: IsNarrativeLocked == true
//     |   +-- Task: PlayDialogueAnimation
//     |   +-- Task: FacePlayer (可选)
//     |
//     +-- [2] Sequence: Suspicious
//     |   +-- ...
//     +-- [3] Sequence: Searching
//     |   +-- ...
//     +-- [4] Sequence: Alert
//     |   +-- ...
//     +-- [5] Sequence: Routine
//         +-- ...
```

### Implementation Guidelines

1. **锁定时机精确定义**

   | 事件 | bIsNarrativeLocked | 说明 |
   |------|-------------------|------|
   | S03.ActivateNode(DialogueNode) | = true | 第一个对话节点激活时锁定 |
   | S03.ActivateNode(ChoiceNode) | = true | 选择节点激活时锁定 |
   | S03.ActivateNode(TriggerNode) | 不变 | TriggerNode 是无 UI 的逻辑节点，不需要锁定 |
   | 节点链中间节点切换 | 保持 true | 锁定贯穿整个对话链 |
   | S03.CompleteNodeChain() | = false | 最后一个节点完成时解锁 |
   | OnRunEnded | = false | 强制解锁（安全兜底） |

2. **解锁恢复行为**
   - S01: DetectionLevel 从冻结值开始正常 Tick（不重置为 0，不跳变）
   - S02: AlertLevel 从冻结值开始正常更新
   - S02 BT: NarrativeLock 优先级块失活，BT 根据当前 AlertLevel 选择正确的优先级块
   - 如果在锁定期间玩家已经移动到很远的位置：解锁后 S01 的第一次 Tick 会因距离变化产生 DetectionLevel 跳变——这是预期行为（玩家在对话期间可以移动）

3. **Narrative Lock 与 Mission Start Grace Period 的交互**
   - 如果叙事在 Grace Period (2.0s) 内触发（理论上不应该发生，因为目标刚开始移动）
   - 安全规则：NarrativeLock 优先于 Grace Period
   - Grace Period 计时器在锁定期间暂停（不消耗时间）

4. **Narrative Lock 与 DETECTED 终态的交互**
   - 如果在锁定**前** S01 已处于 DETECTED 状态：OnMissionFailed 已触发，锁定不影响结果
   - 设计约束：S03 不应在 DETECTED 后触发叙事（S05 应已进入 RUN_END 状态）
   - 防御性编码：S03.ActivateNode() 检查 S05 宏观状态，如果不是 RUN_ACTIVE 则拒绝激活

5. **玩家移动限制**
   - NarrativeLock 期间，S07 输入不自动阻断（与 ADR-013 S08/S07 输入阻断区分）
   - 对话期间（DialogueNode）：玩家可以移动（设计选择——保持潜行紧张感）
   - 选择期间（ChoiceNode）：S08 触发 OnUIStateChanged(true) -> S07 阻断输入
   - 这意味着 NarrativeLock != 输入阻断。两者是独立机制

6. **S09 Audio 响应**
   - S09 绑定 OnNarrativeLockChanged Delegate
   - 锁定时：降低背景音乐音量，淡入对话音乐层
   - 解锁时：恢复原音乐层
   - S09 不需要 Tick 查询（事件驱动即可，不需要帧精确响应）

7. **错误恢复**
   - 如果 S03 因 bug 设置了 Lock 但忘记 Unlock（节点链异常终止）：
   - S05 的 OnRunEnded 处理中强制调用 S03 的安全解锁
   - 开发构建中：如果 Lock 持续超过 60 秒，打印警告日志
   - 超时不自动解锁（避免在长对话中误触发）

## Alternatives Considered

### Alternative 1: S03 直接调用 S01.PauseDetection() / S02.PauseAI()

- **Description**: S03 在激活叙事节点时直接调用 S01 和 S02 的暂停函数
- **Pros**: 零延迟（同帧生效）；明确的调用关系
- **Cons**: 违反层级方向规则（Feature Layer 直接调用 Core Layer 函数）；
  S03 模块需要依赖 StealthSystem 和 AIBehavior 模块；
  如果新增需要锁定的系统（如 S09），S03 需要修改代码添加新调用
- **Estimated Effort**: 低
- **Rejection Reason**: 违反架构原则 P1（层级方向）；扩展性差

### Alternative 2: Event Bus 模式 (S03 广播 PauseAll / ResumeAll)

- **Description**: S03 通过全局 Delegate 广播暂停/恢复事件，所有需要响应的系统订阅
- **Pros**: S03 不需要知道谁在监听；完全解耦
- **Cons**: 暂停/恢复不能保证原子性（Delegate 依次触发，存在中间状态）；
  每个系统需要自己维护"是否暂停"状态变量，状态可能不一致（如果某个系统漏绑定）；
  调试时无法确定"当前谁被锁定了"
- **Estimated Effort**: 中
- **Rejection Reason**: 查询模式（每帧检查一个 bool）比事件模式更可靠——不存在绑定遗漏的风险

### Alternative 3: 时间暂停（UE4 Time Dilation）

- **Description**: 使用 UE4 的 `SetTimeDilation(0.0)` 冻结整个游戏世界
- **Pros**: 引擎级冻结，绝对不漏任何系统；无需手动代码
- **Cons**: 冻结所有动画（对话角色也停止）；冻结粒子特效和环境动画；
  UI 动画也被冻结（对话框文字不滚动）；玩家移动也被冻结（但设计要求对话期间可移动）
- **Estimated Effort**: 极低
- **Rejection Reason**: 过于粗暴——我们需要选择性冻结（仅冻结检测和 AI 感知），
  不是冻结整个世界

## Consequences

### Positive

- X-BLOCK-01 彻底解决：对话期间检测和 AI 感知完全冻结
- 玩家体验一致：阅读对话时不会被意外检测/失败
- 查询模式简单可靠：新系统只需在 Tick 中添加 `IsNarrativeLocked()` 检查
- 单一锁定源：只有 S03 可以设置/清除锁定，调试路径唯一
- 与 ADR-006 自然兼容：S02 冻结 -> 不触发 OnTargetAlertStateChanged -> DetectionFloor 不变

### Negative

- S01 和 S02 的 Tick 每帧多一次 Subsystem 查找和 bool 读取
  - 缓解措施：缓存 NarrativeManager 指针，查询退化为一次指针解引用 + bool 读取
- 解锁时 DetectionLevel 可能突变（玩家在对话期间移动了位置）
  - 缓解措施：这是预期行为；S08 的 Lerp 平滑（0.2s）可以缓解视觉跳变
- NarrativeLock 和输入阻断是两个独立机制，开发者可能混淆
  - 缓解措施：本 ADR 明确区分；代码注释说明两者关系

### Neutral

- S07（Input/Camera）不受 NarrativeLock 直接影响——输入阻断由 S08 通过 OnUIStateChanged 控制
- S10（Scoring）不需要响应 NarrativeLock——评分仅在 OnRunEnded 时计算
- S11（Save）不需要响应 NarrativeLock——自动存档计时器独立运行

## Risks

| Risk | Probability | Impact | Mitigation |
|------|------------|--------|-----------|
| Lock 泄漏：S03 设置 Lock 后因 bug 未 Unlock | LOW | HIGH | OnRunEnded 强制清除 Lock；开发构建中 60s 超时警告日志 |
| 解锁后 DetectionLevel 跳变导致立即 DETECTED | LOW | MEDIUM | S01 在解锁后的第一帧不触发 DETECTED（1 帧宽限期），给 S01 一帧时间重新计算准确的 D 值 |
| 玩家利用 Lock 进行策略性躲避（在检测即将到 1.0 时触发对话） | MEDIUM | LOW | S03 叙事触发由 S02 到达路径点控制，不是玩家触发——玩家无法主动操控锁定时机 |
| 锁定期间 Crowd NPC 继续移动，解锁后 CrowdDensity 变化导致 DetectionLevel 跳变 | LOW | LOW | CrowdDensity 变化通常是渐进的（0.5s 刷新周期），跳变幅度有限 |

## Performance Implications

| Metric | Before | Expected After | Budget |
|--------|--------|---------------|--------|
| CPU (S01 per-frame, locked) | 0.5ms | ~0.01ms (early return) | 0.5ms |
| CPU (S02 per-frame, locked) | 2.0ms | ~0.05ms (early returns) | 2.0ms |
| CPU (S01 per-frame, unlocked) | 0.5ms | 0.5ms (+0.001ms for bool check) | 0.5ms |
| CPU (S02 per-frame, unlocked) | 2.0ms | 2.0ms (+0.001ms for bool check) | 2.0ms |
| Memory | +0 bytes | +1 byte (bIsNarrativeLocked bool) | N/A |

> **正面影响**: 锁定期间 S01 和 S02 几乎不消耗 CPU，释放 ~2.5ms 帧预算给对话 UI 渲染。

## Migration Plan

不需要迁移——这是 S01/S02/S03 编码前的设计决策。

1. S03 实现 `bIsNarrativeLocked` 标记和 `SetNarrativeLocked()` 内部方法
2. S03 实现 `IsNarrativeLocked()` 公开查询接口
3. S03 在 `ActivateNode()` 中对 Dialogue/Choice 节点调用 `SetNarrativeLocked(true)`
4. S03 在 `CompleteNodeChain()` 中调用 `SetNarrativeLocked(false)`
5. S01 在 `TickDetection()` 开头添加 `IsNarrativeLocked()` 守卫
6. S02 在 `SVC_PerceptionUpdate::TickNode()` 和 `AlertStateMachine::TickComponent()` 添加守卫
7. S02 在 BT_TargetCharacter 中添加 NarrativeLock 最高优先级块
8. S05 在 OnRunEnded handler 中添加 `S03->ForceUnlockNarrative()` 安全兜底
9. 编写集成测试：对话期间 DetectionLevel 不变化
10. 编写集成测试：对话结束后 DetectionLevel 恢复正常计算

**Rollback plan**: 移除 IsNarrativeLocked 检查和 SetNarrativeLocked 调用。
回滚后 X-BLOCK-01 重新出现，玩家可能在对话期间被检测。

## Validation Criteria

- [ ] S03 激活 DialogueNode 后，`IsNarrativeLocked()` 返回 true
- [ ] 锁定期间 S01.GetDetectionLevel() 值不变化（连续 10 帧采样相同）
- [ ] 锁定期间 S02 AlertLevel 不变化
- [ ] 锁定期间 S02 BT 执行 NarrativeLock 优先级块（目标播放对话动画）
- [ ] 对话链中间节点切换时锁定持续（不闪烁解锁/重新锁定）
- [ ] CompleteNodeChain 后 `IsNarrativeLocked()` 返回 false
- [ ] 解锁后 S01 从冻结值恢复正常 Tick（不重置为 0）
- [ ] 解锁后 S02 恢复感知更新和 AlertLevel 变化
- [ ] OnRunEnded 后 NarrativeLock 强制清除（即使对话未完成）
- [ ] ChoiceNode 期间 S07 输入被 S08.OnUIStateChanged 阻断（不是 NarrativeLock 阻断）
- [ ] TriggerNode 不触发 NarrativeLock
- [ ] 锁定期间 S01 帧耗时 < 0.05ms（early return 性能验证）

## GDD Requirements Addressed

| GDD Document | System | Requirement | How This ADR Satisfies It |
|-------------|--------|-------------|--------------------------|
| `design/gdd/stealth-tracking-system.md` | S01 | TR-S01-011: Narrative lock freeze DetectionLevel | S01 Tick 中 IsNarrativeLocked() 守卫实现冻结 |
| `design/gdd/character-ai-system.md` | S02 | TR-S02-001: NarrativeLock > Suspicious 优先级 | BT NarrativeLock 优先级块为最高非中断优先级 |
| `design/gdd/character-ai-system.md` | S02 | TR-S02-008: IsNarrativeLocked 暂停 SVC_PerceptionUpdate | SVC_PerceptionUpdate.TickNode() 中的 early return |
| `design/gdd/branching-narrative-system.md` | S03 | TR-S03-001: DialogueNode 和 ChoiceNode 执行 | 两种节点类型触发 NarrativeLock |
| `design/gdd/branching-narrative-system.md` | S03 | TR-S03-007: MaxNodeChainDepth = 50 | 锁定覆盖整个节点链，深度限制防止无限锁定 |
| `design/gdd/ui-hud-system.md` | S08 | TR-S08-004: Typewriter text 30 chars/sec | 锁定期间玩家安全阅读对话，检测不会中断 |
| `design/gdd/ui-hud-system.md` | S08 | TR-S08-005: CHOICE state 输入禁用 | ChoiceNode 通过 S08.OnUIStateChanged 独立阻断输入（与 NarrativeLock 互补） |
| `design/gdd/audio-system.md` | S09 | (Implicit) 对话音频层切换 | S09 绑定 OnNarrativeLockChanged 事件触发音乐层变化 |

## Related

- ADR-004 (ObserverCore) -- `FOnNarrativeLockChanged` Delegate 在 ObserverDelegates.h 中声明
- ADR-005 (Initialization Order) -- S03 PostInit 保证 bIsNarrativeLocked 在其他系统查询前已初始化为 false
- ADR-006 (Dual Detection Sync) -- 锁定期间 S02 不触发 OnTargetAlertStateChanged，因此 DetectionFloor 值不变
- `design/gdd/gdd-cross-review-2026-04-29.md` X-BLOCK-01 -- 本 ADR 的直接起因
- `docs/architecture/architecture.md` Section 5.5: Run Loop Flow 中的叙事锁定标注
