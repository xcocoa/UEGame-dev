# S05 — 运行循环管理 (Run Loop Management)

**系统 ID**: S05
**层级**: Core
**MVP 必需**: ✅ 必需
**创建时间**: 2026-04-29
**状态**: Draft v1.0
**引擎**: Unreal Engine 4.26.2 (原型阶段) | C++ + Blueprint
**作者**: 游戏系统设计师

---

## 1. Overview（概述）

运行循环管理系统（S05）是《观察者协议》整个 Roguelite 游戏循环的协调核心。它拥有并驱动游戏的宏观状态机（`LOBBY → RUN_ACTIVE → RUN_END → RESULT → LOBBY`），负责管理以下四项核心职责：
**①** 运行的启动与结算（初始化 RunConfig、广播运行事件）；
**②** 章节进度的永久推进（跨运行保留，成功才解锁下一章）；
**③** 解锁条件的检查与触发（区域/角色/服装，基于完成度和评级）；
**④** 跨运行的"观察进度"（ObservationProgress）——即 Roguelite 失败奖励机制，确保每次运行无论成败都有实质性收益。
系统通过事件驱动与 S01、S03、S10、S11 通信，向 S02、S03、S04、S08 广播运行配置与状态变化，不直接持有其他系统的引用。

---

## 2. Player Fantasy（玩家体验设计意图）

玩家扮演的是一位耐心积累情报的都市观察专家。每一次跟踪任务都是对目标秘密的一次"揭示"——无论成功还是失败，都有收获：

- **成功**：章节故事向前推进，解锁新剧情和新内容，那种"终于掌握了完整证据"的满足感。
- **失败**：并非一无所获——你观察到的每一个叙事触发点都留下了"情报碎片"。下次再去，已知的情报让你更从容，直到某天你积累的观察足以触发"情报优势"，成功的概率大幅提升。

大厅（Lobby）界面的章节选择屏幕始终清晰呈现：哪些章节已解锁、哪些已完成、观察进度条已积累到哪里。进度是可见的、有形的——玩家不会感到在黑暗中摸索，每次运行都有清晰的意义和预期收益。

这与游戏核心支柱三的设计目标一致：**循环中的发现**——每次运行都应该让玩家发现新东西，重复感是死敌。ObservationProgress 系统正是将"重复"转化为"深化"的机制。

---

## 3. Detailed Rules（详细规则）

### 3.1 宏观状态机定义

游戏存在以下五个顶层状态，任何时刻只处于其中一个：

```
┌─────────────────────────────────────────────────────────────────┐
│                       宏观状态机                                  │
│                                                                   │
│   ┌────────┐    开始运行     ┌────────────┐                       │
│   │        │ ─────────────► │            │                       │
│   │  LOBBY │                │ RUN_ACTIVE │                       │
│   │        │ ◄────────────  │            │                       │
│   └────────┘   返回大厅      └─────┬──────┘                       │
│       ▲                           │ 任务结束                      │
│       │                           │ (SUCCESS / FAIL / ABANDONED)  │
│       │                           ▼                               │
│       │                     ┌──────────┐                          │
│       │      结算完成        │  RUN_END │                          │
│       │   ◄──────────────── │ (内部)   │                          │
│       │                     └─────┬────┘                          │
│       │                           │ 数据计算完毕                   │
│       │                           ▼                               │
│       │                     ┌──────────┐                          │
│       └──────────────────── │  RESULT  │                          │
│             玩家确认         │ (UI展示) │                           │
│                              └──────────┘                         │
└─────────────────────────────────────────────────────────────────┘
```

#### 3.1.1 各状态职责

| 状态 | 描述 | 进入条件 | 离开条件 |
|------|------|----------|----------|
| **LOBBY** | 玩家选择目标角色和章节；显示全局进度和解锁状态 | 游戏启动 / RESULT 状态玩家确认 | 玩家确认角色+章节选择，触发 `RunStartCommand` |
| **RUN_ACTIVE** | 跟踪任务正在进行中；所有实时玩法系统运行 | `RunStartCommand` 被接收，RunConfig 广播完成 | S01 广播 `OnMissionSuccess()` 或 `OnMissionFailed()` |
| **RUN_END** | 内部结算状态（无 UI）；不接受玩家输入 | 任务结束事件到达 | 所有结算计算完成（评分、进度、解锁检查），自动进入 RESULT |
| **RESULT** | 展示任务结果、评级、叙事进展、解锁奖励 | RUN_END 结算完成 | 玩家点击"继续"（或等待 5s 自动跳过） |

#### 3.1.2 状态转换事件

| 转换 | 触发事件/条件 | 触发方 |
|------|--------------|--------|
| `LOBBY → RUN_ACTIVE` | `RunStartCommand(CharacterID, ChapterIdx)` + 有效性验证通过 | S08 UI（玩家确认） |
| `RUN_ACTIVE → RUN_END(SUCCESS)` | `OnMissionSuccess()` | S01 潜行跟踪系统 |
| `RUN_ACTIVE → RUN_END(FAIL)` | `OnMissionFailed()` | S01 潜行跟踪系统 |
| `RUN_ACTIVE → RUN_END(ABANDONED)` | `OnRunAbandoned()`（玩家确认放弃对话框） | S08 UI |
| `RUN_END → RESULT` | 内部结算序列完成（无外部触发） | S05 自驱 |
| `RESULT → LOBBY` | `OnResultDismissed()`（玩家确认 / 超时） | S08 UI |

---

### 3.2 章节进度系统

#### 3.2.1 章节状态枚举

每个角色的每个章节处于以下四种状态之一：

