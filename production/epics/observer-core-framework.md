# Epic: ObserverCore 共享框架

## Epic ID
E-001

## Module
ObserverCore (共享类型模块)

## GDD Source
- `docs/architecture/architecture.md` Section 7 (UE4 Module Structure)
- `design/gdd/systems-index.md` (全系统共享类型定义)

## Governing ADRs
- **ADR-001**: GameInstanceSubsystem Pattern -- 定义子系统发现模式
- **ADR-002**: Event Bus Dynamic Multicast Delegates -- 所有 Delegate 声明在 ObserverCore
- **ADR-003**: DataAsset-Driven Configuration -- DataAsset 字段类型引用 ObserverCore 类型
- **ADR-004**: Shared Enum/Struct Module (ObserverCore) -- **直接定义此 Epic 的核心内容**
- **ADR-005**: Initialization Order Contract -- PostInit 函数使用 ObserverCore 类型

## Scope

### 包含
- ObserverCore 模块创建（Build.cs, Module boilerplate）
- `ObserverEnums.h`: 所有共享枚举（ETrackingState, ETargetAIState, EChapterState, ENarrativeNodeType, EGameMacroState, ERunResult, ETimeOfDay, ECoverType, EMovementState, EScreenState, ERatingGrade, EMissionFailReason）
- `ObserverStructs.h`: 所有共享结构体（FSuspicionEventData, FTargetPerceptionParams, FTargetIndicatorData, FRunConfig, FLobbyMenuData, FUnlockData, FCoverPointData, FWaypointData, FRatingData, FProgressSaveData, FNarrativeSaveData）
- `ObserverDelegates.h`: 所有跨系统 Delegate 签名（25+ 个声明）
- `ISaveDataProvider.h`: Save/Load 数据提供者接口
- `UObserverGameInstance` 类创建（Override Init(), PostInitSystems() 框架）
- 全局辅助函数模板 `GetObserverSubsystem<T>()`
- `GetUrbanLevelManager()` 辅助函数

### 不包含
- 各系统子系统的具体实现（属于各自 Epic）
- DataAsset C++ 类定义（属于各系统 Epic）
- 任何游戏逻辑代码
- Blueprint 资产创建
- 内容数据文件

## Dependencies
- 无前置 Epic 依赖（这是所有其他 Epic 的基础）

## MVP Required
是 -- ObserverCore 是所有系统模块编译的前提

## Estimated Effort
**M** (Medium)
- 纯类型定义模块，无游戏逻辑
- 约 3-5 天：创建模块结构 + 编写所有枚举/结构体/委托声明 + UObserverGameInstance 框架
- 主要工作量在确保类型定义完整正确

## Untraced Requirements
- OQ-07 (Open Question): `entities.yaml` 为空，TR/formula 值不可交叉检查 -- 建议在此 Epic 中填充 entities.yaml 作为类型注册表
- 架构文档未明确定义 `FOnNarrativeLockChanged` Delegate 的签名（ADR-007 中提及但未在 ADR-004 的声明列表中包含）
