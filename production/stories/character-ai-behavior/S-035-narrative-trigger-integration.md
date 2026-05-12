# S-035: 叙事触发集成 (NarrativeTriggerPoints)

## Meta
- **Epic**: E-005 角色 AI 行为系统
- **Type**: Integration
- **Priority**: P1
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- GDD S02 Section 3.7: 叙事触发点集成完整设计
- GDD S02 Section 3.7.1: 触发机制（路点到达→检查 NarrativeTriggerID→广播→S03 接管→NarrativeLock→解锁→恢复）
- GDD S02 Section 3.7.2: 触发点激活配置（NarrativeTriggerPointConfig 控制哪些 ID 有效）
- GDD S02 EC-01: 叙事期间被感知刺激触发（SVC_PerceptionUpdate 暂停，AlertLevel 冻结）
- GDD S02 AC-07: 叙事触发点集成验收标准
- TR-ID: 无直接

## ADR Guidance
- ADR-002: OnNarrativeTriggerReached(TriggerID) Delegate
- ADR-007: Narrative Lock Protocol — IsNarrativeLocked=true 时 BT NarrativeLock 块最高优先级，感知暂停

## Control Manifest Rules
- S03 通过设置 Blackboard.IsNarrativeLocked 控制 AI 行为暂停
- NarrativeTriggerPointConfig 由 S03 在 OnRunStarted 后下发
- S02 仅响应配置中标记为有效的 TriggerID

## Description
实现叙事触发集成逻辑：
1. OnNarrativeTriggerReached(TriggerID) 广播逻辑：
   - 在 BTT_ExecuteWaypointBehavior 执行时检查 NarrativeTriggerID
   - 对照 NarrativeTriggerPointConfig 验证 ID 是否有效
   - 有效则广播，无效则跳过继续执行
2. NarrativeLock 接收逻辑：
   - S03 设置 BB.IsNarrativeLocked = true
   - BT 自动切入 Block_NarrativeLock
   - SVC_PerceptionUpdate 检查 IsNarrativeLocked，true 时跳过更新
   - AlertLevel 在锁定期间冻结
3. NarrativeLock 解除逻辑：
   - S03 设置 BB.IsNarrativeLocked = false
   - BT 恢复正常优先级
   - 目标在 1s 内恢复行进到下一路点
4. NarrativeTriggerPointConfig 管理：
   - OnRunStarted 后 S03 下发有效 TriggerID 列表
   - 未配置时所有触发点均激活（降级行为）
5. EC-01 实现：感知暂停期间不更新 HasActiveStimulus/LastStimulusLocation

## Acceptance Criteria
- [ ] AC-1: 目标到达带 NarrativeTriggerID 路点时 OnNarrativeTriggerReached 被广播（AC-07）
- [ ] AC-2: S03 订阅者在 50ms 内收到事件（AC-07）
- [ ] AC-3: IsNarrativeLocked=true 后目标停止移动且 AlertLevel 不变化（AC-07）
- [ ] AC-4: IsNarrativeLocked=false 后 1s 内目标恢复行进到下一路点（AC-07）
- [ ] AC-5: NarrativeTriggerPointConfig 标记为无效的 ID：到达路点不广播，直接继续（AC-07）
- [ ] AC-6: 叙事锁定期间玩家进入感知范围不触发 AlertLevel 变化（EC-01）

## Test Evidence
- **Type**: Integration
- **Path**: tests/integration/character-ai/narrative_trigger_integration_test.cpp

## Dependencies
- Blocked by: S-030（Block_NarrativeLock BT 结构）, S-032（AlertLevel 冻结逻辑）, S-033（路点 NarrativeTriggerID 检查）
- Blocks: 无直接阻塞
- Cross-Epic: E-006 S-040 需要 NarrativeLock 信号以冻结 S01 DetectionLevel（ADR-007）
