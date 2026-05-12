# ADR-004: Shared Enum/Struct Module (ObserverCore)

## Status

Accepted

## Date

2026-04-29

## Last Verified

2026-04-29

## Decision Makers

Technical Director (solo review)

## Summary

所有游戏模块需要共享枚举（ETrackingState、ETargetAIState 等）和结构体（FRunConfig、
FSuspicionEventData 等），但如果模块之间直接引用头文件，将导致循环依赖和编译耦合。
本 ADR 决定创建 ObserverCore 模块作为唯一的共享类型定义源，所有游戏模块仅依赖
ObserverCore，ObserverCore 不依赖任何游戏模块。

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Unreal Engine 4.26.2 (Prototype) / Unreal Engine 5.7 (Production) |
| **Domain** | Core |
| **Knowledge Risk** | LOW -- UE4 Module system在训练数据中完全覆盖 |
| **References Consulted** | UE4 Module documentation, `docs/architecture/architecture.md` Section 7 |
| **Post-Cutoff APIs Used** | None |
| **Verification Required** | 编译验证：ObserverCore.Build.cs 仅依赖 "Core", "CoreUObject", "Engine" |

> **Note**: UE5 迁移不影响此 ADR。UE5 模块系统与 UE4 完全向后兼容，
> ObserverCore 可直接迁移，无需 API 变更。

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | None -- 这是最基础的模块决策 |
| **Enables** | ADR-001 (GameInstanceSubsystem Pattern), ADR-002 (Event Bus), ADR-003 (DataAsset Configuration), ADR-005 (Initialization Order), ADR-006 (Dual Detection Sync), ADR-007 (Narrative Lock) |
| **Blocks** | 所有游戏模块的编译 -- ObserverCore 必须首先创建 |
| **Ordering Note** | 这是 Priority 1 中最先实施的 ADR。其他所有 ADR 都隐式依赖此决策提供的类型定义 |

## Context

### Problem Statement

《观察者协议》包含 11 个游戏系统（S01-S11），它们之间需要传递共享数据类型。
例如：S01 的 ETrackingState 需要被 S08（UI显示）和 S09（音频触发）读取；
S05 的 FRunConfig 需要被 S02（AI初始化）、S06（环境配置）等多个系统消费。

如果不集中管理这些类型：
- 游戏模块之间将产生直接头文件依赖（StealthSystem `#include` AIBehavior）
- 循环依赖不可避免（S01 读 S02 的状态，S02 读 S01 的噪音事件）
- 添加新枚举值需要修改多个模块的头文件
- 编译时间随依赖链增长而恶化

### Current State

项目处于架构设计阶段，尚无代码。架构文档 Section 7 已规划了 ObserverCore 模块，
但未详细定义其完整类型列表和组织规则。

### Constraints

- UE4 Module 系统要求 .Build.cs 显式声明模块依赖
- `UCLASS`/`USTRUCT`/`UENUM` 必须在模块边界内有唯一定义
- UE4 不支持模块间的前向声明用于反射类型（需要完整头文件 include）
- 所有共享 Delegate 签名需要引用共享类型，因此 Delegate 声明也必须在 ObserverCore

### Requirements

- 所有游戏系统使用的共享枚举和结构体必须在 ObserverCore 中唯一定义
- ObserverCore 仅依赖 UE4 Engine 模块（Core, CoreUObject, Engine）
- 任何游戏模块不得直接 `#include` 另一个游戏模块的头文件
- 添加新共享类型只需修改 ObserverCore，不需要修改消费模块的 .Build.cs
- 所有类型必须支持 Blueprint 暴露（`BlueprintType` 标记）

## Decision

创建 `ObserverCore` 模块，包含三个核心头文件和一个接口头文件，作为所有游戏模块的
唯一共享类型源。

### Architecture

