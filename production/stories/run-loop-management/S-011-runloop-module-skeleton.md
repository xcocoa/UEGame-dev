# S-011: RunLoop 模块骨架 + URunLoopSubsystem

## Meta
- **Epic**: E-003 Run Loop Management
- **Type**: Logic
- **Priority**: P0
- **Effort**: S
- **Status**: Ready

## GDD Requirements
- TR-S05-007: 实现为 UGameInstanceSubsystem（跨关卡持久存在）
- TR-S05-008: 所有调参参数在 DataAsset (BP_RunLoopManagerConfig)

## ADR Guidance
- ADR-001: S05 实现为 UGameInstanceSubsystem，通过 GetGameInstance()->GetSubsystem<T>() 发现
- ADR-003: URunLoopConfig DataAsset 定义，三级回退加载（指定路径 → 默认路径 → CDO）
- ADR-004: 所有共享类型（EGameMacroState, ERunResult, EChapterState, FRunConfig 等）定义在 ObserverCore 模块
- ADR-005: S05 PostInit 为初始化序列 Step 2（S11 之后，S03 之前）

## Control Manifest Rules
- G-01: 使用 GetGameInstance()->GetSubsystem<T>() 模式
- G-02: 禁止缓存指向其他子系统的成员指针
- G-09: 所有可调数值存储在 UDataAsset 子类中
- G-10: DataAsset 命名格式 DA_[System]_[Variant]
- G-13: 共享类型放在 ObserverCore 模块
- G-16: 游戏模块禁止相互直接 #include
- S05-01: PostInit 接收来自 S11 的 FProgressSaveData
- S05-04: 实现为 UGameInstanceSubsystem
- N-01: 禁止缓存指向其他子系统的指针
- N-02: 禁止在 Initialize() 阶段访问其他子系统

## Description
创建 RunLoop 模块的基础代码结构，包括：
1. `RunLoop.Build.cs` 模块定义文件（仅依赖 ObserverCore + Engine）
2. `URunLoopManagerSubsystem` 类声明（继承 UGameInstanceSubsystem）
3. `URunLoopConfig` DataAsset 类声明（含所有 Tuning Knobs UPROPERTY）
4. Initialize() / Deinitialize() 基本生命周期
5. PostInit(const FProgressSaveData&) 签名（接收存档数据）
6. DataAsset 三级回退加载逻辑
7. 辅助模板函数 GetObserverSubsystem<T>() 若尚未存在则在 ObserverCore 中添加

此 Story 不实现任何业务逻辑，仅搭建编译通过的模块骨架。

## Acceptance Criteria
- [ ] AC-1: RunLoop 模块可独立编译，Build.cs 仅依赖 ObserverCore, Core, CoreUObject, Engine
- [ ] AC-2: URunLoopManagerSubsystem 在 GameInstance 初始化时被引擎自动创建（PIE 模式验证日志输出）
- [ ] AC-3: URunLoopConfig DataAsset 包含 GDD §7 中全部 8 个 Tuning Knobs（每个带 Category, ClampMin/Max, ToolTip）
- [ ] AC-4: PostInit(const FProgressSaveData&) 签名存在且可被外部调用（编译通过即可，内部为空实现）
- [ ] AC-5: DataAsset 加载使用三级回退：指定路径 → 默认路径 → CDO + Error 日志

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/run-loop/runloop_subsystem_lifecycle_test.cpp

## Dependencies
- Blocked by: E-001 (ObserverCore 模块须先建立共享类型)
- Blocks: S-012, S-013, S-014, S-015, S-016
