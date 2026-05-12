# ADR-001: GameInstanceSubsystem Pattern

## Status

Accepted

## Date

2026-04-29

## Last Verified

2026-04-29

## Decision Makers

Technical Director (solo review)

## Summary

《观察者协议》需要多个游戏系统在关卡切换（大厅地图 <-> 游戏地图）之间保持状态，同时避免全局单例的测试困难和生命周期混乱。本 ADR 确认 S01/S03/S05/S10/S11 使用 UGameInstanceSubsystem 作为跨关卡持久化骨架，S06 作为关卡 Actor 单例在每次关卡加载时重新初始化，并定义统一的子系统发现模式 `GetGameInstance()->GetSubsystem<T>()`。

## Engine Compatibility

| Field | Value |
|-------|-------|
| **Engine** | Unreal Engine 4.26.2 (Prototype) / Unreal Engine 5.7 (Production) |
| **Domain** | Core |
| **Knowledge Risk** | LOW -- UGameInstanceSubsystem 自 UE 4.24 起稳定，完全在 LLM 训练数据范围内 |
| **References Consulted** | UE4 API: `UGameInstanceSubsystem`, `USubsystem`, `UGameInstance`; `docs/architecture/architecture.md` Section 3, 4, 10 |
| **Post-Cutoff APIs Used** | None（UE4 范围内 API） |
| **Verification Required** | 验证 UE 4.26.2 中 UGameInstanceSubsystem::Initialize() 和 Deinitialize() 的调用时机是否与 Section 5.4 初始化序列一致 |

> **Note**: UE5.7 迁移时需重新验证 Subsystem 生命周期是否有变化。若有变化，标记本 ADR 为 Superseded 并创建新 ADR。

## ADR Dependencies

| Field | Value |
|-------|-------|
| **Depends On** | None（本 ADR 是最基础的架构决策） |
| **Enables** | ADR-002（Event Bus 需要知道子系统的发现方式来绑定 Delegate）、ADR-003（DataAsset 加载依赖子系统初始化顺序）、ADR-004（ObserverCore 共享类型模块）、ADR-005（初始化顺序契约） |
| **Blocks** | 所有系统模块（StealthSystem, NarrativeSystem, RunLoop, ScoringSystem, SaveSystem, UrbanEnvironment）的实现 -- 必须先确认子系统模式才能编写任何系统代码 |
| **Ordering Note** | ADR-001 必须在 ADR-002 ~ ADR-007 之前被接受，因为所有其他 P1 ADR 都假设本 ADR 定义的子系统拓扑 |

## Context

### Problem Statement

《观察者协议》有 11 个游戏系统，其中至少 5 个（S01 Stealth、S03 Narrative、S05 RunLoop、S10 Scoring、S11 Save）必须在 LOBBY 地图和游戏地图之间保持状态。玩家在大厅选择角色和章节后进入游戏关卡，任务结束后返回大厅 -- 整个过程中进度数据、叙事状态、得分数据不能丢失。

如果不做出统一的系统生命周期决策，各系统可能采用不同的持久化方式（GameInstance 成员变量、全局单例、SaveGame 中转），导致：
- 初始化顺序不可控
- 跨系统依赖发现方式不一致
- 单元测试困难（全局状态泄露）
- 关卡切换时状态丢失或残留的 Bug

### Current State

项目处于 Pre-Production 阶段，尚未编写任何系统代码。架构文档（v1.0）已定义了系统分层和依赖方向，但尚未以 ADR 形式固化子系统模式为正式约束。

### Constraints

- **UE 4.26.2 限制**: 无 Enhanced Input、无 CommonUI、无 StateTree，但 UGameInstanceSubsystem 稳定可用
- **关卡切换**: 游戏至少有 Lobby 和多个游戏地图，系统状态必须跨 `OpenLevel` 存活
- **S06 例外**: 城市环境系统（NavMesh、CoverPoint、Crowd）绑定到具体关卡几何体，不适合跨关卡持久化
- **测试性**: 所有系统必须支持依赖注入式测试（Coding Standards 要求）
- **UE5 前向兼容**: 决策不能依赖任何 UE5 废弃的 API

