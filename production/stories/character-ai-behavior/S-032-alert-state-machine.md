# S-032: AlertLevel 4 态状态机

## Meta
- **Epic**: E-005 角色 AI 行为系统
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: L
- **Status**: Ready

## GDD Requirements
- GDD S02 Section 3.4: AI 警觉状态机完整设计
- GDD S02 Section 3.4.1: 4 状态定义（ROUTINE/ALERT/SEARCHING/SUSPICIOUS）+ DETECTED 瞬间事件
- GDD S02 Section 3.4.2: 状态转换规则（升级阈值 + 降级迟滞 + MinStateDuration）
- GDD S02 Section 3.4.3: 各状态行为细节（停步、转向、搜索扫视、确认倒计时）
- GDD S02 Section 4.2: AlertLevel 累积与衰减公式（BaseAccumulationRate, AlertSensitivity, DecayMultiplier）
- GDD S02 Section 4.3: 状态转换判断公式（含迟滞）
- GDD S02 Section 4.4: 自然回头频率计算
- GDD S02 EC-03: AlertLevel 边界震荡处理（迟滞 + 防振荡冷却）
- GDD S02 EC-08: DETECTED 后行为（停止移动 + 锁定 + 等待 S01）
- GDD S02 AC-05: 状态机完整转换流程
- GDD S02 AC-06: DETECTED 事件触发
- TR-ID: 无直接

## ADR Guidance
- ADR-002: OnTargetAlertStateChanged(NewState) Delegate 广播
- ADR-006: Dual Detection Sync — S02 OnTargetAlertStateChanged 驱动 S01 DetectionFloor
- ADR-007: NarrativeLock 期间 AlertLevel 冻结

## Control Manifest Rules
- AlertLevel 是 S02 内部变量，S01 不直接读取
- OnTargetAlertStateChanged 是 S01 获取状态变化的唯一途径
- DETECTED 触发须满足 S01.DetectionLevel >= D_danger（ADR-006 约束）

## Description
实现 UAlertStateMachineComponent 完整逻辑：
1. AlertLevel (float [0,1]) 每帧累积/衰减：
   - 有刺激：ΔAlertLevel = min(PS,1.0) × S × R_acc × Δt
   - 无刺激：ΔAlertLevel = R_dec × D_mult × Δt
2. 状态机 4 态转换：
   - 升级：无延迟，AlertLevel 越过上行阈值即切换
   - 降级：需满足 MinStateDuration + 下行阈值（含迟滞）
3. 各状态行为控制：
   - ROUTINE：正常路线 + 自然回头（T_glance 公式）
   - ALERT：停步/减速 + 转向刺激方向 + AlertResidenceTime 驻留
   - SEARCHING：偏离路线 → 刺激点 + 搜索扫视 + SearchWaitTime
   - SUSPICIOUS：极慢移动 + 直视 + ConfirmationTime 倒计时
4. DETECTED 处理：AlertLevel=1.0 → 广播 OnTargetDetectedPlayer → 停止 + 锁定
5. OnTargetAlertStateChanged Delegate 广播
6. NarrativeLock 期间 AlertLevel 冻结（ADR-007）
7. 防振荡逻辑：迟滞阈值 + 1s 冷却（EC-03）

## Acceptance Criteria
- [ ] AC-1: 持续感知刺激(PS=0.8)下，3-6s 内到达 SUSPICIOUS（AC-05）
- [ ] AC-2: 所有中间状态(ALERT, SEARCHING)均经过，无跳跃（AC-05）
- [ ] AC-3: 移除刺激后满足 MinStateDuration 后降级，30-60s 回到 ROUTINE（AC-05）
- [ ] AC-4: 每次状态变化触发 OnTargetAlertStateChanged 且 S01 监听器收到（AC-05）
- [ ] AC-5: AlertLevel 始终在 [0.0, 1.0] 范围内（AC-05）
- [ ] AC-6: AlertLevel=1.0 时 OnTargetDetectedPlayer 广播恰好一次（AC-06）
- [ ] AC-7: DETECTED 后目标停止移动（AC-06）
- [ ] AC-8: 场景重置后 AlertLevel=0, AIState=ROUTINE（AC-06）
- [ ] AC-9: IsNarrativeLocked=true 时 AlertLevel 不变化（ADR-007）
- [ ] AC-10: AlertLevel 在阈值边界(0.30±0.02)振荡时状态不频繁切换（迟滞生效）

## Test Evidence
- **Type**: Integration + Unit
- **Path**: tests/integration/character-ai/alert_state_machine_full_cycle_test.cpp, tests/unit/character-ai/alert_level_accumulation_test.cpp

## Dependencies
- Blocked by: S-029（UAlertStateMachineComponent 占位）, S-031（PerceptionScore 输入）
- Blocks: S-035（叙事触发需要状态机的 NarrativeLock 冻结逻辑）
- Cross-Epic: E-006 S-040 依赖 OnTargetAlertStateChanged 驱动 DetectionFloor（ADR-006）
