# ADR-005: Initialization Order Contract

## Status

Accepted

## Date

2026-04-29

## Last Verified

2026-04-29

## Decision Makers

Technical Director (solo review)

## Summary

11 个游戏子系统在 UGameInstance::Init() 期间的创建顺序未被 UE4 引擎保证，但系统间
存在初始化依赖（如 S05 恢复数据前 S11 必须完成读档）。本 ADR 定义了一个显式的两阶段
初始化合同：UE4 引擎阶段（Subsystem 创建）+ 自定义 PostInit 阶段（有序初始化），
确保所有系统以正确顺序完成数据恢复和事件绑定。

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Unreal Engine 4.26.2 (Prototype) / Unreal Engine 5.7 (Production) |
| **Domain** | Core |
| **Knowledge Risk** | LOW -- UGameInstanceSubsystem 自 UE 4.24 起稳定，Initialize() 行为在训练数据中有充分文档 |
| **References Consulted** | UE4 Source: `GameInstanceSubsystem.h`, `docs/architecture/architecture.md` Section 5.4 |
| **Post-Cutoff APIs Used** | None |
| **Verification Required** | 验证 UGameInstanceSubsystem::Initialize() 在 UE 4.26.2 中的实际调用顺序是否等于模块加载顺序 |

> **Note**: UE5 保留了 UGameInstanceSubsystem API。迁移到 UE5.7 时，
> 需要重新验证 Initialize() 调用顺序是否发生变化，但自定义 PostInit 阶段
> 不依赖引擎顺序保证，因此迁移风险低。

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | ADR-004 (ObserverCore Shared Types) -- PostInit 函数参数使用共享类型 |
| **Enables** | ADR-006 (Dual Detection Sync), ADR-007 (Narrative Lock) -- 两者都依赖初始化顺序保证 |
| **Blocks** | 所有 Subsystem 的 Initialize() 和 PostInit() 实现 |
| **Ordering Note** | 在 ADR-004 之后、ADR-006/007 之前实施 |

## Context

### Problem Statement

UE4 的 `UGameInstanceSubsystem::Initialize()` 调用顺序取决于模块加载顺序，
而模块加载顺序由 `.uproject` 文件中的模块列表和编译器链接顺序决定——这不是一个
可靠的、文档化的保证。

我们的系统存在以下初始化依赖：

```
S11 (Save) 必须先加载存档数据
  -> S05 (RunLoop) 才能恢复 ProgressData
  -> S03 (Narrative) 才能恢复 NarrativeState
  -> S10 (Scoring) 才能恢复 RatingData

S06 (Environment) 必须初始化 NavMesh 和 CoverPoints
  -> S02 (AI) 才能开始 Behavior Tree 执行
  -> S01 (Stealth) 才能开始 LOS 查询

S03 (Narrative) 必须提供 TriggerConfigs
  -> S02 (AI) 才能配置叙事触发路径点
```

如果不显式控制顺序：
- S05 可能在 S11 加载完成前尝试恢复数据 -> 空指针或无效数据
- S02 可能在 S06 NavMesh 就绪前开始寻路 -> 路径无效
- 在不同平台上可能表现不同（链接顺序差异）

### Current State

架构文档 Section 5.4 描述了期望的初始化序列，但没有定义为绑定合同，也没有指定
如何在代码中强制执行。

### Constraints

- UE4 不提供 UGameInstanceSubsystem 的排序控制 API（没有优先级参数）
- Initialize() 在 UGameInstance::Init() 内部被引擎自动调用，无法跳过或延迟
- Level Actor (S06 AUrbanLevelManager) 的 BeginPlay 发生在关卡加载后，与 Subsystem 初始化不在同一时间点
- 所有 Subsystem 必须在第一帧渲染前完成初始化

### Requirements

- 定义所有系统的初始化先后顺序，消除对引擎隐式顺序的依赖
- 区分"引擎启动初始化"（一次性，GameInstance 生命周期）和"每次运行初始化"（OnRunStarted 触发）
- 初始化失败时，依赖该系统的后续系统必须收到错误通知
- 初始化顺序必须可在日志中审计（开发模式下打印每个阶段的耗时）

