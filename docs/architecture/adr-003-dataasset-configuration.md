# ADR-003: DataAsset-Driven Configuration

## Status

Accepted

## Date

2026-04-29

## Last Verified

2026-04-29

## Decision Makers

Technical Director (solo review)

## Summary

《观察者协议》的所有 11 个系统都包含可调参数（检测速率、AI 阈值、摄像机 FOV、评分权重、存档间隔等），需要在不重新编译的情况下由设计师迭代。本 ADR 确定所有可调参数存储在 `UDataAsset` 子类中，定义 `DA_[System]_[Variant].uasset` 命名约定、Editor 热重载策略以及 DataAsset 缺失或值越界时的默认值回退机制。

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Unreal Engine 4.26.2 (Prototype) / Unreal Engine 5.7 (Production) |
| **Domain** | Core |
| **Knowledge Risk** | LOW -- UDataAsset 自 UE 4.0 起稳定，是 UE4 标准数据驱动模式 |
| **References Consulted** | UE4 API: `UDataAsset`, `UPrimaryDataAsset`, `TSoftObjectPtr`; `docs/architecture/architecture.md` Section 4 (Module Ownership), Section 7 (Content/Data), Section 10 (P2) |
| **Post-Cutoff APIs Used** | None |
| **Verification Required** | 验证 UE 4.26.2 中 `UDataAsset` 在 PIE 中编辑后是否需要重启才能生效（热重载行为） |

> **Note**: UE5 的 Asset Manager 和 Primary Data Asset 有增强功能。UE5 迁移时可评估是否升级到 UPrimaryDataAsset 以利用 Asset Bundle 加载优化，但核心模式不变。

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | ADR-001（子系统在 Initialize() 中加载 DataAsset，需要先确定子系统模式） |
| **Enables** | 所有系统的实现（每个系统都需要 DataAsset 来存储可调参数） |
| **Blocks** | 任何带可调参数的系统实现 -- 必须先确认 DataAsset 约定才能定义 Config 类 |
| **Ordering Note** | 与 ADR-002 无直接依赖关系，但建议同时接受以确保系统初始化时 DataAsset 已加载再绑定 Delegate |

## Context

### Problem Statement

架构文档 Section 10 (P2) 明确要求"零硬编码游戏值"。当前 11 个系统的 GDD 中共定义了 100+ 个可调参数：

| 系统 | DataAsset 类 | 参数示例 | 数量级 |
|------|-------------|---------|--------|
| S01 | UStealthTrackingConfig | D_proximity, theta_hyst, K_crowd_max | ~20 |
| S02 | UDA_AIParameters, UDA_TargetSchedule | FOVHalfAngle, HearingRadius, AlertDecay | ~25 |
| S05 | BP_RunLoopManagerConfig | MinChapterCompletion, IntelBonusModifier | ~15 |
| S06 | UCoverSystemConfig, UCrowdConfig, UTimeOfDayConfig | CellSize, GaussianSigma, CullDistance | ~20 |
| S07 | UInputCameraConfig | SprintSpeed, DodgeDuration, SpringArmLength | ~20 |
| S10 | UScoringConfig | W_stealth, W_efficiency, S_threshold | ~10 |
| S08 | DA_UIHUDConfig | TypewriterSpeed, ColorLerpDuration | ~10 |

如果这些参数硬编码在 C++ 中：
- 设计师每次调参都需要程序员重新编译（15-30分钟/次）
- 不同关卡/角色/章节无法使用不同参数集
- A/B 平衡测试需要维护多个代码分支
- 违反 Coding Standards 中"所有游戏值必须数据驱动"的要求

### Current State

项目处于 Pre-Production 阶段。架构文档已为每个系统指定了 DataAsset 类名，但尚未定义统一的命名约定、加载策略、验证规则和回退机制。

### Constraints