### Requirements

- S01/S03/S05/S10/S11 的运行时状态必须在 Lobby <-> GameMap 切换间保持完整
- S06 必须在每次关卡加载时从 DataAsset + RunConfig 重新初始化
- 所有子系统必须可通过统一模式被其他系统发现，无需硬编码引用
- 子系统初始化顺序必须可预测（为 ADR-005 铺路）
- 内存开销：所有 Subsystem 实例总计 < 5MB 常驻

## Decision

### 1. 跨关卡持久化系统：使用 UGameInstanceSubsystem

以下系统实现为 `UGameInstanceSubsystem` 子类：

| 系统 | 子类名称 | 生命周期 |
|------|---------|----------|
| S01 Stealth Tracking | `UStealthTrackingSubsystem` | GameInstance 级别（跨关卡） |
| S03 Branching Narrative | `UNarrativeManager` | GameInstance 级别（跨关卡） |
| S05 Run Loop Management | `URunLoopManagerSubsystem` | GameInstance 级别（跨关卡） |
| S10 Scoring & Rating | `UScoringRatingSubsystem` | GameInstance 级别（跨关卡） |
| S11 Save System | `USaveSystemSubsystem` | GameInstance 级别（跨关卡） |

**为什么选择 UGameInstanceSubsystem 而非 UWorldSubsystem**：
- `UWorldSubsystem` 绑定到 `UWorld`，关卡切换时销毁重建，不满足持久化需求
- `UGameInstanceSubsystem` 绑定到 `UGameInstance`，存活整个游戏会话

### 2. 关卡绑定系统：使用 AActor 单例

| 系统 | 类名 | 生命周期 |
|------|------|----------|
| S06 Urban Environment | `AUrbanLevelManager` | 关卡级别（随关卡加载/卸载） |

**S06 不使用子系统的理由**：
- NavMesh、CoverPoint、CrowdZone 等空间数据物理绑定到关卡几何体
- 每次关卡加载需从 DataAsset + RunConfig 全量重建
- 作为关卡中放置的 AActor，可直接引用关卡中的空间对象

**单例保证方式**：
- 关卡设计师在每个游戏地图中恰好放置一个 `AUrbanLevelManager`
- `BeginPlay()` 中执行运行时断言：查找同类 Actor，若存在多个则 `ensureAlwaysMsgf` 警告并仅使用第一个
- 其他系统通过 `UGameplayStatics::GetActorOfClass()` 发现 S06

### 3. 统一子系统发现模式

所有子系统间的运行时发现使用以下标准模式：

```cpp
// ================================================================
// 标准发现模式 -- 所有系统统一使用
// ================================================================

// GameInstanceSubsystem 发现（S01, S03, S05, S10, S11）
template<typename T>
T* GetObserverSubsystem(const UObject* WorldContextObject)
{
    UGameInstance* GI = UGameplayStatics::GetGameInstance(WorldContextObject);
    if (!GI) return nullptr;
    return GI->GetSubsystem<T>();
}

// 使用示例：
UStealthTrackingSubsystem* Stealth =
    GetObserverSubsystem<UStealthTrackingSubsystem>(this);

// 关卡 Actor 单例发现（S06）
AUrbanLevelManager* Urban =
    Cast<AUrbanLevelManager>(
        UGameplayStatics::GetActorOfClass(this, AUrbanLevelManager::StaticClass()));
```

### Architecture

```
UGameInstance (应用级生命周期)
  |
  +-- UStealthTrackingSubsystem (S01)     --|
  +-- UNarrativeManager (S03)             --|-- 跨关卡持久化
  +-- URunLoopManagerSubsystem (S05)      --|   通过 GetSubsystem<T>() 发现
  +-- UScoringRatingSubsystem (S10)       --|
  +-- USaveSystemSubsystem (S11)          --|
  |
  v
UWorld (关卡级生命周期)
  |
  +-- AUrbanLevelManager (S06)            ---- 关卡绑定
  |     放置在关卡中                            通过 GetActorOfClass() 发现
  |     BeginPlay 时注册到 S05
  |     EndPlay 时从 S05 注销
  |
  +-- AObserverPlayerCharacter (S07)      ---- 关卡绑定
        Spawned by PlayerController             通过 GetPlayerCharacter() 发现
```