```
ObserverCore/                          [Module: ObserverCore]
|
+-- ObserverCore.Build.cs              // Dependencies: Core, CoreUObject, Engine
|
+-- Public/
|   +-- ObserverCoreModule.h           // Module boilerplate
|   +-- Types/
|   |   +-- ObserverEnums.h            // 所有共享枚举定义
|   |   +-- ObserverStructs.h          // 所有共享结构体定义
|   |   +-- ObserverDelegates.h        // 所有跨系统 Delegate 签名
|   +-- Interfaces/
|       +-- ISaveDataProvider.h        // Save/Load 数据提供者接口
|
+-- Private/
    +-- ObserverCoreModule.cpp         // Module 实现（空）


模块依赖方向（单向）:

  StealthSystem ──────┐
  AIBehavior ─────────┤
  NarrativeSystem ────┤
  RunLoop ────────────┼──> ObserverCore ──> UE4 Engine Only
  UrbanEnvironment ───┤
  InputCamera ────────┤
  UIHUD ──────────────┤
  ScoringSystem ──────┤
  SaveSystem ─────────┘

  ObserverCore 不依赖任何游戏模块（箭头严格单向）
```

### Key Interfaces

#### ObserverEnums.h -- 完整共享枚举列表

```cpp
#pragma once
#include "CoreMinimal.h"
#include "ObserverEnums.generated.h"

// ================================================================
// S01 Stealth Tracking 枚举
// ================================================================

/** 潜行追踪状态 -- S01 拥有，S08/S09/S10 读取 */
UENUM(BlueprintType)
enum class ETrackingState : uint8
{
    TS_SAFE         UMETA(DisplayName = "Safe"),
    TS_CAUTION      UMETA(DisplayName = "Caution"),
    TS_DANGER       UMETA(DisplayName = "Danger"),
    TS_DETECTED     UMETA(DisplayName = "Detected"),
    TS_LOST         UMETA(DisplayName = "Lost")
};

/** 任务失败原因 -- S01 产生，S05/S08 消费 */
UENUM(BlueprintType)
enum class EMissionFailReason : uint8
{
    MFR_DETECTED        UMETA(DisplayName = "Detected"),
    MFR_TARGET_LOST     UMETA(DisplayName = "Target Lost"),
    MFR_NOT_AT_SCENE    UMETA(DisplayName = "Not At Scene")
};

// ================================================================
// S02 Character AI 枚举
// ================================================================

/** AI 目标状态 -- S02 拥有，S01/S08 读取 */
UENUM(BlueprintType)
enum class ETargetAIState : uint8
{
    TAS_ROUTINE     UMETA(DisplayName = "Routine"),
    TAS_ALERT       UMETA(DisplayName = "Alert"),
    TAS_SEARCHING   UMETA(DisplayName = "Searching"),
    TAS_SUSPICIOUS  UMETA(DisplayName = "Suspicious")
};

// ================================================================
// S03 Branching Narrative 枚举
// ================================================================

/** 章节状态 -- S05 拥有，S03/S08 读取（统一为 S05 的 4 值枚举） */
UENUM(BlueprintType)
enum class EChapterState : uint8
{
    CS_LOCKED       UMETA(DisplayName = "Locked"),
    CS_AVAILABLE    UMETA(DisplayName = "Available"),
    CS_COMPLETED    UMETA(DisplayName = "Completed"),
    CS_MASTERED     UMETA(DisplayName = "Mastered")
};

/** 叙事节点类型 -- S03 内部使用 + S08 读取 */
UENUM(BlueprintType)
enum class ENarrativeNodeType : uint8
{
    NNT_DIALOGUE    UMETA(DisplayName = "Dialogue"),
    NNT_CHOICE      UMETA(DisplayName = "Choice"),
    NNT_TRIGGER     UMETA(DisplayName = "Trigger")
};

// ================================================================
// S05 Run Loop 枚举
// ================================================================

/** 游戏宏观状态 -- S05 拥有，S08 读取 */
UENUM(BlueprintType)
enum class EGameMacroState : uint8
{
    GMS_LOBBY       UMETA(DisplayName = "Lobby"),
    GMS_RUN_ACTIVE  UMETA(DisplayName = "Run Active"),
    GMS_RUN_END     UMETA(DisplayName = "Run End"),
    GMS_RESULT      UMETA(DisplayName = "Result")
};

/** 单次任务运行结果 -- S05 产生，S03/S10 消费 */
UENUM(BlueprintType)
enum class ERunResult : uint8
{
    RR_SUCCESS      UMETA(DisplayName = "Success"),
    RR_FAIL         UMETA(DisplayName = "Fail"),
    RR_ABANDONED    UMETA(DisplayName = "Abandoned")
};

// ================================================================
// S06 Urban Environment 枚举
// ================================================================

/** 时间段 -- S05 设定，S06/S01/S09 消费 */
UENUM(BlueprintType)
enum class ETimeOfDay : uint8
{
    TOD_DAY     UMETA(DisplayName = "Day"),
    TOD_NIGHT   UMETA(DisplayName = "Night")
};

/** 掩体类型 -- S06 定义，S01 查询 */
UENUM(BlueprintType)
enum class ECoverType : uint8
{
    CT_FULL_WALL        UMETA(DisplayName = "Full Wall"),
    CT_HALF_WALL        UMETA(DisplayName = "Half Wall"),
    CT_PILLAR           UMETA(DisplayName = "Pillar"),
    CT_CORNER           UMETA(DisplayName = "Corner"),
    CT_VEHICLE          UMETA(DisplayName = "Vehicle"),
    CT_SHADOW_ZONE      UMETA(DisplayName = "Shadow Zone")
};

// ================================================================
// S07 Input & Camera 枚举
// ================================================================

/** 玩家移动状态 -- S07 拥有，S01/S08/S09 读取 */
UENUM(BlueprintType)
enum class EMovementState : uint8
{
    MS_IDLE     UMETA(DisplayName = "Idle"),
    MS_WALK     UMETA(DisplayName = "Walk"),
    MS_RUN      UMETA(DisplayName = "Run"),
    MS_CROUCH   UMETA(DisplayName = "Crouch"),
    MS_COVER    UMETA(DisplayName = "Cover")
};

// ================================================================
// S08 UI/HUD 枚举
// ================================================================

/** UI 屏幕状态 -- S08 拥有，S07 读取（输入阻断） */
UENUM(BlueprintType)
enum class EScreenState : uint8
{
    SS_LOBBY        UMETA(DisplayName = "Lobby"),
    SS_HUD_ACTIVE   UMETA(DisplayName = "HUD Active"),
    SS_DIALOGUE     UMETA(DisplayName = "Dialogue"),
    SS_CHOICE       UMETA(DisplayName = "Choice"),
    SS_RESULT       UMETA(DisplayName = "Result")
};

// ================================================================
// S10 Scoring 枚举
// ================================================================

/** 评级等级 -- S10 产生，S05/S08 消费 */
UENUM(BlueprintType)
enum class ERatingGrade : uint8
{
    RG_S    UMETA(DisplayName = "S"),
    RG_A    UMETA(DisplayName = "A"),
    RG_B    UMETA(DisplayName = "B"),
    RG_C    UMETA(DisplayName = "C"),
    RG_FAIL UMETA(DisplayName = "Fail")
};
```