- **UE 4.26.2**: `UDataAsset` 不支持运行时序列化自定义（与 `USaveGame` 不同）；不支持 Blueprint Struct 的嵌套编辑器
- **设计师工作流**: 设计师使用 UE4 Editor 直接编辑 DataAsset 属性面板，不应接触 C++ 代码
- **版本控制**: `.uasset` 文件是二进制格式，合并冲突需要手动解决
- **构建大小**: DataAsset 打包到最终构建中，不应包含调试数据
- **运行时性能**: DataAsset 加载应在系统初始化时一次性完成，不在热路径中反复加载

### Requirements

- 所有可调参数（100+）存储在 DataAsset 中，C++ 代码中不出现 magic number
- 每个 DataAsset 属性必须有 `UPROPERTY` 元数据（Tooltip, ClampMin, ClampMax, Category）
- 支持同一系统的多个参数变体（如 Day/Night 检测参数）
- 编辑器中修改 DataAsset 后，下次 PIE 运行自动生效（无需重启编辑器）
- DataAsset 缺失或属性值非法时，系统不崩溃，使用安全默认值

## Decision

### 1. 所有可调参数使用 UDataAsset 子类

每个系统定义一个或多个 `UDataAsset` 子类来存储其可调参数：

| 系统 | DataAsset C++ 类 | 说明 |
|------|-----------------|------|
| S01 | `UStealthTrackingConfig` | 检测公式参数、阈值、距离 |
| S02 | `UDA_AIParameters` | AI 感知参数、警报衰减 |
| S02 | `UDA_TargetSchedule` | 目标角色日程（每关卡变体） |
| S05 | `URunLoopConfig` | 运行循环参数、解锁条件 |
| S06 | `UCoverSystemConfig` | 掩体系统参数 |
| S06 | `UCrowdConfig` | 人群密度参数 |
| S06 | `UTimeOfDayConfig` | 时间段光照/参数 |
| S07 | `UInputCameraConfig` | 移动/摄像机参数 |
| S08 | `UDA_UIHUDConfig` | UI 动画/显示参数 |
| S10 | `UScoringConfig` | 评分公式权重和阈值 |

**为什么选择 UDataAsset 而非 DataTable**:
- `UDataAsset` 是强类型的 C++ 对象，属性有编译时检查
- `UDataTable` 适合行列表结构（如物品数据库），不适合系统配置
- `UDataAsset` 的 Editor 面板对设计师更友好（分类、Tooltip、Slider）

### 2. 命名约定

#### C++ 类命名

```
U + [OptionalPrefix] + [SystemName] + Config
```

前缀规则：
- 通用系统配置：直接 `U[System]Config`（如 `UStealthTrackingConfig`）
- 多变体数据（Schedule、Preset）：`UDA_[System]_[DataType]`（如 `UDA_TargetSchedule`）

#### .uasset 文件命名

```
DA_[System]_[Variant].uasset
```

| 示例 | 说明 |
|------|------|
| `DA_Stealth_Day_Normal.uasset` | S01 白天标准难度检测参数 |
| `DA_Stealth_Night_Normal.uasset` | S01 夜间标准难度检测参数 |
| `DA_Stealth_Day_Hard.uasset` | S01 白天困难难度 |
| `DA_AI_Parameters.uasset` | S02 AI 通用参数 |
| `DA_AI_Schedule_HanaMei_Ch1.uasset` | S02 花梅角色第1章日程 |
| `DA_RunLoop_Config.uasset` | S05 运行循环配置 |
| `DA_Cover_Config.uasset` | S06 掩体配置 |
| `DA_Crowd_Config.uasset` | S06 人群配置 |
| `DA_TimeOfDay_Day.uasset` | S06 白天环境配置 |
| `DA_TimeOfDay_Night.uasset` | S06 夜间环境配置 |
| `DA_InputCamera_Config.uasset` | S07 输入/摄像机配置 |
| `DA_UIHUD_Config.uasset` | S08 UI 配置 |
| `DA_Scoring_Config.uasset` | S10 评分配置 |

