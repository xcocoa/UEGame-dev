# S-017: InputCamera 模块骨架 + 输入映射

## Meta
- **Epic**: E-009 Input & Camera System
- **Type**: Logic
- **Priority**: P0
- **Effort**: S
- **Status**: Ready

## GDD Requirements
- TR-S07-002: UE4 传统 Input System（非 Enhanced Input），KB/M + 手柄
- TR-S07-009: 所有参数在 UInputCameraConfig DataAsset

## ADR Guidance
- ADR-001: S07 实现为 ACharacter (AObserverPlayerCharacter) + APlayerController (AObserverPlayerController)，非 Subsystem
- ADR-003: UInputCameraConfig DataAsset 定义，三级回退加载
- ADR-004: EMovementState 枚举定义在 ObserverCore 模块

## Control Manifest Rules
- G-09: 所有可调数值存储在 UDataAsset 子类
- G-10: DataAsset 命名 DA_InputCamera_Default
- G-11: 每个 UPROPERTY 含 Category, ClampMin/Max, ToolTip
- G-13: EMovementState 共享类型在 ObserverCore
- G-16: 模块间禁止直接 #include
- S07-02: 输入映射配置来自 DataAsset
- F-03: S07 每帧预算不超过 0.5ms
- F-04: Foundation 层不反向依赖 Core 层

## Description
创建 InputCamera 模块的基础代码结构和输入映射配置：

### 模块骨架
1. `InputCamera.Build.cs` 模块定义（仅依赖 ObserverCore + Engine）
2. `AObserverPlayerCharacter` 类声明（继承 ACharacter）
   - UCharacterMovementComponent（默认配置）
   - USpringArmComponent + UCameraComponent 挂载
3. `AObserverPlayerController` 类声明（继承 APlayerController）
4. `UInputCameraConfig` DataAsset 类（含 GDD §7.1 全部 ~30 个参数定义）

### 输入映射
5. Project Settings 中配置 Axis Mappings（GDD §3.1.1）:
   - MoveForward (W/S + 左摇杆 Y)
   - MoveRight (A/D + 左摇杆 X)
   - CameraYaw (鼠标 X + 右摇杆 X)
   - CameraPitch (鼠标 Y + 右摇杆 Y)
6. Project Settings 中配置 Action Mappings（GDD §3.1.2）:
   - Sprint (Shift / L3)
   - Crouch (C / B)
   - CoverAttach (E / Y)
   - Dodge (Space / A)
   - LookBehind (LAlt / RB)
   - Interact (F / X)
7. AObserverPlayerController 中绑定 Input 到回调函数（空实现骨架）

### DataAsset 加载
8. 三级回退加载逻辑（指定路径 → 默认路径 → CDO + Error 日志）

## Acceptance Criteria
- [ ] AC-1: InputCamera 模块独立编译通过，Build.cs 仅依赖 ObserverCore, Core, CoreUObject, Engine
- [ ] AC-2: PIE 模式下 AObserverPlayerCharacter 可作为默认 Pawn 生成并在场景中存在
- [ ] AC-3: UInputCameraConfig DataAsset 包含 GDD §7.1 全部参数（~30 个 UPROPERTY），均带 Category/Clamp/ToolTip
- [ ] AC-4: Axis Mapping (MoveForward/MoveRight/CameraYaw/CameraPitch) 在 PIE 中可接收到输入值（日志输出验证）
- [ ] AC-5: Action Mapping (Sprint/Crouch/CoverAttach/Dodge/LookBehind/Interact) 按键后触发对应回调（日志输出验证）
- [ ] AC-6: 手柄连接时 Axis/Action 绑定正常工作（手柄测试用例）

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/input/input_mapping_binding_test.cpp

## Dependencies
- Blocked by: E-001 (ObserverCore 模块须先建立 EMovementState)
- Blocks: S-018, S-019, S-020, S-021