#### ObserverStructs.h -- 完整共享结构体列表

```cpp
#pragma once
#include "CoreMinimal.h"
#include "ObserverEnums.h"
#include "ObserverStructs.generated.h"

// ================================================================
// S01 Stealth Tracking 结构体
// ================================================================

/** 警觉事件数据 -- S01 产生，S10 消费 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FSuspicionEventData
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    ETrackingState PreviousState;

    UPROPERTY(BlueprintReadOnly)
    ETrackingState NewState;

    UPROPERTY(BlueprintReadOnly)
    float DetectionLevel;

    UPROPERTY(BlueprintReadOnly)
    float Timestamp;
};

// ================================================================
// S02 Character AI 结构体
// ================================================================

/** AI 感知参数 -- S02 拥有，S01 每帧查询 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FTargetPerceptionParams
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    float FOVHalfAngle = 45.0f;

    UPROPERTY(BlueprintReadOnly)
    float PeripheralHalfAngle = 80.0f;

    UPROPERTY(BlueprintReadOnly)
    float VisualRange = 1800.0f;

    UPROPERTY(BlueprintReadOnly)
    float HearingRadius = 800.0f;

    UPROPERTY(BlueprintReadOnly)
    float PersonalSpaceRadius = 250.0f;
};

/** 目标 HUD 指示器数据 -- S02 产生，S08 轮询 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FTargetIndicatorData
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    bool bTargetVisible = false;

    UPROPERTY(BlueprintReadOnly)
    FVector2D ScreenPosition = FVector2D::ZeroVector;

    UPROPERTY(BlueprintReadOnly)
    float Distance = 0.0f;

    UPROPERTY(BlueprintReadOnly)
    bool bIsOffScreen = true;
};

// ================================================================
// S05 Run Loop 结构体
// ================================================================

/** 单次运行配置 -- S05 构建，广播给所有系统 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FRunConfig
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FName CharacterID;

    UPROPERTY(BlueprintReadOnly)
    int32 ChapterIndex = 0;

    UPROPERTY(BlueprintReadOnly)
    ETimeOfDay TimeOfDay = ETimeOfDay::TOD_DAY;

    UPROPERTY(BlueprintReadOnly)
    float TargetDurationSeconds = 300.0f;

    UPROPERTY(BlueprintReadOnly)
    TArray<FName> PhaseDefinitions;

    UPROPERTY(BlueprintReadOnly)
    FName AreaID;

    UPROPERTY(BlueprintReadOnly)
    float IntelBonusModifier = 0.0f;

    UPROPERTY(BlueprintReadOnly)
    int32 RunAttemptNumber = 1;
};

/** 大厅菜单数据 -- S05 构建，S08 显示 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FLobbyMenuData
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    TArray<FName> AvailableCharacters;

    UPROPERTY(BlueprintReadOnly)
    TMap<FName, TArray<EChapterState>> ChapterStates;

    UPROPERTY(BlueprintReadOnly)
    TMap<FName, TArray<ERatingGrade>> BestRatings;
};

/** 解锁数据 -- S05 产生，S08 显示 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FUnlockData
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FName UnlockID;

    UPROPERTY(BlueprintReadOnly)
    FName UnlockType;

    UPROPERTY(BlueprintReadOnly)
    FName ContentID;
};

// ================================================================
// S06 Urban Environment 结构体
// ================================================================

/** 掩体点数据 -- S06 拥有，S01 查询 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FCoverPointData
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FVector Location = FVector::ZeroVector;

    UPROPERTY(BlueprintReadOnly)
    ECoverType CoverType = ECoverType::CT_FULL_WALL;

    UPROPERTY(BlueprintReadOnly)
    FVector CoverDirection = FVector::ForwardVector;

    UPROPERTY(BlueprintReadOnly)
    float ArcHalfAngle = 90.0f;

    UPROPERTY(BlueprintReadOnly)
    float EffectiveOcclusion = 1.0f;

    UPROPERTY(BlueprintReadOnly)
    bool bOccupied = false;
};

/** 路径点数据 -- S06 拥有，S02 消费 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FWaypointData
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FVector Location = FVector::ZeroVector;

    UPROPERTY(BlueprintReadOnly)
    FName WaypointID;

    UPROPERTY(BlueprintReadOnly)
    FName BehaviorID;

    UPROPERTY(BlueprintReadOnly)
    float StayDuration = 0.0f;

    UPROPERTY(BlueprintReadOnly)
    FName NarrativeTriggerID;
};

// ================================================================
// S10 Scoring 结构体
// ================================================================

/** 评分结果数据 -- S10 产生，S05/S08 消费 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FRatingData
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    ERatingGrade Grade = ERatingGrade::RG_FAIL;

    UPROPERTY(BlueprintReadOnly)
    float FinalScore = 0.0f;

    UPROPERTY(BlueprintReadOnly)
    float StealthScore = 0.0f;

    UPROPERTY(BlueprintReadOnly)
    float EfficiencyScore = 0.0f;

    UPROPERTY(BlueprintReadOnly)
    float ExposureScore = 0.0f;

    UPROPERTY(BlueprintReadOnly)
    float PerfectBonus = 0.0f;

    UPROPERTY(BlueprintReadOnly)
    int32 CautionCount = 0;

    UPROPERTY(BlueprintReadOnly)
    int32 DangerCount = 0;

    UPROPERTY(BlueprintReadOnly)
    float ExposureTimeSeconds = 0.0f;

    UPROPERTY(BlueprintReadOnly)
    float DurationSeconds = 0.0f;
};

// ================================================================
// S11 Save System 结构体
// ================================================================

/** 存档进度数据 -- S05 提供，S11 序列化 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FProgressSaveData
{
    GENERATED_BODY()

    UPROPERTY()
    TMap<FName, int32> CompletionCounts;

    UPROPERTY()
    TMap<FName, TArray<ERatingGrade>> BestRatings;

    UPROPERTY()
    float ObservationProgress = 0.0f;

    UPROPERTY()
    TMap<FName, TArray<EChapterState>> ChapterStates;
};

/** 叙事存档数据 -- S03 提供，S11 序列化 */
USTRUCT(BlueprintType)
struct OBSERVERCORE_API FNarrativeSaveData
{
    GENERATED_BODY()

    UPROPERTY()
    TMap<FString, bool> PersistentFlags;

    UPROPERTY()
    TArray<FString> SeenNodeIDs;

    UPROPERTY()
    TMap<FName, int32> CharacterRelationships;
};
```

