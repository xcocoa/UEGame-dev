# S10 评分与评价系统 (Scoring & Rating System)

**文档版本**: Draft v1.0  
**最后更新**: 2026-04-29  
**系统层级**: Feature Layer  
**负责人**: 系统设计组  
**引擎**: UE 4.26.2 (原型) / C++ + Blueprint  
**MVP 范围**: 基础 S/A/B/C/FAIL 评级计算；历史最佳记录 (BestRatings) 推迟至 Vertical Slice

---

## 1. 概述 (Overview)

评分与评价系统在每次任务结束时，依据玩家在该次运行 (Run) 中的实时表现数据，计算并输出一个单维度等级评价：**S / A / B / C / FAIL**。

系统在运行期间持续订阅来自 S01（潜行跟踪系统）的 `OnSuspicionEvent` 事件，在内存中累积当次运行的多维指标——包括可疑事件次数、被发现曝露时长、跟踪持续时间及完美阶段数。当 S05（运行循环管理）广播 `OnRunEnded` 时，S10 触发评级计算、将结果回调给 S05 以驱动解锁判定、向 S08（UI/HUD）广播展示评级界面，并向 S11（存档系统）传递本次评级数据以持久化。

> **MVP 边界说明**：本版本不实现历史最佳评级 (BestRatings) 的维护与比较，该功能推迟至 Vertical Slice。S05 中 `BestRatings{}` 的写入逻辑由 S05 在收到 S10 `RatingResult` 后自行完成；S10 只负责计算并返回本次的 `ERatingGrade`。

---

## 2. 玩家幻想 (Player Fantasy)

### 2.1 核心体验

玩家完成一次跟踪任务后，应感受到"**专业特工被客观评估**"的仪式感——不是随机奖励，而是对玩家每一个决策、每一次失误的精准量化反馈。

- **S 级**：全程鬼魅，目标毫无察觉。"我的操作无懈可击。"
- **A 级**：偶有惊险，但始终掌控局面。"专业，但还有提升空间。"
- **B 级**：任务完成，过程粗糙。"活儿干完了，不够漂亮。"
- **C 级**：勉强达标，险象环生。"差点就翻车了。"
- **FAIL**：任务失败，无评级产生。不施加额外惩罚——失败本身就是信息，Roguelite 结构鼓励再次尝试。

### 2.2 设计原则

- **可读性优先**：玩家在评级结果界面应能直接理解"为什么是这个评级"，而非面对黑盒分数。
- **失败不等于惩罚**：FAIL 状态不产生评级，不更新历史记录，玩家可立刻重试而无心理负担。
- **评级是里程碑，不是枷锁**：达到 C 即满足基础解锁门槛，S/A/B 是玩家主动追求的成就目标。

---

## 3. 详细规则 (Detailed Rules)

### 3.1 实时指标追踪

系统在 `UGameInstanceSubsystem` 中维护 `FCurrentRunMetrics` 结构，在运行期间实时更新：

```cpp
USTRUCT(BlueprintType)
struct FCurrentRunMetrics
{
    GENERATED_BODY()

    // 可疑事件累计
    int32 CautionEnterCount     = 0;   // CAUTION_ENTER 事件次数
    int32 DangerEnterCount      = 0;   // DANGER_ENTER 事件次数
    int32 PeripheralNoticeCount = 0;   // PERIPHERAL_NOTICE 事件次数

    // 曝露时长（秒）
    float TotalExposureTime     = 0.f; // 在 CAUTION 或 DANGER 状态的累计时长

    // 效率
    float MissionStartTime      = 0.f; // Run 开始时的任务内时间戳（秒）
    float MissionEndTime        = 0.f; // Run 结束时的任务内时间戳（秒）

    // 阶段完美追踪
    int32 TotalPhaseCount       = 0;   // 本次 Run 的阶段总数
    int32 PerfectPhaseCount     = 0;   // 零可疑事件阶段数（CAUTION/DANGER 均为 0）
};
```

#### 3.1.1 SuspicionEvent 处理规则

当收到 S01 广播的 `OnSuspicionEvent(FSuspicionEventData)` 时：

