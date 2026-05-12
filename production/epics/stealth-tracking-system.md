# Epic: 潜行跟踪系统 (Stealth Tracking System)

## Epic ID
E-006

## Module
StealthSystem (S01)

## GDD Source
- `design/gdd/stealth-tracking-system.md`

## Governing ADRs
- **ADR-001**: GameInstanceSubsystem Pattern -- S01 实现为 `UStealthTrackingSubsystem`
- **ADR-002**: Event Bus -- OnDetectionLevelChanged, OnTrackingStateChanged, OnMissionFailed, OnMissionSuccess, OnNearDetection, OnSuspicionEvent Delegate
- **ADR-003**: DataAsset Configuration -- UStealthTrackingConfig DataAsset（所有检测参数）
- **ADR-004**: ObserverCore Shared Types -- ETrackingState, EMissionFailReason, FSuspicionEventData
- **ADR-005**: Initialization Order -- S01 PostInit Step 5（绑定 S03 IsNarrativeLocked）
- **ADR-006**: Dual Detection Sync -- DetectionFloor 注入机制（S02 -> S01）
- **ADR-007**: Narrative Lock Protocol -- NarrativeLocked 期间冻结 DetectionLevel

## Scope

### 包含
- `UStealthTrackingSubsystem` 实现
- DetectionLevel 计算引擎:
  - 距离因子 F_distance（D_proximity=2m, D_optimal_max=8m, D_max=18m, D_lost=35m）
  - FOV 检测（水平 theta_fov=90deg, 垂直 60deg, 从目标 eye bone）
  - LOS 射线检测（LineTraceSingleByChannel, 0.1s 间隔, 缓存）
  - Cover 因子: F_cover = 1.0 - S06.EffectiveOcclusion
  - Crowd 因子: F_crowd = Clamp(1.0 - rho_crowd * K_crowd_max, K_crowd_min, 1.0)
  - DeltaTime clamp 到 MaxDetectionDeltaTime (0.1s)
- 5 状态机:
  - SAFE / CAUTION / DANGER / DETECTED / LOST
  - hysteresis (theta_hyst = 0.05) 防震荡
  - DETECTED 不可逆终态（所有更新停止）
  - LOST 计时器（超时触发 OnMissionFailed TARGET_LOST）
- DetectionFloor 机制（ADR-006）:
  - HandleTargetAlertStateChanged() handler
  - D_final = max(D_raw, DetectionFloor)
- Narrative Lock 冻结（ADR-007）:
  - IsNarrativeLocked() 每帧查询守卫
  - 冻结期间不更新 D, 不更新 State, 不触发 Delegate
- MissionStartGracePeriod (2.0s): D 强制为 0
- Delegate 广播（含阈值过滤 |delta| > 0.005）
- UStealthTrackingConfig DataAsset 定义
- DetectionCalculator（纯数学，可测试独立组件）
- PostInit() 实现
- 多变体 DataAsset（Day/Night 参数切换）

### 不包含
- S12 AbilityStealthModifiers（占位符，Post-MVP）
- 多目标同时检测
- 听觉检测独立通道（S01 仅处理来自 S02 的间接噪声事件）
- 检测回放/可视化工具

## Dependencies
- **E-001** (ObserverCore): 共享类型和 Delegate
- **E-004** (Urban Environment): S06 提供 CoverPoints, CrowdDensity, LOS traces
- **E-005** (Character AI): S02 提供 TargetPosition, TargetRotation, PerceptionParams, AlertStateChanged
- **E-009** (Input & Camera): S07 提供 PlayerWorldPosition, MovementState

## MVP Required
是 -- 游戏核心假设的直接验证系统，"潜行跟踪循环是否有趣"取决于此

## Estimated Effort
**L** (Large)
- 约 8-10 天
- 检测公式实现和调优（多个数学因子组合）
- 5 状态机完整逻辑
- LOS 射线检测 + 缓存优化
- DetectionFloor 同步机制
- NarrativeLock 冻结逻辑
- 大量数值调优和手感迭代
- 单元测试（DetectionCalculator 纯函数测试）

## Untraced Requirements
- OQ-03: 18m-35m "感知盲区" (D-WARN-01) 是否可接受 -- 需要 Playtest 验证，可能需要调整 D_lost
- 角色移动状态对检测率的具体影响系数：GDD 提到 RUN 更易被发现，但具体数学公式中 MovementState 的权重未在 ADR 中固化
- 检测值下降（衰减）的具体曲线：GDD 定义了上升因子，但衰减速率的详细公式可能需要在实现时补充设计
