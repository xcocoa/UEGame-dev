# S-001: 创建 ObserverCore 模块和 Build.cs

## Meta
- **Epic**: E-001 ObserverCore 共享框架
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: XS
- **Status**: Ready

## GDD Requirements
- 架构文档 Section 7: ObserverCore 模块结构定义（Build.cs 仅依赖 Core, CoreUObject, Engine）
- 架构文档 Section 10 P1: 事件驱动解耦（ObserverCore 不依赖任何游戏模块）

## ADR Guidance
- ADR-004: ObserverCore 是唯一的共享类型定义源，所有游戏模块仅依赖 ObserverCore
- ADR-004 Build.cs 规范: `PublicDependencyModuleNames` 仅包含 `Core`, `CoreUObject`, `Engine`

## Control Manifest Rules
- G-14: ObserverCore 模块的 Build.cs 只允许依赖 Core、CoreUObject、Engine，禁止添加其他模块依赖
- G-16: 各游戏模块禁止相互直接 #include，必须通过 ObserverCore 共享类型
- N-07: 禁止在 ObserverCore 模块中 include 任何游戏模块的头文件

## Description
创建 ObserverCore 模块的目录结构和基础文件，包括：
1. `Source/ObserverCore/ObserverCore.Build.cs` — 模块构建配置，仅依赖 UE4 引擎模块
2. `Source/ObserverCore/Public/ObserverCoreModule.h` — 模块头文件（IModuleInterface boilerplate）
3. `Source/ObserverCore/Private/ObserverCoreModule.cpp` — 模块实现（空实现，仅注册模块）
4. 创建 `Public/Types/` 和 `Public/Interfaces/` 目录结构

这是所有后续 Story 和 Epic 的基础，必须最先完成。

## Acceptance Criteria
- [ ] AC-1: `ObserverCore.Build.cs` 存在且 `PublicDependencyModuleNames` 仅包含 `Core`, `CoreUObject`, `Engine`，无 `PrivateDependencyModuleNames` 中的游戏模块
- [ ] AC-2: `ObserverCoreModule.h` 声明了 `FObserverCoreModule : public IModuleInterface`，包含 `StartupModule()` 和 `ShutdownModule()` 空实现
- [ ] AC-3: `ObserverCoreModule.cpp` 使用 `IMPLEMENT_MODULE(FObserverCoreModule, ObserverCore)` 注册模块
- [ ] AC-4: 目录结构包含 `Public/Types/`、`Public/Interfaces/`、`Private/` 三个子目录
- [ ] AC-5: ObserverCore 模块可独立编译通过（无编译错误、无链接错误）

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/observer-core/test_module_compilation.cpp

## Dependencies
- Blocked by: 无（这是所有 Story 的起点）
- Blocks: S-002, S-003, S-004, S-005