#### 目录结构

```
Content/Data/
  +-- Stealth/          DA_Stealth_*.uasset
  +-- AI/               DA_AI_*.uasset
  +-- RunLoop/          DA_RunLoop_*.uasset
  +-- Environment/      DA_Cover_*, DA_Crowd_*, DA_TimeOfDay_*.uasset
  +-- InputCamera/      DA_InputCamera_*.uasset
  +-- UI/               DA_UIHUD_*.uasset
  +-- Scoring/          DA_Scoring_*.uasset
```

### 3. DataAsset 引用与加载策略

```cpp
// ================================================================
// 子系统中的 DataAsset 引用方式
// ================================================================

UCLASS()
class STEALTHSYSTEM_API UStealthTrackingSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

private:
    // 硬引用 -- 始终加载（适用于核心系统配置）
    UPROPERTY()
    UStealthTrackingConfig* ActiveConfig;

    // DataAsset 路径 -- 在 DefaultGame.ini 或 ProjectSettings 中配置
    // 也可以通过 FRunConfig 动态指定
    TSoftObjectPtr<UStealthTrackingConfig> ConfigAssetPath;

    // 验证后的安全默认值
    FStealthTrackingDefaults HardcodedDefaults;
};
```

**加载时机**:
- **初始化加载**: Subsystem::Initialize() 中同步加载默认 DataAsset
- **运行时切换**: OnRunStarted 时根据 FRunConfig 中的 TimeOfDay/Difficulty 切换到对应变体
- **不在 Tick 中加载**: 热路径中仅读取已加载的 DataAsset 属性

**引用方式选择**:

| 场景 | 引用方式 | 原因 |
|------|---------|------|
| 系统核心配置（始终需要） | 硬引用 `UPROPERTY()` | 启动时必须可用 |
| 变体配置（按关卡/难度切换） | `TSoftObjectPtr<T>` + 同步加载 | 按需加载，减少初始内存 |
| FRunConfig 指定的配置 | `FSoftObjectPath` in FRunConfig | S05 广播时传递路径，接收方加载 |

### 4. 属性元数据规范

每个 DataAsset 属性必须包含以下元数据：

```cpp
UCLASS(BlueprintType)
class STEALTHSYSTEM_API UStealthTrackingConfig : public UDataAsset
{
    GENERATED_BODY()

public:
    // ================================================================
    // 距离阈值
    // ================================================================

    /** 近距离阈值（米）-- 低于此距离检测率急剧上升 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly,
              Category = "Detection|Distance",
              meta = (ClampMin = "0.5", ClampMax = "5.0",
                      UIMin = "0.5", UIMax = "5.0",
                      ToolTip = "D_proximity: 近距离阈值（米）"))
    float ProximityDistance = 2.0f;

    /** 最大跟踪距离（米）-- 超过此距离进入 LOST 状态 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly,
              Category = "Detection|Distance",
              meta = (ClampMin = "10.0", ClampMax = "50.0",
                      ToolTip = "D_max: 最大有效检测距离（米）"))
    float MaxTrackingDistance = 18.0f;

    /** LOST 触发距离（米）-- 超过此距离立即进入 LOST */
    UPROPERTY(EditAnywhere, BlueprintReadOnly,
              Category = "Detection|Distance",
              meta = (ClampMin = "20.0", ClampMax = "60.0",
                      ToolTip = "D_lost: 丢失目标距离（米）"))
    float LostDistance = 35.0f;

    // ================================================================
    // 状态机
    // ================================================================

    /** 迟滞阈值 -- 防止状态在边界值附近震荡 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly,
              Category = "Detection|StateMachine",
              meta = (ClampMin = "0.01", ClampMax = "0.15",
                      ToolTip = "theta_hyst: 状态转换迟滞值"))
    float HysteresisThreshold = 0.05f;

    // ... 其余参数 ...

    /** 验证所有属性值在合法范围内，返回 false 如果有非法值 */
    bool Validate(TArray<FString>& OutErrors) const;
};
```

