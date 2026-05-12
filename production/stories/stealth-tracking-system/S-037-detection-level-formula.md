# S-037: DetectionLevel 核心公式 (7 因子乘法)

## Meta
- **Epic**: E-006 潜行跟踪系统
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: L
- **Status**: Ready

## GDD Requirements
- GDD S01 Section 4.1: 变量总表（D, ΔD, Δt, d, θ_actual, R_base, R_recovery, F_distance, F_fov, F_los, F_move, F_alert, F_cover, F_crowd）
- GDD S01 Section 4.2: 主公式 — DetectionDelta_rise = R_base × F_distance × F_move × F_alert × F_cover × F_crowd
- GDD S01 Section 4.3: F_distance 距离感知因子（4 区间分段函数）
- GDD S01 Section 4.6: F_move 移动方式因子（IDLE=0.7, WALK=1.0, RUN=1.8, CROUCH=0.5, COVER=0.2）
- GDD S01 Section 4.7: F_alert 目标警觉倍率（ROUTINE=1.0, SUSPICIOUS=1.5, SEARCHING=2.0, ALERT=2.5）
- GDD S01 Section 4.8: F_cover = 1.0 - S06.EffectiveOcclusion
- GDD S01 Section 4.9: F_crowd 人群干扰因子（含奔跑减益）
- GDD S01 Section 4.2: 帧时间钳制（MaxDetectionDeltaTime=0.1s）
- GDD S01 AC-01: F_distance 公式正确性
- GDD S01 AC-04: DetectionDelta 计算值符合公式期望
- GDD S01 AC-05: 帧时间钳制防卡顿
- GDD S01 AC-06: F_crowd 公式正确性
- TR-ID: 无直接

## ADR Guidance
- ADR-003: 所有因子参数存储在 UStealthTrackingConfig DataAsset 中
- ADR-006: DetectionFloor 注入机制（D_final = max(D_raw, DetectionFloor)）

## Control Manifest Rules
- DetectionCalculator 应为独立纯数学类，方便单元测试
- 禁止将任何数值硬编码到 C++ 常量中

## Description
实现 DetectionLevel 核心计算引擎（DetectionCalculator 类）：
1. F_distance 计算函数：4 区间分段（0~D_proximity: K_proximity, D_proximity~D_optimal_max: 1.0, D_optimal_max~D_max: 线性衰减, >D_max: 0.0）
2. F_move 查表函数：根据 MovementState 从 DataAsset 读取对应系数
3. F_alert 查表函数：根据 TargetAIState 从 DataAsset 读取对应倍率
4. F_cover 计算：1.0 - S06.EffectiveOcclusion（含 CoverTransitionTime 平滑插值）
5. F_crowd 计算：1.0 - (rho_crowd × K_crowd_max)，Clamp 到 [K_crowd_min, 1.0]
6. F_crowd 奔跑减益：RUN 时 Lerp(F_crowd, 1.0, CrowdRunPenalty)
7. 主公式组合：DetectionDelta_rise = R_base × F_distance × F_move × F_alert × F_cover × F_crowd
8. 衰减路径：D_new = D_old - R_recovery × Δt
9. 帧时间钳制：Δt_effective = Min(RawDeltaTime, MaxDetectionDeltaTime)
10. DetectionFloor 注入：D_final = max(D_raw, DetectionFloor)（ADR-006）
11. MissionStartGracePeriod (2.0s)：豁免期内 D 强制为 0

## Acceptance Criteria
- [ ] AC-1: d=0.5m → F_distance=3.0; d=5m → F_distance=1.0; d=13m → F_distance=0.5; d=18m → F_distance=0.0（AC-01）
- [ ] AC-2: 标准跟踪(all=1.0) DetectionDelta=0.30/s（AC-04 场景 1）
- [ ] AC-3: 奔跑+高警觉+近身 DetectionDelta=4.05/s（AC-04 场景 2）
- [ ] AC-4: 极密集人群+步行 DetectionDelta=0.09/s（AC-04 场景 3）
- [ ] AC-5: LOS 遮断时衰减率=-0.15/s（AC-04 场景 4）
- [ ] AC-6: 卡顿帧(RawDelta=1.0s) 实际增量被钳制到 MaxDetectionDeltaTime×rate（AC-05）
- [ ] AC-7: rho=0.0 → F_crowd=1.0; rho=0.5+WALK → F_crowd=0.65; rho=1.0+WALK → F_crowd=0.30; rho=1.0+RUN → F_crowd=0.65（AC-06）
- [ ] AC-8: MissionStartGracePeriod 内 D 强制为 0（AC-11）
- [ ] AC-9: DetectionFloor 注入后 D >= DetectionFloor
- [ ] AC-10: CoverTransitionTime 内 F_cover 平滑变化（无单帧跳变）

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/stealth-tracking/distance_factor_test.cpp, tests/unit/stealth-tracking/detection_rate_test.cpp, tests/unit/stealth-tracking/crowd_factor_test.cpp, tests/unit/stealth-tracking/delta_clamp_test.cpp, tests/unit/stealth-tracking/grace_period_test.cpp

## Dependencies
- Blocked by: S-036（UStealthTrackingSubsystem + UStealthTrackingConfig 骨架）
- Blocks: S-038（状态机需要 DetectionLevel 驱动转换）, S-040（集成需要公式正确）
- Cross-Epic: E-004 S-024/S-025（F_cover 读取 EffectiveOcclusion, F_crowd 读取 rho_crowd）; E-005 S-032（F_alert 读取 TargetAIState）
