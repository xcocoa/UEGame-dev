// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-042 — NarrativeSystem 模块骨架 + UNarrativeSubsystem
//        S-043 — JSON 叙事数据加载（FNarrativeChoiceData / FNarrativeNodeData / FNarrativeChapterData）
// File:  NarrativeSystem/Public/NarrativeTypes.h
//
// 叙事系统专属运行时类型定义。
// 所有 USTRUCT / UENUM 均通过 BlueprintType 暴露给 Blueprint。
//
// 规则 [G-15]: 本文件可引用 ObserverCore/Types/*.h，不得 include 其他 NarrativeSystem 文件。
// 完整数据结构定义来自 S03 GDD §3.2.1。
//
// JSON 节点格式（S-043）:
//   assets/data/narrative/characters/{CharacterID}/chapter-{N}/nodes.json
//   {
//     "chapter_index": 1,
//     "entry_node_id": "ch1_intro_001",
//     "nodes": [
//       {
//         "node_id": "ch1_intro_001",
//         "node_type": "Dialogue",       // "Dialogue" | "Choice" | "Trigger"
//         "speaker_id": "ALEXEI",
//         "dialogue_text": "...",
//         "choices": [],
//         "prerequisites": [],           // AND 条件；每项支持 "A|B" OR 和 "!A" NOT
//         "next_node_id": "ch1_intro_002",
//         "narrative_trigger_id": ""
//       }
//     ]
//   }

#pragma once

#include "CoreMinimal.h"
#include "Types/ObserverEnums.h"      // ENarrativeNodeType (权威定义在 ObserverCore)
#include "NarrativeTypes.generated.h"

// ============================================================
// 叙事节点类型
// ENarrativeNodeType — 定义在 ObserverCore/Types/ObserverEnums.h
// ============================================================

/**
 * ENarrativeTriggerType
 * TriggerNode 的子类型，决定静默节点执行完毕后的具体行为 — S03 GDD §3.1.3。
 */
UENUM(BlueprintType)
enum class ENarrativeTriggerType : uint8
{
    StateChange     UMETA(DisplayName = "状态切换"),
    ChapterEnd      UMETA(DisplayName = "章节结束"),
    VoiceCue        UMETA(DisplayName = "语音触发"),
    RelationShift   UMETA(DisplayName = "关系变化"),
};

/**
 * EChapterStatus
 * 每个角色每个章节的四态进度状态 — S03 GDD §3.4.1。
 *
 * 状态转换规则（不可逆升级）:
 *   Locked → Available（解锁条件满足时）
 *   Available → Completed（成功完成运行时）
 *   Completed → Mastered（以 S 评级通过时，由 S05 写入）
 */
UENUM(BlueprintType)
enum class EChapterStatus : uint8
{
    Locked      UMETA(DisplayName = "锁定"),
    Available   UMETA(DisplayName = "可用"),
    Completed   UMETA(DisplayName = "已完成"),
    Mastered    UMETA(DisplayName = "精通"),
};

// ============================================================
// 对话相关结构体
// ============================================================

/**
 * FDialogueLine
 * 单条台词数据，由 S08 按顺序渲染 — S03 GDD §3.2.1。
 *
 * Duration == -1 时等待玩家按确认键；>0 时自动推进（秒）。
 * VoiceLineID 为空字符串表示无语音。
 */
USTRUCT(BlueprintType)
struct NARRATIVESYSTEM_API FDialogueLine
{
    GENERATED_BODY()

    /** 台词唯一标识 */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Dialogue",
        meta = (ToolTip = "台词唯一标识，在节点内唯一"))
    FString LineID;

    /** 说话者 ID（角色 ID 或 "NARRATOR"） */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Dialogue",
        meta = (ToolTip = "说话者 ID；NARRATOR 表示旁白"))
    FString SpeakerID;

    /** 展示给玩家的本地化文本 */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Dialogue",
        meta = (ToolTip = "本地化显示文本"))
    FText DisplayText;

    /**
     * 自动推进时长（秒）。
     * -1 = 等待玩家确认；>0 = 自动推进。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Dialogue",
        meta = (ToolTip = "自动推进时长（秒）；-1 = 等待玩家确认"))
    float Duration = -1.0f;

    /** 语音行 ID（空字符串表示无语音） */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Dialogue",
        meta = (ToolTip = "语音行 ID；空字符串表示无语音"))
    FString VoiceLineID;
};

