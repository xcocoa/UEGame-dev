# ADR-006: S01/S02 Dual Detection Sync Protocol

## Status

Accepted

## Date

2026-04-29

## Last Verified

2026-04-29

## Decision Makers

Technical Director (solo review)

## Summary

S01（Stealth Tracking）和 S02（Character AI）各自维护独立的检测值（DetectionLevel
和 AlertLevel），但游戏设计要求两者在特定状态下同步——当 AI 进入 SUSPICIOUS 状态时，
玩家的 DetectionLevel 必须至少达到 DANGER 阈值。本 ADR 定义了 S02 向 S01 的单向
同步注入协议，以及 S02 触发 DETECTED 终态的前提条件，解决架构文档中标识的
D-BLOCK-01 阻塞问题。

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Unreal Engine 4.26.2 (Prototype) / Unreal Engine 5.7 (Production) |
| **Domain** | Core (Gameplay Systems) |
| **Knowledge Risk** | LOW -- 纯游戏逻辑，不依赖特定引擎 API |
| **References Consulted** | `docs/architecture/architecture.md` Section 4 (S01, S02), Section 8 (TR-S01-013, TR-S02-003) |
| **Post-Cutoff APIs Used** | None |
| **Verification Required** | 单元测试验证同步注入在所有状态转换路径下行为正确 |

> **Note**: 此 ADR 是纯逻辑协议，不依赖 UE4/UE5 特定 API。
> 引擎迁移不影响此决策。

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | ADR-004 (ObserverCore) -- 使用 ETrackingState, ETargetAIState 枚举；ADR-005 (Initialization Order) -- S01/S02 初始化顺序保证 |
| **Enables** | S01 和 S02 的实现可以并行开始 |
| **Blocks** | S01 DetectionLevel 计算逻辑实现，S02 SUSPICIOUS/DETECTED 状态转换实现 |
| **Ordering Note** | 必须在 S01 和 S02 编码开始前完成 |

## Context

### Problem Statement

游戏中存在两个独立但相关的"检测"系统：

1. **S01 DetectionLevel** (float 0-1): 衡量目标对玩家存在的察觉程度。
   由距离、视线、掩体、人群密度等环境因素驱动。S01 完全拥有此值。

2. **S02 AlertLevel** (float 0-1): 衡量 AI 目标的警觉状态。
   由 UAIPerceptionComponent（视觉+听觉）驱动。S02 完全拥有此值。

**问题**: 如果两个值完全独立，会出现游戏逻辑不一致：
- S02 的 AI 已经进入 SUSPICIOUS（最高警觉），面向玩家逼近调查
- 但 S01 的 DetectionLevel 可能仍然很低（因为玩家在掩体后面、人群中）
- 这导致 UI 的 DetectionMeter 显示"安全"，但 AI 的行为表演是"高度怀疑"
- 玩家感知不一致：屏幕说安全，但 NPC 在靠近并搜索

**D-BLOCK-01**: 在 GDD Cross-Review 中被标识为阻塞问题。S01 GDD Section 3.13
已记录同步约束，但未定义精确的实现协议。

### Current State

- S01 GDD 定义了 DetectionLevel 的完整计算公式和 5 个状态阈值
- S02 GDD 定义了 AlertLevel 的 4 个状态（ROUTINE/ALERT/SEARCHING/SUSPICIOUS）
- 架构文档标注了 D-BLOCK-01 但未定义同步机制
- S01 GDD Section 3.13 仅说 "S02 SUSPICIOUS -> S01 D >= theta_danger"

### Constraints

- **Single Ownership 原则** (P4): S01 拥有 DetectionLevel 写入权，S02 不得直接修改
- **Event-Driven 原则** (P1): S02 不得直接调用 S01 的 setter 函数
- S01 和 S02 在不同模块中，不可直接 `#include` 对方的头文件
- 同步必须在 1 帧内完成（不能有 1 帧延迟，否则 UI 闪烁）
- 同步不能打破 S01 的状态机迁移逻辑（hysteresis 必须仍然有效）

### Requirements

- 当 S02 AlertLevel 进入 SUSPICIOUS 时，S01 DetectionLevel 必须 >= theta_danger
- S02 的 OnTargetDetectedPlayer 事件仅在 S01.DetectionLevel >= theta_danger 时允许触发
- 同步方向严格单向：S02 -> S01（S01 不影响 S02 AlertLevel）
- 不违反 Single Ownership：S01 仍然是 DetectionLevel 的唯一 writer
- 同步注入不产生额外帧延迟

## Decision