**强制规则**:
1. 每个 `UPROPERTY` 必须有 `Category`（按功能分组）
2. 数值属性必须有 `ClampMin` / `ClampMax`（编辑器中限制范围）
3. 每个属性必须有 `ToolTip`（包含对应公式变量名，如 `D_proximity`）
4. 所有属性设置 C++ 默认值（即使 DataAsset 创建后会在编辑器中修改）
5. 使用 `EditAnywhere` + `BlueprintReadOnly`（设计师可编辑，运行时只读）

### 5. 热重载策略

| 场景 | 行为 | 实现方式 |
|------|------|---------|
| **Editor 中修改 DataAsset 属性** | 下次 PIE 运行自动生效 | UDataAsset 属性在 PIE Start 时重新读取 |
| **PIE 运行中修改 DataAsset** | 不实时生效（需停止 PIE 重新运行） | UE4 标准行为，不做特殊处理 |
| **开发期快速迭代** | 提供 Console Command 重新加载 | `Observer.ReloadConfig [SystemName]` |
| **打包版本** | 无热重载 | DataAsset 烘焙到 .pak 文件 |

```cpp
// ================================================================
// 开发期 Console Command 重载支持
// ================================================================

// 在 Subsystem 中注册:
static FAutoConsoleCommand ReloadStealthConfig(
    TEXT("Observer.ReloadConfig.Stealth"),
    TEXT("Reload stealth tracking DataAsset from disk"),
    FConsoleCommandDelegate::CreateLambda([]()
    {
        if (UStealthTrackingSubsystem* S =
            GEngine->GetGameInstance()->GetSubsystem<UStealthTrackingSubsystem>())
        {
            S->ReloadConfigFromAsset();
            UE_LOG(LogObserver, Log, TEXT("Stealth config reloaded"));
        }
    })
);

// 仅 Editor/Development 构建中编译（#if WITH_EDITOR）
```

### 6. 默认值回退机制

```cpp
// ================================================================
// 三级回退策略
// ================================================================

void UStealthTrackingSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Level 1: 尝试加载指定 DataAsset
    ActiveConfig = LoadObject<UStealthTrackingConfig>(
        nullptr, *ConfigAssetPath.ToString());

    if (!ActiveConfig)
    {
        // Level 2: 尝试加载默认路径的 DataAsset
        ActiveConfig = LoadObject<UStealthTrackingConfig>(
            nullptr,
            TEXT("/Game/Data/Stealth/DA_Stealth_Day_Normal.UStealthTrackingConfig"));

        if (!ActiveConfig)
        {
            // Level 3: 使用 C++ 硬编码默认值 (last resort)
            UE_LOG(LogObserver, Error,
                   TEXT("[StealthTracking] No DataAsset found! "
                        "Using hardcoded defaults. "
                        "Create DA_Stealth_Day_Normal in Content/Data/Stealth/"));
            bUsingHardcodedDefaults = true;
            // C++ 默认值已在 UStealthTrackingConfig 的成员初始化器中定义
            // 创建临时 CDO 用于读取默认值
            ActiveConfig = NewObject<UStealthTrackingConfig>();
        }
        else
        {
            UE_LOG(LogObserver, Warning,
                   TEXT("[StealthTracking] Specified DataAsset not found, "
                        "using default: DA_Stealth_Day_Normal"));
        }
    }

    // 验证加载的 DataAsset 值在合法范围内
    TArray<FString> ValidationErrors;
    if (!ActiveConfig->Validate(ValidationErrors))
    {
        for (const FString& Error : ValidationErrors)
        {
            UE_LOG(LogObserver, Warning,
                   TEXT("[StealthTracking] Config validation: %s"), *Error);
        }
        // 不回退 -- 使用 ClampMin/ClampMax 已经限制了编辑器输入
        // Validate() 检查的是逻辑一致性（如 ProximityDistance < MaxTrackingDistance）
    }
}
```