| `EventData.EventType`  | 执行操作 |
|------------------------|----------|
| `CAUTION_ENTER`        | `CautionEnterCount++` |
| `DANGER_ENTER`         | `DangerEnterCount++` |
| `PERIPHERAL_NOTICE`    | `PeripheralNoticeCount++`（仅记录，不计入惩罚分） |

> **注意**：`PERIPHERAL_NOTICE` 统计用于日志与未来调优，当前版本不纳入评分公式。

#### 3.1.2 曝露时长追踪规则

曝露时长由 S10 在 Tick 中根据 S01 当前的跟踪状态更新：

- 当 S01 当前状态为 `CAUTION` 或 `DANGER` 时，每帧累加 `DeltaTime` 至 `TotalExposureTime`。
- 当 S01 状态为 `SAFE` 或 `LOST` 时，停止累加。
- `DETECTED` 是终止状态，不继续累加（运行已结束）。

#### 3.1.3 阶段完美判定规则

阶段 (Phase) 定义由 `FRunConfig.PhaseDefinitions` 提供（S05 传入）。

- **完美阶段条件**：该阶段内 `CAUTION_ENTER` 和 `DANGER_ENTER` 事件次数均为 0。
- `PERIPHERAL_NOTICE` 不影响完美阶段判定。
- 阶段切换时，S10 对刚结束的阶段进行完美判定并更新 `PerfectPhaseCount`。

#### 3.1.4 运行时长计算规则

- `MissionStartTime` 在 S10 收到 S05 的 `OnRunStarted` 事件时记录。
- `MissionEndTime` 在 S10 收到 S05 的 `OnRunEnded` 事件时记录。
- `ActualDuration = MissionEndTime - MissionStartTime`（单位：秒）。
- 若 `ActualDuration ≤ 0`（异常情况），视为 `ActualDuration = 1`，防止除零。

---

### 3.2 评级触发规则

`OnRunEnded(ERunResult Result, const FRunConfig& CompletedRunConfig)` 广播后：

**步骤 1 — FAIL 判定（先于评分计算）**

若 `Result` 为以下任意值，直接输出 `FAIL`，跳过所有评分计算：

| `ERunResult` 值 | 说明 |
|-----------------|------|
| `REASON_DETECTED` | 被发现度 (`DetectionLevel`) 达到 1.0，任务失败 |
| `REASON_TARGET_LOST` | 目标丢失，任务失败 |
| `REASON_NOT_AT_SCENE` | 玩家不在场景中，任务失败 |
| `ABANDONED` | 玩家主动放弃（见 5.1 节边界案例） |

**步骤 2 — 评分计算**

仅当 `Result = RUN_SUCCESS` 时执行（见第 4 节公式）。

**步骤 3 — 结果广播**

- 通过 `RatingResult` 回调将 `ERatingGrade` 返回给 S05（S05 在 RUN_END 结算第 4 步等待此回调）。
- 广播 `OnRatingCalculated(FRatingData)` 供 S08 展示。
- 向 S11 传递 `FRatingDataForSave`。

---

### 3.3 ERatingGrade 枚举对齐

S10 使用与 S05 完全相同的枚举定义，**不重复声明**，直接复用 S05 中的定义：

| 枚举值 | 整数映射 | 说明 |
|--------|----------|------|
| `ERatingGrade::C` | 1 | 最低通过评级 |
| `ERatingGrade::B` | 2 | 良好 |
| `ERatingGrade::A` | 3 | 优秀 |
| `ERatingGrade::S` | 4 | 完美 |

FAIL 不映射到 `ERatingGrade`，通过 `ERunResult` 区分。

---

### 3.4 MVP 范围边界

| 功能 | MVP (本文档) | Vertical Slice |
|------|-------------|----------------|
| 基础 S/A/B/C/FAIL 计算 | ✅ | ✅ |
| 实时指标累积 | ✅ | ✅ |
| 结果回调给 S05 | ✅ | ✅ |
| 广播给 S08 展示 | ✅ | ✅ |
| 传递给 S11 存档 | ✅ | ✅ |
| BestRatings 历史最佳维护 | ❌ 推迟 | ✅ |
| 跨角色/章节最佳评级比较 | ❌ 推迟 | ✅ |
| 评级结果详情面板（分维度展示） | ❌ 推迟 | ✅ |