// ============================================================
// 选择相关结构体
// ============================================================

/**
 * FChoiceOption
 * 选择节点中单个选项的数据 — S03 GDD §3.2.1。
 *
 * RequiredFlags 满足条件时选项可用；否则根据 bIsHiddenUntilFlag 决定隐藏或置灰。
 * FlagsOnSelect 在玩家选择后写入 SessionFlags（非持久）。
 */
USTRUCT(BlueprintType)
struct NARRATIVESYSTEM_API FChoiceOption
{
    GENERATED_BODY()

    /** 选项唯一标识（在节点内唯一） */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Choice",
        meta = (ToolTip = "选项唯一标识"))
    FString OptionID;

    /** 展示给玩家的选项文本 */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Choice",
        meta = (ToolTip = "选项显示文本"))
    FText OptionText;

    /**
     * 激活此选项所需的标志列表（AND 条件）。
     * 支持管道分隔的 OR 语法："FLAG_A|FLAG_B"。
     * 空数组表示无条件可用。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Choice",
        meta = (ToolTip = "激活所需标志列表；支持 FLAG_A|FLAG_B 的 OR 语法"))
    TArray<FString> RequiredFlags;

    /** 玩家选择此选项后写入 SessionFlags 的标志列表 */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Choice",
        meta = (ToolTip = "选择后写入 SessionFlags 的标志"))
    TArray<FString> FlagsOnSelect;

    /** 选择后跳转到的下一个节点 ID */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Choice",
        meta = (ToolTip = "选择后激活的节点 ID"))
    FString NextNodeID;

    /**
     * 条件未满足时的显示策略。
     * true  = 完全隐藏（玩家看不到此选项）。
     * false = 显示但置灰，并附带 LockedHintText 提示。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Choice",
        meta = (ToolTip = "条件未满足时是否完全隐藏；false = 置灰并显示 LockedHintText"))
    bool bIsHiddenUntilFlag = false;

    /** 选项被置灰时显示的提示文本 */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Choice",
        meta = (ToolTip = "置灰时的提示文本，仅 bIsHiddenUntilFlag == false 时生效"))
    FText LockedHintText;
};

// ============================================================
// 叙事节点（统一结构体）
// ============================================================

/**
 * FNarrativeNode
 * 统一的叙事节点结构体，通过 NodeType 区分 Dialogue / Choice / Trigger — S03 GDD §3.2.1。
 *
 * · Dialogue  节点：使用 Lines 字段；Choices 为空；NextNodeID 有效。
 * · Choice    节点：使用 Lines（前置台词）和 Choices 字段；NextNodeID 为空。
 * · Trigger   节点：Lines 和 Choices 均为空；TriggerType 有效；NextNodeID 可能为空。
 */
USTRUCT(BlueprintType)
struct NARRATIVESYSTEM_API FNarrativeNode
{
    GENERATED_BODY()

