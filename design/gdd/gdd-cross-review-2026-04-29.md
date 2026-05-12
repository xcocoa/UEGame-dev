# Cross-GDD Review Report

**Date**: 2026-04-29
**GDDs Reviewed**: 9
**Systems Covered**: S01, S02, S03, S05, S06, S07, S08, S10, S11
**Base Documents**: `game-concept.md`, `systems-index.md`, `entities.yaml`
**Reviewer**: 高级游戏设计审查专家 (Observer Protocol)

---

## Consistency Issues

### Blocking

#### C-BLOCK-01: 引擎版本严重矛盾

**矛盾文档**: `game-concept.md` vs 全部 9 个系统 GDD

`game-concept.md` 明确指定：
> "Recommended Engine: Unreal Engine 5 —— 写实画质能力、MetaHuman 角色系统、Nanite/Lumen 技术、跨平台支持"

但全部 9 个系统 GDD **一致标注** `Unreal Engine 4.26.2`。例如：
- S01: "引擎: Unreal Engine 4.26.2 | 语言: C++ + Blueprint"
- S02: "引擎: Unreal Engine 4.26.2 · C++ + Blueprint · UE4 Behavior Tree"
- S07: "引擎: Unreal Engine 4.26.2 · C++ + Blueprint · 传统 UE4 Input System"

**影响**: 这不仅仅是标签问题——GDD 中大量技术实现细节基于 UE4 API（如 S02 使用 UE4 Behavior Tree、S07 使用传统 Input System 而非 Enhanced Input、S06 使用 ARecastNavMesh）。如果目标引擎是 UE5，多个 API 调用方式、物理系统（Jolt vs PhysX）和渲染管线将完全不同。

**建议**: 在架构决策前必须明确统一引擎版本。如果确认 UE5，所有 GDD 的技术引用需要全面审核更新。

---

#### C-BLOCK-02: S05 FRunConfig 缺少下游系统必需字段

**矛盾文档**: `run-loop-management.md` §3.4.1 vs `scoring-rating-system.md` §3.1、`urban-environment-system.md` §3.4

S05 定义的 `FRunConfig` 结构体：
```cpp
struct FRunConfig {
    FName CharacterID;
    int32 ChapterIndex;
    float IntelBonusModifier;
    int32 RunAttemptNumber;
    float ObservationProgressSnapshot;
};
```

但以下系统期望从 RunConfig 获取额外字段：

| 下游系统 | 期望字段 | 用途 | RunConfig 中是否存在 |
|---------|---------|------|-------------------|
| **S10** | `TargetDurationSeconds` | 效率评分的目标时长 (§4.3) | **不存在** |
| **S10** | `PhaseDefinitions[]` | 完美阶段判定 (§3.1.3) | **不存在** |
| **S06** | `TimeOfDay` | 昼夜状态初始化 (§3.4.2) | **不存在** |
| **S06** | `AreaID` | 关卡场景加载 (§6.1) | **不存在** |

S06 GDD 明确写道："S05（运行循环管理）在关卡加载时提供 RunConfig，其中包含 TimeOfDay 配置"——但 S05 的 RunConfig 结构体中没有此字段。

S10 GDD 写道："TargetDuration 来自 FRunConfig.TargetDurationSeconds"——但此字段同样不存在。

**影响**: 实现阶段必然报编译错误或需要临时添加字段，导致接口合约不可信。

**建议**: S05 GDD 需增补以下字段至 FRunConfig：
- `ETimeOfDay TimeOfDay` — 由章节配置决定
- `float TargetDurationSeconds` — 由关卡设计师在章节配置中设定
- `TArray<FPhaseDefinition> PhaseDefinitions` — 阶段定义列表
- 可选：AreaID（或由 CharacterID + ChapterIndex 推导）

---

#### C-BLOCK-03: S01 与 S06 隐蔽系统数据尺度不兼容

**矛盾文档**: `stealth-tracking-system.md` §3.6, §4.8 vs `urban-environment-system.md` §3.2, §4.3

