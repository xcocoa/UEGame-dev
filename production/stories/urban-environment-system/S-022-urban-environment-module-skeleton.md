# S-022: UrbanEnvironment 模块骨架 + AUrbanLevelManager

## Meta
- **Epic**: E-004 城市环境系统
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: S
- **Status**: Ready

## GDD Requirements
- GDD S06 Section 3.7: AUrbanLevelManager 单例 Actor 职责定义
- GDD S06 附录 B: 系统状态索引（CoverPointRegistry, WaypointRegistry 等 TMap 容器）
- TR-ID: 无直接对应（模块基础设施）

## ADR Guidance
- ADR-001: S06 作为 AActor 单例（AUrbanLevelManager），非 Subsystem；BeginPlay 注册到 S05
- ADR-003: DataAsset Configuration — UCoverSystemConfig, UCrowdConfig, UTimeOfDayConfig 定义
- ADR-004: ObserverCore 共享类型 — ETimeOfDay, ECoverType, FCoverPointData, FWaypointData
- ADR-005: S06 在关卡 BeginPlay 中初始化，通过 OnEnvironmentReady 通知 S02

## Control Manifest Rules
- G-14: UrbanEnvironment 模块的 Build.cs 依赖 ObserverCore + NavigationSystem
- G-16: 禁止 UrbanEnvironment 直接 include AIBehavior 或 StealthSystem 头文件

## Description
创建 UrbanEnvironment 模块的基础架构：
1. `Source/UrbanEnvironment/UrbanEnvironment.Build.cs` — 模块构建配置
2. `AUrbanLevelManager` Actor 类骨架 — 包含空的注册表容器（TMap/TArray）
3. 三个 DataAsset 类的空壳定义：UCoverSystemConfig、UCrowdConfig、UTimeOfDayConfig
4. OnEnvironmentReady Delegate 声明
5. BeginPlay 初始化流程骨架（读取 RunConfig.TimeOfDay）
6. 模块 Public/Private 目录结构

## Acceptance Criteria
- [ ] AC-1: `UrbanEnvironment.Build.cs` 存在，`PublicDependencyModuleNames` 包含 `ObserverCore`, `NavigationSystem`, `Core`, `CoreUObject`, `Engine`
- [ ] AC-2: `AUrbanLevelManager` 类编译通过，包含空的 `TMap<uint32, ACoverPointActor*> CoverPointRegistry` 等注册表声明
- [ ] AC-3: UCoverSystemConfig、UCrowdConfig、UTimeOfDayConfig 三个 UDataAsset 子类存在，包含 GDD Section 7 中列出的所有 UPROPERTY 字段（可暂用默认值）
- [ ] AC-4: OnEnvironmentReady Delegate 声明在 AUrbanLevelManager 头文件中
- [ ] AC-5: BeginPlay 中调用占位的 InitializeEnvironment() 函数（内部为空，后续 Story 填充）
- [ ] AC-6: 模块可独立编译通过，无编译错误

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/urban-environment/test_module_compilation.cpp

## Dependencies
- Blocked by: E-001 ObserverCore（共享类型 ETimeOfDay, FCoverPointData 等）, E-003 RunLoop（CurrentRunConfig）
- Blocks: S-023, S-024, S-025, S-026, S-027, S-028