    /** 节点唯一标识（全局唯一） */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Node",
        meta = (ToolTip = "节点唯一标识，跨章节全局唯一"))
    FString NodeID;

    /** 节点原子类型 */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Node",
        meta = (ToolTip = "节点类型：Dialogue / Choice / Trigger"))
    ENarrativeNodeType NodeType = ENarrativeNodeType::NNT_Dialogue;

    /**
     * Trigger 节点子类型（仅 NodeType == Trigger 时有效）。
     * 其他节点类型此字段忽略。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Node",
        meta = (ToolTip = "Trigger 节点子类型；非 Trigger 节点忽略此字段"))
    ENarrativeTriggerType TriggerType = ENarrativeTriggerType::StateChange;

    /** 节点所属的角色 ID */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Node",
        meta = (ToolTip = "节点所属角色 ID"))
    FString CharacterID;

    /** 节点所属章节索引（1-based，与 GDD 章节编号一致） */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Node",
        meta = (ClampMin = "1", ToolTip = "节点所属章节索引（1-based）"))
    int32 Chapter = 1;

    /**
     * 激活此节点的前置条件标志列表（AND 条件）。
     * 支持管道分隔的 OR 语法："FLAG_A|FLAG_B"。
     * 支持 NOT 前缀："!FLAG_A"。
     * 空数组表示无条件可激活。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Node",
        meta = (ToolTip = "激活所需标志列表；支持 FLAG_A|FLAG_B OR 语法和 !FLAG_A NOT 语法"))
    TArray<FString> Prerequisites;

    /**
     * 台词数据列表。
     * · Dialogue 节点：正式台词序列。
     * · Choice   节点：选项前的前置台词（等同于 Dialogue）。
     * · Trigger  节点：此字段为空。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Node",
        meta = (ToolTip = "台词列表；Choice 节点此字段为前置对话"))
    TArray<FDialogueLine> Lines;

    /**
     * 选项列表（仅 Choice 节点有效）。
     * 其他节点类型此字段为空数组。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Node",
        meta = (ToolTip = "选项列表；仅 Choice 节点有效"))
    TArray<FChoiceOption> Choices;

    /**
     * 节点执行完成后写入 SessionFlags 的标志列表。
     * Choice 节点不使用此字段（标志由选项的 FlagsOnSelect 写入）。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Node",
        meta = (ToolTip = "执行后写入 SessionFlags 的标志；Choice 节点忽略此字段"))
    TArray<FString> FlagsToSet;

    /**
     * 执行完毕后跳转的下一个节点 ID。
     * · Dialogue / Trigger 节点：有效时自动链式激活。
     * · Choice    节点：此字段为空（由玩家选择决定跳转目标）。
     * 为空时等待下一个世界触发。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Node",
        meta = (ToolTip = "执行后跳转的节点 ID；Choice 节点此字段为空"))
    FString NextNodeID;
};

// ============================================================
// 叙事标志（运行时）
// ============================================================

/**
 * FNarrativeFlag
 * 单个叙事标志的运行时表示 — S03 GDD §3.3。
 *
 * bIsPersistent == true  时，标志在章节结算成功后写入 PersistentFlags 并落盘。
 * bIsPersistent == false 时，标志仅在当前运行（Session）内有效，失败后丢弃。
 */
USTRUCT(BlueprintType)
struct NARRATIVESYSTEM_API FNarrativeFlag
{
    GENERATED_BODY()

    /** 标志唯一标识（对应 flag-registry.json 中的 FlagID） */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Flags",
        meta = (ToolTip = "标志唯一标识"))
    FString FlagID;

    /** 所属角色 ID；"GLOBAL" 表示全局标志（跨角色） */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Flags",
        meta = (ToolTip = "所属角色 ID；GLOBAL = 全局标志"))
    FString CharacterID;

    /**
     * 是否为持久化标志。
     * true  = 章节成功结算时写入存档。
     * false = 仅 Session 内有效，失败后丢弃。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Flags",
        meta = (ToolTip = "true = 持久化（章节结算时落盘）；false = 仅 Session 有效"))
    bool bIsPersistent = false;

    /**
     * 标志当前值（默认 1）。
     * 计数型标志可为 >1（例如追踪某事件发生次数）。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Flags",
        meta = (ClampMin = "0", ToolTip = "标志当前值；默认 1，计数型标志可 >1"))
    int32 Value = 1;
};

// ============================================================
// 角色故事状态（持久化）
// ============================================================

/**
 * FCharacterStoryState
 * 单个角色的持久化故事进度快照 — S03 GDD §3.2.1。
 *
 * 此结构体作为 NarrativeSubsystem 持久化存储的组成部分，
 * 通过 FNarrativeSaveData 序列化到 S11 存档系统。
 */