**S01 定义的隐蔽因子 F_cover**（乘法因子，越低越好）：
- 无隐蔽: `F_cover = 1.0`（无减益）
- PARTIAL_COVER + 站立: `F_cover = C_partial_stand = 0.80`
- FULL_COVER: `F_cover = 0.0`（实际上 F_los=0，此值无意义）

**S06 定义的遮蔽率 EffectiveOcclusion**（遮蔽评分，越高越好）：
- WALL_CORNER: `BaseOcclusionRating = 0.85`
- LOW_WALL 站立: `BaseOcclusionRating = 0.10`
- DOORWAY_ALCOVE: `BaseOcclusionRating = 0.80`
- LARGE_OBJECT: `BaseOcclusionRating = 0.65`

**问题**:
1. 两个系统使用**反向尺度**——S01 的 F_cover 越低越好（乘法），S06 的 OcclusionRating 越高越好
2. 没有任何文档定义从 S06 的 `EffectiveOcclusion` 到 S01 的 `F_cover` 的转换公式
3. S01 将隐蔽简化为 3 级（FULL/PARTIAL/CROWD），S06 定义了 6 种类型——映射关系未定义

**影响**: 实现者需要自行猜测转换逻辑，必将导致两个系统对"同一个隐蔽点有多安全"给出不同的答案。

**建议**: 两种选择（需设计决策）：
- **选项 A**: S01 直接使用 S06 的 EffectiveOcclusion 值，定义 `F_cover = 1.0 - EffectiveOcclusion`
- **选项 B**: S06 输出统一映射到 S01 的三级分类，在 S06 GDD 中添加映射表

---

#### C-BLOCK-04: S01 与 S06 人群遮蔽公式冲突

**矛盾文档**: `stealth-tracking-system.md` §4.9 vs `urban-environment-system.md` §4.2

**S01 的方法（乘法因子）**：
```
F_crowd = Clamp(1.0 - ρ_crowd × K_crowd_max, K_crowd_min, 1.0)
```
输出 [0.30, 1.0]，作为 DetectionDelta 的乘法因子（越低 = 人群遮蔽越好）。

**S06 的方法（加法加成）**：
```
CrowdOcclusionBonus = LocalDensity × CROWD_OCCLUSION_MAX_BONUS (0.50)
// "此值直接加到 S01 的最终遮蔽率上，上限 1.0"
```
输出 [0.0, 0.50]，作为隐蔽率的加法加成。

**冲突**: S01 将人群视为乘法因子（降低检测速率），S06 将人群视为加法加成（增加遮蔽率）。两种方法产生不同的游戏感受和数学效果，实现时必须选择一种。

**建议**: 统一为 S01 的乘法因子方式（已有完整公式和边界值），S06 改为只提供原始密度值 `ρ_crowd`，不计算 CrowdOcclusionBonus。

---

#### C-BLOCK-05: S05 与 S03 章节状态枚举不一致

**矛盾文档**: `run-loop-management.md` §3.2.1 vs `branching-narrative-system.md` §3.2.1

| 枚举 | S05 (EChapterState) | S03 (EChapterStatus) |
|------|---------------------|---------------------|
| 值 1 | Locked | Locked |
| 值 2 | Available | Available |
| 值 3 | Completed | Completed |
| 值 4 | **Mastered** | **不存在** |

S05 定义了 `Mastered` 状态（S 评级完成），但 S03 的枚举中不包含此状态。当 S05 将章节标记为 `Mastered` 后，S03 在检查章节状态时无法正确处理此值。

**影响**: S03 在执行 `ChapterAvailable(c, n)` 时检查 `CS[c, n-1] == COMPLETED`。如果 S05 已将状态升级为 `Mastered`，S03 的条件判断可能失败（`Mastered != COMPLETED`），导致下一章节无法解锁。