采用**下限注入 (Floor Injection)**模式：S02 通过 Delegate 通知 S01 设置
DetectionLevel 的最小值下限，S01 在自身 Tick 计算中应用此下限。

### Architecture

```
S02 (AIBehavior)                      S01 (StealthSystem)
+--------------------------+          +---------------------------+
|                          |          |                           |
| AlertStateMachine        |          | DetectionLevel 计算       |
|   ROUTINE -> ALERT       |          |                           |
|   ALERT -> SEARCHING     |          | D_raw = formula(距离,FOV, |
|   SEARCHING -> SUSPICIOUS|----+     |   掩体,人群,LOS...)       |
|                          |    |     |                           |
| OnTargetAlertStateChanged|    |     | D_floor = S02注入下限     |
|   (broadcast)            |    |     |                           |
+-----------+--------------+    |     | D_final = max(D_raw,      |
            |                   |     |                D_floor)    |
            |                   |     |                           |
            | [SUSPICIOUS]      |     | TrackingState =           |
            |                   |     |   MapToState(D_final)     |
            v                   |     +---------------------------+
   S01 监听此事件 --------+    |              ^
   设置 D_floor            |    |              |
                           |    |              |
                           +----+--------------+
                           (S01 自身 Tick 中应用 D_floor)


同步触发条件:

  S02 AlertState   ->  S01 D_floor 值        ->  S01 最低 TrackingState
  ──────────────────────────────────────────────────────────────────
  ROUTINE              0.0 (无下限)               无约束
  ALERT                0.0 (无下限)               无约束
  SEARCHING            theta_caution (0.30)       >= CAUTION
  SUSPICIOUS           theta_danger  (0.60)       >= DANGER
```

### Key Interfaces

```cpp
// ================================================================
// S01 UStealthTrackingSubsystem -- 接收同步注入
// ================================================================

class UStealthTrackingSubsystem : public UGameInstanceSubsystem
{
    // ...existing interface...

private:
    /**
     * S02 注入的 DetectionLevel 下限值。
     * 在每帧 Tick 中，D_final = FMath::Max(D_calculated, DetectionFloor)
     *
     * 所有权: S01 拥有此变量。S02 通过 Delegate 请求设置，不直接写入。
     * 生命周期: 每次 OnRunStarted 时重置为 0.0。
     */
    float DetectionFloor = 0.0f;

    /**
     * 由 S02 的 OnTargetAlertStateChanged Delegate 触发。
     * S01 在 Initialize/PostInit 阶段绑定此 handler。
     */
    UFUNCTION()
    void HandleTargetAlertStateChanged(ETargetAIState NewState);

    /**
     * 每帧 DetectionLevel 计算的核心函数。
     * 在应用环境因素计算 D_raw 后，取 max(D_raw, DetectionFloor)。
     */
    float CalculateDetectionLevel(float DeltaTime);
};

// ================================================================
// HandleTargetAlertStateChanged 实现
// ================================================================

void UStealthTrackingSubsystem::HandleTargetAlertStateChanged(
    ETargetAIState NewState)
{
    switch (NewState)
    {
    case ETargetAIState::TAS_ROUTINE:
    case ETargetAIState::TAS_ALERT:
        // ROUTINE/ALERT: 不设置下限，S01 自由计算
        DetectionFloor = 0.0f;
        break;

    case ETargetAIState::TAS_SEARCHING:
        // SEARCHING: 下限为 theta_caution
        // 确保 DetectionLevel >= CAUTION 阈值
        DetectionFloor = Config->ThetaCaution;  // 默认 0.30
        break;

    case ETargetAIState::TAS_SUSPICIOUS:
        // SUSPICIOUS: 下限为 theta_danger
        // 确保 DetectionLevel >= DANGER 阈值
        DetectionFloor = Config->ThetaDanger;   // 默认 0.60
        break;
    }

    UE_LOG(LogStealth, Verbose,
        TEXT("DetectionFloor set to %.2f (AI state: %s)"),
        DetectionFloor,
        *UEnum::GetValueAsString(NewState));
}

// ================================================================
// CalculateDetectionLevel -- DetectionFloor 应用位置
// ================================================================

float UStealthTrackingSubsystem::CalculateDetectionLevel(float DeltaTime)
{
    // Step 1: 基于环境因素计算 D_raw
    float D_raw = /* ...existing formula... */;

    // Step 2: 应用 S02 注入的下限
    float D_final = FMath::Max(D_raw, DetectionFloor);

    // Step 3: Clamp 到 [0, 1]
    D_final = FMath::Clamp(D_final, 0.0f, 1.0f);

    // Step 4: 状态机更新使用 D_final
    UpdateTrackingState(D_final);

    return D_final;
}

// ================================================================
// S02 DETECTED 触发门控
// ================================================================

// S02 AIController_Target -- OnTargetDetectedPlayer 发射条件
void UAIController_Target::TryTriggerDetected()
{
    // S02 认为应该触发 DETECTED（例如：个人空间入侵、持续注视）
    // 但必须等待 S01 的 DetectionLevel 确认

    auto* StealthSys = GetGameInstance()->
        GetSubsystem<UStealthTrackingSubsystem>();

    float CurrentDetection = StealthSys->GetDetectionLevel();

    if (CurrentDetection >= AIParams->DetectedTriggerThreshold)
    {
        // theta_danger 已达到 -> 允许触发
        // S02 设置自身 AIState = DETECTED (但这不是 ETargetAIState 的一部分)
        // S01 的 DETECTED 状态由 S01 自身触发（当 D >= theta_detected）
        //
        // 正确流程:
        // 1. S02 SUSPICIOUS -> S01 DetectionFloor = theta_danger
        // 2. S01 Tick: D_final = max(D_raw, theta_danger) >= theta_danger
        // 3. S01 D_final 继续上升（S02 的感知持续刺激）
        // 4. S01 D_final >= theta_detected -> S01 触发 OnMissionFailed(DETECTED)
        //
        // S02 不直接触发 DETECTED。S02 的角色是:
        // - 提供 DetectionFloor 保证
        // - 持续向 S01 提供感知数据（位置、视线）
        // S01 的状态机自然走向 DETECTED。
    }
    else
    {
        UE_LOG(LogAI, Warning,
            TEXT("S02 wants DETECTED but S01 DetectionLevel=%.2f < %.2f. "
                 "Waiting for S01 to catch up."),
            CurrentDetection, AIParams->DetectedTriggerThreshold);
    }
}
```