### Key Interfaces

```cpp
// ================================================================
// 子系统基类约束（编码规范，非引擎强制）
// ================================================================

// 所有 Observer 子系统必须遵循的初始化契约：
// 1. Initialize() -- 引擎自动调用，创建内部状态，加载 DataAsset
// 2. Deinitialize() -- 引擎自动调用，清理委托绑定
// 3. OnRunStarted() -- 绑定 S05 委托，收到 FRunConfig 后初始化运行时状态
// 4. OnRunEnded() -- 收到运行结束事件后清理运行时状态

// 子系统不应重写构造函数做初始化 -- 使用 Initialize() 代替
// 子系统不应持有对其他子系统的缓存指针 -- 每次需要时通过 GetSubsystem 查询
// （避免初始化顺序导致的空指针）

// ================================================================
// S06 关卡 Actor 单例发现辅助
// ================================================================

// 建议在 ObserverCore 模块中提供全局辅助函数：
UFUNCTION(BlueprintCallable, Category = "Observer|Core",
          meta = (WorldContext = "WorldContextObject"))
static AUrbanLevelManager* GetUrbanLevelManager(
    const UObject* WorldContextObject);

// 实现：内部使用 GetActorOfClass，添加 nullptr 检查和日志
// 在 Lobby 地图中调用时返回 nullptr（预期行为，非错误）
```

### Implementation Guidelines

1. **子系统注册**: UE4 自动注册所有 `UGameInstanceSubsystem` 子类，无需手动注册。只要模块被加载，子系统即自动创建。

2. **禁止缓存跨子系统指针**: 子系统之间不应在成员变量中缓存对方的指针。原因：
   - 初始化顺序不保证（虽然 ADR-005 将定义逻辑顺序，但物理创建顺序由引擎决定）
   - 热重载时指针可能失效
   - 正确做法：每次需要时调用 `GetSubsystem<T>()`，开销极低（哈希查找）

3. **S06 注册到 S05 的时机**:
   - `AUrbanLevelManager::BeginPlay()` 中调用 `GetObserverSubsystem<URunLoopManagerSubsystem>()` 注册自身
   - `AUrbanLevelManager::EndPlay()` 中注销
   - S05 在 `OnRunStarted` 广播前检查 S06 是否已注册，未注册则 `OnRunStartFailed(Error)`

4. **Null Safety 规范**:
   ```cpp
   // 所有 GetSubsystem 调用必须检查 nullptr
   UStealthTrackingSubsystem* Stealth =
       GetObserverSubsystem<UStealthTrackingSubsystem>(this);
   if (!Stealth)
   {
       UE_LOG(LogObserver, Warning,
              TEXT("[%s] StealthTrackingSubsystem not found -- degrading gracefully"),
              *GetName());
       return; // 或使用安全默认值
   }
   ```

5. **Blueprint 访问**: 所有子系统的公开查询函数标记 `UFUNCTION(BlueprintCallable)`，允许 UI Widget 和 Blueprint 原型直接访问。

## Alternatives Considered

### Alternative 1: 全局单例模式（Static Singleton）

- **Description**: 每个系统实现为带 `static Get()` 方法的单例类，类似 `GEngine`
- **Pros**: 访问模式最简单（`UStealthSystem::Get()`），无需 WorldContext
- **Cons**: 生命周期完全手动管理；不由引擎控制创建销毁时机；单元测试极难（全局状态泄露）；违反 UE4 惯用模式；无法利用引擎的 Subsystem 自动注册
- **Estimated Effort**: 低（但长期维护成本高）
- **Rejection Reason**: 违反 Coding Standards 中"所有公开方法必须可单元测试（依赖注入优于单例）"的要求，且 UE4 已提供 Subsystem 框架解决同一问题

### Alternative 2: UWorldSubsystem