## Decision

采用**两阶段初始化**模式：

### Phase 1: Engine Init（UE4 自动，不依赖顺序）

UE4 自动调用每个 Subsystem 的 `Initialize()`。此阶段仅做：
- 分配内存
- 设置默认值
- 绑定引擎回调

**关键规则**：Phase 1 中**不得**访问其他 Subsystem、不得加载文件、不得发射事件。

### Phase 2: PostInit（自定义，严格有序）

由 `UObserverGameInstance` 在 `Init()` 末尾手动调用，按固定顺序逐一触发。

### Architecture

```
UGameInstance::Init()
  |
  |  [Phase 1] UE4 自动调用（顺序不可控，不依赖顺序）
  |  +-- USaveSystemSubsystem::Initialize()          仅分配内存
  |  +-- URunLoopManagerSubsystem::Initialize()       仅分配内存
  |  +-- UNarrativeManager::Initialize()              仅分配内存
  |  +-- UScoringRatingSubsystem::Initialize()        仅分配内存
  |  +-- UStealthTrackingSubsystem::Initialize()      仅分配内存
  |  +-- (其他 Subsystem...)                           仅分配内存
  |
  |  [Phase 2] UObserverGameInstance::PostInitSystems() 手动调用（严格有序）
  |
  |  Step 1: S11.PostInit()
  |           - 检测 SaveSlot 存在性
  |           - LoadFromSlot("slot_auto")
  |           - 校验 CRC32
  |           - 检测崩溃恢复标记 (bRunInProgress)
  |           - 完成后: bSaveDataReady = true
  |
  |  Step 2: S05.PostInit(SaveData)
  |           - 前提条件: S11.bSaveDataReady == true
  |           - RestoreProgressData()
  |           - 构建 ChapterAvailability
  |           - 构建 UnlockRegistry
  |           - 注册 S11 崩溃恢复处理
  |           - 完成后: bProgressReady = true
  |
  |  Step 3: S03.PostInit(SaveData)
  |           - 前提条件: S05.bProgressReady == true (读取 ChapterState)
  |           - RestoreNarrativeState()
  |           - 恢复 PersistentFlags
  |           - 恢复 SeenNodeIDs
  |           - 完成后: bNarrativeReady = true
  |
  |  Step 4: S10.PostInit(SaveData)
  |           - 前提条件: S05.bProgressReady == true
  |           - RestoreRatingData()
  |           - 完成后: bScoringReady = true
  |
  |  Step 5: S01.PostInit()
  |           - 前提条件: 无 (S01 在运行时才需要 S02/S06 数据)
  |           - 绑定 S03.IsNarrativeLocked 查询
  |           - 加载 DataAsset 默认配置
  |           - 完成后: bStealthReady = true
  |
  |  Step 6: S08.PostInit()
  |           - 前提条件: S05.bProgressReady == true (需要 LobbyMenuData)
  |           - 绑定所有事件 Delegate
  |           - 完成后: bUIReady = true
  |
  |  -- Phase 2 完成 --
  |
  v
  S05 进入 LOBBY 状态 -> S08 显示 LobbyMenuScreen
  |
  |  [每次运行初始化] OnRunStarted(RunConfig) 触发
  |
  |  Step 7a: S06.ApplyTimeOfDayPreset(TimeOfDay)    关卡 Actor BeginPlay
  |           - 初始化 NavMesh, CoverPoints, CrowdZones
  |           - 生成 Crowd NPCs
  |
  |  Step 7b: S02.OnRunStarted(RunConfig)             等待 S06 就绪
  |           - 前提条件: S06 NavMesh 初始化完成
  |           - 加载 TargetSchedule
  |           - 初始化 AlertLevel=0, AIState=ROUTINE
  |           - 从 S03 获取 NarrativeTriggerConfigs
  |           - 开始 Behavior Tree 执行
  |
  |  Step 7c: S01.OnRunStarted(RunConfig)
  |           - MissionStartGracePeriod 开始 (2.0s)
  |           - DetectionLevel 强制为 0.0
  |
  |  Step 7d: S03.OnRunStarted(RunConfig)
  |           - 加载章节 JSON 数据
  |           - 构建 SessionFlags (空)
  |
  |  Step 7e: S10.OnRunStarted(RunConfig)
  |           - 重置 FCurrentRunMetrics
  |
  |  Step 7f: S11.OnRunStarted(RunConfig)
  |           - 设置 bRunInProgress=true
  |           - StartAutoSaveTimer()
```

