# S-039: LOS 射线检测 + FOV 锥体

## Meta
- **Epic**: E-006 潜行跟踪系统
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- GDD S01 Section 3.3: 视野锥判断（FOV Check）— 水平 theta_fov=90deg, 垂直 theta_fov_vertical=60deg
- GDD S01 Section 3.4: 视线检测（LOS Ray Cast）— LineTraceSingleByChannel, 0.1s 间隔, 缓存
- GDD S01 Section 4.4: F_fov 公式（二值：0 或 1）
- GDD S01 Section 4.5: F_los 公式（二值：0 或 1）
- GDD S01 Section 3.4: 遮挡类型一览（实墙=完全遮挡, 矮墙+站立=不遮挡, 玻璃=不遮挡, 路人NPC=忽略）
- GDD S01 Section 4.11: 外围察觉公式（近身+奔跑+FOV外的随机检测）
- GDD S01 EC-01: 目标快速转身（F_fov 基于当前帧朝向）
- GDD S01 AC-02: F_fov 正确性
- TR-ID: 无直接

## ADR Guidance
- ADR-005: S01 通过 S06 的 IsLineOfSightBlocked() 执行射线检测（0.1s 间隔调用）

## Control Manifest Rules
- LOS 射线通过 S06 AUrbanLevelManager 接口调用
- 射线忽略目标 Actor + 所有路人 NPC + Trigger Volume
- LOS 结果帧间缓存，0.1s 更新一次

## Description
实现 FOV 和 LOS 检测逻辑：
1. F_fov 计算函数：
   - theta_actual = arccos(dot(T_forward, normalize(P_pos - T_eye_pos)))
   - 水平角判断：theta_actual <= theta_fov/2
   - 垂直角判断：|vertical_angle| <= theta_fov_vertical/2
   - 距离判断：d <= D_max
   - 三条件同时满足 → F_fov=1，否则 F_fov=0
2. F_los 计算/缓存逻辑：
   - LOS_CheckInterval Timer（0.1s）
   - 调用 S06.IsLineOfSightBlocked(TargetEyePos, PlayerChestPos)
   - 缓存结果：bLOSBlocked
   - 帧间使用缓存值
3. 外围察觉逻辑（Section 4.11）：
   - 条件：F_fov=0 且 d<D_proximity 且 MovementState=RUN
   - 每秒执行一次随机检测：P_check = P_peripheral_base × (1-d/D_proximity) × F_alert
   - 触发时：D += R_peripheral_burst，广播 OnSuspicionEvent(PERIPHERAL_NOTICE)
4. 获取目标数据：TargetEyePosition, TargetForwardVector 从 S02 接口读取

## Acceptance Criteria
- [ ] AC-1: 正前方(theta=0) d=10m → F_fov=1（AC-02）
- [ ] AC-2: 视锥边界内(theta=44) d=10m → F_fov=1（AC-02）
- [ ] AC-3: 视锥边界外(theta=46) d=10m → F_fov=0（AC-02）
- [ ] AC-4: 正后方(theta=180) d=5m → F_fov=0（AC-02）
- [ ] AC-5: FOV 内但超 D_max(d=20m) → F_fov=0（AC-02）
- [ ] AC-6: 实墙遮挡时 F_los=0（射线命中）
- [ ] AC-7: 空旷视线时 F_los=1（射线畅通）
- [ ] AC-8: LOS 检测以 0.1s 间隔执行（非每帧）
- [ ] AC-9: 外围察觉：FOV外+近身+奔跑时有概率产生 Detection 突增
- [ ] AC-10: 目标转身后 F_fov 基于新朝向立即生效（EC-01）

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/stealth-tracking/fov_check_test.cpp, tests/unit/stealth-tracking/los_cache_test.cpp, tests/unit/stealth-tracking/peripheral_detection_test.cpp

## Dependencies
- Blocked by: S-036（UStealthTrackingSubsystem 骨架）, S-037（F_fov 和 F_los 是主公式的门控因子）
- Blocks: S-040（完整集成需要 FOV+LOS 正确工作）
- Cross-Epic: E-004 S-028（IsLineOfSightBlocked 接口）; E-005 S-029（GetTargetEyePosition/GetTargetWorldRotation 接口）
