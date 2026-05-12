# S-040: S02/S06 集成 (AlertLevel 同步 + 叙事锁定)

## Meta
- **Epic**: E-006 潜行跟踪系统
- **Type**: Integration
- **Priority**: P0 (blocker)
- **Effort**: L
- **Status**: Ready

## GDD Requirements
- GDD S01 Section 3.8: 目标警觉状态修正（F_alert 查表）
- GDD S01 Section 3.13 D-BLOCK-01: S02 AlertLevel 同步约束（SUSPICIOUS 时注入 DetectionFloor=D_danger）
- GDD S01 EC-11 X-BLOCK-01: 叙事锁定期间检测行为（DetectionLevel 冻结，TrackingState 不转换）
- GDD S01 Section 6.1: S01 依赖 S02 的数据（TargetWorldPosition, TargetForwardVector, TargetAIState, FOV 参数）
- GDD S01 Section 6.1: S01 依赖 S06 的数据（CoverPoints, CrowdDensity, LOS, TimeOfDay）
- GDD S02 Section 3.8: S02→S01 数据接口（GetCurrentPerceptionParams, OnTargetAlertStateChanged）
- GDD S02 AC-09: S02→S01 数据接口正确性
- TR-ID: D-BLOCK-01, X-BLOCK-01

## ADR Guidance
- ADR-006: Dual Detection Sync — S02 OnTargetAlertStateChanged 驱动 S01 DetectionFloor
  - HandleTargetAlertStateChanged() handler
  - SUSPICIOUS 时：DetectionFloor = theta_danger (0.60)
  - D_final = max(D_raw, DetectionFloor)
- ADR-007: Narrative Lock Protocol
  - IsNarrativeLocked() 每帧查询守卫
  - 冻结期间不更新 D、不更新 State、不触发 Delegate

## Control Manifest Rules
- S01 订阅 S02 的 OnTargetAlertStateChanged 事件
- S01 每帧查询 S03 的 IsNarrativeLocked() 接口
- S01 不直接持有 S02 组件引用（通过接口查询）

## Description
实现 S01 与 S02/S06/S03 的完整集成：
1. S02 数据读取集成：
   - 每帧从 S02 获取 TargetWorldPosition, TargetWorldRotation, TargetEyePosition
   - 状态变化时获取 GetCurrentPerceptionParams()（FOV, VisualRange, HearingRadius）
   - 订阅 OnTargetAlertStateChanged → 更新 F_alert 查表值
2. S06 数据读取集成：
   - 从 S06 获取 GetOccupiedCoverPoint().EffectiveOcclusion → 计算 F_cover
   - 从 S06 获取 GetCrowdDensityAtLocation(PlayerPos) → 计算 F_crowd
   - 通过 S06 执行 IsLineOfSightBlocked() → 更新 F_los
3. DetectionFloor 机制（ADR-006）：
   - HandleTargetAlertStateChanged() 事件处理器
   - SUSPICIOUS → DetectionFloor = theta_danger
   - SEARCHING → DetectionFloor = theta_caution
   - ALERT/ROUTINE → DetectionFloor = 0.0
   - 每帧 D_final = max(D_raw, DetectionFloor)
4. NarrativeLock 冻结（ADR-007）：
   - 每帧 Tick 开头检查 IsNarrativeLocked()
   - true → 跳过所有 DetectionLevel 更新和状态机评估
   - false → 正常执行
5. S07 数据读取：PlayerWorldPosition, MovementState → F_move
6. 完整 Tick 流程整合：依次执行 GracePeriod检查→NarrativeLock检查→数据采集→公式计算→状态机评估→Delegate广播

## Acceptance Criteria
- [ ] AC-1: GetCurrentPerceptionParams() ROUTINE 状态返回 FOVHalfAngle=55, VisualRange=1800, HearingRadius=800（AC-09）
- [ ] AC-2: GetCurrentPerceptionParams() ALERT 状态返回正确对应值（AC-09）
- [ ] AC-3: 目标位置更新帧延迟 <= 1 帧（AC-09）
- [ ] AC-4: S02 未初始化时调用接口返回默认安全值不 crash（AC-09）
- [ ] AC-5: S02 进入 SUSPICIOUS 时 S01 DetectionLevel >= theta_danger（ADR-006）
- [ ] AC-6: IsNarrativeLocked=true 时 DetectionLevel 不变化、TrackingState 不转换（X-BLOCK-01）
- [ ] AC-7: IsNarrativeLocked=false 后下一 Tick 恢复正常计算
- [ ] AC-8: 完整场景 DAY 模式 5 分钟无崩溃（所有数据流正常）
- [ ] AC-9: 完整场景 NIGHT 模式 5 分钟无崩溃

## Test Evidence
- **Type**: Integration
- **Path**: tests/integration/stealth-tracking/s02_integration_test.cpp, tests/integration/stealth-tracking/narrative_lock_test.cpp, tests/integration/stealth-tracking/full_tracking_loop_test.cpp

## Dependencies
- Blocked by: S-037（DetectionLevel 公式）, S-038（状态机）, S-039（FOV+LOS）
- Blocked by (Cross-Epic): E-005 S-032（OnTargetAlertStateChanged 事件源）, E-004 S-028（空间查询接口）
- Blocks: S-041（信号广播需要集成正确后才能全面验证）
- Cross-Epic: E-005 S-035（NarrativeLock 信号源）, E-009 InputCamera（PlayerWorldPosition, MovementState）