USTRUCT(BlueprintType)
struct NARRATIVESYSTEM_API FCharacterStoryState
{
    GENERATED_BODY()

    /** 角色唯一标识 */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Story",
        meta = (ToolTip = "角色唯一标识"))
    FString CharacterID;

    /**
     * 各章节的完成状态数组（下标 0 = 第1章）。
     * 使用 EChapterStatus 四态枚举，状态不可逆升级。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Story",
        meta = (ToolTip = "各章节状态数组，下标 0 对应第1章"))
    TArray<EChapterStatus> ChapterStatuses;

    /**
     * 玩家已进入过的节点 ID 集合（始终持久化）。
     * 无论运行成败均写入，驱动记忆日志功能（S03 GDD §3.5.2）。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Story",
        meta = (ToolTip = "已见节点 ID 集合，跨运行永久保留"))
    TArray<FString> SeenNodeIDs;

    /**
     * 最后一次成功运行的规范选择记录。
     * Key: ChoiceNodeID | Value: 该次运行选择的选项 ID。
     * 重玩时覆写为最新选择，用于解决 EC-03 互斥标志并存问题。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Story",
        meta = (ToolTip = "ChoiceNodeID -> 最后成功运行的选择 ID"))
    TMap<FString, FString> CanonicalChoices;

    /** 玩家已解锁的结局 ID 列表 */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Story",
        meta = (ToolTip = "已解锁结局 ID 列表"))
    TArray<FString> UnlockedEndings;
};

// ============================================================
// 玩家历史选择记录（持久化）
// ============================================================

/**
 * FPlayerChoiceRecord
 * 单次运行中单个选择节点的历史记录 — S03 GDD §3.2.1。
 *
 * 含成功运行与失败运行的记录（通过 bRunSucceeded 区分）。
 * 用于统计分支覆盖率（BC 公式，GDD §4.4）。
 */
USTRUCT(BlueprintType)
struct NARRATIVESYSTEM_API FPlayerChoiceRecord
{
    GENERATED_BODY()

    /** 本次运行的唯一标识（跨运行递增） */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|History",
        meta = (ToolTip = "运行唯一 ID"))
    FString RunID;

    /** 做出选择时的角色 ID */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|History",
        meta = (ToolTip = "做出选择时的角色 ID"))
    FString CharacterID;

    /** 做出选择时所在的章节索引（1-based） */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|History",
        meta = (ClampMin = "1", ToolTip = "章节索引（1-based）"))
    int32 Chapter = 1;

    /** 做出选择的节点 ID */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|History",
        meta = (ToolTip = "选择节点 ID"))
    FString ChoiceNodeID;

    /** 玩家选择的选项 ID */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|History",
        meta = (ToolTip = "选择的选项 ID"))
    FString SelectedOptionID;

    /**
     * 本次运行是否成功完成（章节通关）。
     * false = 失败/放弃运行，此记录用于统计但不影响规范选择。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|History",
        meta = (ToolTip = "运行是否成功；false = 失败/放弃运行"))
    bool bRunSucceeded = false;
};

// ============================================================
// 世界触发点配置（提供给 S02）
// ============================================================

/**
 * FNarrativeTriggerConfig
 * 叙事触发点配置，由 S03 在运行初始化后提供给 S02 角色行为系统 — S03 GDD §6.4。
 *
 * S02 根据 WorldActorTag 匹配关卡中的 Actor，当目标角色到达该 Actor 的重叠体积时，
 * 调用 UNarrativeSubsystem::HandleNarrativeTriggerReached(TriggerID)。
 */
USTRUCT(BlueprintType)
struct NARRATIVESYSTEM_API FNarrativeTriggerConfig
{
    GENERATED_BODY()

