# S-038: 5 态 TrackingState 状态机 (含滞后)

## Meta
- **Epic**: E-006 潜行跟踪系统
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- GDD S01 Section 3.1: 跟踪状态机（SAFE/CAUTION/DANGER/DETECTED/LOST）完整状态转换图
- GDD S01 Section 4.10: 状态机转换阈值（theta_caution=0.30, theta_danger=0.60, theta_hyst=0.05）
- GDD S01 Section 3.10: LOST 状态与恢复（D_lost=35m, T_lost_grace=30s）
- GDD S01 Section 3.11: 任务结果判定（OnMissionSuccess / OnMissionFailed 三条路径）
- GDD S01 Section 3.12: 可疑事件记录（OnSuspicionEvent 上升转换时广播）
- GDD S01 EC-04: DetectionLevel 在 1.0 边界（DETECTED 不可逆终态）
- GDD S01 EC-05: LOST 与 CAUTION/DANGER 同时触发（LOST 优先）
- GDD S01 AC-03: 状态机转换边界与滞后正确性
- GDD S01 AC-07: DetectionLevel Clamp 正确性
- GDD S01 AC-08: LOST 计时器与恢复
- GDD S01 AC-09: OnMissionSuccess / OnMissionFailed 正确触发
- GDD S01 AC-10: SuspicionEvent 记录正确性
- TR-ID: 无直接

## ADR Guidance
- ADR-002: OnTrackingStateChanged, OnMissionFailed, OnMissionSuccess, OnNearDetection, OnSuspicionEvent Delegate
- ADR-004: ETrackingState, EMissionFailReason, FSuspicionEventData（ObserverCore 共享类型）

## Control Manifest Rules
- DETECTED 为不可逆终态，进入后停止所有 Detection 更新
- LOST 优先级高于 CAUTION/DANGER（但低于 DETECTED）
- OnMissionFailed 广播后系统等待 S05 处理

## Description
实现 5 态 TrackingState 状态机完整逻辑：
1. 上升转换逻辑：
   - SAFE → CAUTION：D >= theta_caution (0.30)
   - CAUTION → DANGER：D >= theta_danger (0.60)
   - DANGER → DETECTED：D >= 1.0
2. 下降转换逻辑（含滞后 theta_hyst=0.05）：
   - DANGER → CAUTION：D < theta_danger - theta_hyst (0.55)
   - CAUTION → SAFE：D < theta_caution - theta_hyst (0.25)
3. LOST 状态管理：
   - 进入：TargetDistance > D_lost (35m)，非 DETECTED 状态
   - 计时：LostTimer 从 0 计时
   - 恢复：TargetDistance <= D_max (18m) 时归零并恢复前状态
   - 超时：T_lost_grace (30s) 后 OnMissionFailed(REASON_TARGET_LOST)
4. DETECTED 终态处理：
   - D=1.0 后 bDetectionUpdateActive=false
   - 广播 OnMissionFailed(REASON_DETECTED)
5. 任务成功判定：
   - 监听 OnNarrativeTriggerReached
   - 非 LOST 且 TargetDistance <= D_observation_required 时广播 OnMissionSuccess
   - LOST 时广播 OnMissionFailed(REASON_NOT_AT_SCENE)
6. SuspicionEvent 记录：上升转换时追加到 SuspicionEvents[]
7. OnNearDetection 广播：D 首次越过 0.80 且上升中
8. OnDetectionLevelChanged 广播：|delta| > 0.005 时每帧广播

## Acceptance Criteria
- [ ] AC-1: D=0.30 → CAUTION, D=0.26(滞后内) → 仍 CAUTION, D=0.24 → SAFE（AC-03）
- [ ] AC-2: D=0.60 → DANGER, D=0.56(滞后内) → 仍 DANGER, D=0.54 → CAUTION（AC-03）
- [ ] AC-3: D=1.0 → DETECTED + OnMissionFailed(REASON_DETECTED)（AC-03）
- [ ] AC-4: Distance=36m → LOST; LostTimer 31s → OnMissionFailed(REASON_TARGET_LOST)（AC-03, AC-08）
- [ ] AC-5: LOST 28s 后返回 15m → LostTimer 归零 + 状态恢复 SAFE（AC-08）
- [ ] AC-6: D=0.0 施加衰减 → D 保持 0.0; D=0.99 增量 0.50 → D=1.0（AC-07）
- [ ] AC-7: SAFE 时触发 OnNarrativeTriggerReached + TargetDistance<=D_obs → OnMissionSuccess（AC-09）
- [ ] AC-8: LOST 时触发 OnNarrativeTriggerReached → OnMissionFailed(REASON_NOT_AT_SCENE)（AC-09）
- [ ] AC-9: SAFE→CAUTION 产生 CAUTION_ENTER SuspicionEvent；DANGER→CAUTION 不产生（AC-10）
- [ ] AC-10: 同一状态内 D 波动不产生新 SuspicionEvent（AC-10）

## Test Evidence
- **Type**: Unit + Integration
- **Path**: tests/unit/stealth-tracking/state_machine_test.cpp, tests/unit/stealth-tracking/lost_timer_test.cpp, tests/unit/stealth-tracking/clamp_test.cpp, tests/unit/stealth-tracking/suspicion_event_test.cpp, tests/integration/stealth-tracking/mission_result_test.cpp

## Dependencies
- Blocked by: S-036（UStealthTrackingSubsystem 骨架）, S-037（DetectionLevel 计算驱动状态转换）
- Blocks: S-040（集成需要完整状态机）
- Cross-Epic: E-005 S-035（OnNarrativeTriggerReached 触发任务成功/失败判定）
