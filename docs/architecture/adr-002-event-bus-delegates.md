# ADR-002: Event Bus -- Dynamic Multicast Delegates

## Status

Accepted

## Date

2026-04-29

## Last Verified

2026-04-29

## Decision Makers

Technical Director (solo review)

## Summary

《观察者协议》的 11 个系统之间存在大量跨系统通信（架构文档依赖矩阵中标记了 30+ 个 Event 连接），需要一种统一的松耦合通信机制来保证低层系统不反向依赖高层系统。本 ADR 确定所有跨系统事件通信使用 UE4 `DECLARE_DYNAMIC_MULTICAST_DELEGATE`，定义 `On[System][Event]` 命名约定和共享结构体 Payload 约定，并强制单向依赖规则（低层不订阅高层事件）。

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Unreal Engine 4.26.2 (Prototype) / Unreal Engine 5.7 (Production) |
| **Domain** | Core |
| **Knowledge Risk** | LOW -- Dynamic Multicast Delegates 是 UE4 核心特性，自 UE4.0 起稳定 |
| **References Consulted** | UE4 API: `DECLARE_DYNAMIC_MULTICAST_DELEGATE`, `FMulticastScriptDelegate`; `docs/architecture/architecture.md` Section 5.2, 10 (P1) |
| **Post-Cutoff APIs Used** | None |
| **Verification Required** | 验证 UE 4.26.2 中 Dynamic Multicast Delegate 的 BlueprintAssignable 在 UMG Widget 中绑定是否正常工作 |

> **Note**: UE5 中 Dynamic Multicast Delegates API 未变化。迁移时无需修改本 ADR 的核心决策。

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | ADR-001（子系统发现模式 -- 订阅者需要知道如何找到发布者来绑定 Delegate） |
| **Enables** | ADR-005（初始化顺序需要定义委托绑定时机）、ADR-006（S01/S02 双检测同步协议基于委托）、ADR-007（叙事锁定协议基于委托） |
| **Blocks** | 所有跨系统通信代码 -- S01 的 OnDetectionLevelChanged、S05 的 OnRunStarted/OnRunEnded 等所有事件 |
| **Ordering Note** | 必须在 ADR-004（ObserverCore 共享类型模块）之前或同时决定，因为共享 Delegate 声明和 Payload 结构体将定义在 ObserverCore 中 |

## Context

### Problem Statement

架构文档的依赖矩阵显示 30+ 个跨系统通信路径，类型包括：
- **Event (E)**: 状态变化通知（如 S01 -> S08 的 DetectionLevel 变化）
- **Callback (C)**: 请求-响应（如 S08 -> S03 的 ChoiceSelected）
- **Query (Q)**: 每帧轮询（如 S01 轮询 S02 的 TargetPosition）

其中 Event 类型占多数且最关键 -- 它们是低层向高层传递信息的唯一通道（架构原则 P1: 低层不引用高层）。如果不统一事件通信模式：
- 开发者可能使用直接函数调用，破坏层次依赖方向
- 不同系统使用不同的通信方式（有的用 Delegate，有的用 Interface），增加认知负担
- Payload 不统一（有的传原始类型，有的传结构体），导致后续扩展困难
- 事件命名混乱，难以从代码中快速理解通信流

### Current State

项目处于 Pre-Production 阶段。架构文档已定义了事件命名约定（`On[Subject][Verb]`）和依赖方向规则，但尚未以 ADR 形式固化为强制执行的编码标准。

### Constraints

- **UE4 限制**: 不支持 C++ 原生 `std::function` 做蓝图绑定；必须使用 UE4 Delegate 宏
- **Blueprint 兼容**: S08 UI Widget 全部用 Blueprint 实现，事件必须对 Blueprint 可见
- **性能**: 检测系统 (S01) 的 `OnDetectionLevelChanged` 每帧触发，Delegate 开销必须可接受
- **调试性**: 必须能在运行时追踪"谁触发了这个事件"和"谁在监听"
- **前向兼容**: 委托声明方式必须在 UE5 中继续有效