**回退层级总结**:

| 层级 | 触发条件 | 行为 | 日志级别 |
|------|---------|------|---------|
| Level 1 | 正常 | 加载指定 DataAsset | Log |
| Level 2 | 指定路径无效 | 加载默认路径 DataAsset | Warning |
| Level 3 | 默认路径也无效 | 使用 C++ 类默认值 (CDO) | Error |
| 验证失败 | 属性逻辑不一致 | 使用加载的值但打印警告 | Warning |

**关键约束**: Level 3 不应在正式构建中触发 -- CI 应检测 DataAsset 缺失。

### Architecture

```
DESIGN TIME (UE4 Editor)                    RUNTIME
==========================                  =======

 Content/Data/Stealth/                      UStealthTrackingSubsystem
 +----------------------------+             +---------------------------+
 | DA_Stealth_Day_Normal      |  LoadObj    |                           |
 |                            |------------>| ActiveConfig (UDataAsset*)|
 | ProximityDistance: 2.0     |             |                           |
 | MaxTrackingDistance: 18.0  |             | GetDetectionRate():       |
 | HysteresisThreshold: 0.05 |             |   return ActiveConfig->   |
 | ...                        |             |     DetectionRate;        |
 +----------------------------+             +---------------------------+
                                                       |
 Content/Data/Stealth/                                 | OnRunStarted
 +----------------------------+                        | (FRunConfig has
 | DA_Stealth_Night_Normal    |  Runtime               |  TimeOfDay=NIGHT)
 |                            |  Switch                |
 | ProximityDistance: 1.5     |<-----------------------+
 | MaxTrackingDistance: 15.0  |
 | ...                        |
 +----------------------------+


FALLBACK CHAIN:
===============

  [1] Specified Asset Path --> [2] Default Asset Path --> [3] C++ CDO Defaults
         |                           |                          |
      (normal)                   (Warning)                   (Error)
```

### Key Interfaces

```cpp
// ================================================================
// DataAsset 基类约束（建议但不强制继承）
// ================================================================

/**
 * 所有 Observer 系统的 DataAsset 建议实现 Validate() 方法。
 * 检查逻辑一致性（如距离递增关系），不检查范围
 * （范围由 UPROPERTY ClampMin/ClampMax 在编辑器中保证）。
 */

// 示例 Validate 实现:
bool UStealthTrackingConfig::Validate(TArray<FString>& OutErrors) const
{
    bool bValid = true;

    if (ProximityDistance >= MaxTrackingDistance)
    {
        OutErrors.Add(FString::Printf(
            TEXT("ProximityDistance (%.1f) must be < MaxTrackingDistance (%.1f)"),
            ProximityDistance, MaxTrackingDistance));
        bValid = false;
    }

    if (MaxTrackingDistance >= LostDistance)
    {
        OutErrors.Add(FString::Printf(
            TEXT("MaxTrackingDistance (%.1f) must be < LostDistance (%.1f)"),
            MaxTrackingDistance, LostDistance));
        bValid = false;
    }

    // ... 其他逻辑一致性检查 ...

    return bValid;
}

// ================================================================
// 子系统 DataAsset 加载标准模式
// ================================================================

// 每个子系统提供以下方法:
void ReloadConfigFromAsset();     // 开发期 Console Command
const UDataAsset* GetActiveConfig() const;  // 只读访问（调试用）
bool IsUsingDefaultConfig() const;  // 是否回退到了默认配置
```

### Implementation Guidelines

1. **一个系统可以有多个 DataAsset 类**: S02 有 `UDA_AIParameters`（通用参数）和 `UDA_TargetSchedule`（日程配置）。S06 有 Cover/Crowd/TimeOfDay 三个配置。