### Key Interfaces

```cpp
// ================================================================
// UObserverGameInstance : UGameInstance
// ================================================================

class UObserverGameInstance : public UGameInstance
{
    GENERATED_BODY()

public:
    virtual void Init() override;

private:
    /**
     * Phase 2: 有序初始化所有子系统。
     * 在 UGameInstance::Init() 末尾、第一帧渲染前调用。
     * 任何 PostInit 步骤失败将中止后续步骤并进入安全模式。
     */
    void PostInitSystems();

    /**
     * 验证 Phase 2 前提条件。
     * 检查所有 Required Subsystem 是否已被 UE4 成功创建。
     */
    bool ValidateSubsystemsCreated() const;
};

// ================================================================
// 每个 Subsystem 的 PostInit 接口约定
// ================================================================

// S11 -- 第一个初始化，无前提条件
// USaveSystemSubsystem
UFUNCTION()
void PostInit();
// 输出: bSaveDataReady = true; 提供 GetLoadedSaveData()

// S05 -- 第二个初始化，依赖 S11
// URunLoopManagerSubsystem
UFUNCTION()
void PostInit(const UObserverSaveGame* SaveData);
// 前提: SaveData != nullptr (S11.PostInit 已完成)
// 输出: bProgressReady = true

// S03 -- 第三个初始化，依赖 S05 (Chapter 状态)
// UNarrativeManager
UFUNCTION()
void PostInit(const UObserverSaveGame* SaveData);
// 前提: S05 已恢复 ChapterState
// 输出: bNarrativeReady = true

// S10 -- 第四个初始化，依赖 S05
// UScoringRatingSubsystem
UFUNCTION()
void PostInit(const UObserverSaveGame* SaveData);
// 输出: bScoringReady = true

// S01 -- 第五个初始化
// UStealthTrackingSubsystem
UFUNCTION()
void PostInit();
// 输出: bStealthReady = true

// S08 -- 最后初始化，依赖 S05 (LobbyMenuData)
// UIHUDManager (或通过 S05 事件触发)
UFUNCTION()
void PostInit();
// 输出: bUIReady = true
```