```cpp
UENUM(BlueprintType)
enum class EChapterState : uint8
{
    Locked      UMETA(DisplayName = "Locked"),     // 尚未解锁，不可选择
    Available   UMETA(DisplayName = "Available"),  // 可选择和游玩
    Completed   UMETA(DisplayName = "Completed"),  // 至少完成过一次
    Mastered    UMETA(DisplayName = "Mastered")    // 以 S 评级完成过
};
```

> **注意**：所有检查章节"已完成"的逻辑应使用 `>= Completed` 的比较，以兼容 `Mastered` 状态。
> 即 `(ChapterState >= EChapterState::Completed)` 代替 `(ChapterState == EChapterState::Completed)`。
> S03 在检查章节是否完成时（例如推进叙事节点、触发叙事驱动解锁）也应使用此模式。

#### 3.2.2 初始状态规则

- 每个角色的 **Chapter 1** 初始状态为 `Available`
- 所有其他章节初始状态为 `Locked`
- 角色本身的解锁规则由叙事里程碑控制（S03 通过 `OnCharacterUnlocked` 通知 S05，MVP 阶段仅1个角色固定解锁）

#### 3.2.3 章节解锁规则

- **顺序解锁**：Chapter N+1 仅在 Chapter N 的 `CompletionCount >= MinChapterCompletion_ForNextUnlock`（默认 = 1）时解锁
- **解锁不可逆**：一旦 `Available`，无论后续运行结果如何，不会退回 `Locked`
- **状态升级路径**：`Locked → Available → Completed → Mastered`（`Completed → Mastered` 在获得 S 评级时自动触发）

#### 3.2.4 章节完成 vs 章节进度

**章节完成（CompletionCount）**：
- 仅当运行结果为 `SUCCESS` 时增加
- 是解锁下一章的唯一条件
- 跨运行永久保留，不可减少

**观察进度（ObservationProgress）**：
- 无论成败都会增加（详见 §3.3）
- 是 Roguelite 失败奖励机制
- 独立于章节完成计数

---

### 3.3 观察进度系统（Roguelite 失败奖励）

#### 3.3.1 设计意图

与其让玩家感到"又失败了又白玩了"，每次运行中到达叙事触发点的行为本身就是有价值的"观察行为"。这些观察以情报的形式积累，最终转化为实质性的游戏优势。

#### 3.3.2 观察进度的来源

每章节独立维护一个 `ObservationProgress[CharID][ChapterIdx]`（范围 0.0 ～ 100.0）：

| 来源 | 增加量 | 条件 |
|------|--------|------|
| 到达叙事触发点（NarrativeTriggerPoint） | `BaseIntelPerTrigger × TriggerWeight` | 每次运行每个触发点仅计一次 |
| 运行成功完成 | `BaseIntelOnSuccess` | 本次 Result = SUCCESS |
| 运行失败/放弃 | 0（无额外奖励，但触发点收益已计） | — |

- `ObservationProgress` 上限为 100.0，不会超出
- `ObservationProgress` **不随失败减少**

#### 3.3.3 观察进度满额（100.0）的效果：情报优势

当某章节的 `ObservationProgress` 达到 100.0 时：
- 下一次进行该章节时，RunConfig 中携带 `IntelBonusModifier > 0`
- S01 读取此 modifier，在该运行 **Phase 1**（首段跟踪阶段）降低检测灵敏度
- 效果仅对 Phase 1 生效（不允许全程无敌）
- **情报优势触发后，`ObservationProgress` 重置为 0.0**，循环重新开始

#### 3.3.4 触发点计数规范

- 一次运行中，同一触发点被多次激活只计一次
- 触发点 ID 由 S03 定义，S05 只接收触发点 ID 和对应权重
- MVP 中每章节固定 3 个叙事触发点，权重均匀分布（`TriggerWeight = 1.0`）

---

### 3.4 运行配置系统

#### 3.4.1 RunConfig 结构

```cpp
USTRUCT(BlueprintType)
struct FRunConfig
{
    GENERATED_BODY()

    // 选择的目标角色 ID（对应数据资产 key）
    UPROPERTY(BlueprintReadOnly) FName CharacterID;

    // 章节索引（从 1 开始）
    UPROPERTY(BlueprintReadOnly) int32 ChapterIndex = 1;

    // 观察进度满额时的情报优势系数（0.0 = 无加成；0.15 = Phase1 检测灵敏度降低15%）
    UPROPERTY(BlueprintReadOnly) float IntelBonusModifier = 0.0f;

    // 本角色本章节的历史尝试次数（含本次，从1开始）
    UPROPERTY(BlueprintReadOnly) int32 RunAttemptNumber = 1;

    // 本章节已积累的观察进度（用于 HUD 提示）
    UPROPERTY(BlueprintReadOnly) float ObservationProgressSnapshot = 0.0f;

    // 昼夜状态，由章节配置数据资产决定。S06 用于初始化对应环境光照和氛围
    UPROPERTY(BlueprintReadOnly) ETimeOfDay TimeOfDay;

    // 目标完成时长（秒），由关卡设计师在章节配置数据资产中设定。S10 用于计算效率评分
    UPROPERTY(BlueprintReadOnly) float TargetDurationSeconds = 0.0f;

    // 阶段定义列表，描述本章节各跟踪阶段的起止条件与权重。S10 用于完美阶段判定
    UPROPERTY(BlueprintReadOnly) TArray<FPhaseDefinition> PhaseDefinitions;

    // 关卡区域 ID，S06 用于加载对应场景（可由 CharacterID + ChapterIndex 从章节配置中查表推导）
    UPROPERTY(BlueprintReadOnly) FName AreaID;
};
```

#### 3.4.2 RunConfig 构建时机