**建议**: 两种选择：
- **选项 A**: S03 的条件改为 `CS[c, n-1] >= COMPLETED`（包括 Mastered）
- **选项 B**: S03 采用与 S05 相同的 4 值枚举

---

### Warnings

#### C-WARN-01: S01/S02 双重检测系统存在同步风险

**相关文档**: `stealth-tracking-system.md` §3.1, §3.8 vs `character-ai-system.md` §3.4, §3.8

S01 和 S02 各自独立运行检测计算：
- **S01 DetectionLevel**: 基于距离/FOV/LOS/Cover/Crowd 的公式，驱动 HUD 仪表
- **S02 AlertLevel**: 基于 UAIPerception 的视觉/听觉/个人空间感知，驱动 AI 行为

两者独立运行但互相影响（S02 的 AIState 影响 S01 的 F_alert；S01 通过 MakeNoise 间接影响 S02）。

**风险场景**:
1. S01 的 DetectionLevel 达到 1.0 → DETECTED，但 S02 的 AI 仍在 ROUTINE 状态（目标看起来毫无察觉却"发现"了玩家）
2. S02 的 AlertLevel 达到 1.0 → OnTargetDetectedPlayer，但 S01 的 HUD 仪表可能还在绿色区域（玩家感觉"突然被发现"，没有预警）

**建议**: 添加校准约束——当 S02 AlertLevel 达到 SUSPICIOUS 时，S01 的 DetectionLevel 应至少处于 DANGER 区域。可通过 S02 在 SUSPICIOUS 状态下向 S01 注入最低 DetectionLevel 下限来实现。

---

#### C-WARN-02: S01/S02 近身检测半径不一致

**相关文档**: `stealth-tracking-system.md` §3.5 vs `character-ai-system.md` §3.3.4

- S01 的 `D_proximity` = 2.0m（200cm），在此范围内 F_distance = 3.0（倍率惩罚）
- S02 的 `PersonalSpaceRadius` = 2.5m（250cm），在此范围内触发强制检测（无视 FOV）

在 2.0m–2.5m 范围内：S02 的个人空间检测已触发（AlertLevel 快速上升），但 S01 仍处于"安全跟随区"（F_distance = 1.0，基准感知）。HUD 显示正常，但目标 AI 已开始紧张。

**建议**: 将 S01 的 D_proximity 与 S02 的 PersonalSpaceRadius 统一为相同值（建议 250cm），或在两个 GDD 中说明差异原因和预期行为。

---

#### C-WARN-03: S08/S07 输入屏蔽接口命名不一致

**相关文档**: `ui-hud-system.md` §3.1, §6.2 vs `input-camera-system.md` §3.7

S08 GDD 在多处写道：
> "S08 向 S07 发送 `SetMovementInputEnabled(false)`"

但 S07 GDD 实际实现的机制是：
> S08 广播 `FOnUIStateChanged(bool bIsOpen)` Delegate，S07 订阅此事件

S07 的接口声明中没有 `SetMovementInputEnabled()` 函数。

**影响**: 实现者可能困惑于是实现直接函数调用还是事件订阅。

**建议**: 统一为 S07 GDD 中已定义的 `FOnUIStateChanged` 事件机制，更新 S08 GDD 的描述。

---

#### C-WARN-04: S09 音频系统被广泛引用但无 GDD

**相关文档**: 被 S01(§6.2)、S02(§6.2)、S03(§6.2)、S06(§6.2) 引用

以下信号声明发送至 S09 但无 S09 GDD 定义接收方：
- S01 → S09: `OnTrackingStateChanged`、`OnNearDetection()`
- S03 → S09: `OnVoiceLineTrigger(VoiceLineID)`
- S06 → S09: `OnTimeOfDaySet(ETimeOfDay)`
- S07 → S09: `OnMovementStateChanged`、`OnDodgeTriggered`

S09 在 systems-index 中标记为 "Not Started"（GDD 状态）。虽然 S09 不阻塞 MVP（仅基础 SFX），但上述接口声明无法被验证。

---