#### ObserverDelegates.h -- 跨系统 Delegate 签名

```cpp
#pragma once
#include "CoreMinimal.h"
#include "ObserverEnums.h"
#include "ObserverStructs.h"

// S01 Delegates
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
    FOnSuspicionEvent, FSuspicionEventData, EventData);

// S02 Delegates
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnTargetAlertStateChanged, ETargetAIState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnNarrativeTriggerReached, FName, TriggerID);

// S03 Delegates
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnDialogueStart, FName, NodeID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnChoiceRequired, FName, NodeID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnChapterUnlocked, FName, CharacterID, int32, ChapterIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnChapterCompleted, FName, CharacterID, int32, ChapterIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnEndingUnlocked, FName, CharacterID, FName, EndingID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnVoiceLineTrigger, FName, LineID);

// S05 Delegates
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnRunStarted, FRunConfig, Config);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnRunEnded, ERunResult, Result, FRunConfig, Config);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnUnlockTriggered, FUnlockData, Data);

// S06 Delegates
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnTimeOfDaySet, ETimeOfDay, NewTimeOfDay);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPlayerExitMissionBoundary);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMissionBoundaryFailed);

// S07 Delegates
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnMovementStateChanged, EMovementState, OldState, EMovementState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDodgeTriggered);

// S08 Delegates
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDialogueFinished);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnChoiceSelected, FName, OptionID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnUIStateChanged, bool, bIsOpen);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnResultDismissed);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnResultScreenReady);

// S10 Delegates
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnRatingCalculated, FRatingData, RatingData);

// S11 Delegates
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSaveCorrupted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSaveComplete);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnLoadComplete);
```

