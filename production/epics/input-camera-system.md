# Epic: 输入与相机系统 (Input & Camera System)

## Epic ID
E-009

## Module
InputCamera (S07)

## GDD Source
- `design/gdd/input-camera-system.md`

## Governing ADRs
- **ADR-001**: GameInstanceSubsystem Pattern -- S07 实现为 ACharacter（`AObserverPlayerCharacter`）+ APlayerController（`AObserverPlayerController`），非 Subsystem
- **ADR-002**: Event Bus -- OnMovementStateChanged, OnDodgeTriggered Delegate; 订阅 S08 OnUIStateChanged
- **ADR-003**: DataAsset Configuration -- UInputCameraConfig DataAsset
- **ADR-004**: ObserverCore Shared Types -- EMovementState

## Scope

### 包含
- `AObserverPlayerCharacter` 实现（ACharacter 子类）:
  - UCharacterMovementComponent 配置
  - 5 状态移动系统（IDLE/WALK/RUN/CROUCH/COVER）
  - 状态转换规则（Sprint blocked in CROUCH/COVER; CoverAttach blocked in RUN）
  - GetPlayerRootPosition() / GetPlayerChestPosition() 接口
  - GetMovementState() 接口
  - OnMovementStateChanged Delegate
- `AObserverPlayerController` 实现:
  - UE4 传统 Input System（Axis/Action Mappings）
  - 键鼠 + 基础手柄支持
  - UI 输入阻断: OnUIStateChanged(true) 清零所有输入
- Dodge 系统:
  - 150cm 位移, 0.4s 持续, 1.5s 冷却
  - 不改变 MovementState
  - GetDodgeCooldownRemaining() 接口
  - OnDodgeTriggered Delegate
  - DodgeHandler 组件
- Cover 系统:
  - 自动附着到最近 CoverPoint（查询 S06）
  - HasCandidateCoverPoint() 接口
  - CoverAttachmentHandler 组件
- Camera 系统:
  - USpringArmComponent + UCameraComponent
  - 非对称缩放: retract 600cm/s, extend 200cm/s, min 50cm
  - FOV: 80deg 正常, 90deg 奔跑, Lerp speed 4.0/s
  - LookBehind: 180deg flip in 0.2s, 移动继续, 相机输入阻断
- UInputCameraConfig DataAsset 定义（SprintSpeed, DodgeDuration, SpringArmLength 等 ~20 参数）
- GetPlayerRootPosition() / GetPlayerChestPosition() / GetMovementState() -- S01 轮询接口

### 不包含
- Enhanced Input System（UE5 迁移后考虑）
- 触屏输入适配（移动端阶段）
- 运动控制器/VR 支持
- 高级相机碰撞穿墙解决方案
- 玩家角色动画状态机（属于 Art/Animation Epic，此处仅处理输入驱动）

## Dependencies
- **E-001** (ObserverCore): EMovementState 类型 + Delegate
- **E-004** (Urban Environment): S06 提供碰撞检测 + GetNearestCandidateCoverPoint()

## MVP Required
是 -- Foundation 层系统，玩家移动和相机是一切交互的基础

## Estimated Effort
**M** (Medium)
- 约 5-7 天
- Character + Controller 基础设置
- 5 状态移动系统（含转换规则）
- Dodge 机制
- Cover 附着系统
- SpringArm 相机（含非对称缩放和 FOV Lerp）
- LookBehind 功能
- 输入映射配置
- DataAsset 参数化

## Untraced Requirements
- 玩家角色的物理尺寸/碰撞体规格：GDD 提到 UCharacterMovementComponent 但未明确胶囊体半径/高度
- 斜坡/台阶行走行为：UE4 默认的 StepHeight 和 MaxWalkableAngle 是否需要自定义
- Camera shake/屏幕抖动效果：紧张时刻是否需要微振反馈（GDD 未提及但常见于潜行游戏）
- 相机与遮挡物的透明化处理：当相机缩回时墙壁等物体的处理策略