### Requirements

- 所有跨系统事件通信使用统一的 Delegate 宏和命名模式
- 低层系统（Foundation/Core）绝不 `#include` 高层系统（Feature/Presentation）的头文件
- 事件 Payload 使用共享结构体，便于在不破坏订阅者签名的情况下扩展字段
- Blueprint 可绑定所有游戏事件
- 单个 Delegate 广播开销 < 0.01ms（考虑每帧最多 3-5 个活跃 Delegate 触发）

## Decision

### 1. 统一使用 DECLARE_DYNAMIC_MULTICAST_DELEGATE

所有跨系统事件通信使用 `DECLARE_DYNAMIC_MULTICAST_DELEGATE` 系列宏声明，并标记为 `UPROPERTY(BlueprintAssignable)`。

**不使用非 Dynamic Delegate 的理由**：
- `DECLARE_MULTICAST_DELEGATE`（非 Dynamic）不支持 Blueprint 绑定
- S08 的 UI Widget 全部是 Blueprint，必须能绑定所有游戏事件
- Dynamic Delegate 的额外开销（FName 查找）在我们的规模下可忽略（< 50 个活跃绑定）

### 2. 命名约定

#### Delegate 类型命名

```
F + On + [System/Subject] + [Event/Verb]
```

示例：
| Delegate 类型名 | 所属系统 | 含义 |
|----------------|---------|------|
| `FOnDetectionLevelChanged` | S01 | 检测等级变化 |
| `FOnTrackingStateChanged` | S01 | 追踪状态枚举变化 |
| `FOnMissionFailed` | S01 | 任务失败（终态） |
| `FOnMissionSuccess` | S01 | 任务成功 |
| `FOnNearDetection` | S01 | 接近检测阈值 |
| `FOnSuspicionEvent` | S01 | 怀疑事件触发 |
| `FOnTargetAlertStateChanged` | S02 | 目标 AI 警报状态变化 |
| `FOnNarrativeTriggerReached` | S02 | 叙事触发点到达 |
| `FOnRunStarted` | S05 | 关卡运行开始 |
| `FOnRunEnded` | S05 | 关卡运行结束 |
| `FOnUnlockTriggered` | S05 | 解锁触发 |
| `FOnDialogueStart` | S03 | 对话开始 |
| `FOnChoiceRequired` | S03 | 需要玩家选择 |
| `FOnChapterUnlocked` | S03 | 章节解锁 |
| `FOnRatingCalculated` | S10 | 评分计算完成 |
| `FOnSaveCorrupted` | S11 | 存档损坏 |
| `FOnTimeOfDaySet` | S06 | 时间段设置 |
| `FOnMovementStateChanged` | S07 | 移动状态变化 |
| `FOnUIStateChanged` | S08 | UI 状态变化 |

#### UPROPERTY 实例命名

```cpp
UPROPERTY(BlueprintAssignable, Category = "Observer|[SystemName]")
FOnDetectionLevelChanged OnDetectionLevelChanged;
```

实例名与类型名相同（去掉 `F` 前缀）。这是 UE4 社区惯例。

#### 禁止的命名

- 不使用 `Event_` 前缀（与 UE4 内部命名冲突）
- 不使用 `Notify` / `Broadcast` 作为名词后缀（这是动词，用于调用侧）
- 不使用系统缩写（`OnS01DetLvlChg` -- 不可读）

### 3. Payload 约定：共享结构体

**规则**: Delegate 参数超过 2 个时，必须使用 `USTRUCT` 打包为 Payload 结构体。

```cpp
// ================================================================
// BAD -- 原始类型参数过多，扩展时破坏所有订阅者签名
// ================================================================
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(
    FOnRunEnded, ERunResult, Result, FName, CharacterID,
    int32, ChapterIndex, float, Duration);

// ================================================================
// GOOD -- 使用共享结构体，扩展字段不破坏签名
// ================================================================
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnRunEnded, ERunResult, Result, const FRunConfig&, Config);
```