在 `LOBBY → RUN_ACTIVE` 转换时，S05 根据以下输入构建 `FRunConfig`：
1. 玩家选择的 `CharacterID` 和 `ChapterIndex`（来自 S08 的 `RunStartCommand`）
2. 当前 `ObservationProgress[CharID][ChapterIdx]` 是否 ≥ 100.0（决定 `IntelBonusModifier`）
3. 当前 `TotalRunsAttempted[CharID][ChapterIdx] + 1`（运行计数自动递增）
4. 从章节配置数据资产（`DT_ChapterDefinitions`）中查表填充以下字段：
   - `TimeOfDay`：该章节的昼夜状态，S06 在收到 `OnRunStarted` 后读取以加载对应环境
   - `TargetDurationSeconds`：关卡设计师设定的目标完成时长，S10 在结算时读取以评估效率
   - `PhaseDefinitions`：阶段定义列表，S10 用于逐阶段比对表现以判定完美阶段
   - `AreaID`：场景区域 ID，S06 用于加载对应关卡（也可由 `CharacterID + ChapterIndex` 推导）

---

### 3.5 解锁系统

#### 3.5.1 解锁类型（MVP 范围）

| 解锁类型 | 解锁条件 | 接收系统 |
|----------|----------|----------|
| **下一章节** | `CompletionCount[N] >= MinChapterCompletion_ForNextUnlock` | S05 内部状态更新 |
| **服装（Costume）** | `CompletionCount[N] >= CostumeThreshold.Completions` AND `BestRating[N] >= CostumeThreshold.Rating` | S04 自定义系统 |
| **新角色**（MVP后） | S03 特定叙事里程碑触发 | S05 角色池更新 |
| **新区域**（MVP后） | S03 叙事里程碑 + 通关条件 | S06 关卡系统 |

#### 3.5.2 解锁检查触发时机

解锁检查在 `RUN_END` 内部结算序列中执行，遵循以下顺序：
1. 接收 S10 的 `RatingResult`
2. 更新 `CompletionCount`、`BestRating`
3. 逐一遍历 `UnlockDefinitions[]`（数据资产），检查每个解锁项的条件
4. 满足条件且尚未解锁的项 → 加入 `PendingUnlockQueue[]`
5. `PendingUnlockQueue[]` 在 RESULT 状态按序展示（间隔 `UnlockNotificationGapSeconds`）

#### 3.5.3 解锁定义数据资产（UnlockDefinition）

```cpp
USTRUCT(BlueprintType)
struct FUnlockDefinition
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere) FName UnlockID;
    UPROPERTY(EditAnywhere) EUnlockType UnlockType;     // Chapter / Costume / Character / Area
    UPROPERTY(EditAnywhere) FName TargetCharacterID;    // 哪个角色的哪章需要满足条件
    UPROPERTY(EditAnywhere) int32 RequiredChapterIndex;
    UPROPERTY(EditAnywhere) int32 RequiredCompletionCount = 1;
    UPROPERTY(EditAnywhere) ERatingGrade RequiredRating = ERatingGrade::C; // C/B/A/S
    UPROPERTY(EditAnywhere) FName UnlockedContentID;    // 解锁的内容 ID（服装/角色/章节）
};
```

---

### 3.6 RUN_END 内部结算序列

RUN_END 是纯逻辑阶段，按以下顺序同步执行（不涉及帧等待）：

```
RUN_END 结算序列:
  Step 1: 记录运行结果类型 (SUCCESS / FAIL / ABANDONED)
  Step 2: TotalRunsAttempted[CharID][ChapterIdx] += 1
  Step 3: 广播 OnRunEnded(Result) → 通知 S03 叙事推进
  Step 4: 等待 S10 返回 RatingResult（通过事件回调）
  Step 5: if SUCCESS:
            CompletionCount[CharID][ChapterIdx] += 1
            if NewRating > BestRating[CharID][ChapterIdx]:
                BestRating[CharID][ChapterIdx] = NewRating
            ObservationProgress += BaseIntelOnSuccess (且触发点已在运行中累加)
            TotalRunsSucceeded[CharID][ChapterIdx] += 1
  Step 6: 更新 ChapterState（Completed / Mastered 检查）
  Step 7: 检查所有 UnlockDefinitions → 填充 PendingUnlockQueue
  Step 8: 广播 OnUnlockTriggered 事件（对已解锁的每一项）
  Step 9: 触发 S11 存档（写入 ProgressDataForSave）
  Step 10: 转换到 RESULT 状态
```

---

### 3.7 大厅数据（LobbyMenuData）

LOBBY 状态下，S05 向 S08 提供以下数据结构（S08 不直接查询其他系统）：

```cpp
USTRUCT(BlueprintType)
struct FLobbyMenuData
{
    GENERATED_BODY()

    // 当前可选的角色列表（仅已解锁）
    UPROPERTY(BlueprintReadOnly) TArray<FCharacterLobbyEntry> AvailableCharacters;
};

USTRUCT(BlueprintType)
struct FCharacterLobbyEntry
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FName CharacterID;
    UPROPERTY(BlueprintReadOnly) FText CharacterDisplayName;
    UPROPERTY(BlueprintReadOnly) UTexture2D* CharacterPortrait;
    UPROPERTY(BlueprintReadOnly) TArray<FChapterLobbyEntry> Chapters;
};

USTRUCT(BlueprintType)
struct FChapterLobbyEntry
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) int32 ChapterIndex;
    UPROPERTY(BlueprintReadOnly) FText ChapterTitle;
    UPROPERTY(BlueprintReadOnly) EChapterState ChapterState;
    UPROPERTY(BlueprintReadOnly) ERatingGrade BestRating;     // C/B/A/S/None
    UPROPERTY(BlueprintReadOnly) float ObservationProgress;   // 0.0 ~ 100.0
    UPROPERTY(BlueprintReadOnly) int32 CompletionCount;
    UPROPERTY(BlueprintReadOnly) bool bIntelBonusReady;       // ObservationProgress >= 100.0
};
```