#### C-WARN-05: S03 叙事锁定期间 S01 持续计算的矛盾

**相关文档**: `character-ai-system.md` §5 EC-01 vs `stealth-tracking-system.md` 整体

S02 GDD EC-01 规定：
> "叙事锁定期间 `SVC_PerceptionUpdate` 服务暂停执行。AlertLevel 在叙事期间冻结不变。"

但 S01 的 DetectionLevel 计算**不受叙事锁定影响**——它仅依赖 S02 的位置/FOV 输出（这些每帧仍在更新，即使行为树暂停）。

**风险场景**: 叙事场景期间，S02 停止感知更新（目标"冻结"），但 S01 仍在计算 DetectionLevel。如果玩家在对话期间位于目标 FOV 内，DetectionLevel 会持续上升直至 DETECTED，导致对话被中断。这对叙事体验是破坏性的。

**建议**: S01 应在 S03 的叙事锁定期间暂停 DetectionLevel 计算（或冻结 D 值），与 S02 的行为一致。需要在 S01 GDD 中增加边界情况处理。

---

#### C-WARN-06: S05 RUN_END 结算序列中 S03 与 S10 的执行顺序不明确

**相关文档**: `run-loop-management.md` §3.6

S05 RUN_END 结算序列：
```
Step 3: 广播 OnRunEnded(Result) → 通知 S03 叙事推进
Step 4: 等待 S10 返回 RatingResult（通过事件回调）
```

Step 3 广播 `OnRunEnded` 至 S03 和 S10。S03 在收到此事件后执行章节完成结算（合并 Flags、解锁下一章等，共 10 个子步骤）。S10 在收到此事件后执行评分计算。

但 Step 4 说 S05 "等待 S10 返回"。在这个等待期间，S03 的 10 步结算是否已完成？如果 S03 的 `OnChapterUnlocked` 在 S10 回调之后才到达，S05 的 Step 7（检查 UnlockDefinitions）可能遗漏叙事驱动的解锁。

**建议**: 在 S05 GDD 中明确 Step 3 → Step 4 之间 S03 结算是否为同步完成；或将 S03 结算移至 Step 4 之后、Step 5 之前。

---

#### C-WARN-07: 实体注册表 (entities.yaml) 为空

`design/registry/entities.yaml` 中 `entities`、`items`、`formulas`、`constants` 全部为空数组。9 个 GDD 中定义的大量跨系统公式和常量（如 `R_base`、`D_proximity`、`AlertThreshold_ToAlert` 等）均未注册。

这意味着跨 GDD 值一致性检查只能通过人工比对完成，/consistency-check 工具无法自动捕获数据漂移。

---

## Game Design Issues

### Blocking

#### D-BLOCK-01: 双重检测系统可能导致"不公平失败"感

**涉及系统**: S01, S02

游戏同时运行两套独立的检测计算：
1. **S01 DetectionLevel** — 玩家可见（HUD 仪表），基于公式计算
2. **S02 AlertLevel** — 玩家不可见，基于 AI 感知系统计算

两者使用不同的输入参数、不同的公式、不同的阈值。S02 的 AlertLevel 达到 1.0 时会触发 `OnTargetDetectedPlayer()` → S01 任务失败，**无论** S01 自身的 DetectionLevel 当前值是多少。

这违反了**玩家幻想 §2.3 反面设计警示**中的核心原则：
> "❌ 感觉被随机判定发现了"

如果 S02 的 DETECTED 在 S01 的仪表未满时触发，玩家会感到"莫名其妙被发现"——这正是设计文档明确禁止的体验。

**建议**: 两种方案（需核心设计决策）：
- **方案 A（简化）**: 将 S02 的 AlertLevel 系统降级为纯行为驱动（只影响目标行为动画，不独立触发 DETECTED），所有检测判定由 S01 统一负责
- **方案 B（同步）**: 在 S01 的公式中引入 S02 AlertLevel 作为输入因子，确保两者趋向同步——当 S02 接近 DETECTED 时，S01 的仪表也必然在 DANGER 区域