    /** 触发点唯一标识 */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Trigger",
        meta = (ToolTip = "触发点唯一标识"))
    FString TriggerID;

    /** 与关卡中 Actor 匹配的 Tag（大小写敏感） */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Trigger",
        meta = (ToolTip = "关卡 Actor Tag，大小写敏感"))
    FString WorldActorTag;

    /** 触发后激活的节点 ID */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Trigger",
        meta = (ToolTip = "触发后激活的节点 ID"))
    FString TargetNodeID;

    /**
     * 触发点激活所需的前置标志列表（AND 条件）。
     * 空数组表示无条件响应。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Trigger",
        meta = (ToolTip = "激活所需标志列表；空 = 无条件响应"))
    TArray<FString> RequiredFlags;

    /**
     * 本次运行中此触发点是否处于激活状态。
     * false 时 HandleNarrativeTriggerReached 静默丢弃对应事件（S03 GDD §5 EC-05）。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Trigger",
        meta = (ToolTip = "本次运行中是否激活；false 时静默丢弃事件"))
    bool bIsActive = true;
};

// ============================================================
// S-043: JSON 叙事数据加载专用结构体
// ============================================================

/**
 * FNarrativeChoiceData
 * JSON 节点中单个选项的原始数据（供 UNarrativeDataLoader 反序列化） — S-043。
 *
 * 字段与 nodes.json choices[] 数组元素一一对应。
 * 加载完成后由 NarrativeSubsystem 转换为 FChoiceOption 运行时结构。
 *
 * S-044 扩展: 添加 OptionID 字段，供 UNarrativeNodeExecutor::HandlePlayerChoice 识别选项。
 */
USTRUCT(BlueprintType)
struct NARRATIVESYSTEM_API FNarrativeChoiceData
{
    GENERATED_BODY()

    /**
     * 选项唯一标识（对应 JSON "option_id"）。
     * HandlePlayerChoice(OptionID) 依据此字段匹配玩家选择。
     * 为空时 UNarrativeDataLoader 自动生成 "choice_{index}" 格式 ID。
     *
     * [S-044] NodeExecutor 选项路由依赖此字段
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Data",
        meta = (ToolTip = "选项唯一标识；为空时自动生成 choice_{index}"))
    FString OptionID;

    /** 选项文本（对应 JSON "choice_text"） */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Data",
        meta = (ToolTip = "选项文本"))
    FString ChoiceText;

    /**
     * 选择后跳转的目标节点 ID（对应 JSON "next_node_id"）。
     * 空字符串表示章节结束。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Data",
        meta = (ToolTip = "选择后跳转节点 ID；空 = 章节结束"))
    FString NextNodeID;

    /**
     * 选项可见的前置标志列表（对应 JSON "prerequisites"）。
     * 支持 "!" 前缀 NOT、"|" 分隔 OR，多元素 AND。
     * 空数组 = 无条件可见。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Data",
        meta = (ToolTip = "显示此选项所需的前置标志列表"))
    TArray<FString> Prerequisites;

    /** 玩家选择此选项后写入 SessionFlags 的标志列表（对应 JSON "flags_on_select"） */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Data",
        meta = (ToolTip = "选择后写入 SessionFlags 的标志列表"))
    TArray<FString> FlagsOnSelect;
};

/**
 * FNarrativeNodeData
 * JSON nodes.json 中单个叙事节点的原始数据结构 — S-043。
 *
 * 字段名与 JSON key 通过 FJsonObjectConverter 自动映射（snake_case → camelCase 或直接匹配）。
 * 加载后缓存在 UNarrativeDataLoader::ChapterCache 中，由 NarrativeSubsystem 按需查询。
 *
 * 节点类型说明（NodeType 字段）:
 *   "Dialogue" — 自动推进对话节点；SpeakerID + DialogueText 有效
 *   "Choice"   — 玩家选择节点；Choices[] 有效；NextNodeID 通常为空
 *   "Trigger"  — 静默触发节点；NarrativeTriggerID 有效
 */