### Implementation Guidelines

1. **事件绑定时机**
   - S01 在 `PostInit()` 中通过 `GetGameInstance()->GetSubsystem<UAIController_Target>()`
     ... 不对。S02 是 AAIController，不是 Subsystem。
   - 正确方式：S01 在 `OnRunStarted` handler 中获取当前关卡的 Target AI Controller，
     绑定其 `OnTargetAlertStateChanged` Delegate
   - S01 在 `OnRunEnded` handler 中解绑 Delegate 并重置 DetectionFloor = 0.0

2. **DetectionFloor 的生命周期**
   ```
   OnRunStarted  -> DetectionFloor = 0.0, 绑定 S02 Delegate
   Running       -> DetectionFloor 由 S02 状态变化驱动
   NarrativeLock -> DetectionFloor 值保持，但 D_final 冻结（不变化）
   OnRunEnded    -> DetectionFloor = 0.0, 解绑 S02 Delegate
   ```

3. **DetectionFloor 降低规则**
   - S02 从 SUSPICIOUS -> SEARCHING：DetectionFloor 从 theta_danger 降为 theta_caution
   - S02 从 SEARCHING -> ALERT/ROUTINE：DetectionFloor 降为 0.0
   - 降低 DetectionFloor 不意味着 DetectionLevel 立即下降——D_final = max(D_raw, DetectionFloor)，
     如果 D_raw 本身已经很高，D_final 不会因为 floor 降低而下降
   - DetectionLevel 的自然衰减由 S01 自身的衰减公式控制

4. **DETECTED 终态的唯一触发者**
   - **S01 是唯一可以触发 DETECTED 状态和 OnMissionFailed(DETECTED) 的系统**
   - S02 不直接触发 DETECTED
   - S02 的角色是通过 DetectionFloor 保证 D_final 不会低于某个阈值
   - 当 S02 进入 SUSPICIOUS 并持续逼近玩家时，S01 的 D_final 会因为距离缩短、
     LOS 暴露等因素自然达到 theta_detected (1.0)
   - 这维持了 Single Ownership 原则

5. **个人空间 (Personal Space) 特殊情况**
   - TR-S02-006: 250cm 个人空间内强制检测
   - 当玩家进入个人空间时，S02 立即跳转到 SUSPICIOUS
   - DetectionFloor 设为 theta_danger
   - S01 因距离极近（D_proximity=200cm 范围内），D_raw 本身会快速上升
   - 两者合力确保在 1-2 秒内达到 DETECTED