---

## 4. 公式 (Formulas)

### 4.1 最终评分公式

$$
\text{FinalScore} = W_s \cdot \text{StealthScore} + W_e \cdot \text{EfficiencyScore} + W_x \cdot \text{ExposureScore} + W_p \cdot \text{PerfectBonus}
$$

**变量定义**

| 变量 | 类型 | 默认值 | 范围 | 说明 |
|------|------|--------|------|------|
| `W_s` | float | 0.45 | [0.0, 1.0] | 潜行评分权重 |
| `W_e` | float | 0.25 | [0.0, 1.0] | 效率评分权重 |
| `W_x` | float | 0.20 | [0.0, 1.0] | 曝露惩罚权重 |
| `W_p` | float | 0.10 | [0.0, 1.0] | 完美阶段加成权重 |
| `StealthScore` | float | — | [0.0, 100.0] | 见 4.2 节 |
| `EfficiencyScore` | float | — | [0.0, 100.0] | 见 4.3 节 |
| `ExposureScore` | float | — | [0.0, 100.0] | 见 4.4 节 |
| `PerfectBonus` | float | — | [0.0, 100.0] | 见 4.5 节 |
| `FinalScore` | float | — | [0.0, 100.0] | 最终评分，用于评级判定 |

**权重约束**：`W_s + W_e + W_x + W_p = 1.0`（配置时必须满足）

---

### 4.2 潜行评分 (StealthScore)

$$
\text{StealthScore} = \max\left(0,\ 100 - \text{CautionPenalty} - \text{DangerPenalty}\right)
$$

$$
\text{CautionPenalty} = \text{CautionEnterCount} \times P_c
$$

$$
\text{DangerPenalty} = \text{DangerEnterCount} \times P_d
$$

**变量定义**

| 变量 | 类型 | 默认值 | 范围 | 说明 |
|------|------|--------|------|------|
| `CautionEnterCount` | int | — | [0, ∞) | 本次 Run 累计 CAUTION_ENTER 次数 |
| `DangerEnterCount` | int | — | [0, ∞) | 本次 Run 累计 DANGER_ENTER 次数 |
| `P_c` | float | 8.0 | [1.0, 30.0] | 每次 CAUTION_ENTER 的惩罚点数 |
| `P_d` | float | 20.0 | [5.0, 50.0] | 每次 DANGER_ENTER 的惩罚点数 |

**计算示例**

- 0 次 CAUTION，0 次 DANGER → StealthScore = 100
- 2 次 CAUTION，1 次 DANGER → `(2×8) + (1×20) = 36` → StealthScore = 64
- 5 次 CAUTION，3 次 DANGER → `(5×8) + (3×20) = 100` → StealthScore = 0（下限截断）

---

### 4.3 效率评分 (EfficiencyScore)

$$
\text{EfficiencyScore} = \text{CLAMP}\left(\frac{\text{TargetDuration}}{\text{ActualDuration}} \times 100,\ 0,\ 100\right)
$$

**变量定义**

| 变量 | 类型 | 来源 | 范围 | 说明 |
|------|------|------|------|------|
| `TargetDuration` | float | `FRunConfig.TargetDurationSeconds` | (0, ∞) | 章节设计目标完成时长（秒）|
| `ActualDuration` | float | `MissionEndTime - MissionStartTime` | (0, ∞) | 实际完成时长（秒），最小值为 1 |

**计算示例**（TargetDuration = 300 秒）

| ActualDuration | EfficiencyScore | 说明 |
|----------------|-----------------|------|
| 240 秒 | 100（上限截断） | 快于目标时长，满分 |
| 300 秒 | 100 | 恰好等于目标时长 |
| 400 秒 | 75 | 慢于目标 33% |
| 600 秒 | 50 | 慢于目标 100% |
| 1200 秒 | 25 | 慢于目标 300% |

> **设计说明**：效率评分只有下行风险（超时扣分），快于目标时长不额外奖励（上限 100）。目标时长由关卡设计师在 `FRunConfig` 中设定。

