# S03 — 分支叙事系统 GDD
# Branching Narrative System — Game Design Document

*游戏：《观察者协议》(Observer Protocol)*
*系统 ID：S03*
*版本：v1.0*
*创建日期：2026-04-29*
*状态：草稿 (Draft)*
*引擎：Unreal Engine 4.26.2 | C++ + Blueprint*

---

## 目录

1. [概述 (Overview)](#1-概述)
2. [玩家幻想 (Player Fantasy)](#2-玩家幻想)
3. [详细规则 (Detailed Rules)](#3-详细规则)
4. [公式 (Formulas)](#4-公式)
5. [边界情况 (Edge Cases)](#5-边界情况)
6. [依赖关系 (Dependencies)](#6-依赖关系)
7. [可调节参数 (Tuning Knobs)](#7-可调节参数)
8. [验收标准 (Acceptance Criteria)](#8-验收标准)

---

## 1. 概述

分支叙事系统 (S03) 是《观察者协议》的核心叙事引擎，负责管理所有目标角色的多章节故事状态、驱动玩家的剧情选择与后果、追踪多条结局路径的解锁进度，以及跨运行地持久化叙事进度。系统采用数据驱动架构，所有故事内容以 JSON 格式存储于 `assets/data/narrative/`，运行时加载到结构化内存中执行。叙事节点分为三种原子类型：`DialogueNode`（展示叙事内容）、`ChoiceNode`（要求玩家做出分支选择）、`TriggerNode`（静默地设置叙事标志并推进状态）。系统实现 Roguelite 叙事核心原则：**成功推进章节，失败保留已见内容**——玩家在失败运行中亲眼见过的对话与事件永久记录于"记忆日志"，但影响故事走向的分支选择只有在章节成功完成后才真正写入持久存档。MVP 范围：1 角色 × 3 章 × 2 个分支选择点。

---

## 2. 玩家幻想

### 核心体验

> 你终于看穿了她表面之下的秘密。那个选择——当时只是直觉——原来改变了一切。

玩家是城市中的隐形观察者，分支叙事系统让"观察"本身具有重量。每一次选择不是游戏机制的演算，而是观察者在特定时刻唯一能做的事：继续靠近还是保持距离？揭露还是沉默？**选择即性格，走向即命运。**

### 情感弧线设计

| 阶段 | 玩家状态 | 叙事系统的工作 |
|------|----------|----------------|
| **第1章 — 陌生感** | 好奇，轻微疏离 | 建立角色存在感；揭示第一层秘密 |
| **第2章 — 熟悉感** | 投入，开始共情或警惕 | 制造认知冲突；分支路径带来不同的情感体验 |
| **第3章 — 归属感** | 已建立情感立场 | 用结局兑现玩家的每一个选择；让后果感觉"应该如此" |

### Roguelite 叙事幻想

失败不是打断叙事，而是叙事的一部分。被发现后玩家的内心独白是：*"她今天注意到有人在看她了，但她不知道是我。我记住了我看到的一切。"* 再次出发时，记忆日志中已经标注了上一次的发现——玩家感受到的不是重置，而是在熟悉轨道上的再次出发。

---

## 3. 详细规则

### 3.1 叙事节点类型系统

系统定义三种原子叙事节点类型。所有节点共享相同的基础字段，通过 `NodeType` 字段区分。

#### 3.1.1 DialogueNode — 对话节点

**用途**：展示叙事内容（旁白、角色台词、场景描述），无需玩家输入，自动推进到下一节点。

**行为规则**：
1. 节点激活时，向 S08 发出 `OnDialogueStart(DialogueData)` 事件。
2. S08 逐行显示台词，每行显示 `LineDuration` 秒后自动推进（或玩家按确认键跳过）。
3. 所有台词播放完毕后，执行 `FlagsToSet`（如有），然后跳转到 `NextNodeID`。
4. 节点进入的瞬间（第一行台词显示前），将此 `NodeID` 写入 `SeenNodeIDs`（永久，即使运行失败）。

#### 3.1.2 ChoiceNode — 选择节点

**用途**：在关键叙事分叉点要求玩家主动做出选择，选择结果决定后续走向并设置叙事标志。

**行为规则**：
1. 节点激活时，先播放 `IntroLines`（选择前的前置对话，等同于 DialogueNode 台词组）。
2. 前置对话结束后，向 S08 发出 `OnChoiceRequired(ChoiceData)` 事件，游戏进入**暂停输入状态**（玩家控制角色的移动被 S08 通知 S07 禁用）。
3. S08 显示选项列表。选项可用性规则：
   - `RequiredFlags` 为空：选项始终显示且可选。
   - `RequiredFlags` 非空且所有标志均已设置（SessionFlags ∪ PersistentFlags）：选项显示且可选。
   - `RequiredFlags` 非空但条件未满足：
     - 若 `IsHiddenUntilFlag == true`：选项完全隐藏。
     - 若 `IsHiddenUntilFlag == false`：选项显示但置灰，附带提示文本 `LockedHintText`。
4. 玩家选择某项后：
   - 将该选项的 `FlagsOnSelect` 写入 **SessionFlags**（非持久，仅当前运行有效）。
   - 记录本次选择到 `SessionChoiceHistory`（非持久）。
   - 跳转到该选项的 `NextNodeID`。
5. **重要**：ChoiceNode 不直接写入 PersistentFlags。PersistentFlags 的写入仅在章节完成时（见 3.4.3 节）。

#### 3.1.3 TriggerNode — 触发节点

**用途**：无 UI 表现的静默节点，用于设置标志、推进状态机、触发章节结束或解锁条件判断。

**行为规则**：
1. 节点激活时，不向 S08 发出任何 UI 事件（无对话框、无选项）。
2. 依次执行 `FlagsToSet`（写入 SessionFlags）。
3. 若 `TriggerType == CHAPTER_END`：向 S05 发出 `OnChapterCompleted(CharacterID, ChapterIndex)` 事件，启动章节结算流程（见 3.4.3 节）。
4. 若 `TriggerType == VOICE_CUE`：向 S09 发出 `OnVoiceLineTrigger(VoiceLineID)` 事件。
5. 执行完毕后跳转 `NextNodeID`（若为空，则节点执行结束，等待外部激活）。

#### 3.1.4 节点执行约束

- 同一运行中，同一节点不可重复执行。执行完毕的节点写入 `CompletedNodesInSession`，后续激活检查会跳过已完成节点。
- 节点链最大深度（一次运行中从激活点到 ChapterEnd TriggerNode 的最长路径）不超过 **50 个节点**（防止无限循环的保护上限，可配置）。
- 所有节点激活前必须通过先决条件检查（见 3.3.2 节）。

---

### 3.2 数据结构定义

#### 3.2.1 运行时 C++ 结构体

以下结构体定义运行时内存中的叙事状态，通过 `UNarrativeManager` 管理（GameInstance Subsystem）。

```cpp
// 叙事节点类型枚举
UENUM(BlueprintType)
enum class ENarrativeNodeType : uint8
{
    Dialogue    UMETA(DisplayName = "对话节点"),
    Choice      UMETA(DisplayName = "选择节点"),
    Trigger     UMETA(DisplayName = "触发节点"),
};

// TriggerNode 子类型
UENUM(BlueprintType)
enum class ENarrativeTriggerType : uint8
{
    StateChange   UMETA(DisplayName = "状态切换"),
    ChapterEnd    UMETA(DisplayName = "章节结束"),
    VoiceCue      UMETA(DisplayName = "语音触发"),
    RelationShift UMETA(DisplayName = "关系变化"),
};

// 章节状态枚举
UENUM(BlueprintType)
enum class EChapterStatus : uint8
{
    Locked      UMETA(DisplayName = "锁定"),
    Available   UMETA(DisplayName = "可用"),
    Completed   UMETA(DisplayName = "已完成"),
    Mastered    UMETA(DisplayName = "精通"),   // 获得 S 评级的章节（由 S05 评分系统写入）
};

// 单条台词数据
USTRUCT(BlueprintType)
struct FDialogueLine
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FString LineID;
    UPROPERTY(BlueprintReadOnly) FString SpeakerID;   // 角色ID或"NARRATOR"
    UPROPERTY(BlueprintReadOnly) FText   DisplayText;
    UPROPERTY(BlueprintReadOnly) float   Duration;    // 自动推进秒数，-1=等待玩家确认
    UPROPERTY(BlueprintReadOnly) FString VoiceLineID; // 空=无语音
};

// 单个选择选项
USTRUCT(BlueprintType)
struct FChoiceOption
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FString          OptionID;
    UPROPERTY(BlueprintReadOnly) FText            OptionText;
    UPROPERTY(BlueprintReadOnly) TArray<FString>  RequiredFlags;
    UPROPERTY(BlueprintReadOnly) TArray<FString>  FlagsOnSelect;
    UPROPERTY(BlueprintReadOnly) FString          NextNodeID;
    UPROPERTY(BlueprintReadOnly) bool             bIsHiddenUntilFlag;
    UPROPERTY(BlueprintReadOnly) FText            LockedHintText;
};

// 叙事节点（统一结构，用 NodeType 区分）
USTRUCT(BlueprintType)
struct FNarrativeNode
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FString               NodeID;
    UPROPERTY(BlueprintReadOnly) ENarrativeNodeType    NodeType;
    UPROPERTY(BlueprintReadOnly) ENarrativeTriggerType TriggerType;   // 仅 Trigger 节点有效
    UPROPERTY(BlueprintReadOnly) FString               CharacterID;
    UPROPERTY(BlueprintReadOnly) int32                 Chapter;
    UPROPERTY(BlueprintReadOnly) TArray<FString>       Prerequisites; // 激活所需的 FlagID 列表
    UPROPERTY(BlueprintReadOnly) TArray<FDialogueLine> Lines;         // Dialogue / ChoiceNode 前置台词
    UPROPERTY(BlueprintReadOnly) TArray<FChoiceOption> Choices;       // 仅 Choice 节点有效
    UPROPERTY(BlueprintReadOnly) TArray<FString>       FlagsToSet;    // 执行后设置的标志
    UPROPERTY(BlueprintReadOnly) FString               NextNodeID;    // Choice 节点此字段为空
};

// 叙事标志（运行时）
USTRUCT(BlueprintType)
struct FNarrativeFlag
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FString FlagID;
    UPROPERTY(BlueprintReadOnly) FString CharacterID; // "GLOBAL" 表示全局标志
    UPROPERTY(BlueprintReadOnly) bool    bIsPersistent; // true=写入存档, false=仅session有效
    UPROPERTY(BlueprintReadOnly) int32   Value;          // 默认 1；计数型标志可为 >1
};

// 角色故事状态（持久化）
USTRUCT(BlueprintType)
struct FCharacterStoryState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FString                  CharacterID;
    UPROPERTY(BlueprintReadOnly) TArray<EChapterStatus>   ChapterStatuses; // 索引 0 = 第1章
    UPROPERTY(BlueprintReadOnly) TArray<FString>          SeenNodeIDs;     // 见过的节点，始终持久
    UPROPERTY(BlueprintReadOnly) TMap<FString, FString>   CanonicalChoices;// ChoiceNodeID -> OptionID
    UPROPERTY(BlueprintReadOnly) TArray<FString>          UnlockedEndings; // 已解锁的结局ID列表
};

// 玩家选择记录（持久化）
USTRUCT(BlueprintType)
struct FPlayerChoiceRecord
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FString RunID;
    UPROPERTY(BlueprintReadOnly) FString CharacterID;
    UPROPERTY(BlueprintReadOnly) int32   Chapter;
    UPROPERTY(BlueprintReadOnly) FString ChoiceNodeID;
    UPROPERTY(BlueprintReadOnly) FString SelectedOptionID;
    UPROPERTY(BlueprintReadOnly) bool    bRunSucceeded; // 本次运行是否成功完成
};

// 叙事触发点配置（提供给 S02）
USTRUCT(BlueprintType)
struct FNarrativeTriggerConfig
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FString         TriggerID;
    UPROPERTY(BlueprintReadOnly) FString         WorldActorTag;  // 关卡中 Actor 的 Tag，与S02对接
    UPROPERTY(BlueprintReadOnly) FString         TargetNodeID;   // 触发后激活的节点 ID
    UPROPERTY(BlueprintReadOnly) TArray<FString> RequiredFlags;  // 触发点激活的前置标志
    UPROPERTY(BlueprintReadOnly) bool            bIsActive;      // 本次运行中是否可激活
};
```

#### 3.2.2 JSON 数据文件格式

所有叙事内容以 JSON 格式存储，路径规范为：

```
assets/data/narrative/
├── characters/
│   └── {character_id}/
│       ├── character-config.json        ← 角色元数据与章节列表
│       ├── chapter-01/
│       │   ├── nodes.json               ← 本章所有节点定义
│       │   ├── trigger-config.json      ← 本章触发点与世界坐标映射
│       │   └── voice-manifest.json      ← 语音文件路径清单
│       ├── chapter-02/
│       │   └── ...
│       └── chapter-03/
│           └── ...
├── flags/
│   └── flag-registry.json              ← 所有 FlagID 的注册表与说明
└── global/
    └── milestone-config.json           ← 全局叙事里程碑定义
```

**nodes.json 格式示例（以 MVP 第1章选择节点为例）**：

```json
{
  "chapter": 1,
  "characterId": "CHARACTER_ALPHA",
  "nodes": [
    {
      "nodeId": "CA_C01_DLG_001",
      "nodeType": "Dialogue",
      "prerequisites": [],
      "lines": [
        {
          "lineId": "CA_C01_VL_001",
          "speakerId": "NARRATOR",
          "text": "她在那家咖啡馆已经坐了整整四十分钟。你从街对面看着她翻阅一本没有书名的笔记本。",
          "duration": -1,
          "voiceLineId": ""
        }
      ],
      "flagsToSet": [],
      "nextNodeId": "CA_C01_DLG_002"
    },
    {
      "nodeId": "CA_C01_CHOICE_A",
      "nodeType": "Choice",
      "prerequisites": [],
      "lines": [
        {
          "lineId": "CA_C01_CHOICE_A_INTRO",
          "speakerId": "NARRATOR",
          "text": "她起身，往咖啡馆内侧走去。现在是你唯一的机会。",
          "duration": -1,
          "voiceLineId": ""
        }
      ],
      "choices": [
        {
          "optionId": "OPT_FOLLOW_INSIDE",
          "optionText": "跟随她进入建筑",
          "requiredFlags": [],
          "flagsOnSelect": ["FLAG_CA_C01_INDOOR_ENTRY"],
          "nextNodeId": "CA_C01_DLG_INDOOR_001",
          "isHiddenUntilFlag": false,
          "lockedHintText": ""
        },
        {
          "optionId": "OPT_STAY_OUTSIDE",
          "optionText": "保持距离，在外面继续观察",
          "requiredFlags": [],
          "flagsOnSelect": ["FLAG_CA_C01_OUTDOOR_WATCH"],
          "nextNodeId": "CA_C01_DLG_OUTDOOR_001",
          "isHiddenUntilFlag": false,
          "lockedHintText": ""
        }
      ],
      "flagsToSet": [],
      "nextNodeId": ""
    },
    {
      "nodeId": "CA_C01_TRIGGER_END",
      "nodeType": "Trigger",
      "triggerType": "ChapterEnd",
      "prerequisites": ["FLAG_CA_C01_INDOOR_ENTRY | FLAG_CA_C01_OUTDOOR_WATCH"],
      "flagsToSet": ["FLAG_CA_C01_COMPLETE"],
      "nextNodeId": ""
    }
  ]
}
```

> **注意**：Prerequisites 中使用 `|` 分隔表示 OR 条件。多个元素之间默认为 AND 条件。
> 条件解析规则见 3.3.2 节。

**flag-registry.json 格式示例**：

```json
{
  "flags": [
    {
      "flagId": "FLAG_CA_C01_INDOOR_ENTRY",
      "characterId": "CHARACTER_ALPHA",
      "description": "玩家在第1章选择跟随目标进入建筑",
      "isPersistent": true,
      "defaultValue": 0
    },
    {
      "flagId": "FLAG_CA_C01_OUTDOOR_WATCH",
      "characterId": "CHARACTER_ALPHA",
      "description": "玩家在第1章选择在外观察",
      "isPersistent": true,
      "defaultValue": 0
    },
    {
      "flagId": "FLAG_CA_C01_COMPLETE",
      "characterId": "CHARACTER_ALPHA",
      "description": "CHARACTER_ALPHA 第1章已完成",
      "isPersistent": true,
      "defaultValue": 0
    }
  ]
}
```

---

### 3.3 NarrativeFlags 系统

#### 3.3.1 标志存储层级

系统维护两个相互独立的标志存储层：

| 存储层 | 名称 | 生命周期 | 写入时机 | 读取时机 |
|--------|------|----------|----------|----------|
| **L1** | SessionFlags | 单次运行内存 | 节点执行时即时写入 | 任何节点的 Prerequisites 检查 |
| **L2** | PersistentFlags | 跨运行存档 | 章节完成结算时 | 任何节点的 Prerequisites 检查 |

**评估规则（FlagIsSet）**：任何标志检查均同时查询 L1 和 L2。即：
```
FlagIsSet(flagId) := (flagId ∈ SessionFlags) OR (flagId ∈ PersistentFlags)
```

**Roguelite 核心原则的实现**：
- 运行**成功**（章节完成）→ 将 SessionFlags 合并入 PersistentFlags，写入 S11 存档。
- 运行**失败**（OnMissionFailed）→ SessionFlags 丢弃，不写入 PersistentFlags。
- 无论成败，`SeenNodeIDs` 的增量均立即写入 PersistentFlags（见 3.5.2 节）。

#### 3.3.2 Prerequisites 条件语法

Prerequisites 字段为字符串数组，支持简单的布尔逻辑：

| 格式 | 语义 | 示例 |
|------|------|------|
| 单个字符串 | 该标志必须已设置（AND 基础单元） | `"FLAG_CA_C01_COMPLETE"` |
| 数组中多个元素 | 所有元素均须满足（AND） | `["FLAG_A", "FLAG_B"]` |
| 字符串内含 `\|` | 管道分隔的任一满足即可（OR） | `"FLAG_A\|FLAG_B"` |
| 前缀 `!` | 该标志必须**未**设置（NOT） | `"!FLAG_CA_C01_COMPLETE"` |

条件解析示例：
```json
"prerequisites": ["FLAG_C01_DONE", "FLAG_C01_INDOOR|FLAG_C01_OUTDOOR", "!FLAG_BAD_END"]
```
解析为：`FLAG_C01_DONE AND (FLAG_C01_INDOOR OR FLAG_C01_OUTDOOR) AND NOT FLAG_BAD_END`

#### 3.3.3 全局标志 (GLOBAL)

`CharacterID == "GLOBAL"` 的标志跨越所有角色的故事线，用于：
- 全局叙事里程碑（所有角色某章节均完成）
- 真结局触发条件
- 跨角色叙事联动（角色 B 的故事因角色 A 的选择而改变）

MVP 阶段不使用全局标志，为 Full Vision 阶段保留接口。

---

### 3.4 章节进度规则

#### 3.4.1 章节状态机

每个角色的每个章节独立维护一个四状态机：

```
LOCKED ──(解锁条件满足)──► AVAILABLE ──(运行成功完成)──► COMPLETED ──(获得 S 评级)──► MASTERED
                                ▲                              │
                                └──────(可重玩)────────────────┘
```

- **LOCKED**：前置章节未完成，或全局解锁条件未满足。章节选择界面不可点击。
- **AVAILABLE**：解锁条件满足，可以开始此章节运行。
- **COMPLETED**：已成功完成至少一次。角色已经历此章节的故事推进。
- **MASTERED**：以 S 评级完成本章节（由 S05 写入）。解锁专属成就或提示内容（Full Vision 功能）。

章节完成后**可重玩**（状态保持 COMPLETED），以供玩家探索不同分支。重玩不会覆盖已记录的 PersistentFlags（追加 OR 逻辑），但 `CanonicalChoices` 会更新为最新一次成功运行的选择。

#### 3.4.2 章节解锁条件

```
ChapterAvailable(char, n) =
    IF n == 1:
        TRUE  ← 第1章始终可用（教程关卡）
    ELSE:
        ChapterStatus[char, n-1] >= COMPLETED
        AND ForAll(f in ChapterRequiredFlags[char, n]): FlagIsSet(f)
```

`ChapterRequiredFlags` 在 `character-config.json` 中为每章独立配置，允许设计师添加跨章节或跨角色的前置条件。

#### 3.4.3 章节完成结算流程

当 `TriggerNode(CHAPTER_END)` 激活时，执行以下结算序列：

```
1. 验证运行状态 = SUCCESS（S05 确认任务成功完成）
2. 将 SessionFlags → PersistentFlags（合并，不覆盖已有值）
3. 将 SessionChoiceHistory → PlayerChoiceHistory（追加记录，标记 bRunSucceeded=true）
4. 将 ChoiceNode 产生的标志写入 CanonicalChoices（最新选择覆盖旧记录）
5. 将当前章节状态从 AVAILABLE → COMPLETED（若本次评级为 S 且当前状态 < MASTERED，则升级为 MASTERED）
6. 检查下一章节解锁条件 → 若满足，将下一章从 LOCKED → AVAILABLE
7. 发出 OnChapterUnlocked(CharacterID, NextChapterIndex) → S05
8. 检查所有结局解锁条件（见 3.6 节）→ 若满足，触发结局解锁
9. 将完整叙事状态推送给 S11（NarrativeStateForSave）
10. 发出 OnChapterCompleted(CharacterID, ChapterIndex) → S08（显示章节结束演出）
```

#### 3.4.4 章节重玩规则

玩家可对 COMPLETED 章节重新运行，以探索不同分支：
- 重玩时 SessionFlags 从空开始（不继承上次的 SessionFlags）。
- PersistentFlags 保持不变（之前设置的 FLAG 仍然可用，可影响新选项可用性）。
- 若选择了与上次不同的分支，新的 FlagsOnSelect 被追加到 PersistentFlags（不删除旧标志）。
- 设计约束：**同一 ChoiceNode 的两个互斥选项不应同时触发**（设计师须保证通过 `!FLAG_OLD_CHOICE` 让重选时旧路径不可达，或接受两条路径都被探索过的状态）。

---

### 3.5 Roguelite 叙事规则

#### 3.5.1 失败处理流程

当 S05 接收到 S01 的 `OnMissionFailed()` 并发出 `OnRunEnded(FAILED)` 时：

```
1. 丢弃 SessionFlags（不写入 PersistentFlags）
2. 丢弃 SessionChoiceHistory 中 bRunSucceeded=false 的记录
   （但仍追加到 PlayerChoiceHistory，标记 bRunSucceeded=false，用于统计）
3. 章节状态不变（AVAILABLE → 保持 AVAILABLE，不推进）
4. SeenNodeIDs 的增量保持（已在节点进入时即时写入，不回滚）
5. 发出 OnRunFailed(CharacterID, ChapterIndex) → S08（显示失败结算界面）
6. 失败内心独白文本通过 S08 显示（文本内容在 chapter-config.json 中配置）
```

**关键设计原则**：步骤 4 确保了"失败保留已发现信息"——玩家在本次失败运行中见过的节点内容已经记录，在记忆日志中可以回顾。

#### 3.5.2 SeenNodeIDs — 即时写入机制

`SeenNodeIDs` 是唯一在运行结束前（进入节点时立即）写入持久存档的叙事数据：

```cpp
// 伪代码：节点激活时调用
void UNarrativeManager::ActivateNode(const FString& NodeID)
{
    // 1. 立即写入 SeenNodeIDs（无论运行成败，永久保存）
    if (!PersistentState.SeenNodeIDs.Contains(NodeID))
    {
        PersistentState.SeenNodeIDs.Add(NodeID);
        SaveSystem->CommitSeenNode(CharacterID, NodeID); // 立即落盘
    }
    
    // 2. 执行节点逻辑（SessionFlags、UI事件等）
    ExecuteNodeLogic(NodeID);
}
```

`SeenNodeIDs` 的作用：
- 驱动**记忆日志**界面（S08 展示玩家已发现的对话/事件）
- 驱动**叙事发现进度**百分比（见 4.3 节公式）
- 作为"已发现未完成"的中间状态标记，供后续运行中 UI 提示："你之前在这里看到过某事"

#### 3.5.3 记忆日志 (Memory Journal)

记忆日志是玩家在大厅界面可访问的叙事档案，以角色/章节为索引，展示所有已发现的节点内容（对话、旁白）。未发现的节点显示为 `【???】`（存在感但内容隐藏）。

记忆日志数据由 S03 维护（`SeenNodeIDs` 映射到节点内容），由 S08 渲染显示。

---

### 3.6 多结局路径系统

#### 3.6.1 结局定义

每个角色在 `character-config.json` 中定义其可能的结局：

```json
{
  "characterId": "CHARACTER_ALPHA",
  "chapters": [1, 2, 3],
  "endings": [
    {
      "endingId": "ENDING_ALPHA_EXPOSURE",
      "displayName": "曝光结局",
      "requiredFlags": ["FLAG_CA_C02_EXPOSED"],
      "requiredChapterCompleted": 3,
      "endingNodeId": "CA_C03_ENDING_A_DLG_001"
    },
    {
      "endingId": "ENDING_ALPHA_PROTECTION",
      "displayName": "守护结局",
      "requiredFlags": ["FLAG_CA_C02_PROTECTED"],
      "requiredChapterCompleted": 3,
      "endingNodeId": "CA_C03_ENDING_B_DLG_001"
    }
  ]
}
```

#### 3.6.2 结局激活规则

```
EndingUnlocked(endingID) =
    ChapterStatus[char, requiredChapterCompleted] >= COMPLETED
    AND ForAll(f in ending.RequiredFlags): f ∈ PersistentFlags
```

在章节完成结算步骤（3.4.3 节第 8 步）中，系统遍历当前角色的所有结局定义，对每个满足解锁条件的结局：
1. 将 `endingId` 写入 `UnlockedEndings`（持久化）。
2. 向 S08 发出 `OnEndingUnlocked(CharacterID, EndingID)`，S08 显示结局解锁演出。
3. 激活对应的 `endingNodeId` 节点，播放结局对话序列。

#### 3.6.3 MVP 结局路径图

MVP 实现以下故事树（1角色 × 3章 × 2分支点 × 2结局）：

```
第1章开始
    │
    ▼
[DLG] 观察序列 (固定)
    │
    ▼
[CHOICE_A] 分叉点一
    ├─── 选项A: 跟随进入 ──► 设置 FLAG_CA_C01_INDOOR_ENTRY
    │        │
    │        ▼
    │    [DLG] 室内观察序列 (PATH_A 内容)
    │        │
    │        └──────────────────────────────┐
    │                                       │
    └─── 选项B: 留在外面 ──► 设置 FLAG_CA_C01_OUTDOOR_WATCH
             │
             ▼
         [DLG] 室外观察序列 (PATH_B 内容)
             │
             └──────────────────────────────┘
                                            │
                                            ▼
                                [TRIGGER] CHAPTER_1_END
                                            │
第2章（两路径在此汇合进入，但FLAG不同，影响对话内容）
                                            │
                                            ▼
                                [DLG] 关键发现序列
                       （FLAG_CA_C01_INDOOR_ENTRY → 版本A内容）
                       （FLAG_CA_C01_OUTDOOR_WATCH → 版本B内容）
                                            │
                                            ▼
                               [CHOICE_B] 分叉点二（两路径共用）
                    ├─────────── 选项1: 记录证据 ──► 设置 FLAG_CA_C02_EXPOSED
                    │
                    └─────────── 选项2: 放弃跟踪 ──► 设置 FLAG_CA_C02_PROTECTED
                                            │
                                [TRIGGER] CHAPTER_2_END
                                            │
第3章（根据 FLAG_CA_C02_EXPOSED / PROTECTED 走不同路径）
                    ├─ FLAG_CA_C02_EXPOSED  ──► [DLG] 曝光路径  ──► ENDING_A 解锁
                    │
                    └─ FLAG_CA_C02_PROTECTED ──► [DLG] 守护路径  ──► ENDING_B 解锁
                                            │
                                [TRIGGER] CHAPTER_3_END
```

**章节内容摘要**（设计占位，需叙事撰写团队填充）：

| 章节 | 标题（占位） | 叙事焦点 | 分支影响 |
|------|--------------|----------|----------|
| 第1章 | 第一次跟踪 | 建立目标形象，揭示第一个疑点 | 路径A：更多内部信息；路径B：更多外部行为观察 |
| 第2章 | 深层秘密 | 揭露目标的核心秘密 | 路径A 玩家信息更丰富；路径B 玩家信息偏表面；但选择节点相同 |
| 第3章 | 结局 | 兑现玩家的选择后果 | 曝光 vs 守护，两种截然不同的故事结尾 |

---

### 3.7 运行时执行流程

#### 3.7.1 运行开始初始化

接收 `OnRunStarted(RunConfig)` 来自 S05：

```
1. 根据 RunConfig.CharacterID 和 RunConfig.ChapterIndex，
   从资产加载器读取对应章节的 nodes.json 和 trigger-config.json
2. 初始化 SessionFlags = {} (空)
3. 初始化 CompletedNodesInSession = {} (空)
4. 初始化 SessionChoiceHistory = [] (空)
5. 从 PersistentFlags 中读取当前角色的所有已设置标志（供节点激活检查使用）
6. 构建本次运行的 NarrativeTriggerConfig[]（所有满足前置条件的触发点设为 bIsActive=true）
7. 发出 NarrativeTriggerPointConfig[] → S02（告知本章有哪些触发点及其世界坐标）
```

#### 3.7.2 节点激活触发路径

节点激活有两条路径：

**路径 A — 世界触发（S02 → S03）**：
```
S02: 目标角色到达关卡中标记的触发点 Actor
  → S02.OnNarrativeTriggerReached(TriggerID)
  → S03.HandleWorldTrigger(TriggerID)
     → 查找 TriggerID 对应的节点 ID
     → 执行节点前置条件检查
     → 若满足：ActivateNode(NodeID)
     → 若不满足：记录日志，等待（不报错）
```

**路径 B — 链式执行（节点内跳转）**：
```
当前节点执行完毕 → 读取 NextNodeID
  → 若 NextNodeID 非空：ActivateNode(NextNodeID)
  → 若 NextNodeID 为空：执行结束，等待下一个世界触发
```

#### 3.7.3 对话节点执行序列

```
ActivateNode("CA_C01_DLG_001")
  1. 写入 SeenNodeIDs["CA_C01_DLG_001"]（立即落盘）
  2. Emit OnDialogueStart(DialogueData{Lines:[...]}) → S08
  3. 等待 S08 完成台词播放（S08 回调 OnDialogueFinished）
  4. 设置 FlagsToSet 中的标志到 SessionFlags
  5. ActivateNode("CA_C01_DLG_002")（链式）
```

#### 3.7.4 选择节点执行序列

```
ActivateNode("CA_C01_CHOICE_A")
  1. 写入 SeenNodeIDs["CA_C01_CHOICE_A"]（立即落盘）
  2. 播放 IntroLines（同 DialogueNode 流程）
  3. 构建 ChoiceData：
     - 遍历 Choices[]，对每个 Option：
       - 若 RequiredFlags 满足：bIsAvailable = true
       - 若 RequiredFlags 不满足且 bIsHiddenUntilFlag：从列表移除
       - 若 RequiredFlags 不满足且 !bIsHiddenUntilFlag：bIsAvailable = false
  4. Emit OnChoiceRequired(ChoiceData) → S08
  5. 通知 S07 禁用移动输入（via S08 状态）
  6. 等待 S08 回调 OnChoiceSelected(OptionID)
  7. 找到对应 Option：
     - 将 FlagsOnSelect 写入 SessionFlags
     - 追加 SessionChoiceRecord{ChoiceNodeID, OptionID}
  8. 恢复移动输入
  9. ActivateNode(选中选项的 NextNodeID)
```

---

## 4. 公式

### 4.1 章节解锁条件

**定义变量**：
- `CS[c, n]` = 角色 `c` 第 `n` 章的当前状态（LOCKED / AVAILABLE / COMPLETED / MASTERED）
- `CRF[c, n]` = 角色 `c` 第 `n` 章的解锁所需标志集合（来自 character-config.json）
- `PF` = 当前 PersistentFlags 集合

**公式**：
```
ChapterAvailable(c, n) =
    n == 1
    OR
    (CS[c, n-1] >= COMPLETED AND ∀f ∈ CRF[c, n]: f ∈ PF)
```

**示例计算**（MVP）：
- 第2章解锁：`CS[ALPHA, 1] >= COMPLETED AND FLAG_CA_C01_COMPLETE ∈ PF`
- 第3章解锁：`CS[ALPHA, 2] >= COMPLETED AND FLAG_CA_C02_COMPLETE ∈ PF`

---

### 4.2 结局解锁条件

**定义变量**：
- `ERF[e]` = 结局 `e` 的解锁所需标志集合
- `ERC[e]` = 结局 `e` 所需的最低已完成章节索引
- `PF` = PersistentFlags 集合

**公式**：
```
EndingUnlocked(e) =
    CS[char, ERC[e]] >= COMPLETED
    AND ∀f ∈ ERF[e]: f ∈ PF
```

**示例计算**（MVP）：
- 曝光结局：`CS[ALPHA, 3] >= COMPLETED AND FLAG_CA_C02_EXPOSED ∈ PF`
- 守护结局：`CS[ALPHA, 3] >= COMPLETED AND FLAG_CA_C02_PROTECTED ∈ PF`

---

### 4.3 叙事发现进度

**用途**：向玩家展示对某角色故事了解的深度（驱动进度条/成就）。

**定义变量**：
- `SNI[c]` = 角色 `c` 所有节点的 ID 集合（总节点数，来自 JSON 文件统计）
- `SEN[c]` = 玩家已进入的角色 `c` 的节点 ID 集合（来自 SeenNodeIDs）

**公式**：
```
NDP(c) = |SEN[c] ∩ SNI[c]| / |SNI[c]|      （范围：0.0 — 1.0）
NDP_percent(c) = NDP(c) × 100               （范围：0 — 100%）
```

**示例计算**（MVP 中角色 ALPHA 有 30 个节点，已见过 12 个）：
```
NDP(ALPHA) = 12 / 30 = 0.4
NDP_percent(ALPHA) = 40%
```

---

### 4.4 分支覆盖率

**用途**：追踪玩家探索过多少种不同的选择路径（成就系统、内容完整度统计）。

**定义变量**：
- `TCO[c]` = 角色 `c` 所有 ChoiceNode 的所有 Options 总数
- `UCE[c]` = 玩家在历史运行中实际选择过的 Options 集合（去重，含所有历史成功运行）

**公式**：
```
BC(c) = |UCE[c]| / TCO[c]                  （范围：0.0 — 1.0）
BC_percent(c) = BC(c) × 100                （范围：0 — 100%）
```

**示例计算**（MVP 共 4 个选项：CHOICE_A 的 2 个 + CHOICE_B 的 2 个，玩家已探索 3 个）：
```
BC(ALPHA) = 3 / 4 = 0.75
BC_percent(ALPHA) = 75%
```

---

### 4.5 节点链路最大深度限制

**用途**：防止循环引用导致无限执行（安全保护）。

**定义变量**：
- `MaxNodeChainDepth` = 配置参数（默认 50，见第 7 节）
- `CurrentDepth` = 当前执行的链式跳转深度计数器

**执行规则**：
```
IF CurrentDepth >= MaxNodeChainDepth:
    强制中断节点链，写入错误日志，向 S08 显示通用内容结束提示
    NOT 崩溃游戏，NOT 触发任务失败
CurrentDepth 在 ActivateNode() 每次递归调用时 +1
CurrentDepth 在运行初始化时 Reset 为 0
```

---

## 5. 边界情况

### EC-01：玩家在 ChoiceNode 等待输入时强制退出游戏

**情况描述**：ChoiceNode 已进入（SeenNodeIDs 已写入），但玩家在选择界面时强制退出（Alt+F4、应用崩溃等）。

**处理规则**：
- `SeenNodeIDs` 的增量已在节点进入时落盘，不丢失。
- `SessionFlags` 未提交，待选择未写入。
- 下次打开游戏，章节重新开始（因 SessionFlags 已清空）。
- 玩家再次到达该 ChoiceNode 时，不会看到"上次的选择"（因为未提交），但记忆日志中显示他们之前见过此节点的前置对话。
- **不**保存半完成的 SessionFlags 到磁盘（防止数据不一致）。

### EC-02：Prerequisites 引用了不存在的 FlagID

**情况描述**：JSON 文件中 Prerequisites 包含一个未在 flag-registry.json 中注册的 FlagID。

**处理规则**：
- 加载时进行验证：遍历所有节点的 Prerequisites，检查每个 FlagID 是否存在于 flag-registry。
- 发现未注册 FlagID：在编辑器日志中打印 **[NARRATIVE WARNING]** 提示，但**不崩溃**。
- 运行时将未知 FlagID 视为**永远未设置**（即该节点永远不会通过此前置条件激活）。
- 设计师必须在 flag-registry.json 中注册所有使用的 FlagID。

### EC-03：两条互斥选项的标志在历史运行中均被设置

**情况描述**：CHOICE_A 的两个选项理论上互斥（一次运行只能选一个），但玩家通过重玩设置了两条路径的标志，导致 PersistentFlags 中同时存在 `FLAG_CA_C01_INDOOR_ENTRY` 和 `FLAG_CA_C01_OUTDOOR_WATCH`。

**处理规则**：
- 系统不禁止此状态（这是重玩的正常探索结果）。
- 第2章中需要区分路径的对话版本，应使用优先级规则：`CanonicalChoices[CHOICE_A_NODE_ID]` 记录**最后一次成功运行**的选择，取此值作为第2章版本判断依据，而非单纯检查标志存在性。
- 设计师在编写第2章路径对话时，必须在 Prerequisites 中使用 `CanonicalChoice` 标志（命名惯例：`FLAG_CANONICAL_CHOICE_A_INDOOR`），此标志在章节结算时由系统根据 CanonicalChoices 记录自动设置。
- 不向玩家展示内部矛盾（两条路径都显示），而是以最新规范选择为准。

### EC-04：章节3中结局所需标志不存在（设计错误）

**情况描述**：玩家完成了第3章，但 PersistentFlags 中既无 `FLAG_CA_C02_EXPOSED` 也无 `FLAG_CA_C02_PROTECTED`（设计缺陷，第2章逻辑漏洞未能设置任何一个）。

**处理规则**：
- 章节结算时，若无任何结局的解锁条件满足：启用**默认结局**(`ENDING_DEFAULT`)。
- 每个角色必须在 character-config.json 中定义一个 `isDefault: true` 的结局作为兜底。
- 同时在开发日志中打印 **[NARRATIVE ERROR]** 警告，标记为设计缺陷需修复。
- 玩家侧：显示默认结局内容，不显示任何错误信息。

### EC-05：S02 触发事件来自已禁用的触发点

**情况描述**：S02 发来 `OnNarrativeTriggerReached(TriggerID)`，但 S03 在本次运行初始化时将该触发点标记为 `bIsActive = false`（前置条件不满足）。

**处理规则**：
- S03 收到事件后，首先查询 `ActiveTriggerConfigs` 中该 TriggerID 的 `bIsActive` 状态。
- 若为 false：**静默丢弃**该事件，不激活任何节点，不报错。
- 日志中记录 `[NARRATIVE DEBUG] Ignored inactive trigger: {TriggerID}`。
- 这是正常情况，例如玩家第2次运行同一章节时，某触发点因为标志已设置而被重新评估为非活跃。

### EC-06：同一运行中重复触发同一节点

**情况描述**：由于 AI 路线循环，S02 可能在同一运行中多次到达同一触发点，导致同一节点被重复激活。

**处理规则**：
- 每个节点激活前检查 `CompletedNodesInSession`：若 NodeID 已在其中，**静默跳过**。
- 触发点在被激活一次后，S03 通知 S02 将该触发点从 `bIsActive` 设为 false（本次运行内不再响应）。
- 这保证每个节点在一次运行中最多执行一次。

### EC-07：存档文件损坏导致 PersistentFlags 无法加载

**情况描述**：S11 通知 S03 叙事存档数据损坏或丢失。

**处理规则**：
- S03 初始化为全空 PersistentFlags 状态（等同于新游戏）。
- 向 S08 请求显示一次性告警弹窗："叙事进度数据异常，部分已完成的章节进度可能丢失。请检查存档。"
- 不崩溃，不阻止游戏启动。
- `SeenNodeIDs` 同样重置为空（记忆日志清空）。
- 章节解锁状态重置：第1章 AVAILABLE，其余 LOCKED。

---

## 6. 依赖关系

### 6.1 S03 依赖的系统

| 系统 | 依赖类型 | 从该系统获取的数据/事件 | 用途 |
|------|----------|------------------------|------|
| **S02 角色 AI 行为系统** | 事件订阅 | `OnNarrativeTriggerReached(TriggerID)` | 激活关卡中对应的叙事节点 |
| **S05 运行循环管理** | 事件订阅 | `OnRunStarted(RunConfig)` | 初始化当前运行的节点数据和会话状态 |
| **S05 运行循环管理** | 事件订阅 | `OnRunEnded(RunResult)` | 触发章节结算或失败处理流程 |
| **S08 UI/HUD 系统** | 回调接收 | `OnChoiceSelected(OptionID)` | 接收玩家在选择节点的选择结果 |
| **S10 评分与评价系统** | 数据读取 | `RatingResult` | 部分隐藏选项或特殊节点需要 S 级评价解锁 |
| **S11 存档系统** | 数据加载 | `NarrativeStateData` | 会话开始时恢复持久化叙事状态 |

### 6.2 依赖 S03 的系统

| 系统 | 依赖类型 | S03 提供的数据/事件 | 用途 |
|------|----------|---------------------|------|
| **S02 角色 AI 行为系统** | 配置接收 | `NarrativeTriggerPointConfig[]` | 得知本次运行哪些世界触发点激活及其 Tag |
| **S05 运行循环管理** | 事件订阅 | `OnChapterUnlocked(CharacterID, ChapterIndex)` | 更新章节可用性，驱动大厅界面刷新 |
| **S08 UI/HUD 系统** | 事件订阅 | `OnDialogueStart(DialogueData)` | 显示对话界面 |
| **S08 UI/HUD 系统** | 事件订阅 | `OnChoiceRequired(ChoiceData)` | 显示选项选择界面 |
| **S08 UI/HUD 系统** | 事件订阅 | `OnChapterCompleted(CharacterID, Chapter)` | 显示章节结束演出 |
| **S08 UI/HUD 系统** | 事件订阅 | `OnEndingUnlocked(CharacterID, EndingID)` | 显示结局解锁演出 |
| **S08 UI/HUD 系统** | 数据查询 | `GetNarrativeDiscoveryProgress(CharacterID)` | 在角色选择界面显示发现进度百分比 |
| **S09 音频系统** | 事件订阅 | `OnVoiceLineTrigger(VoiceLineID)` | 播放角色叙事语音 |
| **S11 存档系统** | 数据推送 | `NarrativeStateForSave` | 在章节完成和 SeenNode 写入时持久化叙事状态 |

### 6.3 数据流向图

```
                    ┌─────────────────┐
                    │   S11 存档系统   │
                    │  (会话开始加载)  │
                    └────────┬────────┘
                             │ NarrativeStateData
                             ▼
┌──────────────┐      ┌─────────────────┐      ┌─────────────────┐
│ S02 角色 AI  │ ───► │                 │ ───► │  S08 UI/HUD     │
│ OnNarrative  │      │  S03 分支叙事   │      │  OnDialogue     │
│ TriggerReach │      │    系统         │ ───► │  OnChoice       │
└──────────────┘      │                 │ ───► │  OnChapterEnd   │
                      │  UNarrativeMgr  │      └─────────────────┘
┌──────────────┐      │                 │      ┌─────────────────┐
│ S05 运行循环 │ ───► │                 │ ───► │  S09 音频系统   │
│ OnRunStarted │      │                 │      │  OnVoiceLine    │
│ OnRunEnded   │      └────────┬────────┘      └─────────────────┘
└──────────────┘               │
        ▲                      │ OnChapterUnlocked
        │                      ▼
        │              ┌─────────────────┐
        └──────────────│  S05 运行循环   │
         章节可用性更新 └─────────────────┘
                                │
                                │ NarrativeStateForSave
                                ▼
                       ┌─────────────────┐
                       │   S11 存档系统   │
                       │   (章节完成时)   │
                       └─────────────────┘
```

### 6.4 接口合约 (Interface Contracts)

#### S03 → S02 接口：触发点配置

```cpp
// S03 在运行初始化后调用，传递给 S02 的角色行为控制器
TArray<FNarrativeTriggerConfig> UNarrativeManager::GetActiveTriggerConfigs();
```

每个配置项的 `WorldActorTag` 必须与关卡中 Actor 的 Tag 完全匹配（大小写敏感）。S02 负责在目标角色到达对应 Actor 的重叠体积时调用 S03 的回调。

#### S02 → S03 接口：触发回调

```cpp
// S02 在目标角色到达触发点时调用
void UNarrativeManager::HandleNarrativeTriggerReached(const FString& TriggerID);
```

#### S03 → S05 接口：章节解锁通知

```cpp
// S03 内部定义的 Delegate，S05 订阅
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnChapterUnlocked, 
    const FString&, CharacterID, 
    int32, ChapterIndex
);
UPROPERTY(BlueprintAssignable) FOnChapterUnlocked OnChapterUnlocked;
```

#### S05 → S03 接口：运行生命周期事件

```cpp
// S05 运行开始时调用
void UNarrativeManager::InitializeForRun(const FRunConfig& RunConfig);

// S05 运行结束时调用（任务成功或失败均调用）
void UNarrativeManager::FinalizeRun(const FRunResult& Result);
// Result.bSuccess = true 触发章节结算
// Result.bSuccess = false 触发失败处理
```

---

## 7. 可调节参数

以下参数存储在 `assets/data/narrative/narrative-config.json`，可在不修改代码的情况下调整。

| 参数名 | 默认值 | 安全范围 | 影响的游戏行为 |
|--------|--------|----------|----------------|
| `MaxNodeChainDepth` | `50` | `10 — 200` | 一次 ActivateNode 链式调用的最大深度。增大允许更长的节点链，减小更早触发安全中断。 |
| `ChoiceDisplayDuration` | `-1`（等待玩家） | `-1 或 5.0 — 60.0` | 选择界面显示时长（秒）。-1=无限等待；正数=超时后自动选第一个选项（适合 Demo 或 kiosk 模式）。 |
| `DialogueAutoAdvanceDelay` | `0.3`（秒） | `0.0 — 2.0` | 玩家按确认键后到下一行台词开始的延迟。太小会感觉仓促；太大会感觉迟钝。 |
| `MaxSeenNodeCacheSize` | `500` | `100 — 2000` | SeenNodeIDs 列表的最大条目数（防止存档文件无限膨胀）。超出时删除最早的条目。 |
| `MaxChoiceHistoryRecords` | `200` | `50 — 1000` | PlayerChoiceHistory 的最大记录数。超出时删除最早的记录。 |
| `ChapterCompleteAutoSaveDelay` | `2.0`（秒） | `0.0 — 10.0` | 章节结算完成后多少秒触发自动存档（等待章节演出播放后再存）。 |
| `FailureRetentionFlags` | `["SeenNodes"]` | 字符串枚举列表 | 失败运行时保留的数据类型。`SeenNodes` = 保留已见节点；`SessionFlags` = 保留会话标志（谨慎使用，会减弱Roguelite循环紧张感）。 |
| `DefaultEndingFallbackEnabled` | `true` | `true / false` | 若无结局条件满足时是否显示默认结局（false 时不显示任何结局，直接结束章节）。 |

---

## 8. 验收标准

以下测试为 BLOCKING 级别——所有条目必须通过，方可将 S03 标记为 MVP 实现完成。

### AC-01：第1章章节解锁（基础流程）

**前置条件**：新游戏，PersistentFlags 为空。

**步骤**：
1. 进入大厅界面，选择目标角色 CHARACTER_ALPHA。
2. 观察章节列表显示状态。

**预期结果**：
- 第1章显示为 AVAILABLE（可点击开始）。
- 第2章显示为 LOCKED（不可点击）。
- 第3章显示为 LOCKED（不可点击）。

**测试类型**：集成测试 | **位置**：`tests/integration/narrative/`

---

### AC-02：成功运行后章节标志持久化

**前置条件**：新游戏，进入第1章运行。

**步骤**：
1. 完成第1章运行（到达 CHAPTER_1_END TriggerNode，任务成功）。
2. 选择 CHOICE_A 的 OPT_FOLLOW_INSIDE。
3. 退出到大厅，关闭并重启游戏。
4. 重新进入游戏，打开角色大厅。

**预期结果**：
- `FLAG_CA_C01_INDOOR_ENTRY` 存在于 PersistentFlags。
- `FLAG_CA_C01_COMPLETE` 存在于 PersistentFlags。
- 第1章状态为 COMPLETED。
- 第2章状态为 AVAILABLE。

**测试类型**：集成测试（需要存档 I/O）

---

### AC-03：失败运行后章节标志不持久化

**前置条件**：新游戏，进入第1章运行。

**步骤**：
1. 开始第1章运行。
2. 到达 CHOICE_A 节点，选择 OPT_FOLLOW_INSIDE（此时 FLAG_CA_C01_INDOOR_ENTRY 写入 SessionFlags）。
3. 触发任务失败（被发现，S01 发出 OnMissionFailed）。
4. 退出到大厅，检查状态。

**预期结果**：
- `FLAG_CA_C01_INDOOR_ENTRY` **不存在**于 PersistentFlags。
- `FLAG_CA_C01_COMPLETE` **不存在**于 PersistentFlags。
- 第1章状态仍为 AVAILABLE（未推进到 COMPLETED）。
- 第2章状态仍为 LOCKED。

**测试类型**：集成测试

---

### AC-04：失败运行后 SeenNodeIDs 持久化

**前置条件**：新游戏，进入第1章运行。

**步骤**：
1. 开始第1章运行。
2. 经过 CHOICE_A 节点前的对话节点 `CA_C01_DLG_001`（第一句旁白显示）。
3. 触发任务失败（被发现）。
4. 退出到大厅，打开角色记忆日志。

**预期结果**：
- 记忆日志中 `CA_C01_DLG_001` 对应的对话内容**已显示**（不再是 `【???】`）。
- 该节点在 PersistentState.SeenNodeIDs 中存在。

**测试类型**：集成测试

---

### AC-05：分支选择影响后续章节路径内容

**前置条件**：第1章已完成，选择了 OPT_FOLLOW_INSIDE（FLAG_CA_C01_INDOOR_ENTRY 已设置）。

**步骤**：
1. 开始第2章运行。
2. 观察第2章开头的对话节点内容。

**预期结果**：
- 显示的是第2章 PATH_A（室内路径）版本的对话文本，而非 PATH_B。
- 若选择的是 OPT_STAY_OUTSIDE（FLAG_CA_C01_OUTDOOR_WATCH），则显示 PATH_B 版本。

**测试类型**：集成测试（需要比对对话文本来源节点ID）

---

### AC-06：正确结局在第3章触发

**前置条件**：第1、2章已完成，选择了 OPT_CAPTURE_EVIDENCE（FLAG_CA_C02_EXPOSED 已设置）。

**步骤**：
1. 完成第3章运行（成功）。
2. 观察结局演出内容。

**预期结果**：
- 触发 `ENDING_ALPHA_EXPOSURE`（曝光结局）的对话节点序列。
- `ENDING_ALPHA_EXPOSURE` 写入 `UnlockedEndings[]`。
- 若 FLAG_CA_C02_PROTECTED 已设置，则触发 `ENDING_ALPHA_PROTECTION`。

**测试类型**：集成测试

---

### AC-07：JSON 内容修改后热重载（无代码变更）

**前置条件**：游戏已构建，叙事 JSON 文件存在。

**步骤**：
1. 修改 `assets/data/narrative/characters/character_alpha/chapter-01/nodes.json` 中某个对话节点的 `text` 字段。
2. 重启游戏（不重新编译代码）。
3. 进入第1章，观察该节点的台词。

**预期结果**：
- 对话内容显示为修改后的文本。
- 不需要修改任何 C++ 代码或重新编译。

**测试类型**：集成测试

---

### AC-08：S02 触发点配置接口正确性

**前置条件**：第1章运行初始化完成。

**步骤**：
1. 调用 `UNarrativeManager::GetActiveTriggerConfigs()`。
2. 检查返回的 `FNarrativeTriggerConfig[]` 列表。
3. 在关卡中，AI 目标角色到达 `WorldActorTag == "TRIGGER_CAFE_EXIT"` 的触发区域。
4. 检查 S03 接收到的回调。

**预期结果**：
- 步骤 2：返回的配置列表包含 `TriggerID = "CA_C01_TRIG_CAFE_EXIT"`，`bIsActive = true`，`WorldActorTag = "TRIGGER_CAFE_EXIT"`。
- 步骤 4：`HandleNarrativeTriggerReached("CA_C01_TRIG_CAFE_EXIT")` 被调用，`CA_C01_DLG_001` 节点（或对应节点）激活。

**测试类型**：集成测试（需要 S02 Mock 或实际关卡中测试）

---

### AC-09：S05 章节解锁信号触达

**前置条件**：第1章运行中。

**步骤**：
1. S05 订阅 `UNarrativeManager::OnChapterUnlocked`。
2. 触发第1章结算（任务成功 + CHAPTER_END TriggerNode 激活）。
3. 检查 S05 是否接收到信号。

**预期结果**：
- S05 接收到 `OnChapterUnlocked("CHARACTER_ALPHA", 2)` 信号。
- S05 内部 `ChapterAvailability[CHARACTER_ALPHA][1]` 更新为 AVAILABLE。

**测试类型**：单元测试（Mock S05，直接测试信号发射）| **位置**：`tests/unit/narrative/`

---

### AC-10：节点链路深度超限时安全降级

**前置条件**：设置 `MaxNodeChainDepth = 5`（测试用低值）。

**步骤**：
1. 创建一个节点链，深度为 7（节点A → B → C → D → E → F → G）。
2. 触发节点 A 激活。
3. 观察执行结果。

**预期结果**：
- 执行在第5个节点后停止（不崩溃）。
- 日志中出现 `[NARRATIVE ERROR] Node chain depth limit reached at node E`。
- 游戏继续正常运行，不触发任务失败。

**测试类型**：单元测试

---

*文档版本：v1.0 | 创建：2026-04-29*
*下一步：运行 `/design-review design/gdd/branching-narrative-system.md` 进行设计评审*
*关联系统：S02 角色 AI 行为系统 GDD | S05 运行循环管理 GDD | S08 UI/HUD 系统 GDD | S11 存档系统 GDD*