---

### Warnings

#### D-WARN-01: "感知盲区"（18m–35m）可能成为无代价主导策略

**涉及系统**: S01 (§3.5)

S01 的距离分区：
- D_max = 18m — 超过此距离，目标完全感知不到玩家（F_distance = 0）
- D_lost = 35m — 超过此距离，进入 LOST 状态

在 18m–35m 的"感知盲区"中：
- 玩家**完全安全**（F_distance = 0，DetectionLevel 衰减）
- 玩家**没有丢失目标**（未触发 LOST）
- 目标 AI 仍在正常行动

这创造了一个无代价的安全区。高级玩家可能会持续在此距离跟踪，仅在叙事触发点需要时才接近。这与支柱 1"紧张潜行体验"直接冲突。

**建议**: 两种缓解方案：
- 缩小盲区范围（将 D_lost 降至 25m，或将 D_max 提高至 25m）
- 在感知盲区中引入"目标感知退化"：D > D_max 时目标方向指示器逐渐模糊（减少信息确定性），迫使玩家在安全和信息之间权衡

---

#### D-WARN-02: 跨章节难度缩放无文档指引

**涉及系统**: S01, S02, S10

S01 提供了多套 DataAsset 预设（Tutorial、Normal、Night、Hard），S02 的 AI 参数按章节配置。但没有任何 GDD 定义：
- 第 1 章到第 3 章，S01 的检测参数应如何递增？
- 第 1 章到第 3 章，S02 的 AI 警觉灵敏度应如何提升？
- S10 的目标时长 `TargetDurationSeconds` 各章节应为多少？

MVP 有 3 个章节，如果难度曲线不合理（全用 Normal 配置 → 第 3 章太简单；全用 Hard 配置 → 第 1 章太难），核心循环的吸引力将大打折扣。

**建议**: 在 `design/balance/` 中创建一个"难度缩放规范"文档，定义每章节的 S01/S02 参数预设选择。

---

#### D-WARN-03: 支柱 4（角色自定义深度）无系统支撑

**涉及系统**: S04

游戏四大支柱中的**支柱 4"角色自定义深度"**在 systems-index 中对应 S04（角色自定义系统），但 S04 的 GDD 状态为 "Not Started"。

虽然 S04 在 MVP 中仅需"基础必需"（MetaHuman 预设选择），但作为游戏的四大设计支柱之一，完全没有 GDD 意味着：
- 其与 S05（解锁系统）的集成接口未经设计审查
- 其存档数据结构仅在 S11 中有预留空壳
- 无法判断 S04 的 MVP 子集是否真的满足支柱要求

---

#### D-WARN-04: 评分系统 FinalScore 与 HUD 展示之间存在信息断层

**涉及系统**: S10, S08

S10 计算 FinalScore 基于 4 个维度（StealthScore、EfficiencyScore、ExposureScore、PerfectBonus），但 S08 的 MissionResultScreen 显示的是：

```cpp
struct FScoreBreakdown {
    int32 BaseScore;        // 来源不明
    int32 DetectionPenalty;  // 来源不明
    int32 TimeBonus;         // 来源不明
    int32 IntelBonus;        // 来源不明
    int32 FinalScore;
    ERatingGrade Grade;
};
```

S08 期望的字段名（`BaseScore`、`DetectionPenalty`、`TimeBonus`、`IntelBonus`）与 S10 实际计算的维度（`StealthScore`、`EfficiencyScore`、`ExposureScore`、`PerfectBonus`）**完全不匹配**。

S10 的 `FRatingData` 输出也不包含 S08 期望的 `FScoreBreakdown` 结构。

**影响**: 实现者将无法正确显示评分明细。

**建议**: 统一 S10 输出和 S08 输入的数据结构，使用一致的字段命名。

---

## Cross-System Scenario Issues

### Blockers