- **Description**: 所有系统使用 `UWorldSubsystem` 而非 `UGameInstanceSubsystem`
- **Pros**: 与关卡生命周期完全同步；关卡切换时自动清理
- **Cons**: 关卡切换时状态丢失，需要额外的序列化/反序列化机制在关卡间传递 S01/S03/S05/S10/S11 状态；增加复杂度和 Bug 风险
- **Estimated Effort**: 高（需要为 5 个系统实现状态迁移）
- **Rejection Reason**: 《观察者协议》的 LOBBY <-> GameMap 切换是核心循环，状态持久化是硬性需求，UWorldSubsystem 与此需求直接矛盾

### Alternative 3: GameInstance 成员变量

- **Description**: 创建自定义 `UObserverGameInstance` 子类，将所有系统作为 UPROPERTY 成员变量
- **Pros**: 集中管理；初始化顺序完全可控
- **Cons**: GameInstance 类变得巨大；所有系统耦合到一个文件中；无法独立加载/卸载模块；违反单一职责原则；不利于团队并行开发
- **Estimated Effort**: 中
- **Rejection Reason**: 违反模块化设计原则；11 个系统全部塞进一个 GameInstance 会导致 God Class 反模式

## Consequences

### Positive

- **关卡切换零状态丢失**: S01/S03/S05/S10/S11 的运行时状态在 LOBBY <-> GameMap 之间自动保持
- **统一发现模式**: 所有系统使用 `GetSubsystem<T>()` 或 `GetActorOfClass()`，新开发者学习成本低
- **模块化编译**: 每个系统独立模块，修改 S01 不需要重新编译 S03
- **引擎原生支持**: 利用 UE4 内置 Subsystem 生命周期管理，无需自定义框架
- **测试友好**: 可通过创建 Mock GameInstance 注入测试用 Subsystem
- **Blueprint 可访问**: 子系统天然支持 `UFUNCTION(BlueprintCallable)` 暴露给 BP

### Negative

- **初始化顺序不确定**: UE4 不保证 Subsystem 的创建顺序，需要 ADR-005 额外定义逻辑初始化序列
- **S06 双轨发现**: 关卡绑定的 S06 使用不同的发现路径（`GetActorOfClass` vs `GetSubsystem`），增加一点认知负担
- **内存常驻**: 5 个 Subsystem 即使在 Lobby 也占用内存（虽然不多，但 S01 的检测缓存在 Lobby 是浪费的）
- **热重载局限**: C++ Subsystem 不支持热重载（需要重启编辑器），Blueprint 系统原型迭代更灵活

### Neutral

- UE4 的 `GetSubsystem<T>()` 开销极低（TMap 查找），不影响帧性能
- S06 作为关卡 Actor 的模式在 UE4 项目中非常常见，不引入新概念

## Risks

| Risk | Probability | Impact | Mitigation |
|------|------------|--------|-----------|
| Subsystem 初始化顺序导致 nullptr 崩溃 | 中 | 高 | ADR-005 定义逻辑初始化顺序；所有 GetSubsystem 调用必须 nullptr 检查；Initialize() 中不调用其他 Subsystem |
| S06 关卡中忘记放置 AUrbanLevelManager | 低 | 高 | BeginPlay 时 S05 检查 S06 存在性；缺失时 OnRunStartFailed 而非崩溃；关卡检查脚本自动化 |
| S06 关卡中误放多个 AUrbanLevelManager | 低 | 中 | BeginPlay 运行时断言 + 使用 FindFirst 策略 |
| UE5 迁移时 Subsystem API 变更 | 低 | 中 | UGameInstanceSubsystem 是 UE5 中继续存在的核心 API；迁移时重新验证 |

## Performance Implications

| Metric | Before | Expected After | Budget |
|--------|--------|---------------|--------|
| CPU (frame time) | N/A (新系统) | +0.001ms (Subsystem 查找) | 16.6ms 总预算 |
| Memory | N/A | ~2-4MB (5 Subsystem 实例常驻) | 无硬限制 |
| Load Time | N/A | +0ms (Subsystem 自动创建，几乎零开销) | < 5s 总启动 |

## Migration Plan

本项目为绿地开发（Greenfield），无需迁移。