---

### 4.4 曝露评分 (ExposureScore)

$$
\text{ExposureScore} = \max\left(0,\ 100 \times \left(1 - \frac{\text{TotalExposureTime}}{\text{MaxExposureTime}}\right)\right)
$$

**变量定义**

| 变量 | 类型 | 来源 | 范围 | 说明 |
|------|------|------|------|------|
| `TotalExposureTime` | float | S10 实时累计 | [0, ∞) | 在 CAUTION/DANGER 状态的累计时长（秒） |
| `MaxExposureTime` | float | `UScoringConfig.MaxExposureTimeSeconds` | (0, ∞) | 曝露时长满扣阈值（秒），默认 60 |

**计算示例**（MaxExposureTime = 60 秒）

| TotalExposureTime | ExposureScore |
|-------------------|---------------|
| 0 秒 | 100 |
| 15 秒 | 75 |
| 30 秒 | 50 |
| 60 秒 | 0（下限截断） |
| 90 秒 | 0（下限截断） |

---

### 4.5 完美阶段加成 (PerfectBonus)

$$
\text{PerfectBonus} = \begin{cases} 100 & \text{if } \text{TotalPhaseCount} = 0 \\ 100 \times \dfrac{\text{PerfectPhaseCount}}{\text{TotalPhaseCount}} & \text{otherwise} \end{cases}
$$

**变量定义**

| 变量 | 类型 | 来源 | 说明 |
|------|------|------|------|
| `PerfectPhaseCount` | int | S10 阶段切换时判定 | 零可疑事件（CAUTION/DANGER）阶段数 |
| `TotalPhaseCount` | int | `FRunConfig.PhaseDefinitions.Num()` | 本次 Run 的总阶段数 |

**计算示例**

| TotalPhaseCount | PerfectPhaseCount | PerfectBonus |
|-----------------|-------------------|--------------|
| 0（无阶段配置） | 0 | 100（保底满分） |
| 3 | 3 | 100 |
| 3 | 2 | 66.7 |
| 3 | 1 | 33.3 |
| 3 | 0 | 0 |

---

### 4.6 评级判定阈值

仅当 `ERunResult = RUN_SUCCESS` 时执行以下判定：

| 评级 | 条件 |
|------|------|
| **S** | `FinalScore ≥ 90` |
| **A** | `FinalScore ≥ 75` 且 `< 90` |
| **B** | `FinalScore ≥ 55` 且 `< 75` |
| **C** | `FinalScore ≥ 30` 且 `< 55` |
| **FAIL** | `ERunResult ≠ RUN_SUCCESS`（已在步骤 1 判定，不经过分数计算） |

> **说明**：`FinalScore < 30` 且 `ERunResult = RUN_SUCCESS` 的情况理论上存在（极差表现但任务完成）。此时仍输出 **C**，不输出 FAIL——FAIL 只由 `ERunResult` 决定，不由分数决定。这是有意设计：完成任务本身就值得一个通过评级。

**端到端计算示例**

场景：玩家完成一次 Run，配置为 3 阶段，目标时长 300 秒。

| 指标 | 值 |
|------|-----|
| CautionEnterCount | 1 |
| DangerEnterCount | 0 |
| TotalExposureTime | 20 秒 |
| ActualDuration | 280 秒 |
| PerfectPhaseCount | 2 / 3 |

计算过程：
```
StealthScore  = max(0, 100 - 1×8 - 0×20) = 92
EfficiencyScore = CLAMP(300/280 × 100, 0, 100) = CLAMP(107.1, 0, 100) = 100
ExposureScore = max(0, 100 × (1 - 20/60)) = max(0, 66.7) = 66.7
PerfectBonus  = 100 × (2/3) = 66.7

FinalScore = 0.45×92 + 0.25×100 + 0.20×66.7 + 0.10×66.7
           = 41.4 + 25.0 + 13.3 + 6.7
           = 86.4

评级 → A（86.4 ≥ 75 且 < 90）
```

---

## 5. 边界案例 (Edge Cases)

### 5.1 玩家主动放弃 (ABANDONED)