**Payload 结构体定义位置**: 全部在 `ObserverCore` 模块的 `ObserverStructs.h` 中声明。

**参数数量规则**:

| 参数数量 | 策略 | 示例 |
|---------|------|------|
| 0 | 无参 Delegate | `FOnNearDetection` |
| 1 | 单参数允许原始类型 | `FOnDetectionLevelChanged(float NewLevel)` |
| 2 | 两参数允许原始类型 | `FOnTrackingStateChanged(ETrackingState Old, ETrackingState New)` |
| 3+ | **必须**打包为 USTRUCT | `FOnSuspicionEvent(const FSuspicionEventData& Data)` |

### 4. 单向依赖规则

```
PRESENTATION (S08, S09)
    |  可以订阅 Feature/Core/Foundation 层事件
    |  不暴露任何被低层订阅的事件（S08.OnUIStateChanged 是例外：S07 订阅它）
    v
FEATURE (S03, S04, S10)
    |  可以订阅 Core/Foundation 层事件
    |  不订阅 Presentation 层事件
    v
CORE (S01, S02, S05)
    |  可以订阅 Foundation 层事件
    |  不订阅 Feature/Presentation 层事件
    v
FOUNDATION (S06, S07, S11)
    |  不订阅任何高层事件
    |  只暴露事件供高层订阅
```

**已知例外（架构文档认可）**:
- S07 (Foundation) 订阅 S08 (Presentation) 的 `OnUIStateChanged` -- 用于 UI 打开时禁用移动输入
- 这是架构文档明确定义的设计决策（Section 4, S07 Consumes），以 Comment 形式标注在代码中

**例外机制: 请求-响应回调 (Callback)**

当高层系统需要向低层系统发送"命令"时（如 S08 UI 发送 RunStartCommand 给 S05），使用直接函数调用，而不是让低层订阅高层事件：

```cpp
// S05 暴露一个接收命令的方法，S08 直接调用
// 这不违反依赖方向 -- S08 持有 S05 的引用（高层引用低层）
void URunLoopManagerSubsystem::RequestRunStart(
    const FString& CharacterID, int32 ChapterIndex);
```

### 5. Delegate 声明位置

所有共享 Delegate 类型在 `ObserverCore` 模块的 `ObserverDelegates.h` 中集中声明：

```cpp
// ObserverCore/Public/Types/ObserverDelegates.h

#pragma once
#include "ObserverEnums.h"
#include "ObserverStructs.h"
#include "ObserverDelegates.generated.h"

// ================================================================
// S01 -- Stealth Tracking Delegates
// ================================================================
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnDetectionLevelChanged, float, NewLevel);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnTrackingStateChanged, ETrackingState, OldState, ETrackingState, NewState);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnMissionFailed, EMissionFailReason, Reason);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnMissionSuccess, FName, TriggerID, float, DetectionLevel);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnNearDetection);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnSuspicionEvent, const FSuspicionEventData&, Data);

// ================================================================
// S02 -- Character AI Delegates
// ================================================================
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnTargetAlertStateChanged, ETargetAIState, NewState);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnNarrativeTriggerReached, FName, TriggerID);

// ================================================================
// S03 -- Branching Narrative Delegates
// ================================================================
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnDialogueStart, const FDialogueData&, Data);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnChoiceRequired, const FChoiceData&, Data);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnChapterUnlocked, const FString&, CharacterID, int32, ChapterIndex);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnChapterCompleted, const FString&, CharacterID, int32, ChapterIndex);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnEndingUnlocked, const FString&, CharacterID, FName, EndingID);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnVoiceLineTrigger, FName, LineID);

// ================================================================
// S05 -- Run Loop Delegates
// ================================================================
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnRunStarted, const FRunConfig&, Config);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnRunEnded, ERunResult, Result, const FRunConfig&, Config);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnUnlockTriggered, const FUnlockData&, Data);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnRunStartFailed, const FString&, ErrorMessage);

// ================================================================
// S06 -- Urban Environment Delegates
// ================================================================
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnTimeOfDaySet, ETimeOfDay, NewTimeOfDay);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPlayerExitMissionBoundary);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMissionBoundaryFailed);

// ================================================================
// S07 -- Input & Camera Delegates
// ================================================================
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnMovementStateChanged, EMovementState, OldState, EMovementState, NewState);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDodgeTriggered);

// ================================================================
// S08 -- UI/HUD Delegates (upward exception: S07 subscribes)
// ================================================================
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnUIStateChanged, bool, bIsUIOpen);

// ================================================================
// S10 -- Scoring Delegates
// ================================================================
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnRatingCalculated, const FRatingData&, Data);

// ================================================================
// S11 -- Save System Delegates
// ================================================================
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSaveCorrupted);
```

