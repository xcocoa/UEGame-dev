# S-005: 实现 UObserverGameInstance 和 PostInitSystems()

## Meta
- **Epic**: E-001 ObserverCore 共享框架
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- 架构文档 Section 5.4: 初始化序列定义（Phase 1 引擎自动 + Phase 2 手动有序）
- TR-S05-007: RunLoopManagerSubsystem 实现为 UGameInstanceSubsystem
- TR-S11-005: 崩溃恢复 via bRunInProgress 标志（PostInit Step 1 检测）

## ADR Guidance
- ADR-001: 所有跨关卡持久化系统使用 UGameInstanceSubsystem；统一发现模式 GetGameInstance()->GetSubsystem<T>()
- ADR-001: 禁止缓存跨子系统指针；提供辅助模板 GetObserverSubsystem<T>()
- ADR-005: 两阶段初始化 -- Phase 1 仅分配内存，Phase 2 (PostInitSystems) 按固定顺序逐一触发
- ADR-005: PostInit 顺序：S11 -> S05 -> S03 -> S10 -> S01 -> S08

## Control Manifest Rules
- G-01: 必须使用 GetGameInstance()->GetSubsystem<T>() 发现子系统
- G-02: 禁止缓存指向其他子系统的成员指针
- G-03: 使用 GetObserverSubsystem<T>(WorldContextObject) 辅助模板
- G-04: S06 通过 GetActorOfClass 发现（提供 GetUrbanLevelManager 辅助函数）
- GR-05: Phase 1 (Initialize()) 中禁止访问其他子系统
- GR-13: 新 GameInstanceSubsystem 必须注册到 PostInitSystems() 中
- N-01: 禁止缓存指向其他子系统的指针
- N-02: 禁止在 Initialize() 阶段访问其他子系统

## Description
实现 `UObserverGameInstance` 类及相关辅助设施：

### 1. UObserverGameInstance 类
- 继承 `UGameInstance`
- Override `Init()` -- 调用 Super::Init() 后执行 PostInitSystems()
- 实现 `ValidateSubsystemsCreated()` -- 检查所有必需子系统是否已创建
- 实现 `PostInitSystems()` -- 6 步有序初始化框架（当前为 TODO 占位，各系统在后续 Epic 中实现 PostInit）

### 2. 辅助模板函数
- `GetObserverSubsystem<T>(const UObject* WorldContextObject)` -- 封装子系统发现逻辑
- `GetUrbanLevelManager(const UObject* WorldContextObject)` -- S06 AActor 单例发现
- 统一 nullptr 检查和错误日志

### 3. ISaveDataProvider 接口
- 在 `Source/ObserverCore/Public/Interfaces/ISaveDataProvider.h` 中定义
- 提供 `GetSaveData()` 和 `RestoreSaveData()` 纯虚方法
- 供各系统实现统一的存档数据提供模式

### 4. Project Settings 配置
- 将 GameInstance Class 设置为 UObserverGameInstance

### PostInitSystems() 骨架实现：
```
Step 1: S11->PostInit()              // Save 最先
Step 2: S05->PostInit(SaveData)      // RunLoop 依赖 S11
Step 3: S03->PostInit(SaveData)      // Narrative 依赖 S05
Step 4: S10->PostInit(SaveData)      // Scoring 依赖 S05
Step 5: S01->PostInit()              // Stealth
Step 6: S08->PostInit()              // UI 最后
```

注意：Sprint 1 中 S11 是唯一将实现实际 PostInit 逻辑的系统（E-002），其他系统的 PostInit 在各自 Epic 中实现。此 Story 只建立框架和调用骨架。

## Acceptance Criteria
- [ ] AC-1: UObserverGameInstance 类存在，Override Init() 并调用 PostInitSystems()
- [ ] AC-2: PostInitSystems() 包含 6 步调用骨架（TODO 占位），每步包含计时日志
- [ ] AC-3: ValidateSubsystemsCreated() 检查所有 5 个必需子系统存在性
- [ ] AC-4: GetObserverSubsystem<T>() 模板函数可用，包含 nullptr 检查和日志
- [ ] AC-5: GetUrbanLevelManager() 辅助函数可用（Lobby 地图返回 nullptr 不崩溃）
- [ ] AC-6: ISaveDataProvider 接口定义完整（GetSaveData / RestoreSaveData）
- [ ] AC-7: Project Settings 中 GameInstance 已设为 UObserverGameInstance
- [ ] AC-8: PIE 启动后，PostInitSystems 日志输出可见（即使子系统尚未实现 PostInit）

## Test Evidence
- **Type**: Integration
- **Path**: tests/integration/observer-core/test_game_instance_init.cpp

## Dependencies
- Blocked by: S-001 (模块), S-002 (枚举), S-003 (结构体), S-004 (委托)
- Blocks: S-006 (SaveSystem 需要被 PostInitSystems 调用)