- **触发条件**：玩家通过暂停菜单选择"放弃任务"，S05 广播 `OnRunEnded(ERunResult::ABANDONED, ...)`。
- **处理方式**：S10 将 ABANDONED 视同 FAIL 处理——不进行评分计算，`FinalRating` 设为 FAIL，广播 `OnRatingCalculated` 时携带 `bIsAbandoned = true`。
- **理由**：主动放弃不应产生评级；S08 可根据 `bIsAbandoned` 显示"任务放弃"而非"任务失败"界面。

### 5.2 零时长运行 (ZeroDuration)

- **触发条件**：`ActualDuration ≤ 0`（时钟异常、关卡加载问题等）。
- **处理方式**：`ActualDuration` 被强制设为 `1.0f`，记录 Warning 日志。效率评分按 `TargetDuration / 1.0` 计算（通常被 CLAMP 截断到 100）。
- **不中断流程**：评级计算继续进行，不抛异常。

### 5.3 零阶段配置 (NoPhases)

- **触发条件**：`FRunConfig.PhaseDefinitions` 为空（关卡未配置阶段）。
- **处理方式**：`TotalPhaseCount = 0`，`PerfectBonus` 返回 100（见 4.5 节公式分支）。
- **设计意图**：阶段加成满分作为保底，确保无阶段关卡不因缺配置而被惩罚。

### 5.4 极短时间内连续多次 SuspicionEvent

- **触发条件**：S01 在 ≤ 0.1 秒内连续广播 3 次 `CAUTION_ENTER`（AI 状态切换抖动）。
- **处理方式**：S10 不做去重——每次事件均计入计数器。防抖是 S01 的职责，S10 仅被动接收；若 S01 已做防抖，S10 不应引入二次过滤。
- **风险**：如 S01 存在抖动 Bug 导致评分异常，应在 S01 层修复，不在 S10 层掩盖。

### 5.5 任务成功但曝露时间超过 MaxExposureTime

- **触发条件**：玩家在 CAUTION/DANGER 状态停留超过 60 秒，但未被发现（DetectionLevel < 1.0），最终成功完成任务。
- **处理方式**：`ExposureScore = 0`（下限截断）。`FinalScore` 仍可能通过其他维度的高分达到 C 评级。
- **示例**：StealthScore=100，EfficiencyScore=80，ExposureScore=0，PerfectBonus=0 → FinalScore = 0.45×100 + 0.25×80 = 65 → B 级。

### 5.6 Run 结束时 OnRatingCalculated 订阅者缺失

- **触发条件**：S08 或 S11 尚未初始化，对应委托无绑定。
- **处理方式**：广播无订阅者的委托是合法操作（UE Multicast Delegate 不会崩溃）。S10 不持有对 S08/S11 的直接引用，单纯广播即可，无需检查订阅者数量。

### 5.7 FinalScore 恰好位于阈值边界

- **触发条件**：`FinalScore = 90.0`（S/A 边界）或 `FinalScore = 75.0`（A/B 边界）等。
- **处理方式**：判定规则明确为 `≥`，即边界归属较高评级（`90.0 → S`，`75.0 → A`）。浮点比较使用 `FinalScore >= Threshold - KINDA_SMALL_NUMBER`（UE 内置精度容差）。

---

## 6. 依赖关系 (Dependencies)

### 6.1 上游依赖（S10 接收）

#### S01 — 潜行跟踪系统

| 接口 | 类型 | 触发时机 |
|------|------|----------|
| `OnSuspicionEvent(FSuspicionEventData)` | Multicast Delegate | SAFE→CAUTION、CAUTION→DANGER、PERIPHERAL_NOTICE 触发时 |

S10 在 Run 开始时绑定此委托，Run 结束（`OnRunEnded` 收到）后解绑。

S10 使用的字段：

```cpp
FSuspicionEventData {
    float    Timestamp;       // 记录事件时间顺序（调试用）
    EEventType EventType;     // CAUTION_ENTER / DANGER_ENTER / PERIPHERAL_NOTICE
    float    DetectionLevel;  // 当前被发现度（调试/日志用）
    FVector  Position;        // 玩家位置（当前版本不使用，保留供回放功能）
    EAIState TargetAIState;   // 目标警觉状态（当前版本不使用，保留供调优分析）
}
```