USTRUCT(BlueprintType)
struct NARRATIVESYSTEM_API FNarrativeNodeData
{
    GENERATED_BODY()

    /** 节点全局唯一标识（对应 JSON "node_id"） */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Data",
        meta = (ToolTip = "节点全局唯一标识"))
    FString NodeID;

    /**
     * 节点类型字符串（对应 JSON "node_type"）。
     * 合法值: "Dialogue" | "Choice" | "Trigger"
     * 非法值时记录 Error 日志，节点被跳过（不崩溃）。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Data",
        meta = (ToolTip = "节点类型：Dialogue / Choice / Trigger"))
    FString NodeType;

    /** 说话者角色 ID（对应 JSON "speaker_id"；Dialogue 节点有效） */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Data",
        meta = (ToolTip = "说话者角色 ID；Dialogue 节点有效"))
    FString SpeakerID;

    /** 对话文本（对应 JSON "dialogue_text"；Dialogue 节点有效） */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Data",
        meta = (ToolTip = "对话文本；Dialogue 节点有效"))
    FString DialogueText;

    /**
     * 选项数据列表（对应 JSON "choices"；Choice 节点有效）。
     * 其他节点类型此字段为空数组。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Data",
        meta = (ToolTip = "选项列表；Choice 节点有效"))
    TArray<FNarrativeChoiceData> Choices;

    /**
     * 节点激活前置条件（对应 JSON "prerequisites"）。
     * 支持 "!" 前缀 NOT、"|" 分隔 OR，多元素 AND（详见 CheckPrerequisites）。
     * 空数组 = 无条件激活。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Data",
        meta = (ToolTip = "激活前置标志条件；支持 NOT(!)/OR(|)/AND(多元素)"))
    TArray<FString> Prerequisites;

    /**
     * 执行完成后跳转的下一个节点 ID（对应 JSON "next_node_id"）。
     * Dialogue/Trigger 节点：有效时自动链式激活。
     * Choice 节点：通常为空（由玩家选择决定跳转目标）。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Data",
        meta = (ToolTip = "执行后跳转节点 ID；Choice 节点通常为空"))
    FString NextNodeID;

    /**
     * 叙事触发器 ID（对应 JSON "narrative_trigger_id"；Trigger 节点有效）。
     * 对应世界中配置的 FNarrativeTriggerConfig::TriggerID。
     * 空字符串表示无触发器绑定。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Data",
        meta = (ToolTip = "Trigger 节点绑定的触发器 ID；空 = 无绑定"))
    FString NarrativeTriggerID;

    /**
     * 节点执行完成后写入 SessionFlags 的标志列表（对应 JSON "flags_to_set"）。
     *
     * · Dialogue 节点：OnDialogueFinished 回调触发后写入 [S-044 AC-3]。
     * · Trigger  节点：立即同步写入（TriggerNode 不产生锁）[S-044 AC-11]。
     * · Choice   节点：此字段忽略；标志改由玩家选项的 FlagsOnSelect 写入 [S-044 AC-5]。
     *
     * [S-044] NodeExecutor 写入标志的依据字段
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Data",
        meta = (ToolTip = "执行后写入 SessionFlags 的标志列表；Choice 节点忽略此字段"))
    TArray<FString> FlagsToSet;

    /**
     * Trigger 节点的行为子类型（对应 JSON "trigger_subtype"；仅 NodeType == "Trigger" 时有效）。
     *
     * 合法值:
     *   "StateChange"   — 仅写入 FlagsToSet（默认行为，空字符串视为此类型）
     *   "ChapterEnd"    — 广播 OnChapterCompleted(CharacterID, ChapterIndex) [S-044 AC-6]
     *   "VoiceCue"      — 广播 OnVoiceLineTrigger(NarrativeTriggerID)
     *   "RelationShift" — 保留（角色关系变化，后续迭代实现）
     *
     * [S-044] ExecuteTriggerNode 子类型分发依据
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Data",
        meta = (ToolTip = "Trigger 节点子类型：StateChange/ChapterEnd/VoiceCue/RelationShift；空 = StateChange"))
    FString TriggerSubtype;
};

/**
 * FNarrativeChapterData
 * JSON nodes.json 反序列化后的完整章节数据包 — S-043。
 *
 * UNarrativeDataLoader::LoadChapterData() 的返回值。
 * 章节数据以 CharacterID + ChapterIndex 为键缓存在 DataLoader 内存中，
 * 支持通过 ReloadAllData() 热重载（PIE 中 JSON 修改立即生效）。
 *
 * 有效性判断：bIsValid == true 且 Nodes.Num() > 0。
 */