### 6. 完整事件注册表

| Delegate | Publisher | Subscribers | Layer Direction | Payload |
|----------|-----------|-------------|-----------------|---------|
| OnDetectionLevelChanged | S01 | S08 | Core -> Presentation | `float NewLevel` |
| OnTrackingStateChanged | S01 | S08, S09 | Core -> Presentation | `ETrackingState Old, New` |
| OnMissionFailed | S01 | S05 | Core -> Core (同层) | `EMissionFailReason Reason` |
| OnMissionSuccess | S01 | S05 | Core -> Core (同层) | `FName TriggerID, float DetectionLevel` |
| OnNearDetection | S01 | S08 | Core -> Presentation | (无参数) |
| OnSuspicionEvent | S01 | S10 | Core -> Feature | `FSuspicionEventData` |
| OnTargetAlertStateChanged | S02 | S08, S09 | Core -> Presentation | `ETargetAIState NewState` |
| OnNarrativeTriggerReached | S02 | S03 | Core -> Feature | `FName TriggerID` |
| OnDialogueStart | S03 | S08 | Feature -> Presentation | `FDialogueData` |
| OnChoiceRequired | S03 | S08 | Feature -> Presentation | `FChoiceData` |
| OnChapterUnlocked | S03 | S05, S08 | Feature -> Core/Presentation | `FString CharID, int32 Chapter` |
| OnChapterCompleted | S03 | S05 | Feature -> Core | `FString CharID, int32 Chapter` |
| OnEndingUnlocked | S03 | S08 | Feature -> Presentation | `FString CharID, FName EndingID` |
| OnVoiceLineTrigger | S03 | S09 | Feature -> Presentation | `FName LineID` |
| OnRunStarted | S05 | S01, S02, S03, S06, S10, S11 | Core -> 全层 | `FRunConfig` |
| OnRunEnded | S05 | S03, S10 | Core -> Feature | `ERunResult, FRunConfig` |
| OnUnlockTriggered | S05 | S04, S08 | Core -> Feature/Presentation | `FUnlockData` |
| OnTimeOfDaySet | S06 | S09 | Foundation -> Presentation | `ETimeOfDay` |
| OnPlayerExitMissionBoundary | S06 | S05 | Foundation -> Core | (无参数) |
| OnMissionBoundaryFailed | S06 | S05 | Foundation -> Core | (无参数) |
| OnMovementStateChanged | S07 | S09 | Foundation -> Presentation | `EMovementState Old, New` |
| OnDodgeTriggered | S07 | S09 | Foundation -> Presentation | (无参数) |
| OnUIStateChanged | S08 | S07 | **Presentation -> Foundation (例外)** | `bool bIsOpen` |
| OnRatingCalculated | S10 | S08 | Feature -> Presentation | `FRatingData` |
| OnSaveCorrupted | S11 | S08 | Foundation -> Presentation | (无参数) |

### Architecture