2. **DataAsset 不包含运行时状态**: DataAsset 只存储配置参数，不存储运行时变量（如当前 DetectionLevel）。运行时状态属于 Subsystem。

3. **DataAsset 属性全部 BlueprintReadOnly**: 运行时不应通过 Blueprint 修改配置。如需运行时覆盖（如技能系统修改检测率），使用 Subsystem 内部的覆盖变量，不直接改 DataAsset。

4. **版本控制策略**: DataAsset 的 `.uasset` 文件是二进制格式。为避免合并冲突：
   - 每个系统的 DataAsset 由该系统的负责人独占修改
   - 使用文件锁（`git lfs lock`）在修改时锁定
   - 平衡调整记录在 `design/balance/` 文本文件中，DataAsset 值仅由一人同步

5. **FRunConfig 中的 DataAsset 路径**:
   ```cpp
   USTRUCT(BlueprintType)
   struct FRunConfig
   {
       GENERATED_BODY()

       // ... 其他字段 ...

       /** S01 使用的 DataAsset（根据 TimeOfDay + Difficulty 选择） */
       UPROPERTY()
       TSoftObjectPtr<UStealthTrackingConfig> StealthConfig;

       /** S02 使用的日程 DataAsset */
       UPROPERTY()
       TSoftObjectPtr<UDA_TargetSchedule> TargetSchedule;
   };
   ```

6. **CI 验证**: 添加自动化测试，验证所有 `Content/Data/` 下的 DataAsset 均可正常加载且通过 Validate()。

## Alternatives Considered

### Alternative 1: DataTable (.csv / .json)

- **Description**: 使用 UE4 DataTable，数据存储在 CSV/JSON 文件中导入
- **Pros**: 文本格式，Git 合并友好；批量编辑容易（用 Excel/Google Sheets）
- **Cons**: 弱类型（行列结构，无嵌套）；不支持 UPROPERTY 元数据（ClampMin/Max, Category）；设计师需要学习外部工具工作流；不适合"一个系统一组参数"的配置模式
- **Estimated Effort**: 低
- **Rejection Reason**: DataTable 适合大量同质行（如道具数据库、对话文本），不适合系统级配置。我们的参数是"每系统一组异质属性"，UDataAsset 的强类型属性面板更适合

### Alternative 2: .ini / Config 文件

- **Description**: 使用 UE4 的 Config 系统（`GConfig`, `DefaultGame.ini`）存储参数
- **Pros**: 纯文本，Git 友好；可在不打开 Editor 的情况下修改；UE4 原生支持
- **Cons**: 无 Editor 面板（设计师不熟悉 .ini 格式）；无范围验证（任何值都能写入）；不支持多变体切换（需要手动管理 Section 名）；与 UE4 的 Asset 工作流脱节
- **Estimated Effort**: 低
- **Rejection Reason**: 设计师友好性差；缺乏 UPROPERTY 的类型安全和编辑器支持；多变体管理复杂

### Alternative 3: Blueprint 派生配置类

- **Description**: 为每个系统配置创建 Blueprint 子类（如 `BP_StealthConfig : UStealthTrackingConfig`），在 Blueprint Editor 中编辑默认值
- **Pros**: Blueprint 原生工作流；可以在 Blueprint 中添加计算属性
- **Cons**: 配置类不应有逻辑（它是纯数据）；Blueprint 子类增加资产数量和加载开销；不如 DataAsset 直观（Blueprint 暗示"有行为"，DataAsset 暗示"纯数据"）
- **Estimated Effort**: 中
- **Rejection Reason**: 概念不清晰（数据 vs 行为）；DataAsset 专为纯数据设计，语义更准确

## Consequences

### Positive