---

## 4. Formulas（公式）

### 4.1 章节解锁条件

```
IsChapterNPlusOneUnlockable(CharID) =
    CompletionCount[CharID][N] >= MinChapterCompletion_ForNextUnlock

变量:
  CompletionCount[CharID][N]          : 目标角色第N章的成功完成次数（整数）
  MinChapterCompletion_ForNextUnlock  : 最低完成次数阈值（默认 = 1，可配置）

示例:
  MinChapterCompletion_ForNextUnlock = 1
  CompletionCount["Yuki"][1] = 1
  → Chapter 2 解锁 ✓
```

### 4.2 观察进度增量（叙事触发点）

```
ΔObservationProgress_trigger(i) = BaseIntelPerTrigger × TriggerWeight(i)

变量:
  BaseIntelPerTrigger  : 每个触发点的基础情报量（默认 = 15.0，范围 [5.0, 25.0]）
  TriggerWeight(i)     : 第i个触发点的权重（默认 = 1.0，范围 [0.5, 2.0]）

MVP 简化示例（3个触发点，权重均匀）:
  BaseIntelPerTrigger = 15.0, TriggerWeight = 1.0
  到达1个触发点: ΔObservationProgress = 15.0 × 1.0 = 15.0
  到达3个触发点: ΔObservationProgress = 45.0
```

### 4.3 运行成功的额外观察进度

```
ΔObservationProgress_success = BaseIntelOnSuccess

变量:
  BaseIntelOnSuccess : 成功完成跑图的额外情报量（默认 = 25.0，范围 [15.0, 40.0]）

MVP 示例（3个触发点全部到达 + 成功）:
  总增量 = 3 × 15.0 + 25.0 = 70.0
  → 经过 2 次完美成功跑图: 70.0 + 30.0（第2次已积累30） = 100.0 → 满额
  → 经过 ~4 次失败（每次到达2个触发点): 4 × 30.0 = 120.0 → 满额（上限100.0）
```

### 4.4 观察进度累积（含上限约束）

```
ObservationProgress[CharID][ChapterIdx]_new =
    MIN(100.0,
        ObservationProgress[CharID][ChapterIdx]_old
        + ΣΔObservationProgress_trigger(i, 本次运行到达的触发点)
        + ΔObservationProgress_success (仅 SUCCESS 时))

变量:
  ObservationProgress  : 当前观察进度值，范围 [0.0, 100.0]
  Σ                    : 本次运行中实际到达的全部触发点的求和
  MIN(100.0, x)        : 上限截断，不超过100
```

### 4.5 情报优势修正系数

```
当 ObservationProgress[CharID][ChapterIdx] >= 100.0 时:
    RunConfig.IntelBonusModifier = IntelBonusReduction = 0.15

Phase1检测灵敏度_修正 = Phase1检测灵敏度_基础 × (1.0 - IntelBonusModifier)
                       = Phase1检测灵敏度_基础 × 0.85

触发后:
    ObservationProgress[CharID][ChapterIdx] = 0.0  （重置）

变量:
  IntelBonusReduction      : 情报优势对检测灵敏度的降幅（默认 = 0.15，范围 [0.05, 0.30]）
  Phase1检测灵敏度_基础    : 由 S01 在该关卡配置中定义（S05 不直接持有，仅传递 modifier）

示例:
  S01 Phase1 基础检测速率 = 1.0 单位/秒
  情报优势激活后: 有效检测速率 = 1.0 × 0.85 = 0.85 单位/秒
  效果: Phase1 阶段"被发现"阈值达到更难，给予玩家明显但不破坏紧张感的优势
```

### 4.6 服装解锁条件检查

```
IsUnlockEligible(CostumeK) =
    CompletionCount[CharID][ChapterIdx] >= RequiredCompletionCount
    AND BestRating[CharID][ChapterIdx] >= RequiredRating (数值比较)

RatingGrade 数值映射:
    C = 1, B = 2, A = 3, S = 4

示例:
  服装 "Outfit_YukiNight" 解锁条件: CompletionCount >= 1, BestRating >= B (2)
  玩家 CompletionCount["Yuki"][1] = 1, BestRating["Yuki"][1] = A (3)
  → 3 >= 2 ✓ AND 1 >= 1 ✓ → 解锁触发
```

### 4.7 运行统计更新

```
每次运行结束时:
  TotalRunsAttempted[CharID][ChapterIdx] += 1

若 Result == SUCCESS:
  TotalRunsSucceeded[CharID][ChapterIdx] += 1
  CompletionCount[CharID][ChapterIdx] += 1
  BestRating[CharID][ChapterIdx] = MAX(BestRating_old, NewRating_int)

成功率（仅用于统计展示，不影响解锁）:
  SuccessRate[CharID][ChapterIdx] =
      TotalRunsSucceeded[CharID][ChapterIdx] / TotalRunsAttempted[CharID][ChapterIdx]

变量:
  MAX(a, b) : 取两整数中较大者（RatingGrade 整数比较）
```

---

## 5. Edge Cases（边界情况处理）

### EC-01：首次游戏启动（无存档）

**情况**：玩家首次安装游戏，无存档文件。
**处理**：
- `GlobalProgress` 以默认值初始化：所有角色中仅 `Character_0` 的 `Chapter 1` = `Available`，其余全部 `Locked`
- 所有 `ObservationProgress` = 0.0，所有 `CompletionCount` = 0
- `UnlockRegistry` 仅包含初始默认服装 ID
- 不显示错误，直接进入正常 LOBBY 状态