```
DELEGATE 声明与发现流
=====================

  ObserverCore/Public/Types/
    |
    +-- ObserverDelegates.h       <-- 所有 DECLARE_DYNAMIC_MULTICAST_DELEGATE
    +-- ObserverStructs.h         <-- 所有 payload USTRUCT
    +-- ObserverEnums.h           <-- 所有共享 UENUM
    |
    v
  每个子系统模块依赖 ObserverCore，可使用所有 delegate 类型

  发布者:                          订阅者:
  +------------------+             +------------------+
  | S01 Subsystem    |             | S08 UI Manager   |
  | (owns delegate)  |  Broadcast  | (binds delegate) |
  |                  | ---------> |                  |
  | OnDetectionLevel |             | UpdateMeter()    |
  | Changed          |             |                  |
  +------------------+             +------------------+
         ^
         | AddDynamic() 在 S08 的 NativeConstruct 或
         | BeginPlay 中执行


  MODULE COMPILE DEPENDENCY
  =========================

  ObserverCore          StealthSystem         UIHUD
  +----------------+    +----------------+    +----------------+
  | ObserverEnums  |    | StealthTracking|    | UIHUDManager   |
  | ObserverStructs|<---| Subsystem      |    |                |
  | ObserverDeleg. |    | (fires event)  |    | (binds event)  |
  +----------------+    +----------------+    +----------------+
         ^                                           |
         |                                           |
         +-------------------------------------------+
         (UIHUD depends on ObserverCore, NOT on StealthSystem)

  -> StealthSystem 和 UIHUD 互不依赖
  -> 都只依赖 ObserverCore 的类型定义
```

### Key Interfaces

```cpp
// ================================================================
// 订阅者绑定标准模式 (在 Subsystem::Initialize 或 Actor::BeginPlay 中)
// ================================================================

void UScoringRatingSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // 查找发布者 (通过 ADR-001 定义的发现模式)
    if (UStealthTrackingSubsystem* Stealth =
        GetGameInstance()->GetSubsystem<UStealthTrackingSubsystem>())
    {
        Stealth->OnSuspicionEvent.AddDynamic(
            this, &UScoringRatingSubsystem::HandleSuspicionEvent);
    }

    if (URunLoopManagerSubsystem* RunLoop =
        GetGameInstance()->GetSubsystem<URunLoopManagerSubsystem>())
    {
        RunLoop->OnRunStarted.AddDynamic(
            this, &UScoringRatingSubsystem::HandleRunStarted);
        RunLoop->OnRunEnded.AddDynamic(
            this, &UScoringRatingSubsystem::HandleRunEnded);
    }
}

// ================================================================
// 订阅者解绑标准模式 (在 Deinitialize 或 EndPlay 中)
// ================================================================

void UScoringRatingSubsystem::Deinitialize()
{
    if (UStealthTrackingSubsystem* Stealth =
        GetGameInstance()->GetSubsystem<UStealthTrackingSubsystem>())
    {
        Stealth->OnSuspicionEvent.RemoveDynamic(
            this, &UScoringRatingSubsystem::HandleSuspicionEvent);
    }
    // ... 其余解绑 ...
    Super::Deinitialize();
}

// ================================================================
// 发布者广播标准模式
// ================================================================

void UStealthTrackingSubsystem::UpdateDetectionLevel(float DeltaTime)
{
    float OldLevel = DetectionLevel;
    // ... 计算新 DetectionLevel ...

    // 阈值过滤：避免每帧无意义触发
    if (FMath::Abs(DetectionLevel - OldLevel) > 0.005f)
    {
        OnDetectionLevelChanged.Broadcast(DetectionLevel);
    }
}
```

### Implementation Guidelines

1. **绑定时机**:
   - `UGameInstanceSubsystem`: 在 `Initialize()` 中绑定其他 Subsystem 的 Delegate
   - `AActor` (S06, S07): 在 `BeginPlay()` 中绑定
   - `UUserWidget` (S08): 在 `NativeConstruct()` 中绑定