#### X-BLOCK-01: 叙事对话期间被发现 — S01/S02/S03/S08 数据竞态

**场景**: 玩家触发叙事节点 → S03 激活对话 → S08 进入 DIALOGUE 状态 → 同时 S01 仍在计算 DetectionLevel。

**预期数据流**:
1. S02 目标到达触发点 → `OnNarrativeTriggerReached` → S03 激活对话
2. S03 设置 `IsNarrativeLocked = true` → S02 暂停感知更新（AlertLevel 冻结）
3. S08 显示 DialoguePanel，HUD 继续显示
4. S01 每帧继续计算 DetectionDelta（因 S01 不感知叙事锁定）

**问题**:
- 步骤 2 冻结了 S02 的感知，但 S01 仍在运行。S02 的 `TargetFOVHalfAngle` 和 `TargetAIState` 仍然是叙事锁定前的值，S01 基于这些值继续计算。
- 如果叙事锁定前目标正面朝向玩家（F_fov=1, F_los=1），且玩家在对话期间无法移动（CHOICE 状态下 S07 锁定输入），DetectionLevel 将持续上升。
- DetectionLevel 达到 1.0 → DETECTED → S05 → RUN_END → S08 必须中断对话（S08 EC-02 已处理此情况）
- 结果：**叙事场景被自己的触发机制打断**。

**未定义行为**: S01 在叙事锁定期间是否应暂停计算？当前无文档规定。S01 GDD 的边界情况（EC-01 至 EC-10）中未涵盖此场景。

**建议**: 在 S01 GDD 中新增边界情况：叙事锁定期间 DetectionLevel 冻结（或衰减），不允许上升。

---

### Warnings

#### X-WARN-01: 章节完成结算顺序 — S03/S05/S10 三方协调

**场景**: 玩家成功完成任务 → S01 `OnMissionSuccess` → S05 进入 RUN_END → 三方结算。

**数据流时序**:
```
S05 Step 3: 广播 OnRunEnded(SUCCESS) → [S03 开始 10 步章节结算] + [S10 开始评分计算]
S05 Step 4: 等待 S10 回调 RatingResult
--- S10 计算完成，回调 RatingResult ---
S05 Step 5: 更新 CompletionCount、BestRating
S05 Step 6: 更新 ChapterState
S05 Step 7: 检查 UnlockDefinitions
--- 但 S03 的 OnChapterUnlocked 可能在此时才到达 ---
```

**问题**: S03 的章节完成结算（10 个子步骤）是否在 S05 Step 3 广播后同步完成？如果 S03 使用异步处理，`OnChapterUnlocked` 可能在 S05 已完成 Step 7 之后才到达，导致叙事驱动的解锁被遗漏。

**建议**: S05 GDD 应明确：Step 7（解锁检查）必须在 S03 结算完成后执行。可通过 S03 广播 `OnChapterSettlementComplete` 事件来保证顺序。

---

#### X-WARN-02: 任务开始时 S01/S02/S03/S06 初始化竞态

**场景**: S05 广播 `OnRunStarted(RunConfig)` → 所有系统同时开始初始化。

**潜在竞态**:
- S06 需要从 RunConfig 读取 TimeOfDay 来初始化隐蔽点和人群（但 RunConfig 缺少此字段 — 见 C-BLOCK-02）
- S02 需要从 S06 读取 NavMesh 和路点数据来加载 AI 日程
- S01 需要从 S02 读取目标位置来开始计算（但 S01 有 2s 豁免期 MissionStartGracePeriod）
- S03 需要从 RunConfig 和持久存档来构建触发点配置

如果 S06 尚未完成初始化时 S02 就尝试路径寻路，将导致空引用或不可达路径。

**缓解**: S01 的 2s 豁免期提供了缓冲，但 S02 和 S06 之间没有类似的保护机制。

**建议**: 定义明确的初始化顺序：S06 先完成 → S02 初始化 → S03 配置触发点 → S01 解除豁免。

---

### Info