### EC-02：存档文件损坏或丢失（非首次启动）

**情况**：S11 报告存档数据校验失败或文件不存在。
**处理**：
- 退回 EC-01 的默认初始化逻辑
- 向 S08 发送通知事件，要求显示提示："存档数据无法读取，进度已重置"
- 记录错误日志（Error level），包含存档路径和失败原因
- **不崩溃**，继续正常运行

### EC-03：运行中应用被强制终止（崩溃/系统杀进程）

**情况**：RUN_ACTIVE 期间进程意外终止，未执行正常的 RUN_END 流程。
**处理**：
- `CurrentRunConfig` 为易失性数据，不作为存档检查点
- 自动存档（Auto-Save）每 `AutoSaveIntervalSeconds` 触发一次，**仅存储 ObservationProgress 的增量部分**（已到达的触发点情报）
- 下次启动时：S11 检测到"运行中断标记"（`bRunInProgress = true`），S05 以 `ABANDONED` 方式处理，保留中断前已存档的 ObservationProgress 增量
- 章节 `CompletionCount` 不增加

### EC-04：玩家主动放弃运行中途退出

**情况**：玩家在 RUN_ACTIVE 中按 ESC/返回，选择"放弃本次运行"。
**处理流程**：
1. S08 显示确认对话框："放弃当前跟踪？本次运行将以失败结算，但已收集的情报将保留。"
2. 玩家确认 → S08 广播 `OnRunAbandoned()`
3. S05 触发 `RUN_ACTIVE → RUN_END(ABANDONED)`
4. ABANDONED 视同 FAIL：`CompletionCount` 不增加，但触发点情报增量已在运行中实时累积（保留）
5. `TotalRunsAttempted` 计数 +1（配置项 `AbandonRunCountsAsAttempt = true` 时）
6. 正常进入 RESULT 状态，显示"任务放弃"结算界面

### EC-05：同一章节重复通关

**情况**：玩家反复游玩已完成的章节（追求更高评级）。
**处理**：
- 允许且鼓励：`CompletionCount` 每次成功均递增（无上限）
- `BestRating` 仅在新评级更高时更新
- `ObservationProgress` 继续按公式 4.4 积累（直至 100.0 重置）
- 不存在内容被"锁定在重复通关后面"——重复通关纯粹为了评级和成就感

### EC-06：多个解锁条件同时满足

**情况**：一次成功的运行同时触发了章节解锁和服装解锁。
**处理**：
- 两个解锁事件均加入 `PendingUnlockQueue[]`
- 章节解锁（更高优先级）优先展示
- 展示间隔为 `UnlockNotificationGapSeconds`（默认 1.5 秒）
- 全部展示完毕后，"继续"按钮可用

### EC-07：解锁通知触发时 UI 尚未就绪（快速操作）

**情况**：在 RESULT 状态初始化完成前，PendingUnlockQueue 已填充。
**处理**：
- `PendingUnlockQueue` 的展示绑定到 RESULT 状态的 `OnUIReady` 回调
- S05 在收到 S08 的 `OnResultScreenReady` 事件后，才开始按序 drain 队列
- 队列不超时，不丢失

### EC-08：章节索引越界

**情况**：因数据配置错误，请求的 `ChapterIndex` 超出该角色定义的最大章节数。
**处理**：
- 验证在 `LOBBY → RUN_ACTIVE` 转换时的 `RunStartCommand` 中执行
- 无效章节索引 → 转换被拒绝，停留在 LOBBY 状态
- S08 收到 `OnRunStartFailed(ERunStartError::InvalidChapter)` 事件，显示内部错误提示
- 记录警告日志（Warning level），包含请求的 CharacterID 和 ChapterIndex

### EC-09：全部章节全部角色通关（游戏结局）

**情况**：玩家完成所有角色的最终章节。
**处理**：
- 检测到 `GlobalEndgameCondition`（所有角色最终章节 `CompletionCount >= 1`）
- 广播 `OnGlobalEndgameTriggered()`（MVP 后实现：真结局解锁）
- MVP 阶段：进入特殊 RESULT 界面，显示"恭喜通关"提示
- 不锁闭游戏，玩家可继续自由游玩任意章节（追求 S 评级/成就）

### EC-10：情报进度满额但玩家立即切换到其他章节

**情况**：A章节ObservationProgress = 100.0，玩家在LOBBY选择B章节开始运行。
**处理**：
- 情报优势**仅绑定到对应章节**（A章节的情报不影响B章节运行）
- A章节的 `bIntelBonusReady = true` 状态持续保留，直到玩家实际开始A章节时消费
- 进度不因时间流逝或其他运行而减少

---

## 6. Dependencies（系统依赖）

### 6.1 上游依赖（S05 接收的数据和事件）