#### ISaveDataProvider.h -- Save/Load 接口

```cpp
#pragma once
#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "ISaveDataProvider.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UISaveDataProvider : public UInterface
{
    GENERATED_BODY()
};

class OBSERVERCORE_API IISaveDataProvider
{
    GENERATED_BODY()
public:
    // 由 S11 在存档时调用
    virtual TSharedPtr<FJsonObject> GetSaveData() const = 0;

    // 由 S11 在读档时调用
    virtual void RestoreSaveData(const TSharedPtr<FJsonObject>& Data) = 0;
};
```

#### ObserverCore.Build.cs

```csharp
using UnrealBuildTool;

public class ObserverCore : ModuleRules
{
    public ObserverCore(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        // 仅依赖 UE4 引擎模块，不依赖任何游戏模块
        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine"
        });

        // 无 PrivateDependencyModuleNames -- 保持零游戏模块依赖
    }
}
```

### Implementation Guidelines

1. **文件组织规则**
   - 每个头文件有且仅有一个职责：Enums、Structs、Delegates 严格分文件
   - ObserverStructs.h 可以 `#include "ObserverEnums.h"`（结构体内使用枚举）
   - ObserverDelegates.h 可以 `#include "ObserverStructs.h"`（Delegate 参数使用结构体）
   - Include 链严格单向：`Enums <- Structs <- Delegates`

2. **新类型添加规则**
   - 仅当类型被 2 个或以上模块引用时，才放入 ObserverCore
   - 仅被单个模块内部使用的类型，留在该模块自己的头文件中
   - 添加新共享类型后，必须更新本 ADR 的类型列表

3. **OBSERVERCORE_API 导出宏**
   - 所有 `USTRUCT` 必须标记 `OBSERVERCORE_API`
   - `UENUM` 不需要导出宏（枚举自动导出）
   - Delegate 声明不需要导出宏（宏展开自动处理）

4. **版本稳定性**
   - 枚举值一旦发布，不得修改已有值的顺序或含义
   - 可以在末尾追加新枚举值
   - 结构体字段可以追加，不可删除或重新排序（影响序列化兼容性）

5. **游戏模块 Build.cs 模板**
   ```csharp
   PublicDependencyModuleNames.AddRange(new string[]
   {
       "Core", "CoreUObject", "Engine",
       "ObserverCore"  // <-- 所有游戏模块唯一需要的游戏模块依赖
   });
   ```