**S01 文档反向引用**：`stealth-tracking-system.md` 第 6.3 节已声明向 S10 广播 `OnSuspicionEvent`。

#### S05 — 运行循环管理

| 接口 | 类型 | 触发时机 |
|------|------|----------|
| `OnRunStarted(FRunConfig)` | Multicast Delegate | 新 Run 开始时（S10 用于记录 MissionStartTime 和 PhaseCount） |
| `OnRunEnded(ERunResult, FRunConfig)` | Multicast Delegate | Run 结束结算时，S05 RUN_END Step 3 广播 |

S10 从 `FRunConfig` 中读取：

```cpp
FRunConfig {
    int32    CharacterID;              // 当前角色 ID（存档用）
    int32    ChapterIndex;             // 章节索引（存档用）
    float    TargetDurationSeconds;    // 效率评分目标时长
    TArray<FPhaseDefinition> PhaseDefinitions; // 阶段定义，用于完美阶段计数
    float    IntelBonusModifier;       // 情报加成（当前版本不影响评分）
}
```

S10 在 RUN_END 结算中处于 **Step 4**（S05 等待 `RatingResult` 回调后进行 Step 5 BestRating 更新）：

```
RUN_END 结算顺序（S05 视角）：
  Step 3: 广播 OnRunEnded → S10 开始计算
  Step 4: 等待 S10 返回 RatingResult（ERatingGrade）
  Step 5: 更新 BestRating（S05 自行维护）
```

**S05 文档反向引用**：`run-loop-management.md` 第 4 节 RUN_END 流程中明确标注"等待 S10 返回 RatingResult"，并定义了 `ERatingGrade` 枚举及 `BestRatings` 写入逻辑。

---

### 6.2 下游依赖（S10 输出）

#### S08 — UI/HUD 系统

| 接口 | 类型 | 触发时机 |
|------|------|----------|
| `OnRatingCalculated(FRatingData)` | Multicast Delegate | 评级计算完成后广播 |

`FRatingData` 结构：

```cpp
USTRUCT(BlueprintType)
struct FRatingData
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) ERatingGrade  Grade;            // S/A/B/C
    UPROPERTY(BlueprintReadOnly) bool          bIsFail;          // true = FAIL
    UPROPERTY(BlueprintReadOnly) bool          bIsAbandoned;     // true = ABANDONED
    UPROPERTY(BlueprintReadOnly) float         FinalScore;       // 原始评分（调试用）
    UPROPERTY(BlueprintReadOnly) int32         CautionCount;     // 用于结果面板显示
    UPROPERTY(BlueprintReadOnly) int32         DangerCount;      // 用于结果面板显示
    UPROPERTY(BlueprintReadOnly) float         ActualDuration;   // 用于结果面板显示
    UPROPERTY(BlueprintReadOnly) int32         PerfectPhases;    // 用于结果面板显示
    UPROPERTY(BlueprintReadOnly) int32         TotalPhases;      // 用于结果面板显示
};
```

**S08 文档反向引用**：`ui-hud-system.md` 任务结果界面部分应声明订阅 S10 的 `OnRatingCalculated` 委托。

#### S05 — 运行循环管理（RatingResult 回调）

S10 通过 `RatingResultCallback.ExecuteIfBound(Grade)` 将 `ERatingGrade` 返回给 S05，由 S05 执行 Step 5 的 BestRating 更新。该回调在 `OnRunEnded` 处理完成后触发。

#### S11 — 存档系统

| 接口 | 类型 | 触发时机 |
|------|------|----------|
| `OnRatingDataForSave(FRatingDataForSave)` | Multicast Delegate | 与 `OnRatingCalculated` 同时广播 |

```cpp
USTRUCT(BlueprintType)
struct FRatingDataForSave
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) int32        CharacterID;
    UPROPERTY(BlueprintReadOnly) int32        ChapterIndex;
    UPROPERTY(BlueprintReadOnly) ERatingGrade Grade;
    UPROPERTY(BlueprintReadOnly) bool         bIsFail;
    UPROPERTY(BlueprintReadOnly) float        FinalScore;
};
```