| 依赖系统 | 数据/事件 | 时机 | 用途 |
|----------|-----------|------|------|
| **S01 潜行跟踪系统** | `OnMissionFailed()` | 被发现度达到 1.0 | 触发 `RUN_ACTIVE → RUN_END(FAIL)` |
| **S01 潜行跟踪系统** | `OnMissionSuccess()` | 玩家到达目标终点且未被发现 | 触发 `RUN_ACTIVE → RUN_END(SUCCESS)` |
| **S03 分支叙事系统** | `OnChapterUnlocked(CharacterID, ChapterIdx)` | 叙事驱动的章节解锁 | 更新 `ChapterAvailability`（叙事条件解锁，区别于通关解锁） |
| **S03 分支叙事系统** | `OnNarrativeTriggerReached(TriggerID, TriggerWeight)` | 目标角色到达剧情触发点 | 更新 `ObservationProgress` 增量 |
| **S08 UI/HUD 系统** | `RunStartCommand(CharacterID, ChapterIdx)` | 玩家确认开始运行 | 构建 RunConfig，触发 LOBBY → RUN_ACTIVE |
| **S08 UI/HUD 系统** | `OnRunAbandoned()` | 玩家确认放弃对话框 | 触发 RUN_ACTIVE → RUN_END(ABANDONED) |
| **S08 UI/HUD 系统** | `OnResultDismissed()` | 玩家点击继续 | 触发 RESULT → LOBBY |
| **S10 评分系统** | `RatingResult(ERatingGrade)` | RUN_END 结算期间回调 | 解锁条件检查、BestRating 更新 |
| **S11 存档系统** | `SaveData（结构体见 §6.3）` | 游戏启动时加载 | 恢复 GlobalProgress、UnlockRegistry、ObservationProgress |

### 6.2 下游输出（S05 提供的数据和事件）

| 接收系统 | 数据/事件 | 时机 | 用途 |
|----------|-----------|------|------|
| **S02 角色 AI 系统** | `OnRunStarted(FRunConfig)` | LOBBY → RUN_ACTIVE | AI 加载对应角色+章节的日程表 |
| **S02 角色 AI 系统** | `CurrentRunConfig`（只读查询） | 运行中按需查询 | AI 读取当前章节 ID 决定使用哪套行为树 |
| **S03 分支叙事系统** | `OnRunStarted(FRunConfig)` | LOBBY → RUN_ACTIVE | 激活对应章节的叙事节点 |
| **S03 分支叙事系统** | `OnRunEnded(ERunResult)` | RUN_END 结算开始 | 叙事系统推进章节故事状态 |
| **S04 角色自定义系统** | `OnUnlockTriggered(FUnlockData)` | RUN_END 解锁检查后 | 新服装加入可选列表 |
| **S06 城市环境系统** | `CurrentRunConfig.CharacterID + ChapterIndex` | LOBBY → RUN_ACTIVE | 加载对应关卡场景和时段配置 |
| **S08 UI/HUD 系统** | `LobbyMenuData`（FLobbyMenuData） | 每次进入 LOBBY 状态时更新 | 章节选择界面显示 |
| **S08 UI/HUD 系统** | `OnUnlockTriggered(FUnlockData)` | RESULT 状态，按序 | 展示解锁通知弹窗 |
| **S11 存档系统** | `ProgressDataForSave`（FProgressSaveData） | RUN_END Step 9 / 定时自动存档 | 持久化全局进度 |

### 6.3 接口契约（Interface Contracts）

#### S05 核心事件声明（C++ 头文件）

```cpp
// 运行开始广播（S02、S03、S06 订阅）
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnRunStarted, const FRunConfig&, RunConfig);

// 运行结束广播（S03、S10 订阅）
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnRunEnded, ERunResult, Result, const FRunConfig&, CompletedRunConfig);

// 解锁触发广播（S04、S08 订阅）
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnUnlockTriggered, const FUnlockData&, UnlockData);

// 运行失败通知（用于日志/分析）
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnRunStartFailed, ERunStartError, ErrorCode);
```

#### S05 → S11 存档数据结构

```cpp
USTRUCT(BlueprintType)
struct FCharacterProgress
{
    GENERATED_BODY()

    // Key: ChapterIndex (1-based), Value: CompletionCount
    UPROPERTY() TMap<int32, int32> CompletionCounts;

    // Key: ChapterIndex, Value: BestRating (ERatingGrade as uint8)
    UPROPERTY() TMap<int32, uint8> BestRatings;

    // Key: ChapterIndex, Value: ObservationProgress (0.0-100.0)
    UPROPERTY() TMap<int32, float> ObservationProgress;

    // Key: ChapterIndex, Value: TotalRunsAttempted
    UPROPERTY() TMap<int32, int32> TotalRunsAttempted;

    // Key: ChapterIndex, Value: TotalRunsSucceeded
    UPROPERTY() TMap<int32, int32> TotalRunsSucceeded;

    // Key: ChapterIndex, Value: EChapterState as uint8
    UPROPERTY() TMap<int32, uint8> ChapterStates;
};

USTRUCT(BlueprintType)
struct FProgressSaveData
{
    GENERATED_BODY()

    // Key: CharacterID (FName), Value: progress per character
    UPROPERTY() TMap<FName, FCharacterProgress> CharacterProgress;

    // 已解锁内容 ID 集合（章节/服装/角色/区域）
    UPROPERTY() TSet<FName> UnlockRegistry;

    // 全局叙事里程碑标志（叙事驱动的角色/区域解锁依据）
    UPROPERTY() TMap<FName, bool> GlobalNarrativeFlags;

    // 总体统计
    UPROPERTY() int32 GlobalTotalRunsAttempted = 0;
    UPROPERTY() int32 GlobalTotalRunsSucceeded = 0;

    // 存档版本号（用于未来迁移）
    UPROPERTY() int32 SaveVersion = 1;
};
```

#### S01 → S05 订阅方式

S05 在 `BeginPlay` 时订阅 S01 的代理，不持有 S01 的引用（通过 `UGameInstanceSubsystem` 或 `UWorld->GetSubsystem<>()` 获取）：

```cpp
// S05::BeginPlay() 中
if (US01StealthSystem* StealthSys = GetGameInstance()->GetSubsystem<US01StealthSystem>())
{
    StealthSys->OnMissionSuccess.AddDynamic(this, &US05RunLoopManager::HandleMissionSuccess);
    StealthSys->OnMissionFailed.AddDynamic(this, &US05RunLoopManager::HandleMissionFailed);
}
```