2. **解绑时机**:
   - `UGameInstanceSubsystem`: 在 `Deinitialize()` 中解绑
   - `AActor`: 在 `EndPlay()` 中解绑
   - `UUserWidget`: 在 `NativeDestruct()` 中解绑
   - **必须解绑**: 不解绑会导致悬挂指针崩溃

3. **Broadcast 线程安全**:
   - 所有 `Broadcast()` 调用必须在 Game Thread 上执行
   - 不要在异步任务或 Worker Thread 中广播

4. **Delegate 阈值过滤**:
   - `OnDetectionLevelChanged`: 仅在 `|delta| > 0.005` 时广播，避免每帧无意义触发
   - `OnTrackingStateChanged`: 仅在 OldState != NewState 时广播
   - 所有事件 Delegate 都应有类似的"有意义变化"过滤

5. **广播守则**:
   - 在广播前验证 payload 有效性
   - 不在 delegate 回调中再广播同一个 delegate（防止递归）
   - Broadcast 调用后不假设回调已修改了发布者的状态

6. **Query (Q) 模式** -- 对于每帧轮询（如 S01 轮询 S02 的 TargetPosition）：
   - 不使用 Delegate -- 直接调用 `GetSubsystem<T>()->GetXxx()`
   - 这些是同步的、低开销的读取操作
   - 在依赖矩阵中标记为 Q 而非 E

7. **依赖方向检查**: Code Review 时检查 `#include` 路径。如果 Foundation 模块的 .cpp 文件中出现 Feature 或 Presentation 模块的头文件，即为违规。

## Alternatives Considered

### Alternative 1: 中央事件总线类（Event Bus Singleton）

- **Description**: 创建 `UObserverEventBus` 单例，所有事件通过它中转：`EventBus->Dispatch(EEventType::DetectionChanged, Payload)`
- **Pros**: 单一入口点便于调试和日志；可以实现事件队列和延迟派发
- **Cons**: 所有系统耦合到事件总线类；事件类型枚举需要频繁修改；payload 需要动态类型转换（不类型安全）；UE4 已提供原生 delegate 机制，额外封装是重复造轮子
- **Estimated Effort**: 1.5x
- **Rejection Reason**: UE4 原生 Dynamic Multicast Delegate 已完全满足需求，且与引擎生态（Blueprint、编辑器调试工具）深度集成。中央事件总线在 UE4 中是反模式

### Alternative 2: Interface + 直接调用（Observer Pattern via UInterface）

- **Description**: 定义 `IStealthListener` 等 UInterface，订阅者实现接口，发布者遍历调用
- **Pros**: 编译时完全类型安全；IDE 自动完成友好
- **Cons**: 发布者必须维护订阅者列表（手动注册/注销）；发布者需要 `#include` 接口头（可能引入循环依赖）；不支持 Blueprint 绑定（需要额外包装）
- **Estimated Effort**: 1.3x
- **Rejection Reason**: 不支持 Blueprint 绑定（S08 全部是 BP Widget）；手动管理订阅者列表容易出错

### Alternative 3: 非 Dynamic Multicast Delegate

- **Description**: 使用 `DECLARE_MULTICAST_DELEGATE`（非 Dynamic 版本），性能略优
- **Pros**: 运行时调用开销更低（无反射查找）
- **Cons**: 不支持 Blueprint 绑定（`BlueprintAssignable` 要求 Dynamic）；调试时无法在编辑器中看到绑定列表
- **Estimated Effort**: 0.9x
- **Rejection Reason**: Blueprint 访问是硬性需求。Dynamic delegate 的额外开销在我们的规模（~25 delegate，每帧广播 < 10 次）下可忽略

## Consequences

### Positive