USTRUCT(BlueprintType)
struct NARRATIVESYSTEM_API FNarrativeChapterData
{
    GENERATED_BODY()

    /**
     * 章节索引（对应 JSON "chapter_index"；1-based，与 GDD 章节编号一致）。
     * 0 表示未初始化（无效章节）。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Data",
        meta = (ClampMin = "0", ToolTip = "章节索引（1-based）；0 = 未初始化"))
    int32 ChapterIndex = 0;

    /** 章节内所有节点数组（对应 JSON "nodes"） */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Data",
        meta = (ToolTip = "章节内所有叙事节点"))
    TArray<FNarrativeNodeData> Nodes;

    /** 章节的入口节点 ID（对应 JSON "entry_node_id"） */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Data",
        meta = (ToolTip = "章节入口节点 ID"))
    FString EntryNodeID;

    /**
     * 数据是否有效（加载成功时为 true；JSON 解析失败或文件不存在时为 false）。
     * 调用方在使用前应先检查此字段，避免使用空/残缺数据。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Data",
        meta = (ToolTip = "加载是否成功；false 表示 JSON 解析失败或文件不存在"))
    bool bIsValid = false;
};

// ============================================================
// 对话数据包（发送给 S08）
// ============================================================

/**
 * FDialogueEventData
 * OnDialogueStart 委托携带的数据包，供 S08 UI 系统渲染对话界面。
 * Owner: S03 (NarrativeSystem)
 * Consumer: S08 (UISystem)
 */
USTRUCT(BlueprintType)
struct NARRATIVESYSTEM_API FDialogueEventData
{
    GENERATED_BODY()

    /** 触发此对话的节点 ID */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Event",
        meta = (ToolTip = "触发对话的节点 ID"))
    FString NodeID;

    /** 对话台词列表（按顺序播放） */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Event",
        meta = (ToolTip = "按顺序播放的台词列表"))
    TArray<FDialogueLine> Lines;

    /** 说话者角色 ID（若台词说话者不同，此字段为首行说话者） */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Event",
        meta = (ToolTip = "首行说话者 ID"))
    FString CharacterID;
};

// ============================================================
// 选择数据包（发送给 S08）
// ============================================================

/**
 * FChoiceEventData
 * OnChoiceRequired 委托携带的数据包，供 S08 UI 系统渲染选择界面。
 * Owner: S03 (NarrativeSystem)
 * Consumer: S08 (UISystem)
 */
USTRUCT(BlueprintType)
struct NARRATIVESYSTEM_API FChoiceEventData
{
    GENERATED_BODY()

    /** 触发此选择的节点 ID */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Event",
        meta = (ToolTip = "触发选择的节点 ID"))
    FString NodeID;

    /**
     * 可见的选项列表（已过滤掉 bIsHiddenUntilFlag == true 且条件未满足的选项）。
     * 置灰选项保留在列表中（bIsHiddenUntilFlag == false），由 S08 渲染为不可点击状态。
     */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Event",
        meta = (ToolTip = "可见选项列表；置灰选项保留，隐藏选项已移除"))
    TArray<FChoiceOption> VisibleOptions;

    /** 选择节点所属的角色 ID */
    UPROPERTY(BlueprintReadOnly, Category = "Narrative|Event",
        meta = (ToolTip = "选择节点所属角色 ID"))
    FString CharacterID;
};