## Alternatives Considered

### Alternative 1: 头文件直接跨模块引用

- **Description**: 每个模块在自己的头文件中定义自己的枚举/结构体，消费模块直接
  `#include` 提供模块的头文件，并在 Build.cs 中添加对提供模块的依赖
- **Pros**: 类型与所有者系统在同一模块中，物理位置直观
- **Cons**: 导致模块间蜘蛛网依赖（S01 依赖 S02, S02 依赖 S06, S08 依赖所有），
  编译时间随依赖链增长指数膨胀；添加一个新消费者需要修改提供者的 Build.cs
- **Estimated Effort**: 初始更低，长期维护成本极高
- **Rejection Reason**: 违反架构原则 P1（Event-Driven Decoupling），循环依赖不可避免

### Alternative 2: 使用 UE4 Gameplay Tags 代替枚举

- **Description**: 用 `FGameplayTag` 替代所有自定义枚举（如 `State.Tracking.Safe`
  代替 `ETrackingState::TS_SAFE`）
- **Pros**: 完全数据驱动，不需要头文件依赖，支持运行时扩展
- **Cons**: 丧失编译时类型安全；switch 语句无法使用；性能开销（字符串比较 vs 整数比较）；
  IDE 自动补全失效；对于有限的、预定义的状态（如 5 个 TrackingState），杀鸡用牛刀
- **Estimated Effort**: 相同初始工作量，但调试和维护成本更高
- **Rejection Reason**: 我们的枚举是设计时确定的有限集合，编译时类型安全比运行时灵活性更有价值

### Alternative 3: 接口模块 + 实现模块分离

- **Description**: 每个系统拆为两个模块（如 StealthInterface + StealthImpl），共享类型
  放在 Interface 模块中
- **Pros**: 更精细的依赖控制，编译隔离更强
- **Cons**: 模块数量翻倍（11 系统 = 22 模块 + ObserverCore），对 2 人独立开发团队
  过度工程化；UE4 编译速度因模块数量增加而下降
- **Estimated Effort**: 2 倍以上
- **Rejection Reason**: 工程规模过度；ObserverCore 单模块已足够解决共享类型问题

## Consequences

### Positive

- 所有游戏模块仅需在 Build.cs 中添加一个依赖（ObserverCore），消除蜘蛛网依赖
- 编译隔离：修改 StealthSystem 内部实现不会触发 AIBehavior 重编译
- 类型一致性：ETrackingState 全局唯一定义，不存在版本不一致的风险
- Blueprint 集成：所有共享类型自动暴露给 Blueprint，设计师可直接使用
- 集中审计：所有跨系统数据契约在 3 个文件中可审查

### Negative

- ObserverCore 成为全局热点文件：修改 ObserverEnums.h 会触发所有游戏模块重编译
  - 缓解措施：枚举/结构体在原型阶段变更频率高，但进入生产后趋于稳定
- 新开发者需要理解"类型定义与系统实现分离"的模式
  - 缓解措施：在 ObserverCore 头文件中用注释标注每个类型的 Owner 和 Consumer

### Neutral

- 系统内部类型（不跨模块共享）仍然在各自模块中定义，不受此 ADR 约束
- ObserverCore 模块不包含任何逻辑代码，仅是类型容器

## Risks

| Risk | Probability | Impact | Mitigation |
|------|------------|--------|-----------|
| ObserverCore 类型膨胀：后期添加过多仅用于 1 个模块的类型 | MEDIUM | LOW | 执行"2 模块引用"规则；定期审查 |
| ObserverEnums.h 修改导致全量重编译 | HIGH | MEDIUM | 枚举在设计阶段频繁变更，生产阶段稳定后风险消失；考虑按层拆分头文件（如果超过 50 个类型） |
| 开发者忘记在 ObserverCore 声明 Delegate，在游戏模块中重复声明 | LOW | MEDIUM | Code review checklist 项；CI lint 检查重复 Delegate 名称 |

## Performance Implications

| Metric | Before | Expected After | Budget |
|--------|--------|---------------|--------|
| CPU (frame time) | N/A | 0ms（纯类型定义，零运行时开销） | N/A |
| Memory | N/A | ~0KB（枚举和结构体不占用独立内存） | N/A |
| Compile Time (full) | N/A | +2-3s（额外模块） | N/A |
| Compile Time (incremental, ObserverCore change) | N/A | ~30s（触发所有游戏模块重编译） | 可接受 |