> **架构说明**：S05 实现为 `UGameInstanceSubsystem`，在游戏实例生命周期内持久存在，跨关卡加载不销毁。这保证了状态机在关卡转换（LOBBY ↔ RUN 关卡）时不丢失数据。

---

## 7. Tuning Knobs（可调参数）

以下参数均定义在 `BP_RunLoopManagerConfig` 数据资产中，设计师可在不重新编译的情况下调整：

| 参数名 | 默认值 | 安全范围 | 影响的游戏体验 |
|--------|--------|---------|----------------|
| `BaseIntelPerTrigger` | 15.0 | [5.0, 25.0] | 每个叙事触发点的情报收益；**越高** → 失败奖励感越强，但100%门槛到得越快，情报优势过于频繁 |
| `BaseIntelOnSuccess` | 25.0 | [15.0, 40.0] | 成功完成的额外情报奖励；**越高** → 成功感更明显，2~3次成功即满额（可能过快） |
| `IntelBonusReduction` | 0.15 | [0.05, 0.30] | 情报满额时对Phase1检测灵敏度的降幅；**<0.10** → 玩家感受不明显；**>0.25** → 过于破坏紧张感 |
| `MinChapterCompletion_ForNextUnlock` | 1 | [1, 3] | 解锁下一章的最低成功次数；**=1** → 入门友好；**=2+** → 强迫重复，慎用 |
| `UnlockNotificationGapSeconds` | 1.5 | [0.5, 3.0] | 多解锁通知间隔；**<0.5** → 感觉像刷屏；**>3.0** → 结算界面等待过长 |
| `AutoSaveIntervalSeconds` | 30.0 | [15.0, 120.0] | 运行中情报进度的自动存档间隔；**<15** → IO开销影响性能；**>120** → 崩溃损失过多进度 |
| `ResultAutoSkipSeconds` | 5.0 | [3.0, 10.0] | 结算界面无输入时自动跳过的等待时间；影响节奏感 |
| `AbandonRunCountsAsAttempt` | true | {true, false} | 放弃的运行是否计入尝试统计；**true** → 数据更准确；**false** → 对统计焦虑玩家更友好 |

**调参优先级建议（MVP 测试阶段）**：
1. 先固定 `BaseIntelPerTrigger = 15.0` + `BaseIntelOnSuccess = 25.0`，观察"达到满额需要几次运行"是否在 3～6 次范围内
2. 如果测试者感觉"失败没有收获感"，提高 `BaseIntelPerTrigger`
3. 如果测试者觉得情报优势"太给力"破坏紧张感，降低 `IntelBonusReduction`

---

## 8. Acceptance Criteria（验收标准）

### AC-S05-01：LOBBY → RUN_ACTIVE 正常转换

**前置条件**：玩家在大厅选择了已解锁的 Character_0 的 Chapter 1
**操作**：玩家点击"开始任务"
**预期结果**：
- [ ] GameState 变为 `RUN_ACTIVE`（可通过 Blueprint 调试器或日志验证）
- [ ] `OnRunStarted(RunConfig)` 被广播，RunConfig.CharacterID = "Character_0"，ChapterIndex = 1
- [ ] S02 日志显示：加载了 "Character_0_Chapter1" 的 AI 日程表
- [ ] S03 日志显示：激活了 "Chapter1_Node_Root" 叙事节点
- [ ] HUD 可见（被发现度仪表显示）

---

### AC-S05-02：任务成功 → 章节进度推进 + 下一章解锁

**前置条件**：处于 RUN_ACTIVE 状态，Character_0 Chapter 1，当前 CompletionCount = 0
**操作**：S01 广播 `OnMissionSuccess()`
**预期结果**：
- [ ] GameState 转为 RUN_END，再转为 RESULT
- [ ] `CompletionCount["Character_0"][1]` = 1
- [ ] Chapter 2 的 `ChapterState` = `Available`
- [ ] `OnUnlockTriggered` 被广播，UnlockType = Chapter，UnlockedContentID = "Chapter_2"
- [ ] RESULT 界面显示"第2章已解锁"通知
- [ ] S11 的 ProgressDataForSave 中 CompletionCount 已更新（可检查存档文件）

---

### AC-S05-03：任务失败 → 章节进度不推进，观察进度保留

**前置条件**：处于 RUN_ACTIVE 状态，已到达2个叙事触发点（各权重1.0），`ObservationProgress` 初始 = 0.0
**操作**：S01 广播 `OnMissionFailed()`
**预期结果**：
- [ ] `CompletionCount["Character_0"][1]` 保持不变（= 0）
- [ ] Chapter 2 保持 `Locked` 状态
- [ ] `ObservationProgress["Character_0"][1]` = 30.0（2个触发点 × 15.0）
- [ ] RESULT 界面显示观察进度条从0增长到30%（有动画效果）
- [ ] 无"章节解锁"通知

---

### AC-S05-04：观察进度满额 → 情报优势激活

**前置条件**：`ObservationProgress["Character_0"][1]` = 100.0（通过测试命令或多次运行达到）
**操作**：玩家选择 Chapter 1 开始新运行
**预期结果**：
- [ ] RunConfig.IntelBonusModifier = 0.15
- [ ] S01 接收到 modifier，日志显示 Phase1 检测速率 = 基础值 × 0.85
- [ ] LOBBY 界面章节1的"情报优势"标识（星形/金色高亮）显示
- [ ] 本次运行结束后（无论成败），`ObservationProgress["Character_0"][1]` = 0.0（重置）
- [ ] 下次开始 Chapter 1 时，RunConfig.IntelBonusModifier = 0.0（不再有情报优势）

---