6. **hysteresis 兼容性**
   - S01 的状态机使用 hysteresis (theta_hyst = 0.05) 防止状态抖动
   - DetectionFloor 注入后，D_final 直接跳到 floor 值（无渐变）
   - 跳变不影响 hysteresis：hysteresis 仅在状态**下降**边界检查
   - 上升方向跳变直接触发状态升级（SAFE -> CAUTION 或 CAUTION -> DANGER）

## Alternatives Considered

### Alternative 1: S02 直接调用 S01.SetDetectionLevel()

- **Description**: S02 在状态变化时直接调用 S01 的 setter 函数设置 DetectionLevel
- **Pros**: 实现最简单；零延迟
- **Cons**: 违反 Single Ownership 原则（P4）——S01 和 S02 都可以写 DetectionLevel；
  S02 模块需要依赖 StealthSystem 模块（违反模块隔离）；
  S01 的 Tick 计算可能在同一帧覆盖 S02 的设置（竞态）
- **Estimated Effort**: 最低
- **Rejection Reason**: 违反两个架构原则，引入写入竞态

### Alternative 2: 双向同步（S01 也影响 S02）

- **Description**: S01 DetectionLevel 变化时也反向影响 S02 AlertLevel
  （如 D >= DANGER 时强制 S02 进入 SEARCHING）
- **Pros**: 两个系统完全一致；消除任何不一致窗口
- **Cons**: 循环依赖风险（S01 改 S02，S02 改 S01，无限循环）；
  增加调试难度（"谁先触发的？"无法追踪）；
  S02 的 AI 行为由 UAIPerceptionComponent 驱动，人工覆盖可能导致 BT 状态不一致
- **Estimated Effort**: 高
- **Rejection Reason**: 循环依赖风险不可接受；单向同步已足够解决 D-BLOCK-01

### Alternative 3: 合并为单一检测系统

- **Description**: 将 S01 和 S02 的检测逻辑合并为一个系统
- **Pros**: 彻底消除同步问题；单一代码路径
- **Cons**: 违反 SoC（关注点分离）；S01 侧重"物理检测计算"，S02 侧重"AI 行为响应"，
  合并后代码职责不清；S02 的 Crowd NPC 系统、Schedule 系统、Behavior Tree 与检测无关，
  不应耦合进 S01
- **Estimated Effort**: 重构成本极高
- **Rejection Reason**: 为解决一个同步点问题而合并两个独立系统，代价过大

## Consequences

### Positive

- D-BLOCK-01 彻底解决：S02 SUSPICIOUS 时，S01 DetectionLevel 保证 >= theta_danger
- Single Ownership 保持：S01 仍然是 DetectionLevel 的唯一 writer
- 模块隔离保持：S02 通过 Delegate 通信，不 `#include` StealthSystem 头文件
- UI 一致性：DetectionMeter 显示的状态与 AI 行为表演匹配
- 可测试性：DetectionFloor 注入逻辑是纯函数（max(D_raw, floor)），易于单元测试

### Negative

- 增加 S01 的 Tick 复杂度：每帧多一次 FMath::Max 操作
  - 缓解措施：开销可忽略（一次浮点比较）
- DetectionFloor 跳变可能导致 DetectionMeter UI 产生突变（非渐变上升）
  - 缓解措施：S08 的 DetectionMeter 使用 0.2s Lerp 平滑显示值（TR-S08-003）
- 开发者需理解"两个检测值"的概念模型
  - 缓解措施：本 ADR 和代码注释提供完整文档

### Neutral

- S01 的衰减逻辑不受影响——当 DetectionFloor 降低后，D_final 按原有衰减速率下降
- S02 的 Behavior Tree 优先级结构不变——SUSPICIOUS 仍然是最高非锁定优先级

## Risks

| Risk | Probability | Impact | Mitigation |
|------|------------|--------|-----------|
| S02 频繁在 SEARCHING/SUSPICIOUS 间切换导致 DetectionFloor 抖动 | MEDIUM | LOW | S02 AlertStateMachine 已有 hysteresis 防止频繁切换；S01 显示值使用 Lerp 平滑 |
| DetectionFloor 与 NarrativeLock 交互：锁定期间 S02 状态变化是否更新 floor？ | LOW | MEDIUM | ADR-007 定义：NarrativeLock 期间 S02 AlertLevel 冻结，因此不会发射 OnTargetAlertStateChanged，DetectionFloor 值保持不变 |
| S01 Tick 在 S02 Delegate 回调之前执行（同帧延迟 1 帧） | LOW | LOW | UE4 Delegate 回调在广播时同步执行；S02 状态变化通常在 BT Tick 中发生，S01 Tick 在同帧稍后执行时已经看到新的 DetectionFloor |