## Migration Plan

无需迁移——这是首个被创建的模块，在任何游戏模块之前实施。

1. 创建 ObserverCore 模块目录结构和 Build.cs
2. 编写 ObserverEnums.h（所有枚举）
3. 编写 ObserverStructs.h（所有结构体，include Enums）
4. 编写 ObserverDelegates.h（所有 Delegate 签名，include Structs）
5. 编写 ISaveDataProvider.h（接口）
6. 编译验证：ObserverCore 独立编译通过
7. 为第一个游戏模块（StealthSystem）添加 ObserverCore 依赖，验证类型可用

**Rollback plan**: 删除 ObserverCore 目录，将类型分散回各游戏模块头文件。回滚成本低
（仅在项目最初期有代码），但会引入前述的蜘蛛网依赖问题。

## Validation Criteria

- [ ] ObserverCore.Build.cs 仅包含 Core, CoreUObject, Engine 依赖
- [ ] `ObserverEnums.h` 编译通过，所有枚举可在 Blueprint 中使用
- [ ] `ObserverStructs.h` 编译通过，所有结构体可在 Blueprint 中创建/读取
- [ ] `ObserverDelegates.h` 编译通过，Delegate 签名可在任意游戏模块中绑定
- [ ] 任意两个游戏模块（如 StealthSystem 和 AIBehavior）的 Build.cs 中不存在对彼此的依赖
- [ ] 修改 StealthTrackingSubsystem.cpp 不触发 AIBehavior 模块重编译

## GDD Requirements Addressed

| GDD Document | System | Requirement | How This ADR Satisfies It |
|-------------|--------|-------------|--------------------------|
| Foundational | All | -- | 所有系统的跨模块通信依赖共享类型。本 ADR 为所有 TR-* 需求提供类型基础设施 |
| `design/gdd/stealth-tracking-system.md` | S01 | TR-S01-002: 5-state machine (ETrackingState) | ETrackingState 在 ObserverEnums.h 定义，S01/S08/S09/S10 均可引用 |
| `design/gdd/character-ai-system.md` | S02 | TR-S02-003: 4-state AlertLevel (ETargetAIState) | ETargetAIState 在 ObserverEnums.h 定义，S01/S08 可查询 |
| `design/gdd/run-loop-management.md` | S05 | TR-S05-002: FRunConfig 包含 CharacterID, TimeOfDay 等 | FRunConfig 在 ObserverStructs.h 定义，所有系统可消费 |
| `design/gdd/branching-narrative-system.md` | S03 | TR-S03-008: Chapter status 4 值枚举 | EChapterState 在 ObserverEnums.h 统一定义（解决 C-BLOCK-05） |
| `design/gdd/urban-environment-system.md` | S06 | TR-S06-004: TimeOfDay 静态枚举 | ETimeOfDay 在 ObserverEnums.h 定义 |
| `design/gdd/input-camera-system.md` | S07 | TR-S07-001: 5-state movement (EMovementState) | EMovementState 在 ObserverEnums.h 定义 |
| `design/gdd/scoring-rating-system.md` | S10 | TR-S10-001: FinalScore + Grade | FRatingData / ERatingGrade 在 ObserverCore 定义 |
| `design/gdd/save-system.md` | S11 | TR-S11-001: USaveGame 序列化 | FProgressSaveData / FNarrativeSaveData 提供序列化结构 |

## Related

- ADR-001 (GameInstanceSubsystem Pattern) -- 使用 ObserverCore 枚举作为 Subsystem 状态类型
- ADR-002 (Event Bus) -- 使用 ObserverDelegates.h 中声明的 Delegate 签名
- ADR-003 (DataAsset Configuration) -- DataAsset 字段类型引用 ObserverCore 枚举/结构体
- ADR-005 (Initialization Order) -- 初始化函数参数使用 ObserverCore 结构体
- ADR-006 (Dual Detection Sync) -- S01/S02 同步协议使用 ETrackingState 和 ETargetAIState
- ADR-007 (Narrative Lock) -- 锁定协议通过 ObserverCore Delegate 通信
- `docs/architecture/architecture.md` Section 7: UE4 Module Structure