- **零硬编码**: 满足架构原则 P2，所有可调参数集中在 DataAsset 中，C++ 代码中无 magic number
- **设计师自助迭代**: 设计师在 Editor 中修改 DataAsset 属性面板，无需程序员参与，无需重新编译
- **多变体支持**: 同一系统可以有多个 DataAsset（Day/Night, Normal/Hard），通过 FRunConfig 动态切换
- **编辑器安全**: ClampMin/ClampMax 在编辑器层面阻止非法输入，Validate() 在运行时检查逻辑一致性
- **永不崩溃**: 三级回退机制保证即使 DataAsset 缺失或损坏，游戏也能使用默认值运行
- **调试友好**: Console Command `Observer.ReloadConfig.[System]` 支持开发期快速迭代

### Negative

- **二进制资产合并冲突**: `.uasset` 无法文本合并，需要文件锁或独占修改策略
- **DataAsset 增殖**: 11 个系统 x 多个变体 = 可能产生 30+ 个 DataAsset 文件，需要纪律性管理
- **运行时切换复杂度**: 按 TimeOfDay/Difficulty 切换 DataAsset 增加了初始化逻辑复杂度
- **CDO 回退隐患**: Level 3 回退使用 NewObject 创建临时 DataAsset，如果此路径频繁触发则暗示资产管理问题

### Neutral

- DataAsset 不参与存档序列化 -- 配置参数不需要持久化（每次运行从资产加载）
- 热重载不支持 PIE 运行中实时更新 -- 这是 UE4 标准行为，不引入新限制

## Risks

| Risk | Probability | Impact | Mitigation |
|------|------------|--------|-----------|
| 设计师设置逻辑不一致的值（如 ProximityDist > MaxDist） | 中 | 中 | Validate() 函数在初始化时检查并打印 Warning |
| DataAsset 文件被误删除或丢失 | 低 | 中 | 三级回退机制 + CI 检查所有 DataAsset 存在 |
| 多人同时编辑同一 DataAsset 导致冲突 | 中 | 低 | 文件锁策略（git lfs lock）+ 系统负责人独占 |
| DataAsset 变体过多导致管理混乱 | 中 | 低 | 严格命名约定 + 目录结构 + 审批流程 |
| UE5 迁移时 UDataAsset API 变更 | 极低 | 低 | UDataAsset 是 UE5 中继续存在的基础类型 |

## Performance Implications

| Metric | Before | Expected After | Budget |
|--------|--------|---------------|--------|
| CPU (frame time) | N/A | +0ms（属性读取是直接内存访问） | 16.6ms |
| Memory | N/A | ~0.5-1MB（所有 DataAsset 实例） | 无硬限制 |
| Load Time | N/A | +0.1-0.3s（启动时同步加载所有 DataAsset） | < 5s 总启动 |
| Runtime Switch | N/A | ~5ms（OnRunStarted 时加载变体 DataAsset） | 不在帧预算内 |

## Migration Plan

本项目为绿地开发，无需迁移。

**创建顺序建议**:
1. 首先创建每个系统的 DataAsset C++ 类（定义 UPROPERTY，含默认值）
2. 然后在 Editor 中创建默认 DataAsset 实例（`DA_[System]_[DefaultVariant].uasset`）
3. 系统实现时引用对应 DataAsset
4. 平衡调整阶段创建变体 DataAsset

**UE5 迁移注意事项**:
1. 考虑升级到 `UPrimaryDataAsset` 以利用 Asset Bundle 和 AssetManager 自动发现
2. `.uasset` 格式可能需要通过 UE5 Editor 重新保存（标准迁移流程）
3. 核心的 UPROPERTY 声明方式不变

**Rollback plan**: 若 DataAsset 模式在原型中不便于快速迭代（不太可能），可临时改为 .ini 配置文件，迁移成本约 3 天。

## Validation Criteria