#### X-INFO-01: LOST 恢复后 HUD 状态显示验证

**场景**: 玩家进入 LOST → 在宽限期内恢复 → TrackingState 重新评估。

S01 EC-05 定义了恢复后的 TrackingState 评估规则（基于当前 DetectionLevel），S08 订阅 `OnTrackingStateChanged` 更新颜色。此流程逻辑清晰，但 LOST → 非 LOST 的过渡中，S08 需要同时处理：
- LOSTCountdownWidget 淡出（0.5s）
- 仪表颜色从蓝色切换回绿/黄/红
- TrackingStateOverlay 从蓝色晕影切换

三个 UI 元素同时过渡可能在视觉上产生短暂的混乱状态。建议 S08 在实现时确保这三个过渡的时序协调。

---

## GDDs Flagged for Revision

| 系统 GDD | 需修订项 | 严重程度 | 修订原因 |
|---------|---------|---------|---------|
| **S05 运行循环管理** | FRunConfig 结构体 | Blocking | 缺少 TimeOfDay、TargetDurationSeconds、PhaseDefinitions 字段 (C-BLOCK-02) |
| **S05 运行循环管理** | EChapterState 枚举 | Blocking | 与 S03 的 EChapterStatus 不一致 (C-BLOCK-05) |
| **S01 潜行跟踪系统** | F_cover 与 S06 的映射 | Blocking | 缺少 EffectiveOcclusion → F_cover 转换公式 (C-BLOCK-03) |
| **S01 潜行跟踪系统** | F_crowd 公式 | Blocking | 与 S06 的 CrowdOcclusionBonus 公式冲突 (C-BLOCK-04) |
| **S01 潜行跟踪系统** | 叙事锁定期间行为 | Blocking | 缺少叙事锁定期间的 DetectionLevel 处理 (X-BLOCK-01) |
| **S06 城市环境系统** | CrowdOcclusionBonus | Blocking | 与 S01 的 F_crowd 公式冲突 (C-BLOCK-04) |
| **S10 评分与评价系统** | FRatingData 输出结构 | Warning | 与 S08 期望的 FScoreBreakdown 不匹配 (D-WARN-04) |
| **S08 UI/HUD 系统** | FScoreBreakdown 输入 | Warning | 字段命名与 S10 输出不一致 (D-WARN-04) |
| **S02 角色 AI 行为系统** | DETECTED 触发与 S01 的关系 | Warning | 双重检测系统需要校准约束 (D-BLOCK-01) |
| **全部 9 个 GDD** | 引擎版本标注 | Blocking | UE 4.26.2 与 game-concept 的 UE5 矛盾 (C-BLOCK-01) |

---

## Verdict: CONCERNS

**综合判定：CONCERNS（有顾虑，需修订后通过）**

**判定理由**:

9 个 GDD 在各自的系统内部质量很高——8 个标准章节齐全、公式完整、边界情况详尽、验收标准可测试。单系统设计深度在独立游戏项目中属于优秀水平。

但跨系统一致性存在 **5 个 Blocking 级问题**，其中：
- C-BLOCK-01（引擎版本）影响所有 GDD 的技术实现基础
- C-BLOCK-02（RunConfig 缺字段）直接阻断 S06 和 S10 的实现
- C-BLOCK-03/04（隐蔽/人群公式冲突）导致核心玩法系统 S01 无法正确集成 S06 数据
- D-BLOCK-01（双重检测系统）可能导致违反核心设计支柱的"不公平失败"体验

这些问题必须在进入架构阶段前解决。**不建议在这些问题存在的情况下开始实现。**

好消息是：所有 Blocking 问题都有明确的修复路径（上文已给出建议），不需要推翻任何系统的核心设计，多数可通过增补字段、统一公式或添加边界情况处理来解决。预计修订工作量约 2-4 小时。

---

*审查完成时间: 2026-04-29*
*下一步操作: 按优先级修订上述 Blocking 问题，然后运行 `/consistency-check` 验证修复*
