# 程序员控制手册 — 观察者协议

**Manifest Version:** 1.0  
**日期:** 2026-04-29  
**适用引擎:** Unreal Engine 4.26.2（原型）→ UE 5.7（生产）  
**适用语言:** C++（主）+ Blueprint（原型）  
**维护者:** 技术总监  

> **使用说明**  
> 本手册是 ADR 的扁平化可操作摘要。ADR 解释"为什么"，本手册告诉你"必须做什么"和"绝对不能做什么"。  
> 每条规则末尾标注来源（如 `[ADR-001]`）。  
> 如有冲突，以对应 ADR 为准。

---

## 目录

1. [MUST DO — 跨层通用强制规则](#1-must-do--跨层通用强制规则)
2. [MUST DO — Foundation 层（S06, S07, S11）](#2-must-do--foundation-层)
3. [MUST DO — Core 层（S01, S02, S05）](#3-must-do--core-层)
4. [MUST DO — Feature 层（S03, S04, S10）](#4-must-do--feature-层)
5. [MUST DO — Presentation 层（S08, S09）](#5-must-do--presentation-层)
6. [MUST NOT DO — 绝对禁止](#6-must-not-do--绝对禁止)
7. [GUARDRAILS — 条件性护栏](#7-guardrails--条件性护栏)
8. [Per-System Rules — 各系统专属规则](#8-per-system-rules--各系统专属规则)
9. [帧预算参考](#9-帧预算参考)
10. [初始化顺序参考](#10-初始化顺序参考)

---

## 1. MUST DO — 跨层通用强制规则

### 1.1 子系统发现模式

| # | 规则 | 来源 |
|---|------|------|
| G-01 | **必须**使用 `GetGameInstance()->GetSubsystem<T>()` 模式获取所有 GameInstanceSubsystem（S01/S03/S05/S10/S11）。 | [ADR-001] |
| G-02 | 每次调用时都必须动态查找子系统引用，**禁止**缓存指向其他子系统的成员指针。 | [ADR-001] |
| G-03 | 使用辅助模板函数 `GetObserverSubsystem<T>(WorldContextObject)` 封装发现逻辑，统一错误处理。 | [ADR-001] |
| G-04 | S06（城市环境）是 AActor 单例，必须通过 `UGameplayStatics::GetActorOfClass(this, AUrbanLevelManager::StaticClass())` 查找，而非 Subsystem 模式。 | [ADR-001] |

### 1.2 事件总线规范

| # | 规则 | 来源 |
|---|------|------|
| G-05 | 所有跨系统通信**必须**通过 `ObserverEventBus`（Dynamic Multicast Delegates）进行，禁止直接函数调用跨系统接口。 | [ADR-002] |
| G-06 | Delegate 命名格式**必须**为 `FOn[System][Event]`，例如 `FOnDetectionLevelChanged`、`FOnNarrativeNodeEntered`。 | [ADR-002] |
| G-07 | 订阅事件**必须**在 `BeginPlay` 或 `PostInitialization` 阶段完成；**必须**在 `EndPlay` 或 `Deinitialize` 阶段解除绑定（`RemoveDynamic`/`Unbind`）。 | [ADR-002] |
| G-08 | 参数 ≥3 个的 Delegate Payload **必须**封装为 `USTRUCT`（如 `FSuspicionEventData`）。 | [ADR-002] |

### 1.3 数据驱动配置

| # | 规则 | 来源 |
|---|------|------|
| G-09 | 所有可调游戏数值**必须**存储在 `UDataAsset` 子类中，禁止在 C++ 中硬编码数值常量。 | [ADR-003] |
| G-10 | DataAsset 文件命名格式**必须**为 `DA_[System]_[Variant]`，例如 `DA_Stealth_Default`、`DA_AI_AggressiveGuard`。 | [ADR-003] |
| G-11 | DataAsset 的每个 `UPROPERTY` 字段**必须**包含：`Category`、`ClampMin`/`ClampMax`（数值型）、`ToolTip`。 | [ADR-003] |
| G-12 | DataAsset 加载**必须**实现三级回退：① 指定路径 → ② 系统默认路径 → ③ C++ CDO（同时输出错误日志）。 | [ADR-003] |

### 1.4 共享类型模块（ObserverCore）

| # | 规则 | 来源 |
|---|------|------|
| G-13 | 所有跨模块共享的枚举、结构体、委托声明**必须**放在 `ObserverCore` 模块中（`ObserverEnums.h` / `ObserverStructs.h` / `ObserverDelegates.h`）。 | [ADR-004] |
| G-14 | `ObserverCore` 模块的 `Build.cs` 只允许依赖 `Core`、`CoreUObject`、`Engine`，**禁止**添加其他模块依赖。 | [ADR-004] |
| G-15 | Include 顺序**必须**遵循单向链：`ObserverEnums.h ← ObserverStructs.h ← ObserverDelegates.h`。`ObserverEnums.h` 不得 include 其他两个文件。 | [ADR-004] |
| G-16 | 各游戏模块（StealthTracking、CharacterAI 等）**禁止**相互直接 `#include`，必须通过 `ObserverCore` 共享类型。 | [ADR-004] |

### 1.5 编码质量

| # | 规则 | 来源 |
|---|------|------|
| G-17 | 所有公开 API 方法**必须**包含 doc 注释（`/** ... */` 格式）。 | [Coding Standards] |
| G-18 | 所有游戏玩法数值**必须**数据驱动（外部配置），禁止内联魔法数字。 | [Coding Standards] |
| G-19 | 所有公开方法**必须**可单元测试（依赖注入优于单例）。 | [Coding Standards] |
| G-20 | 每个系统**必须**有对应的 ADR 文档在 `docs/architecture/`。 | [Coding Standards] |

---

## 2. MUST DO — Foundation 层

> Foundation 层：S06（城市环境）、S07（输入相机）、S11（存档）  
> 职责：引擎集成、持久化、输入抽象。所有其他层依赖此层。

| # | 规则 | 来源 |
|---|------|------|
| F-01 | **S11（存档）必须最先初始化**（PostInit 阶段第一步），为 S05、S03、S10 提供存档数据。 | [ADR-005] |
| F-02 | **S06（城市环境）**初始化完毕后**必须**广播 `OnEnvironmentReady` 事件，通知 S02 可以开始感知查询。 | [ADR-005] |
| F-03 | **S07（输入相机）**每帧预算**不得超过 0.5ms**。 | [Architecture] |
| F-04 | Foundation 层组件不得反向依赖 Core 层或更高层（单向向上依赖）。 | [ADR-004] |
| F-05 | S11 必须将存档数据（`FProgressSaveData`、`FNarrativeSaveData`）通过参数传递给 S05/S03 的 PostInit，不得通过事件总线传递初始化数据。 | [ADR-005] |

---

## 3. MUST DO — Core 层

> Core 层：S01（潜行追踪）、S02（角色 AI）、S05（运行循环）  
> 职责：核心游戏机制执行。依赖 Foundation，被 Feature 层消费。

| # | 规则 | 来源 |
|---|------|------|
| C-01 | **S01（潜行追踪）每帧 Tick 开始时必须先查询叙事锁定状态**：若 `UNarrativeManager::IsNarrativeLocked()` 返回 `true`，立即 `return`，冻结当帧所有检测计算。 | [ADR-007] |
| C-02 | **S01 的 `CalculateDetectionLevel` 必须应用 Floor Injection**：`D_final = FMath::Max(D_raw, DetectionFloor)`，确保检测值下限受 S02 AI 状态驱动。 | [ADR-006] |
| C-03 | S01 每帧预算**不得超过 0.5ms**。 | [Architecture] |
| C-04 | **S02（角色 AI）负责设置 S01 的 `DetectionFloor`**，通过 `UStealthTrackingSubsystem::SetDetectionFloor(float)` 接口单向注入。 | [ADR-006] |
| C-05 | **S02 每帧 Tick 开始时必须先查询叙事锁定状态**：若 `IsNarrativeLocked()` 返回 `true`，挂起 BT 执行（设置 EBTNodeResult::InProgress 或暂停 BehaviorTree）。 | [ADR-007] |
| C-06 | S02 的行为树**必须**将叙事锁定检测节点置于最高优先级（优先于 Suspicious、Searching、Alert、Routine 所有状态）。 | [ADR-007] |
| C-07 | S02 每帧预算**不得超过 2.0ms**。 | [Architecture] |
| C-08 | **S05（运行循环）**必须在 S11 PostInit 之后、S03 PostInit 之前完成初始化。 | [ADR-005] |
| C-09 | S05 接收存档数据时通过 `PostInit(const FProgressSaveData&)` 签名，不得在 `Initialize()` 阶段读取存档。 | [ADR-005] |

---

## 4. MUST DO — Feature 层

> Feature 层：S03（分支叙事）、S04（角色定制）、S10（评分评价）  
> 职责：游戏功能逻辑。依赖 Core 和 Foundation，被 Presentation 层消费。

| # | 规则 | 来源 |
|---|------|------|
| Fe-01 | **S03（分支叙事）是叙事锁定的唯一所有者**，通过成员变量 `bIsNarrativeLocked` 管理状态，并暴露无参查询接口 `IsNarrativeLocked() const`。 | [ADR-007] |
| Fe-02 | S03 **必须**在 `EnterNarrativeNode()` 时广播 `OnNarrativeLockAcquired` 事件，在 `ExitNarrativeNode()` 时广播 `OnNarrativeLockReleased` 事件。 | [ADR-007] |
| Fe-03 | S03 **禁止**直接调用 S01 或 S02 的任何暂停/恢复函数——锁定效果必须通过 S01/S02 的每帧轮询实现。 | [ADR-007] |
| Fe-04 | S03 PostInit **必须**接收来自 S11 的 `FNarrativeSaveData` 以恢复叙事进度。 | [ADR-005] |
| Fe-05 | S10（评分评价）PostInit **必须**在 S03 PostInit 之后执行。 | [ADR-005] |
| Fe-06 | S10 接收存档数据时通过 `PostInit(const FProgressSaveData&)` 签名。 | [ADR-005] |

---

## 5. MUST DO — Presentation 层

> Presentation 层：S08（UI/HUD）、S09（音频）  
> 职责：渲染和呈现。只能订阅事件，不得主动驱动游戏状态。

| # | 规则 | 来源 |
|---|------|------|
| P-01 | S08（UI/HUD）**只能订阅**事件总线上的事件；**禁止**直接查询游戏状态或直接调用 Core/Feature 层的写操作接口。 | [ADR-002] |
| P-02 | **S08 是允许订阅高层（Core/Feature）事件的唯一 Presentation 层组件**（例如 `OnDetectionLevelChanged`、`OnNarrativeNodeEntered`）——这是架构记录的例外，不构成模式。 | [ADR-002] |
| P-03 | S08 PostInit **必须**在所有 Core/Feature 层系统初始化完成后最后执行（PostInit 第六步）。 | [ADR-005] |
| P-04 | S08 每帧预算**不得超过 1.0ms**。 | [Architecture] |
| P-05 | S09（音频）每帧预算**不得超过 0.5ms**。 | [Architecture] |
| P-06 | Presentation 层不得修改任何游戏状态枚举（`EGameMacroState`、`ETrackingState` 等）。 | [ADR-004] |

---

## 6. MUST NOT DO — 绝对禁止

### 6.1 子系统与架构禁令

| # | 禁止行为 | 后果 | 来源 |
|---|----------|------|------|
| N-01 | **禁止**在子系统成员变量中缓存指向其他子系统的指针（如 `UPROPERTY() UStealthTrackingSubsystem* CachedStealth;`）。 | 跨 Level 切换时指针失效，导致崩溃。 | [ADR-001] |
| N-02 | **禁止**在 `Initialize()` 阶段（Phase 1）访问其他子系统。 | 初始化顺序不保证，访问未初始化子系统导致空指针。 | [ADR-001][ADR-005] |
| N-03 | **禁止** Foundation 层（S06/S07/S11）订阅 Core 层或 Feature 层广播的事件（S07/S08 的架构记录例外除外）。 | 破坏单向层级依赖，产生循环依赖风险。 | [ADR-002] |
| N-04 | **禁止**低层系统（Foundation/Core）订阅高层系统（Feature/Presentation）广播的事件。 | 同上。 | [ADR-002] |
| N-05 | **禁止**在 Tick 函数中同步加载 DataAsset（`LoadObject<>` 同步调用）。 | 产生帧率峰值，超出帧预算。 | [ADR-003] |
| N-06 | **禁止**游戏模块之间直接 `#include` 对方头文件（如 `StealthTracking` 直接 include `CharacterAI` 的头文件）。 | 产生模块循环依赖，破坏编译隔离。 | [ADR-004] |
| N-07 | **禁止**在 `ObserverCore` 模块中 include 任何游戏模块的头文件。 | ObserverCore 是基础层，不得向上依赖。 | [ADR-004] |

### 6.2 检测系统禁令

| # | 禁止行为 | 后果 | 来源 |
|---|----------|------|------|
| N-08 | **禁止 S02（角色 AI）直接设置 S01 的 `DetectionLevel`**（即绕过 `SetDetectionFloor` 直接写入检测值）。 | 破坏双检测同步合同，两个系统状态不一致。 | [ADR-006] |
| N-09 | **禁止 S02 直接触发 `DETECTED`（被发现）状态**——`DETECTED` 状态只能由 S01 的检测计算逻辑触发。 | S02 无权决定最终发现结果，只提供 Floor 下限。 | [ADR-006] |
| N-10 | **禁止**在 `DetectionFloor` 注入之前对 `D_raw` 应用 Clamp 操作。必须先 Max(Floor)，再 Clamp(0,1)。 | 错误顺序导致 Floor 可能被 Clamp 截断，同步机制失效。 | [ADR-006] |

### 6.3 叙事锁定禁令

| # | 禁止行为 | 后果 | 来源 |
|---|----------|------|------|
| N-11 | **禁止 S03（分支叙事）直接调用 S01 的 `PauseDetection()` 或等效暂停接口**。 | 破坏叙事锁定协议，造成状态不一致。 | [ADR-007] |
| N-12 | **禁止 S03 直接调用 S02 的 `PauseBehaviorTree()` 或等效暂停接口**。 | 同上。 | [ADR-007] |
| N-13 | **禁止**任何系统在 S01/S02 Tick 守卫之外处理叙事锁定逻辑——锁定效果唯一实现路径是 S01/S02 每帧主动轮询 `IsNarrativeLocked()`。 | 绕过守卫会导致锁定状态不同步。 | [ADR-007] |
| N-14 | **禁止** S01/S02 以外的系统修改 `bIsNarrativeLocked` 变量——该变量是 S03 的私有状态。 | 破坏单一所有权原则（P4）。 | [ADR-007] |

### 6.4 数据与配置禁令

| # | 禁止行为 | 后果 | 来源 |
|---|----------|------|------|
| N-15 | **禁止**在 C++ 代码中硬编码游戏数值常量（如检测阈值、AI 参数、评分权重等）。 | 无法在不重新编译的情况下调整平衡，违反 P2 原则。 | [ADR-003][Architecture P2] |
| N-16 | **禁止**重新编号已存在的 `TR-XXX-NNN` 技术需求 ID。 | 破坏故事追踪和 ADR 依赖链。 | [Docs CLAUDE.md] |
| N-17 | **禁止**跳过 ADR 的 `Accepted` 状态直接标记为 `Superseded`。 | 引用 `Proposed` ADR 的故事会被自动阻塞。 | [Docs CLAUDE.md] |

---

## 7. GUARDRAILS — 条件性护栏

> 格式：**如果** [条件]，**则必须** [行为] / **则禁止** [行为]

| # | 条件 | 则必须 / 则禁止 | 来源 |
|---|------|-----------------|------|
| GR-01 | 如果 Delegate Payload 包含 **≥3 个参数** | 则必须将参数封装为 `USTRUCT`（如 `FSuspicionEventData`） | [ADR-002] |
| GR-02 | 如果 Delegate Payload 包含 **≤2 个参数** | 则可以使用原始类型（`float`、`bool`、`ETrackingState` 等） | [ADR-002] |
| GR-03 | 如果系统属于 **Foundation 层** | 则禁止订阅 Core 层或 Feature 层的任何事件（除 S07 订阅 Core 输入事件和 S08 订阅所有层事件这两个架构记录例外） | [ADR-002] |
| GR-04 | 如果 DataAsset 在 **指定路径加载失败** | 则必须尝试默认路径；若默认路径也失败，则必须创建 CDO 并输出 `UE_LOG(LogObserver, Error, ...)` | [ADR-003] |
| GR-05 | 如果在 **Phase 1（`Initialize()` 阶段）** 执行 | 则禁止访问其他 GameInstanceSubsystem（跨子系统访问只允许在 Phase 2 `PostInit` 及之后） | [ADR-005] |
| GR-06 | 如果系统需要 **访问存档数据** | 则必须通过 `PostInit(const FSaveData&)` 参数接收，不得在 Phase 1 或通过事件总线获取初始化所需的存档数据 | [ADR-005] |
| GR-07 | 如果 **S06 尚未广播 `OnEnvironmentReady`** | 则 S02 禁止发起任何环境感知查询（需要 `bEnvironmentReady` 竞态保护标志） | [ADR-005] |
| GR-08 | 如果 **S02 AI 状态为 `SEARCHING`** | 则必须将 S01 的 `DetectionFloor` 设为 `theta_caution`（0.30） | [ADR-006] |
| GR-09 | 如果 **S02 AI 状态为 `SUSPICIOUS`** | 则必须将 S01 的 `DetectionFloor` 设为 `theta_danger`（0.60） | [ADR-006] |
| GR-10 | 如果 **S02 AI 状态为 `ROUTINE` 或 `ALERT`** | 则必须将 S01 的 `DetectionFloor` 设为 `0.0`（无下限约束） | [ADR-006] |
| GR-11 | 如果系统每帧**超出分配的帧预算** | 则必须在 Review 时提交优化方案；禁止合并超预算的代码到 main | [Architecture] |
| GR-12 | 如果添加新的**跨模块共享类型**（枚举/结构体/委托） | 则必须添加到 `ObserverCore` 对应头文件，不得在各模块内部重复定义 | [ADR-004] |
| GR-13 | 如果创建新的 **GameInstanceSubsystem** | 则必须将其注册到 `UObserverGameInstance::PostInitSystems()` 初始化序列中，并确定其在序列中的正确位置 | [ADR-005] |
| GR-14 | 如果叙事场景（Narrative Node）**需要阻止玩家被检测** | 则必须通过 `UNarrativeManager::EnterNarrativeNode()` 触发锁定，禁止直接操作 S01/S02 内部状态 | [ADR-007] |
| GR-15 | 如果为公开 API 添加新 **UPROPERTY 数值字段** | 则必须包含 `UPROPERTY(EditAnywhere, Category="[System]", meta=(ClampMin="...", ClampMax="...", ToolTip="..."))` | [ADR-003] |

---

## 8. Per-System Rules — 各系统专属规则

### S01 — 潜行追踪系统（StealthTrackingSubsystem）

| # | 规则 | 来源 |
|---|------|------|
| S01-01 | 每帧 Tick 最先执行叙事锁定守卫：`if (NarrativeMgr->IsNarrativeLocked()) return;` | [ADR-007] |
| S01-02 | 检测计算公式必须按顺序：① 计算 `D_raw` → ② `D_final = Max(D_raw, DetectionFloor)` → ③ `D_final = Clamp(D_final, 0, 1)` → ④ `UpdateTrackingState(D_final)` | [ADR-006] |
| S01-03 | 每帧预算上限 **0.5ms** | [Architecture] |
| S01-04 | 只能通过 `SetDetectionFloor(float)` 接口接受来自 S02 的状态注入，该接口是 S02→S01 的唯一合法写入通道 | [ADR-006] |
| S01-05 | 状态转换后必须广播对应事件（`OnDetectionLevelChanged`、`OnTrackingStateChanged`、`OnTargetDetected`） | [ADR-002] |
| S01-06 | 检测阈值（`theta_caution`、`theta_danger`）必须来自 `UStealthTrackingConfig` DataAsset | [ADR-003] |

**S01 关键接口：**
```cpp
// S02→S01 唯一合法写入通道
void SetDetectionFloor(float Floor);  // 必须由 S02 调用，S01 内部勿重置

// S01 每帧 Tick 守卫模板
void UStealthTrackingSubsystem::TickDetection(float DeltaTime) {
    auto* NarrativeMgr = GetGameInstance()->GetSubsystem<UNarrativeManager>();
    if (NarrativeMgr && NarrativeMgr->IsNarrativeLocked()) return; // [ADR-007]
    float D_raw = /* 公式计算 */;
    float D_final = FMath::Max(D_raw, DetectionFloor); // [ADR-006] Floor Injection
    D_final = FMath::Clamp(D_final, 0.0f, 1.0f);
    UpdateTrackingState(D_final);
}
```

---

### S02 — 角色 AI 系统（CharacterAISystem）

| # | 规则 | 来源 |
|---|------|------|
| S02-01 | 每帧 BT 执行前必须检查叙事锁定：叙事锁定节点置于行为树最高优先级 | [ADR-007] |
| S02-02 | AI 状态变更时必须立即调用 `S01->SetDetectionFloor(floor_value)` 更新 Floor | [ADR-006] |
| S02-03 | **禁止**直接设置 S01 的 `DetectionLevel` 或触发 `DETECTED` 状态 | [ADR-006] |
| S02-04 | 等待 `bEnvironmentReady = true` 后才能发起感知查询（防竞态） | [ADR-005] |
| S02-05 | 每帧预算上限 **2.0ms** | [Architecture] |
| S02-06 | AI 状态 → DetectionFloor 映射：`ROUTINE/ALERT → 0.0`，`SEARCHING → 0.30`，`SUSPICIOUS → 0.60` | [ADR-006] |
| S02-07 | 通过订阅 `OnEnvironmentReady` 事件设置 `bEnvironmentReady` 标志 | [ADR-005] |

**S02 BT 优先级顺序（从高到低）：**
1. NarrativeLock 检测（最高）`[ADR-007]`
2. Suspicious 状态响应
3. Searching 状态响应
4. Alert 状态响应
5. Routine 巡逻（最低）

---

### S03 — 分支叙事系统（NarrativeManager）

| # | 规则 | 来源 |
|---|------|------|
| S03-01 | 是 `bIsNarrativeLocked` 的唯一所有者；其他系统只能调用 `IsNarrativeLocked()` 查询 | [ADR-007] |
| S03-02 | `EnterNarrativeNode()` 必须：① 设置 `bIsNarrativeLocked = true` → ② 广播 `OnNarrativeLockAcquired` | [ADR-007] |
| S03-03 | `ExitNarrativeNode()` 必须：① 设置 `bIsNarrativeLocked = false` → ② 广播 `OnNarrativeLockReleased` | [ADR-007] |
| S03-04 | **禁止**直接调用 S01 或 S02 的任何暂停/恢复方法 | [ADR-007] |
| S03-05 | PostInit 接收来自 S11 的 `FNarrativeSaveData`，在 S05 PostInit 之后、S10 PostInit 之前执行 | [ADR-005] |
| S03-06 | 叙事节点配置（分支条件、解锁条件）必须来自 DataAsset | [ADR-003] |

---

### S04 — 角色定制系统

| # | 规则 | 来源 |
|---|------|------|
| S04-01 | 装备与能力配置必须完全通过 DataAsset 驱动（`DA_Character_*` 命名） | [ADR-003] |
| S04-02 | 定制变更通过事件总线广播（`OnCharacterEquipmentChanged`），其他系统订阅响应 | [ADR-002] |
| S04-03 | 属于 Feature 层，不得直接访问 Presentation 层（S08/S09） | [ADR-004] |

---

### S05 — 运行循环管理（RunLoopSubsystem）

| # | 规则 | 来源 |
|---|------|------|
| S05-01 | PostInit 接收来自 S11 的 `FProgressSaveData`；在 S11 PostInit 之后、S03 PostInit 之前执行 | [ADR-005] |
| S05-02 | Roguelite 运行参数（`FRunConfig`）必须来自 DataAsset | [ADR-003] |
| S05-03 | 运行状态变更必须广播 `OnRunStateChanged` / `OnRunCompleted` 事件 | [ADR-002] |
| S05-04 | 实现为 `UGameInstanceSubsystem` | [ADR-001] |

---

### S06 — 城市环境系统（UrbanLevelManager）

| # | 规则 | 来源 |
|---|------|------|
| S06-01 | 实现为 AActor 单例（非 Subsystem）；通过 `GetActorOfClass()` 发现 | [ADR-001] |
| S06-02 | 环境就绪后**必须**广播 `OnEnvironmentReady` 事件，触发 S02 的 `bEnvironmentReady` 标志 | [ADR-005] |
| S06-03 | 每帧预算上限 **1.0ms** | [Architecture] |
| S06-04 | 关卡配置（遮蔽点、路点、时间系统参数）必须来自 DataAsset | [ADR-003] |
| S06-05 | Foundation 层组件，不得订阅 Core/Feature/Presentation 层事件 | [ADR-002] |

---

### S07 — 输入与相机系统

| # | 规则 | 来源 |
|---|------|------|
| S07-01 | 每帧预算上限 **0.5ms** | [Architecture] |
| S07-02 | 输入映射配置必须来自 DataAsset（`DA_Input_*` 命名） | [ADR-003] |
| S07-03 | Foundation 层，但允许订阅 Core 层输入请求事件（架构记录例外） | [ADR-002] |
| S07-04 | 相机参数（FOV、灵敏度、平滑系数）必须来自 DataAsset | [ADR-003] |

---

### S08 — UI/HUD 系统

| # | 规则 | 来源 |
|---|------|------|
| S08-01 | 只能通过订阅事件总线获取游戏状态更新，**禁止**主动轮询或直接调用 Core/Feature 层接口 | [ADR-002] |
| S08-02 | 允许订阅所有层级的事件（架构记录的 Presentation 层例外） | [ADR-002] |
| S08-03 | PostInit 最后执行（PostInit 序列第六步，在 S01 之后） | [ADR-005] |
| S08-04 | 每帧预算上限 **1.0ms** | [Architecture] |
| S08-05 | UI 配置（屏幕布局、颜色、动画时长）必须来自 DataAsset | [ADR-003] |
| S08-06 | **禁止**修改任何游戏状态枚举或调用任何游戏状态写操作 | [ADR-004] |

---

### S09 — 音频系统

| # | 规则 | 来源 |
|---|------|------|
| S09-01 | 每帧预算上限 **0.5ms** | [Architecture] |
| S09-02 | 音频触发必须通过订阅事件总线，**禁止**主动轮询游戏状态 | [ADR-002] |
| S09-03 | 音频配置（音量曲线、混音参数、触发条件）必须来自 DataAsset | [ADR-003] |
| S09-04 | Presentation 层，禁止修改任何游戏状态 | [ADR-004] |

---

### S10 — 评分与评价系统（RatingSubsystem）

| # | 规则 | 来源 |
|---|------|------|
| S10-01 | PostInit 接收来自 S11 的存档数据；在 S03 PostInit 之后执行 | [ADR-005] |
| S10-02 | 评分公式和权重必须完全来自 DataAsset（`DA_Rating_*` 命名） | [ADR-003] |
| S10-03 | 评分结果变更时广播 `OnRatingUpdated` 事件（Payload：`FRatingData`） | [ADR-002] |
| S10-04 | 实现为 `UGameInstanceSubsystem` | [ADR-001] |

---

### S11 — 存档系统（SaveSubsystem）

| # | 规则 | 来源 |
|---|------|------|
| S11-01 | **最先完成 PostInit**（PostInit 序列第一步） | [ADR-005] |
| S11-02 | 提供 `FProgressSaveData`（给 S05/S10）和 `FNarrativeSaveData`（给 S03）两种存档数据类型 | [ADR-005] |
| S11-03 | 存档文件格式和版本管理配置必须来自 DataAsset | [ADR-003] |
| S11-04 | 实现为 `UGameInstanceSubsystem`，在游戏实例生命周期内持久 | [ADR-001] |
| S11-05 | 存档/读档操作必须异步执行（Async SaveGame），**禁止**在 Tick 中同步 IO | [Architecture] |

---

## 9. 帧预算参考

> 总帧预算：**16.6ms**（60 FPS 目标）

| 系统 | 分配预算 | 超限处理 |
|------|----------|----------|
| S07 输入相机 | 0.5ms | 强制 Review |
| S06 城市环境 | 1.0ms | 强制 Review |
| S01 潜行追踪 | 0.5ms | 强制 Review |
| S02 角色 AI | 2.0ms | 强制 Review |
| S08 UI/HUD | 1.0ms | 强制 Review |
| S09 音频 | 0.5ms | 强制 Review |
| **渲染** | 10.0ms | — |
| **余量** | 1.1ms | — |

**规则：** 超出分配预算的代码禁止合并到 main 分支。`[Architecture]`

---

## 10. 初始化顺序参考

> `UObserverGameInstance::Init()` 执行顺序：

```
Phase 1 — 引擎自动（Initialize()）：
  所有 GameInstanceSubsystem 并行初始化
  ⚠️ 此阶段禁止访问其他子系统 [ADR-001][ADR-005]

Phase 2 — 手动有序（PostInitSystems()）：
  Step 1: S11->PostInit()                          // 存档最先，提供 SaveData
  Step 2: S05->PostInit(S11.ProgressSaveData)      // 运行循环，依赖存档
  Step 3: S03->PostInit(S11.NarrativeSaveData)     // 叙事恢复，依赖存档
  Step 4: S10->PostInit(S11.ProgressSaveData)      // 评分恢复，依赖存档
  Step 5: S01->PostInit()                          // 检测系统，依赖 S03 存在
  Step 6: S08->PostInit()                          // UI 最后，订阅所有已就绪系统

异步竞态（Level 加载后）：
  S06->OnEnvironmentReady 广播  →  S02->bEnvironmentReady = true
  （S02 在此之前禁止发起感知查询）[ADR-005]
```

---

*本手册由技术总监根据 ADR-001 至 ADR-007 及主架构文档综合生成。*  
*如需修改规则，必须先更新对应 ADR，再更新本手册版本号和日期。*  
*下次审阅计划：完成 ADR-008 或有新系统加入时。*