- [ ] 每个系统的 DataAsset C++ 类编译通过，在 Editor 中可创建实例
- [ ] 所有 UPROPERTY 有 Category、ClampMin/Max、ToolTip
- [ ] 修改 DataAsset 后重启 PIE，新值生效
- [ ] 删除 DataAsset 文件后启动 PIE，系统使用默认值运行且不崩溃（Level 3 回退）
- [ ] Console Command `Observer.ReloadConfig.Stealth` 在 Development 构建中正常工作
- [ ] Validate() 检测到 ProximityDistance >= MaxTrackingDistance 时输出 Warning
- [ ] 命名约定一致：所有 Content/Data/ 下的资产遵循 `DA_[System]_[Variant]` 格式

## GDD Requirements Addressed

| GDD Document | System | Requirement | How This ADR Satisfies It |
|-------------|--------|-------------|--------------------------|
| `docs/architecture/architecture.md` | All | Section 10 P2: 零硬编码游戏值 | 所有可调参数存储在 UDataAsset 中，C++ 代码无 magic number |
| `docs/architecture/architecture.md` | All | Section 10 P5: 缺失依赖优雅降级 | 三级回退机制：DataAsset 缺失时使用 C++ 默认值，不崩溃 |
| `design/gdd/stealth-tracking-system.md` | S01 | TR-S01-012: 所有检测参数存储在 UStealthTrackingConfig DataAsset | UStealthTrackingConfig 继承 UDataAsset，存储所有检测公式参数 |
| `design/gdd/stealth-tracking-system.md` | S01 | TR-S01-005: 距离区域 D_proximity=2m, D_optimal_max=8m, D_max=18m, D_lost=35m | DataAsset 属性含 ClampMin/Max 和默认值，设计师可调 |
| `design/gdd/character-ai-system.md` | S02 | TR-S02-004: 日程系统由 UDA_TargetSchedule DataAsset 驱动 | UDA_TargetSchedule 继承 UDataAsset，每角色每章节一个变体 |
| `design/gdd/character-ai-system.md` | S02 | TR-S02-009: 所有 AI 参数在 UDA_AIParameters DataAsset | UDA_AIParameters 继承 UDataAsset |
| `design/gdd/run-loop-management.md` | S05 | TR-S05-008: 所有调优参数在 DataAsset (BP_RunLoopManagerConfig) | URunLoopConfig 继承 UDataAsset |
| `design/gdd/urban-environment-system.md` | S06 | TR-S06-003: CrowdDensityGrid 200cm cells, Gaussian, 0.5s 刷新 | UCrowdConfig DataAsset 存储 CellSize, GaussianSigma, RefreshInterval |
| `design/gdd/urban-environment-system.md` | S06 | TR-S06-004: TimeOfDay 静态每关卡 | UTimeOfDayConfig DataAsset 按 Day/Night 提供不同参数集 |
| `design/gdd/input-camera-system.md` | S07 | TR-S07-009: 所有参数在 UInputCameraConfig DataAsset | UInputCameraConfig 继承 UDataAsset |
| `design/gdd/scoring-rating-system.md` | S10 | TR-S10-006: 所有权重和阈值在 UScoringConfig DataAsset | UScoringConfig 继承 UDataAsset |
| `design/gdd/ui-hud-system.md` | S08 | TR-S08-003: 检测仪表色阶映射、0.2s 颜色 Lerp | DA_UIHUDConfig 存储 ColorLerpDuration 等 UI 参数 |

## Related

- **ADR-001** (GameInstanceSubsystem Pattern): 子系统在 Initialize() 中加载 DataAsset，生命周期由 ADR-001 决定
- **ADR-002** (Event Bus Delegates): OnRunStarted 事件携带 FRunConfig（含 DataAsset 路径），驱动运行时 DataAsset 切换
- **ADR-005** (Initialization Order): 定义 DataAsset 加载在初始化序列中的位置
- `docs/architecture/architecture.md` Section 7 (Content/Data 目录结构), Section 10 (P2: DataAsset-Driven Configuration)