```cpp
// ================================================================
// UObserverGameInstance::Init() 实现骨架
// ================================================================

void UObserverGameInstance::Init()
{
    Super::Init();  // Phase 1: UE4 自动创建所有 Subsystem

    if (!ValidateSubsystemsCreated())
    {
        UE_LOG(LogObserver, Fatal,
            TEXT("Critical subsystem missing. Cannot start game."));
        return;
    }

    PostInitSystems();  // Phase 2: 有序初始化
}

void UObserverGameInstance::PostInitSystems()
{
    double PhaseStartTime = FPlatformTime::Seconds();

    // Step 1: S11 Save (无依赖)
    auto* SaveSys = GetSubsystem<USaveSystemSubsystem>();
    SaveSys->PostInit();
    UE_LOG(LogObserver, Log,
        TEXT("[PostInit] Step 1/6: S11 Save complete (%.1fms)"),
        (FPlatformTime::Seconds() - PhaseStartTime) * 1000.0);

    const UObserverSaveGame* SaveData = SaveSys->GetLoadedSaveData();
    // SaveData 可能为 nullptr (首次运行或存档损坏) -- 各系统必须处理 nullptr

    // Step 2: S05 RunLoop (依赖 S11)
    auto* RunLoop = GetSubsystem<URunLoopManagerSubsystem>();
    RunLoop->PostInit(SaveData);

    // Step 3: S03 Narrative (依赖 S05)
    auto* Narrative = GetSubsystem<UNarrativeManager>();
    Narrative->PostInit(SaveData);

    // Step 4: S10 Scoring (依赖 S05)
    auto* Scoring = GetSubsystem<UScoringRatingSubsystem>();
    Scoring->PostInit(SaveData);

    // Step 5: S01 Stealth (运行时依赖 S02/S06，初始化无依赖)
    auto* Stealth = GetSubsystem<UStealthTrackingSubsystem>();
    Stealth->PostInit();

    // Step 6: S08 UI (依赖 S05 for LobbyData)
    // 注意: S08 是 UMG Widget 系统，可能通过 S05 事件触发初始化
    // 而非直接 PostInit 调用（取决于实现）

    double TotalTime = (FPlatformTime::Seconds() - PhaseStartTime) * 1000.0;
    UE_LOG(LogObserver, Log,
        TEXT("[PostInit] All systems initialized in %.1fms"), TotalTime);

    // 进入 LOBBY 状态
    RunLoop->EnterLobbyState();
}

bool UObserverGameInstance::ValidateSubsystemsCreated() const
{
    bool bAllPresent = true;
    bAllPresent &= (GetSubsystem<USaveSystemSubsystem>() != nullptr);
    bAllPresent &= (GetSubsystem<URunLoopManagerSubsystem>() != nullptr);
    bAllPresent &= (GetSubsystem<UNarrativeManager>() != nullptr);
    bAllPresent &= (GetSubsystem<UScoringRatingSubsystem>() != nullptr);
    bAllPresent &= (GetSubsystem<UStealthTrackingSubsystem>() != nullptr);
    return bAllPresent;
}
```

### Implementation Guidelines

1. **Phase 1 绝对禁止事项**
   - `Initialize()` 中不得调用 `GetGameInstance()->GetSubsystem<T>()`
   - `Initialize()` 中不得触发 Delegate
   - `Initialize()` 中不得读写文件
   - `Initialize()` 仅用于：内存分配、成员变量默认值设置、简单的自身状态初始化

2. **PostInit 错误处理**
   - 每个 PostInit 必须返回 `bool`（文档中的 `void` 仅为简化）
   - 如果 S11.PostInit() 失败（存档损坏），SaveData 应为 nullptr
   - 后续系统收到 nullptr SaveData 时，必须使用新游戏默认值（而非崩溃）
   - 任何系统 PostInit 失败不阻塞其他系统（降级模式优于崩溃）

3. **每次运行初始化 (OnRunStarted)**
   - S06 是 Level Actor，在关卡加载时的 BeginPlay 中初始化
   - S02 在 OnRunStarted handler 中必须等待 S06 就绪信号
   - 使用 S06 的 `OnEnvironmentReady` Delegate 通知 S02 可以开始
   - S01/S03/S10 的 OnRunStarted 处理可以并行（无相互依赖）

4. **日志审计**
   - 开发构建中，每个 PostInit 步骤记录开始时间和结束时间
   - 格式：`[PostInit] Step N/6: SXX SystemName complete (X.Xms)`
   - Shipping 构建中移除计时日志（保留错误日志）

5. **S06 <-> S02 运行时初始化同步**
   ```cpp
   // S06 AUrbanLevelManager::BeginPlay() 末尾
   OnEnvironmentReady.Broadcast();

   // S02 UAIController_Target::OnRunStarted()
   // 绑定 S06 就绪信号
   UrbanLevelManager->OnEnvironmentReady.AddDynamic(
       this, &UAIController_Target::OnEnvironmentReady);
   ```

## Alternatives Considered

### Alternative 1: 依赖 UE4 模块加载顺序

- **Description**: 通过控制 .uproject 中的模块列表顺序来隐式控制 Initialize() 顺序
- **Pros**: 不需要自定义代码；UE4 引擎自动处理
- **Cons**: UE4 文档不保证 Subsystem Initialize() 顺序等于模块加载顺序；
  不同平台链接器行为可能不同；不可审计（无日志）；当项目迁移到 UE5 时，
  模块加载行为可能改变
- **Estimated Effort**: 零代码（但风险极高）
- **Rejection Reason**: 依赖未文档化的隐式行为，在多平台和引擎版本迁移中不可靠