### AC-S05-05：主动放弃运行

**前置条件**：处于 RUN_ACTIVE 状态，已到达1个叙事触发点
**操作**：玩家打开菜单 → 选择"放弃运行" → 确认对话框选"确认"
**预期结果**：
- [ ] GameState 转为 RUN_END(ABANDONED)，再进入 RESULT
- [ ] `CompletionCount` 不变
- [ ] `ObservationProgress` 增加 15.0（1个触发点的情报保留）
- [ ] `TotalRunsAttempted` + 1（若 `AbandonRunCountsAsAttempt = true`）
- [ ] RESULT 界面标题显示"任务放弃"

---

### AC-S05-06：存档恢复（会话重启）

**前置条件**：Chapter 1 已完成一次（CompletionCount = 1），ObservationProgress = 40.0，退出游戏
**操作**：重新启动游戏
**预期结果**：
- [ ] S11 加载存档后，S05 恢复 `CompletionCount["Character_0"][1]` = 1
- [ ] Chapter 2 = `Available`（正确恢复）
- [ ] `ObservationProgress["Character_0"][1]` = 40.0（正确恢复）
- [ ] LOBBY 界面显示 Chapter 1 = "已完成"，Chapter 2 = "可游玩"，Chapter 3 = "锁定"

---

### AC-S05-07：存档损坏处理

**前置条件**：手动损坏存档文件（删除关键字段）
**操作**：启动游戏
**预期结果**：
- [ ] 游戏不崩溃
- [ ] 显示"存档数据无法读取，进度已重置"的 UI 通知
- [ ] 进度回到初始状态（Chapter 1 = Available，其余 Locked）
- [ ] 错误信息写入游戏日志文件

---

### AC-S05-08：大厅菜单数据正确性

**前置条件**：Chapter 1 = Completed（BestRating = A），Chapter 2 = Available（ObservationProgress = 55.0），Chapter 3 = Locked
**操作**：进入 LOBBY 状态，查询 LobbyMenuData
**预期结果**：
- [ ] Chapter 1 的 `ChapterState` = `Completed`，`BestRating` = A，`ObservationProgress` = 0.0（上次满额后已重置）或实际值
- [ ] Chapter 2 的 `ChapterState` = `Available`，`ObservationProgress` = 55.0
- [ ] Chapter 3 的 `ChapterState` = `Locked`（不显示在可选列表中，或以灰色锁定状态显示）
- [ ] 界面不显示任何不存在的章节

---

### AC-S05-09：MVP 完整循环（端到端冒烟测试）

**前置条件**：全新存档（无进度）
**操作**：完成以下操作序列
1. 选择 Character_0 / Chapter 1 → 开始运行
2. 到达所有3个叙事触发点 → 任务成功
3. 查看 RESULT 界面 → 点击继续
4. 选择 Chapter 2 → 开始运行
5. 到达1个触发点 → 任务失败
6. 查看 RESULT → 继续
7. 选择 Chapter 2 → 再次运行 → 成功
8. 查看 RESULT → 继续
9. 选择 Chapter 3 → 开始运行 → 成功
10. 查看最终 RESULT

**预期结果**：
- [ ] 每次成功后，对应章节 CompletionCount 正确递增
- [ ] 步骤5失败后，ObservationProgress[Chapter2] > 0
- [ ] 步骤3成功后，Chapter 2 解锁；步骤7成功后，Chapter 3 解锁
- [ ] 步骤9完成后，RESULT 界面包含"恭喜完成全部章节"提示
- [ ] 所有状态正确持久化到存档，重启后一致

---

## 附录 A：MVP 配置参考（1角色×3章）

| 配置项 | MVP 值 | 说明 |
|--------|--------|------|
| 角色数量 | 1（Character_0，占位名"Yuki"） | 验证核心循环，无需多角色 |
| 章节数量 | 3（Chapter 1/2/3） | 完整故事弧：引入/深入/揭露 |
| 每章叙事触发点数量 | 3 | 固定触发点，无随机（简化 S02） |
| 触发点权重 | 均匀（TriggerWeight = 1.0） | 避免权重不均引入调参复杂度 |
| 满额情报所需完美运行次数 | 2次（70×2 > 100，第2次截断） | 较短但足够体验到奖励循环 |
| 满额情报所需失败运行次数（每次2触发点） | ~4次 | 符合"不让玩家感到无望"的设计目标 |
| 初始解锁服装数量 | 1套（默认） | 通关Chapter1获得第2套 |

---

## 附录 B：相关文件路径

| 文件 | 路径 | 说明 |
|------|------|------|
| 本 GDD | `design/gdd/run-loop-management.md` | 当前文档 |
| 游戏概念文档 | `design/gdd/game-concept.md` | 游戏整体设计基础 |
| 系统索引 | `design/gdd/systems-index.md` | 系统依赖全景图 |
| 潜行跟踪 GDD | `design/gdd/stealth-tracking-system.md` | S01，S05 的主要上游 |
| 分支叙事 GDD | `design/gdd/branching-narrative-system.md` | S03，章节推进协作 |
| 存档系统 GDD | `design/gdd/save-system.md` | S11，数据持久化接口 |
| 运行循环配置资产 | `assets/data/run-loop/BP_RunLoopManagerConfig.uasset` | Tuning Knobs 的数据驱动来源（待创建） |
| 解锁定义资产 | `assets/data/run-loop/DT_UnlockDefinitions.uasset` | 全部解锁条件的数据表（待创建） |

---

*文档版本: v1.0 | 创建: 2026-04-29 | 下次审查: Vertical Slice 阶段前*
*需要 `/design-review design/gdd/run-loop-management.md` 验证后方可进入实现阶段*
