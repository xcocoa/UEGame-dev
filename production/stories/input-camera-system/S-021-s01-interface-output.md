# S-021: S01 接口输出 (PlayerPosition + MovementState)

## Meta
- **Epic**: E-009 Input & Camera System
- **Type**: Integration
- **Priority**: P0
- **Effort**: S
- **Status**: Ready

## GDD Requirements
- TR-S07-001: 5 状态移动系统输出 EMovementState
- TR-S07-002: 向 S01 每帧暴露 PlayerWorldPosition 和 MovementState

## ADR Guidance
- ADR-002: OnMovementStateChanged Delegate 订阅模式
- ADR-004: EMovementState 枚举在 ObserverCore 中定义，S01 通过该共享类型查表 F_move

## Control Manifest Rules
- G-01: S01 通过 GetGameInstance()->GetSubsystem<T>() 发现 S07（或通过 World 获取 PlayerCharacter）
- G-05: OnMovementStateChanged 通过事件总线广播
- G-13: EMovementState 在 ObserverCore 中定义
- G-16: S01 模块不直接 #include S07 头文件
- F-04: S07 (Foundation) 不依赖 S01 (Core)，单向输出

## Description
验证并最终确认 S07 向 S01 输出的核心接口合同：

### 接口实现验证
1. `GetPlayerRootPosition()` — 返回 ACharacter::GetActorLocation()（角色根部/脚底坐标）
2. `GetPlayerChestPosition()` — 返回胸部骨骼 Socket 位置（或根部 + Z 偏移）
   - 站立时 ChestPos.Z - RootPos.Z ≈ 120cm
   - 蹲伏时 ChestPos.Z - RootPos.Z ≈ 80cm
3. `GetMovementState()` — 返回当前 EMovementState 枚举值
4. `OnMovementStateChanged(Old, New)` — 每次有效转换广播
5. `GetDodgeCooldownRemaining()` — 返回闪躲冷却剩余秒数
6. `HasCandidateCoverPoint()` — 返回是否有可附着的隐蔽点
7. `OnDodgeTriggered` — 闪躲触发事件

### S01 消费场景验证
8. S01 每帧可通过 World 获取 AObserverPlayerCharacter 并调用接口
9. 验证 EMovementState -> F_move 映射一致性（S01 GDD §4.5 的查表值）:
   - MS_IDLE = 0.7, MS_WALK = 1.0, MS_RUN = 1.8, MS_CROUCH = 0.5, MS_COVER = 0.2
10. S09 订阅 OnMovementStateChanged 和 OnDodgeTriggered 的通道验证

### UI 输入阻断接口（GDD §3.7）
11. 订阅 S08 的 OnUIStateChanged(bIsOpen) 事件
12. bIsOpen=true 时：所有移动/相机 Axis 归零，Action 忽略
13. bIsOpen=false 时：恢复正常输入处理
14. COVER 状态在 UI 期间保持（不因无输入退出）

### 初始值安全（GDD EC-12）
15. BeginPlay 第一帧 GetPlayerRootPosition() 返回有效出生点（非零向量）
16. GetMovementState() 默认 MS_IDLE

## Acceptance Criteria
- [ ] AC-1: GetPlayerRootPosition() 在角色静止时每帧变化 < 0.1cm
- [ ] AC-2: GetPlayerChestPosition().Z > GetPlayerRootPosition().Z（始终在根部之上）
- [ ] AC-3: 站立时胸部高度偏移 ≈ 120cm（±10cm）；蹲伏时 ≈ 80cm（±10cm）
- [ ] AC-4: 角色移动 1 秒（WALK, 220cm/s）后 GetPlayerRootPosition() 位移约 220cm（±5cm）
- [ ] AC-5: S01 调用 GetMovementState() 获得的枚举值与 F_move 查表完全一致（5 种状态全部验证）
- [ ] AC-6: S08 广播 OnUIStateChanged(true) 后，角色移动输入被完全屏蔽
- [ ] AC-7: UI 关闭后 COVER 状态保持（不退出隐蔽点）
- [ ] AC-8: BeginPlay 首帧 GetPlayerRootPosition() 返回非零有效坐标
- [ ] AC-9: OnMovementStateChanged 事件 S01 和 S09 均可正常订阅接收

## Test Evidence
- **Type**: Integration
- **Path**: tests/integration/input/movement_state_s01_interface_test.cpp

## Dependencies
- Blocked by: S-018 (MovementState 实现), S-019 (相机 Transform), S-020 (Cover/Dodge 完整)
- Blocks: 无（E-009 终端 Story，下游为 E-006 潜行跟踪系统集成）