### Alternative 2: Subsystem 内部依赖解析（懒加载模式）

- **Description**: 每个 Subsystem 在首次被访问时检查依赖是否就绪，如果没有就等待
  或自行触发依赖初始化
- **Pros**: 去中心化，每个系统自包含；无需中央编排
- **Cons**: 初始化顺序难以追踪和调试；可能产生循环等待；首帧延迟不可预测；
  降低代码可读性（每个 getter 都需要 `EnsureInitialized()` 守卫）
- **Estimated Effort**: 单系统更低，但总体复杂度更高
- **Rejection Reason**: 对于 6 个明确的初始化步骤，中央编排比分布式等待更清晰可控

### Alternative 3: 使用 UE4 的 FAutoConsoleCommand 注册初始化优先级

- **Description**: 模仿 UE4 内部的模块初始化机制，用自定义优先级数值控制顺序
- **Pros**: 每个系统可以声明自己的优先级（如 S11=100, S05=200）
- **Cons**: 过度工程化；优先级数字容易冲突；UE4 没有为 Subsystem 提供原生优先级接口
- **Estimated Effort**: 高于中央编排方案
- **Rejection Reason**: 引入新的抽象层解决一个简单的线性序列问题，不值得

## Consequences

### Positive

- 初始化顺序作为代码合同存在于 `PostInitSystems()` 中，IDE 可跳转，Git 可追踪
- 每个系统的 PostInit 前提条件明确标注，新开发者一目了然
- 开发日志提供完整的初始化计时数据，性能问题可早期发现
- SaveData 为 nullptr 时的降级路径被显式要求，提升鲁棒性

### Negative

- `UObserverGameInstance::PostInitSystems()` 成为中央协调点——添加新系统需修改此函数
  - 缓解措施：MVP 只有 11 个系统，不太可能频繁添加新 Subsystem
- Phase 1 的限制（不得访问其他 Subsystem）需要开发者自律
  - 缓解措施：Code review checklist；CI 可检查 Initialize() 中是否包含 GetSubsystem 调用

### Neutral

- S06、S07 不是 UGameInstanceSubsystem（S06 是 Level Actor，S07 是 Character），
  它们的初始化在关卡加载阶段而非 GameInstance::Init() 阶段
- S02 是 AAIController，在 Pawn Spawn 时初始化，同样不在 PostInitSystems 中
- S04（Character Customization）和 S09（Audio）的初始化无前提条件，可并行或任意顺序

## Risks

| Risk | Probability | Impact | Mitigation |
|------|------------|--------|-----------|
| S11 加载大存档导致 PostInit 阻塞主线程超过 100ms | LOW | MEDIUM | 存档文件小于 1MB（MVP 数据量）；如果增长，S11.PostInit 可改为异步+加载屏幕 |
| 新系统忘记在 PostInitSystems 中注册 | MEDIUM | LOW | PostInitSystems 函数头注释列出完整清单；Sprint review 检查 |
| S06 OnEnvironmentReady 在 S02 绑定前已触发（竞态） | LOW | HIGH | S06 缓存 bEnvironmentReady 标记；S02 绑定时检查标记，如果已就绪则立即回调 |
| UE5 迁移改变 GameInstance::Init() 时序 | LOW | MEDIUM | PostInitSystems 不依赖引擎顺序（Phase 2 全手动），迁移风险仅在 Phase 1 |

## Performance Implications

| Metric | Before | Expected After | Budget |
|--------|--------|---------------|--------|
| CPU (Init time) | N/A | ~50ms (6 steps total) | < 200ms |
| CPU (per step) | N/A | ~5-10ms average | < 50ms per step |
| Memory | N/A | +0KB（无额外内存，仅调用顺序控制） | N/A |
| First frame delay | N/A | +50ms (PostInit before first render) | < 200ms |

## Migration Plan

无需迁移——这是初始架构决策，在任何 Subsystem 实现之前生效。

