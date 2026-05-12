# S-018: 5 态移动状态机 (IDLE/WALK/RUN/CROUCH/COVER)

## Meta
- **Epic**: E-009 Input & Camera System
- **Type**: Logic
- **Priority**: P0
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- TR-S07-001: 5 状态移动: IDLE/WALK/RUN/CROUCH/COVER，定义明确转换规则
- TR-S07-003: Sprint 在 CROUCH/COVER 中被阻断; CoverAttach 在 RUN 中被阻断

## ADR Guidance
- ADR-002: OnMovementStateChanged(OldState, NewState) Delegate，S01/S09 订阅
- ADR-004: EMovementState 枚举在 ObserverCore 中定义

## Control Manifest Rules
- G-05: OnMovementStateChanged 通过事件总线广播
- G-06: Delegate 命名 FOnMovementStateChanged
- G-09: 移动速度/加速度来自 UInputCameraConfig DataAsset
- S07-01: 每帧预算不超过 0.5ms
- S07-02: 输入映射配置来自 DataAsset
- F-04: Foundation 层不反向依赖 Core 层

## Description
在 AObserverPlayerCharacter 中实现完整的 5 态移动状态机：

### 状态定义与转换规则（GDD §3.2）
1. IDLE: 静止，无移动输入
2. WALK: 正常步行，有方向输入
3. RUN: 奔跑，Sprint + 方向输入同时满足
4. CROUCH: 蹲伏移动，Toggle 切换
5. COVER: 贴墙附着（本 Story 仅处理状态入口/出口，附着逻辑在 S-020）

### 转换守卫条件
- IDLE -> WALK: 任意方向输入
- WALK -> IDLE: 输入归零持续 >= IdleInputDelay (0.1s)
- WALK -> RUN: Sprint 按住 + 方向输入
- RUN -> WALK: 松开 Sprint
- WALK <-> CROUCH: Crouch Toggle (含 CrouchToggleCooldown 0.15s 防抖)
- CROUCH + Sprint: 忽略（不进入 RUN）
- COVER + Sprint: 忽略（不进入 RUN）
- RUN + CoverAttach: 忽略（不进入 COVER）

### 移动物理参数（GDD §3.3）
- 每状态配置：TargetSpeed, Acceleration, Deceleration, TurningRate
- 通过 UCharacterMovementComponent 设置 MaxWalkSpeed/MaxAcceleration 等属性
- 状态切换时平滑过渡（引擎内置加速/减速机制）

### 事件广播
- OnMovementStateChanged(OldState, NewState): 每次有效转换广播一次
- 不变化时不广播（防止噪音事件）
- OldState != NewState 不变量

### GetMovementState() 接口
- 返回当前 EMovementState 枚举值
- 默认值 MS_IDLE（BeginPlay 后立即有效）

## Acceptance Criteria
- [ ] AC-1: 游戏启动后 GetMovementState() 返回 MS_IDLE
- [ ] AC-2: 按 W 后 0~1 帧内状态切换为 MS_WALK
- [ ] AC-3: 松开 W 等待 0.1s 后状态回 MS_IDLE；松开 0.05s 不切换
- [ ] AC-4: W + Shift 后状态为 MS_RUN；松开 Shift 回到 MS_WALK
- [ ] AC-5: 按 C (Crouch Toggle) 从 WALK 切换为 CROUCH；再按 C 回到 WALK
- [ ] AC-6: CROUCH 状态下按 Shift 无反应（保持 CROUCH）
- [ ] AC-7: RUN 状态下按 E (CoverAttach) 无反应（保持 RUN）
- [ ] AC-8: 每次有效状态转换时 OnMovementStateChanged 广播一次，Payload 中 OldState != NewState
- [ ] AC-9: 各状态下角色移动速度与 DataAsset 配置一致（WALK=220, RUN=480, CROUCH=140 cm/s, ±5%）
- [ ] AC-10: Crouch Toggle 0.15s 防抖生效：快速双击 C 只切换一次

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/input/movement_state_machine_test.cpp

## Dependencies
- Blocked by: S-017 (InputCamera 模块骨架)
- Blocks: S-019 (相机系统需要知道 MovementState), S-020 (Cover 附着需状态机支持), S-021 (接口输出)