---

## 7. 调优旋钮 (Tuning Knobs)

所有调优参数封装在 `UScoringConfig` (UDataAsset 子类) 中，路径：`Content/Data/Scoring/DA_ScoringConfig.uasset`。

| 参数名 | 默认值 | 安全范围 | 影响 |
|--------|--------|----------|------|
| `Weight_Stealth` | 0.45 | [0.20, 0.70] | 潜行维度在总分中的权重；增大→潜行失误惩罚更重 |
| `Weight_Efficiency` | 0.25 | [0.10, 0.50] | 效率维度权重；增大→超时玩家更难获得高评级 |
| `Weight_Exposure` | 0.20 | [0.10, 0.40] | 曝露时长维度权重；增大→被发现度区域停留代价更高 |
| `Weight_PerfectPhase` | 0.10 | [0.05, 0.30] | 完美阶段加成权重；增大→全完美阶段区别更显著 |
| `CautionEnterPenalty` | 8.0 | [2.0, 30.0] | 每次进入 CAUTION 的惩罚点数；增大→轻度可疑更受惩罚 |
| `DangerEnterPenalty` | 20.0 | [5.0, 50.0] | 每次进入 DANGER 的惩罚点数；增大→高度可疑代价极高 |
| `MaxExposureTimeSeconds` | 60.0 | [20.0, 180.0] | 曝露时长满扣阈值（秒）；减小→曝露评分更严格 |
| `Threshold_S` | 90.0 | [80.0, 99.0] | S 评级下限；降低→S 级更易获得 |
| `Threshold_A` | 75.0 | [60.0, 89.0] | A 评级下限；需满足 `< Threshold_S` |
| `Threshold_B` | 55.0 | [40.0, 74.0] | B 评级下限；需满足 `< Threshold_A` |
| `Threshold_C` | 30.0 | [10.0, 54.0] | C 评级下限；需满足 `< Threshold_B` |

**权重约束检查**：引擎启动时，`UScoringRatingSubsystem::Initialize()` 验证 `Weight_Stealth + Weight_Efficiency + Weight_Exposure + Weight_PerfectPhase == 1.0`（允许 `KINDA_SMALL_NUMBER` 误差）；不满足则输出 Error 日志并使用硬编码默认值。

**阈值约束检查**：`Threshold_C < Threshold_B < Threshold_A < Threshold_S`；不满足则输出 Error 日志并使用硬编码默认值。

---

## 8. 验收标准 (Acceptance Criteria)

### 8.1 自动化测试 (BLOCKING — 必须通过)

| 测试 ID | 测试场景 | 预期结果 | 文件路径 |
|---------|----------|----------|----------|
| S10-AUTO-01 | 0 次 CAUTION、0 次 DANGER，ActualDuration=TargetDuration，MaxExposureTime=60，曝露 0 秒，3/3 完美阶段 | FinalScore = 100，评级 = S | `tests/unit/scoring/scoring_formula_test.cpp` |
| S10-AUTO-02 | 2 次 CAUTION、1 次 DANGER，ActualDuration=400s，TargetDuration=300s，曝露 20s，2/3 完美阶段 | StealthScore=64，EffScore=75，ExpScore=66.7，PerfBonus=66.7，FinalScore≈70.5，评级=B | `tests/unit/scoring/scoring_formula_test.cpp` |
| S10-AUTO-03 | ERunResult=REASON_DETECTED 时调用 CalculateRating | 返回 FAIL，不执行分数计算，`bIsFail=true` | `tests/unit/scoring/scoring_fail_test.cpp` |
| S10-AUTO-04 | ERunResult=ABANDONED 时调用 CalculateRating | 返回 FAIL，`bIsAbandoned=true`，`bIsFail=true` | `tests/unit/scoring/scoring_fail_test.cpp` |
| S10-AUTO-05 | ActualDuration=0 时调用效率评分计算 | 不崩溃，ActualDuration 被强制为 1.0f，输出 Warning 日志 | `tests/unit/scoring/scoring_edge_test.cpp` |
| S10-AUTO-06 | TotalPhaseCount=0 时计算 PerfectBonus | PerfectBonus = 100 | `tests/unit/scoring/scoring_edge_test.cpp` |
| S10-AUTO-07 | FinalScore=90.0 时判定评级 | 评级 = S（边界归属高评级） | `tests/unit/scoring/scoring_threshold_test.cpp` |
| S10-AUTO-08 | FinalScore=29.9（任务成功）时判定评级 | 评级 = C（任务成功不输出 FAIL） | `tests/unit/scoring/scoring_threshold_test.cpp` |
| S10-AUTO-09 | 权重之和 ≠ 1.0 时系统初始化 | 输出 Error 日志，使用硬编码默认权重，系统不崩溃 | `tests/unit/scoring/scoring_config_test.cpp` |
| S10-AUTO-10 | 连续 3 次 SuspicionEvent（间隔 ≤ 0.05s） | CautionEnterCount = 3，无去重 | `tests/unit/scoring/scoring_event_test.cpp` |