1. 创建 `UObserverGameInstance` 类，Override `Init()`
2. 实现 `PostInitSystems()` 框架（6 步，每步 TODO 占位）
3. 在 Project Settings 中将 GameInstance 设为 `UObserverGameInstance`
4. 实现 S11 的 `PostInit()`（第一个有实质逻辑的 Subsystem）
5. 逐个实现其他系统的 `PostInit()`
6. 实现 S06 的 `OnEnvironmentReady` Delegate 和 S02 的绑定

**Rollback plan**: 如果两阶段模式过于复杂，可退化为单阶段模式——在 Initialize()
中直接进行初始化，但需手动确保 .uproject 中的模块顺序正确。风险参见 Alternative 1。

## Validation Criteria

- [ ] PostInitSystems 中每个步骤的执行顺序在日志中可审计
- [ ] S05 在 S11 加载数据后才恢复 ProgressData（日志时间戳验证）
- [ ] S03 在 S05 恢复后才恢复 NarrativeState
- [ ] SaveData 为 nullptr 时（首次启动），所有系统使用默认值正常启动
- [ ] S06.OnEnvironmentReady 和 S02 绑定无竞态（S02 晚绑定也能正确回调）
- [ ] 整个 PostInitSystems 耗时 < 200ms（开发机器上）
- [ ] Phase 1 的 Initialize() 中无 GetSubsystem 调用（静态分析或 Code Review 验证）

## GDD Requirements Addressed

| GDD Document | System | Requirement | How This ADR Satisfies It |
|-------------|--------|-------------|--------------------------|
| `design/gdd/save-system.md` | S11 | TR-S11-001: CRC32 校验 + TR-S11-005: 崩溃恢复 | S11 作为第一个 PostInit 步骤加载并校验存档，崩溃恢复标记在此阶段检测 |
| `design/gdd/run-loop-management.md` | S05 | TR-S05-001: 宏观状态机 LOBBY 入口 | S05 PostInit 后进入 LOBBY 状态，依赖 S11 提供的存档数据 |
| `design/gdd/run-loop-management.md` | S05 | TR-S05-007: UGameInstanceSubsystem 跨关卡持久 | PostInit 在 GameInstance 级别执行，确保 Subsystem 在关卡切换后仍持有正确状态 |
| `design/gdd/branching-narrative-system.md` | S03 | TR-S03-002: PersistentFlags 恢复 | S03 PostInit 在 S05 之后执行，确保 ChapterState 已就绪供 S03 引用 |
| `design/gdd/branching-narrative-system.md` | S03 | TR-S03-004: SeenNodeIDs 恢复 | S03 PostInit 从 SaveData 恢复已看过的节点列表 |
| `design/gdd/character-ai-system.md` | S02 | TR-S02-004: Schedule waypoint 初始化 | S02 OnRunStarted 中等待 S06 NavMesh 就绪后才加载 TargetSchedule |
| `design/gdd/stealth-tracking-system.md` | S01 | TR-S01-009: MissionStartGracePeriod | S01 OnRunStarted 中启动 2.0s 宽限期，确保在 S02/S06 之后开始检测 |
| `design/gdd/scoring-rating-system.md` | S10 | TR-S10-006: DataAsset 配置加载 | S10 PostInit 恢复历史 Rating 数据，OnRunStarted 中重置当次指标 |
| `design/gdd/urban-environment-system.md` | S06 | TR-S06-001: NavMesh 初始化 | S06 在关卡 BeginPlay 中初始化，通过 OnEnvironmentReady 通知 S02 |
| `design/gdd/ui-hud-system.md` | S08 | TR-S08-001: Screen state machine | S08 PostInit 绑定所有事件后，由 S05 LOBBY 状态触发初始屏幕显示 |

## Related

- ADR-004 (ObserverCore Shared Types) -- PostInit 函数使用 ObserverCore 中定义的类型（FRunConfig, SaveData 结构等）
- ADR-006 (Dual Detection Sync) -- 初始化顺序保证 S01 和 S02 都已完成 PostInit 后才开始同步协议
- ADR-007 (Narrative Lock) -- S03 PostInit 后 IsNarrativeLocked() 查询可用，S01 可安全绑定
- `docs/architecture/architecture.md` Section 5.4: 初始化序列图