**UE5 迁移注意事项**:
1. `UGameInstanceSubsystem` 在 UE5 中保持兼容，API 无变化
2. S06 的 `AUrbanLevelManager` 可能需要适配 Chaos Physics 和 Nanite 环境
3. 验证 `GetSubsystem<T>()` 在 UE5.7 中的行为一致性
4. 若 UE5 引入更优的 Subsystem 变体（如 LocalPlayerSubsystem），评估是否迁移

**Rollback plan**: 若 Subsystem 模式在原型中暴露问题，可退回到 Alternative 3（GameInstance 成员变量），迁移成本约 2 天。

## Validation Criteria

- [ ] 5 个 UGameInstanceSubsystem 子类均可在 PIE（Play In Editor）中正常创建
- [ ] 从 Lobby 地图 OpenLevel 到 GameMap 后，S05 的 MacroState 保持不变
- [ ] 从 GameMap 返回 Lobby 后，S03 的 NarrativeFlags 和 S10 的 BestRatings 保持不变
- [ ] 在 GameMap 中 `GetActorOfClass(AUrbanLevelManager)` 返回非空
- [ ] 在 Lobby 中 `GetActorOfClass(AUrbanLevelManager)` 返回空且无崩溃
- [ ] 所有 GetSubsystem 调用在 PIE 和 Standalone 构建中行为一致

## GDD Requirements Addressed

| GDD Document | System | Requirement | How This ADR Satisfies It |
|-------------|--------|-------------|--------------------------|
| `design/gdd/stealth-tracking-system.md` | S01 | TR-S01-012: 所有检测参数存储在 DataAsset 中 | S01 作为 UGameInstanceSubsystem 可在 Initialize() 中加载 DataAsset，跨关卡保持配置 |
| `design/gdd/branching-narrative-system.md` | S03 | TR-S03-002: 双层 Flag 存储（Session + Persistent） | UGameInstanceSubsystem 跨关卡保持 SessionFlags，不因关卡切换丢失 |
| `design/gdd/branching-narrative-system.md` | S03 | TR-S03-003: 成功时 SessionFlags 合并到 PersistentFlags | NarrativeManager 在 GameInstance 级别操作，合并逻辑不受关卡切换影响 |
| `design/gdd/run-loop-management.md` | S05 | TR-S05-001: 宏状态机 LOBBY -> RUN_ACTIVE -> RUN_END -> RESULT -> LOBBY | RunLoopManagerSubsystem 跨关卡持久化，宏状态机在关卡切换间保持连续性 |
| `design/gdd/run-loop-management.md` | S05 | TR-S05-007: 实现为 UGameInstanceSubsystem | 直接满足 |
| `design/gdd/urban-environment-system.md` | S06 | TR-S06-001: ARecastNavMesh 静态烘焙 | AUrbanLevelManager 作为关卡 Actor 单例，与 NavMesh 共享关卡生命周期 |
| `design/gdd/urban-environment-system.md` | S06 | TR-S06-004: TimeOfDay 每关卡静态设置 | 关卡 Actor 在 BeginPlay 时从 RunConfig 接收 TimeOfDay，关卡级别初始化 |
| `design/gdd/scoring-rating-system.md` | S10 | TR-S10-006: 所有权重和阈值在 DataAsset 中 | ScoringRatingSubsystem 在 Initialize() 中加载 ScoringConfig DataAsset |
| `design/gdd/save-system.md` | S11 | TR-S11-001: CRC32 校验存档 | SaveSystemSubsystem 跨关卡持久化，管理存档生命周期 |
| `design/gdd/save-system.md` | S11 | TR-S11-005: bRunInProgress 崩溃恢复 | 崩溃恢复标志在 GameInstance 级别子系统中管理，不受关卡状态影响 |

## Related

- **ADR-002** (Event Bus): 依赖本 ADR 定义的子系统发现模式来绑定 Delegate
- **ADR-003** (DataAsset): 依赖本 ADR 定义的子系统初始化时机来加载 DataAsset
- **ADR-005** (Initialization Order): 在本 ADR 基础上定义子系统的逻辑初始化序列
- `docs/architecture/architecture.md` Section 3 (System Layer Map), Section 4 (Module Ownership), Section 7 (Module Structure), Section 10 (Architecture Principles P3)