- **编译时解耦**: 没有任何游戏模块直接 `#include` 另一个游戏模块的头文件；所有类型在 ObserverCore 中声明
- **Blueprint 完全兼容**: S08 的 Widget Blueprint 可以在编辑器中直接绑定任何游戏事件
- **统一认知模型**: 所有跨系统事件使用同一模式（`AddDynamic` / `Broadcast`），新成员 30 分钟内掌握
- **Payload 可扩展**: 使用 USTRUCT 的事件可以添加字段而不破坏现有订阅者
- **依赖方向强制**: 低层系统只 Broadcast，不 AddDynamic 高层事件，编译依赖图自然保持单向

### Negative

- **Dynamic Delegate 开销**: 比非 Dynamic Delegate 多约 0.5-1.0 微秒/次调用（FName 查找），但在帧预算中可忽略
- **Broadcast 时序不保证**: 多个订阅者的调用顺序不确定 -- 如果 S05 依赖 S03 的 settlement 在 S10 评分之前完成，不能靠 Broadcast 顺序保证（ADR-010 处理）
- **运行时错误风险**: `AddDynamic` 绑定到错误签名的函数在编译时不报错（仅 UE4 反射检查），运行时才崩溃
- **ObserverDelegates.h 热文件**: 修改任何一个声明会触发大量模块重编译（通过 PCH 缓解）

### Neutral

- 所有 Delegate 声明集中在 `ObserverDelegates.h`，文件会随系统增加而变长，但结构清晰（按系统分区）
- Query (Q) 模式的通信不走 Delegate，保持直接函数调用 -- 这是设计意图而非遗漏

## Risks

| Risk | Probability | Impact | Mitigation |
|------|------------|--------|-----------|
| Dynamic Delegate 签名不匹配导致运行时崩溃 | 中 | 高 | CI 中添加 PIE 启动测试，验证所有 AddDynamic 绑定成功 |
| 忘记解绑导致悬挂指针崩溃 | 中 | 高 | 编码规范：每个 AddDynamic 必须有对应 RemoveDynamic；Code Review 检查 |
| Broadcast 顺序依赖导致逻辑 Bug | 中 | 中 | ADR-010 定义 settlement 显式同步；禁止依赖 Broadcast 调用顺序 |
| ObserverDelegates.h 修改导致全量重编译 | 高 | 低 | 使用 PCH；声明稳定后极少修改 |
| S07 订阅 S08（例外规则）被其他系统效仿 | 低 | 中 | 例外必须在 ADR 中明确记录；Code Review 拒绝未授权的反向订阅 |

## Performance Implications

| Metric | Before | Expected After | Budget |
|--------|--------|---------------|--------|
| CPU (单次 Broadcast, 3 订阅者) | N/A | ~3-5 microseconds | < 50 microseconds |
| CPU (每帧所有 Broadcast, worst case) | N/A | ~30-50 microseconds | < 100 microseconds |
| Memory (25 delegate 实例) | N/A | ~2KB | < 1MB |
| Compile time (ObserverDelegates.h change) | N/A | ~30s incremental rebuild | < 60s |

**注意**: `OnDetectionLevelChanged` 是最高频的 Delegate（每帧触发），但带有 `|delta| > 0.005` 过滤。实际触发频率远低于 60Hz。

## Migration Plan

本项目为绿地开发，无需迁移。

**UE5 迁移影响**: Dynamic Multicast Delegate API 在 UE5 中完全不变。`DECLARE_DYNAMIC_MULTICAST_DELEGATE` 宏、`AddDynamic`、`RemoveDynamic`、`Broadcast` 签名均相同。迁移成本为零。

**Rollback plan**: 若 Dynamic Delegate 性能不满足某个热路径要求（极不可能），可将该特定 delegate 降级为非 Dynamic `DECLARE_MULTICAST_DELEGATE`（牺牲 Blueprint 绑定能力），局部优化不影响整体架构。成本 < 1 天。

## Validation Criteria