### 8.2 集成测试 (BLOCKING)

| 测试 ID | 测试场景 | 预期结果 |
|---------|----------|----------|
| S10-INT-01 | 完整 Run 流程：S01 广播 2 次 OnSuspicionEvent → S05 广播 OnRunEnded(RUN_SUCCESS) → 检查 S10 广播 OnRatingCalculated | `FRatingData.Grade` 非空，`FRatingData.CautionCount=2`，S05 的 RatingResult 回调已被调用 |
| S10-INT-02 | S05 广播 OnRunEnded(REASON_DETECTED) | S10 广播 `OnRatingCalculated`，`bIsFail=true`，S05 RatingResult 回调已调用，S11 收到 `FRatingDataForSave`（`bIsFail=true`） |

### 8.3 手动测试 (ADVISORY)

| 测试 ID | 操作步骤 | 通过标准 |
|---------|----------|----------|
| S10-MAN-01 | 完成一次任务（无任何 CAUTION/DANGER），观察任务结果界面 | 界面显示 S 级评级，无崩溃，评级在 2 秒内显示 |
| S10-MAN-02 | 故意触发 3 次 DANGER 后完成任务，观察任务结果界面 | 界面显示 B 或 C 评级，DangerCount 显示 3 |
| S10-MAN-03 | 触发 DETECTED（被发现），观察任务结果界面 | 界面显示"任务失败"，无评级字母显示 |
| S10-MAN-04 | 通过暂停菜单放弃任务，观察任务结果界面 | 界面显示"任务放弃"（非"任务失败"），无评级字母显示 |
| S10-MAN-05 | 以 S 级完成任务后，在 S05 调试工具中检查 `ERatingGrade` 返回值 | 值为 `ERatingGrade::S`（整数值 4） |

---

## 附录 A：数据流图

```
S01 (潜行跟踪系统)
    │
    │ OnSuspicionEvent(FSuspicionEventData)
    │ [CAUTION_ENTER / DANGER_ENTER / PERIPHERAL_NOTICE]
    ▼
┌─────────────────────────────────────────────────────────┐
│              S10 评分与评价系统                           │
│                                                          │
│  FCurrentRunMetrics (实时累积)                           │
│  ├── CautionEnterCount                                   │
│  ├── DangerEnterCount                                    │
│  ├── TotalExposureTime                                   │
│  ├── ActualDuration                                      │
│  └── PerfectPhaseCount / TotalPhaseCount                 │
│                                                          │
│  [OnRunEnded 触发] → CalculateRating()                   │
│  → FinalScore → ERatingGrade                             │
└──────────────┬──────────────────────────────────────────┘
               │
    ┌──────────┼──────────┐
    │          │          │
    ▼          ▼          ▼
  S05        S08        S11
RatingResult  OnRating  RatingData
(ERating      Calculated ForSave
Grade)       (FRatingData)
```

---

*文档状态：Draft v1.0 — 待 Review*  
*关联系统：S01 (stealth-tracking-system.md), S05 (run-loop-management.md), S08 (ui-hud-system.md), S11 (save-system.md)*  
*下一步：提交 /review-all-gdds 进行跨系统一致性审查*