## Performance Implications

| Metric | Before | Expected After | Budget |
|--------|--------|---------------|--------|
| CPU (S01 per-frame) | 0.5ms | 0.5ms (+0.001ms for FMath::Max) | 0.5ms |
| Memory | +0 bytes | +4 bytes (DetectionFloor float) | N/A |
| Events per run | N/A | ~3-5 state changes (average) | N/A |

## Migration Plan

不需要迁移——这是 S01 和 S02 编码前的设计决策。

1. S01 实现 `DetectionFloor` 成员变量和 `HandleTargetAlertStateChanged()` handler
2. S01 在 `CalculateDetectionLevel()` 中加入 `FMath::Max(D_raw, DetectionFloor)`
3. S02 实现 `OnTargetAlertStateChanged` Delegate 广播（在 AlertStateMachine 状态转换时）
4. S01 在 `OnRunStarted` handler 中绑定 S02 的 Delegate
5. 编写单元测试：验证各 AIState -> DetectionFloor 值映射
6. 编写集成测试：S02 SUSPICIOUS 时 S01 DetectionLevel >= theta_danger

**Rollback plan**: 移除 DetectionFloor 逻辑，S01 和 S02 完全独立运行。
回滚后 D-BLOCK-01 重新出现，UI 显示可能与 AI 行为不一致。

## Validation Criteria

- [ ] S02 进入 SUSPICIOUS 后，S01.GetDetectionLevel() >= Config->ThetaDanger (0.60)
- [ ] S02 进入 SEARCHING 后，S01.GetDetectionLevel() >= Config->ThetaCaution (0.30)
- [ ] S02 回到 ROUTINE 后，DetectionFloor == 0.0（但 DetectionLevel 可能仍然高于 0 直到自然衰减）
- [ ] S01 的 DETECTED 状态仅由 S01 自身状态机触发，S02 不直接触发
- [ ] NarrativeLock 期间 DetectionFloor 值不变化
- [ ] OnRunEnded 后 DetectionFloor 重置为 0.0
- [ ] 个人空间（250cm）入侵在 2 秒内达到 DETECTED（端到端集成测试）

## GDD Requirements Addressed

| GDD Document | System | Requirement | How This ADR Satisfies It |
|-------------|--------|-------------|--------------------------|
| `design/gdd/stealth-tracking-system.md` | S01 | TR-S01-013: D-BLOCK-01 sync: S02 SUSPICIOUS -> S01 D >= theta_danger | DetectionFloor 注入机制直接满足此约束 |
| `design/gdd/stealth-tracking-system.md` | S01 | TR-S01-002: 5-state machine with hysteresis | DetectionFloor 注入与 hysteresis 兼容：上升跳变不受 hysteresis 阻挡 |
| `design/gdd/stealth-tracking-system.md` | S01 | TR-S01-010: DETECTED 不可逆终态 | DETECTED 仅由 S01 状态机触发，S02 无权直接设置 |
| `design/gdd/character-ai-system.md` | S02 | TR-S02-003: 4-state AlertLevel machine + DETECTED trigger | DETECTED trigger 受 S01 DetectionLevel 门控，避免 AI 行为与玩家感知不一致 |
| `design/gdd/character-ai-system.md` | S02 | TR-S02-006: 250cm 个人空间强制检测 | 个人空间入侵 -> S02 SUSPICIOUS -> DetectionFloor = theta_danger -> S01 快速达到 DETECTED |
| `design/gdd/character-ai-system.md` | S02 | TR-S02-007: GetCurrentPerceptionParams() | S01 仍然轮询 S02 感知参数用于 FOV/距离计算，与 DetectionFloor 机制并行 |
| `design/gdd/ui-hud-system.md` | S08 | TR-S08-003: Detection meter 反映 TrackingState | DetectionFloor 保证 UI 显示值与 AI 行为一致（消除"安全但被搜索"的矛盾） |

## Related

- ADR-004 (ObserverCore) -- ETrackingState, ETargetAIState 枚举定义
- ADR-005 (Initialization Order) -- S01/S02 绑定时机保证
- ADR-007 (Narrative Lock) -- NarrativeLock 期间 DetectionFloor 冻结（S02 不发射状态变化）
- `design/gdd/gdd-cross-review-2026-04-29.md` D-BLOCK-01 -- 本 ADR 的直接起因
- `docs/architecture/architecture.md` Section 4 S01, S02 ownership map