- [ ] `ObserverDelegates.h` 编译通过，所有 Delegate 类型在 Blueprint 中可见
- [ ] S01 -> S08: OnDetectionLevelChanged 在 PIE 中正常触发和接收
- [ ] S05 -> S03/S10: OnRunEnded 广播后两个订阅者都收到通知
- [ ] S06 AActor 在 EndPlay 中正确解绑所有 Delegate，关卡切换无崩溃
- [ ] 编译依赖图中 StealthSystem 和 UIHUD 之间无直接依赖
- [ ] 帧性能测试：所有 Delegate Broadcast 总开销 < 0.05ms/帧
- [ ] `#include` 分析确认无 Foundation 模块包含 Feature/Presentation 头文件

## GDD Requirements Addressed

| GDD Document | System | Requirement | How This ADR Satisfies It |
|-------------|--------|-------------|--------------------------|
| `docs/architecture/architecture.md` | All | Section 10 P1: 低层不引用高层 | Dynamic Multicast Delegate 实现单向事件流：低层 Broadcast，高层 Subscribe |
| `design/gdd/stealth-tracking-system.md` | S01 | TR-S01-002: 5 态机状态变化通知 | `OnTrackingStateChanged(Old, New)` Delegate |
| `design/gdd/stealth-tracking-system.md` | S01 | TR-S01-010: DETECTED 为不可逆终态 | `OnMissionFailed` Delegate 触发后系统停止所有更新 |
| `design/gdd/stealth-tracking-system.md` | S01 | TR-S01-011: 叙事锁定冻结 D 值 | S01 通过查询 S03 IsNarrativeLocked 冻结，不通过 delegate 反向依赖 |
| `design/gdd/character-ai-system.md` | S02 | TR-S02-003: AlertLevel 状态变化 | `OnTargetAlertStateChanged(NewState)` Delegate |
| `design/gdd/branching-narrative-system.md` | S03 | TR-S03-001: Trigger nodes 由 S02 激活 | `OnNarrativeTriggerReached(TriggerID)` 从 S02 发布，S03 订阅 |
| `design/gdd/run-loop-management.md` | S05 | TR-S05-001: 宏状态机转换 | `OnRunStarted` / `OnRunEnded` Delegate 驱动所有系统响应 |
| `design/gdd/run-loop-management.md` | S05 | TR-S05-006: RUN_END settlement | `OnRunEnded` 广播触发 S03 和 S10 的 settlement 流程 |
| `design/gdd/urban-environment-system.md` | S06 | TR-S06-006: 任务边界超时失败 | `OnPlayerExitMissionBoundary` / `OnMissionBoundaryFailed` Delegate |
| `design/gdd/input-camera-system.md` | S07 | TR-S07-008: UI 输入阻塞 | S07 订阅 S08 `OnUIStateChanged(true)` 清零所有移动/摄像机轴 |
| `design/gdd/ui-hud-system.md` | S08 | TR-S08-002: 纯展示架构 | UI Widget 仅通过 Delegate 接收数据，不直接调用系统逻辑 |
| `design/gdd/scoring-rating-system.md` | S10 | TR-S10-001: 评分公式基于 S01 事件 | `OnSuspicionEvent` 将检测事件数据传递给 S10 累积统计 |
| `design/gdd/save-system.md` | S11 | TR-S11-007: 存档损坏处理 | `OnSaveCorrupted` Delegate 通知 S08 显示损坏提示 |

## Related

- **ADR-001** (GameInstanceSubsystem Pattern): 定义了 Delegate 发布者（Subsystem）的发现方式
- **ADR-003** (DataAsset Configuration): DataAsset 不使用 Delegate（静态配置，非运行时事件）
- **ADR-005** (Initialization Order): 将定义 AddDynamic 绑定的时序约束
- **ADR-006** (S01/S02 Dual Detection Sync): 基于本 ADR 的 Delegate 机制定义同步协议
- **ADR-007** (Narrative Lock Protocol): 基于本 ADR 的 Delegate 机制定义叙事锁定协议
- `docs/architecture/architecture.md` Section 5.2 (Event/Signal Path), Section 10 (P1: Event-Driven Decoupling)
