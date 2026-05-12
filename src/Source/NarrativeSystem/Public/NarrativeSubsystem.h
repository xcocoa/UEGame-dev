// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-042 — NarrativeSystem 模块骨架 + UNarrativeSubsystem
//        S-043 — JSON 叙事数据加载（集成 UNarrativeDataLoader，公开 GetChapterData/ReloadData）
//        S-045 — 两层标志系统（SessionFlags/PersistentFlags 完整 API，CheckPrerequisites，SeenNodeIDs 管理）
//        S-046 — 章节结算集成（HandleRunEnded 10步成功/5步失败结算，结局判定，NDP 进度公式）
// File:  NarrativeSystem/Public/NarrativeSubsystem.h
//
// [ADR-005] 双阶段初始化：UGameInstanceSubsystem::Initialize() 加载配置与数据，
//           PostInit(FNarrativeSaveData) 在存档数据就绪后恢复运行时状态。
// [ADR-007] Narrative Lock Protocol：IsNarrativeLocked() 检查叙事推进是否被锁定。
// [ADR-004] 对外通信仅通过 Delegate 广播，不持有其他游戏模块的直接引用。
// [S03 GDD §3] 三类节点：DialogueNode（自动推进）、ChoiceNode（玩家输入）、TriggerNode（静默）
// [S03 GDD §5] 旗标系统：SessionFlags（单局临时） vs PersistentFlags（跨局持久）
//
// S-045 两层标志系统规则:
//   · SessionFlags  — 单次 Run 内有效；Run 失败时 ClearSessionFlags() 丢弃
//   · PersistentFlags — 跨 Run 持久；仅章节成功后 MergeSessionToPersistent() 合并
//   · CheckPrerequisites(Expr) — 布尔表达式求值：AND(多元素数组) / OR("|"分隔) / NOT("!"前缀)
//   · SeenNodeIDs — 节点进入时立即写入（CommitSeenNode），不受 Run 成败影响

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Types/ObserverStructs.h"    // FNarrativeSaveData（ObserverCore 共享类型）
#include "Types/ObserverDelegates.h"  // FOnDialogueStart、FOnChoiceRequired 等（ObserverCore 共享委托）
#include "Types/ObserverEnums.h"      // ERunResult、EChapterState、ERatingGrade（S-046）
#include "NarrativeTypes.h"           // FNarrativeChapterData（S-043）
#include "NarrativeSubsystem.generated.h"

// Forward declarations — 避免不必要的头文件包含
class UNarrativeConfig;
class UNarrativeDataLoader;
class UNarrativeNodeExecutor;    // S-044: 叙事节点执行引擎
class URunLoopManagerSubsystem;  // S-046: 直接调用 OnNarrativeSettlementComplete（ADR-005）

// ─────────────────────────────────────────────────────────────────────────────
// Log Category
// ─────────────────────────────────────────────────────────────────────────────

DECLARE_LOG_CATEGORY_EXTERN(LogNarrative, Log, All);

// ─────────────────────────────────────────────────────────────────────────────
// UNarrativeSubsystem
// ─────────────────────────────────────────────────────────────────────────────

/**
 * UNarrativeSubsystem — 叙事系统 GameInstance 级别子系统
 *
 * Owner:    GameInstance（生命周期与游戏实例绑定）
 * Consumers: SaveSystem（调用 PostInit + GetNarrativeSaveData）
 *            RunLoop（调用 IsNarrativeLocked + SetNarrativeLocked）
 *            DialogueWidget（监听 OnDialogueStart + OnChoiceRequired 委托）
 *            StealthSystem（监听 OnVoiceLineTrigger 委托）
 *
 * 初始化顺序:
 *   1. Initialize()   — UE 框架调用；加载 UNarrativeConfig，解析 JSON 数据文件
 *   2. PostInit(Data) — SaveSystem 在存档加载完成后调用；恢复 SeenNodeIDs、PersistentFlags
 *   3. Deinitialize() — UE 框架调用；清理所有运行时状态
 *
 * [ADR-007] Narrative Lock:
 *   当另一个系统（如过场动画、教程）需要暂停叙事推进时，
 *   调用 SetNarrativeLocked(true)；结束后调用 SetNarrativeLocked(false)。
 *   所有叙事推进入口（StartDialogue、AdvanceNode 等）必须先检查 IsNarrativeLocked()。
 *
 * [S03 GDD §5.3] Chapter Settlement:
 *   章节成功：CommitSessionFlags() 将 SessionFlags 合并入 PersistentFlags
 *   章节失败：DiscardSessionFlags() 丢弃 SessionFlags（SeenNodeIDs 已持久化，不回滚）
 */
UCLASS()
class NARRATIVESYSTEM_API UNarrativeSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────────
    // UGameInstanceSubsystem Interface
    // ─────────────────────────────────────────────────────────────────────────

    /** [UE Framework] 子系统初始化：加载 NarrativeConfig，解析叙事 JSON 数据。 */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /** [UE Framework] 子系统反初始化：清理运行时状态，释放缓存数据。 */
    virtual void Deinitialize() override;

    // ─────────────────────────────────────────────────────────────────────────
    // ADR-005: Two-Phase Init
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * 第二阶段初始化 — 由 SaveSystem 在存档数据就绪后调用。
     *
     * 从 SaveData 恢复：
     *   - SeenNodeIDs：已访问节点集合（即使 Run 失败也已持久化）
     *   - PersistentFlags：跨局持久旗标
     *   - CanonicalChoices：玩家的典范选择记录
     *   - CharacterRelationships：角色关系状态
     *
     * @param InSaveData  从 SaveSystem 加载的叙事存档数据快照
     *
     * [ADR-005] 必须在 Initialize() 之后调用；若 Initialize() 未完成则 check() 失败。
     * [S03 GDD §5.1] SeenNodeIDs 在节点进入时立即写入，不受 Run 成败影响。
     */
    UFUNCTION(BlueprintCallable, Category = "Narrative|Init",
        meta = (ToolTip = "由 SaveSystem 在存档加载完成后调用，恢复叙事运行时状态"))
    void PostInit(const FNarrativeSaveData& InSaveData);

    // ─────────────────────────────────────────────────────────────────────────
    // ADR-007: Narrative Lock Protocol
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * 查询叙事系统当前是否处于锁定状态。
     * 锁定时，所有叙事推进请求（StartDialogue、AdvanceNode 等）应被拒绝。
     *
     * @return true 表示叙事被锁定（不可推进），false 表示正常可用。
     *
     * [ADR-007] Narrative Lock Protocol
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Narrative|Lock",
        meta = (ToolTip = "查询叙事系统是否处于锁定状态"))
    bool IsNarrativeLocked() const;

    /**
     * 设置叙事锁定状态。
     * 当过场动画、教程或其他系统需要独占叙事时调用 true；结束后调用 false。
     *
     * @param bLocked  true = 锁定（暂停叙事推进）；false = 解锁（恢复正常）
     *
     * [ADR-007] Narrative Lock Protocol
     */
    UFUNCTION(BlueprintCallable, Category = "Narrative|Lock",
        meta = (ToolTip = "设置叙事系统锁定状态，true=锁定，false=解锁"))
    void SetNarrativeLocked(bool bLocked);

    // ─────────────────────────────────────────────────────────────────────────
    // State Accessors (Read-Only)
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * 获取已访问节点 ID 集合的只读引用。
     * SeenNodeIDs 在每个节点进入时立即更新，Run 失败不回滚。
     *
     * @return 已访问的节点 FName 集合（跨局持久）
     *
     * [S03 GDD §5.1] SeenNodeIDs 持久化规则
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Narrative|State",
        meta = (ToolTip = "获取已访问节点 ID 集合（跨局持久）"))
    const TSet<FName>& GetSeenNodeIDs() const;

    /**
     * 获取跨局持久旗标的只读引用。
     * PersistentFlags 仅在章节成功结算时通过 CommitSessionFlags() 更新。
     *
     * @return 持久旗标 Map（FName → bool）
     *
     * [S03 GDD §5.2] PersistentFlags 更新时机：章节成功结算
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Narrative|State",
        meta = (ToolTip = "获取跨局持久旗标 Map（仅章节成功后更新）"))
    const TMap<FName, bool>& GetPersistentFlags() const;

    /**
     * 获取单局临时旗标的只读引用。
     * SessionFlags 在 Run 开始时清空，章节成功时合并入 PersistentFlags，
     * Run 失败时直接丢弃（不写入持久存档）。
     *
     * @return 临时旗标 Map（FName → bool）
     *
     * [S03 GDD §5.3] SessionFlags 生命周期：单次 Run
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Narrative|State",
        meta = (ToolTip = "获取单局临时旗标 Map（Run 结束时丢弃或合并）"))
    const TMap<FName, bool>& GetSessionFlags() const;

    /**
     * 获取叙事 JSON 数据加载器（只读访问）。
     * 可用于直接查询章节数据缓存状态，通常由 NarrativeSubsystem 内部使用。
     *
     * @return DataLoader 指针；Initialize() 未完成时可能为 nullptr
     *
     * [S-043] JSON 数据加载器访问入口
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Narrative|Data",
        meta = (ToolTip = "获取 JSON 数据加载器（通常仅内部使用）"))
    UNarrativeDataLoader* GetDataLoader() const;

    /**
     * 加载指定角色的指定章节数据（委托给 UNarrativeDataLoader）。
     *
     * 章节数据首次加载后缓存，后续调用直接返回缓存结果（O(1)）。
     * JSON 路径: assets/data/narrative/characters/{CharacterID}/chapter-{N}/nodes.json
     *
     * @param CharacterID    角色唯一标识
     * @param ChapterIndex   章节索引（1-based）
     * @return               章节数据结构体；解析失败时 bIsValid=false
     *
     * [S-043] JSON 叙事数据加载入口
     */
    UFUNCTION(BlueprintCallable, Category = "Narrative|Data",
        meta = (ToolTip = "加载角色章节 JSON 数据；失败时返回 bIsValid=false"))
    FNarrativeChapterData GetChapterData(const FString& CharacterID, int32 ChapterIndex);

    /**
     * 热重载：清空 DataLoader 所有缓存，下次请求重新从磁盘读取。
     * 主要用于 PIE 中修改 nodes.json 后立即生效，无需重启编辑器。
     *
     * [S-043] PIE 热重载支持
     */
    UFUNCTION(BlueprintCallable, Category = "Narrative|Data",
        meta = (ToolTip = "热重载叙事数据：清空缓存，下次请求重新从磁盘读取（PIE 用）"))
    void ReloadNarrativeData();

    // ─────────────────────────────────────────────────────────────────────────
    // S-045: Two-Tier Flag System — Write API
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * 向 SessionFlags 写入标志（单局临时）。
     *
     * SessionFlags 在 Run 开始时清空（ClearSessionFlags），
     * 章节成功时通过 MergeSessionToPersistent 合并入 PersistentFlags。
     * Run 失败时通过 ClearSessionFlags 丢弃，不落盘。
     *
     * @param FlagName   标志名（大小写敏感的 FName）
     * @param bValue     标志值（true/false）
     *
     * [S-045] [S03 GDD §5.3] SessionFlags 写入
     */
    UFUNCTION(BlueprintCallable, Category = "Narrative|Flags",
        meta = (ToolTip = "向 SessionFlags 写入临时标志（Run 失败时丢弃）"))
    void SetSessionFlag(FName FlagName, bool bValue);

    /**
     * 向 PersistentFlags 直接写入标志（跨局持久，立即生效）。
     *
     * 通常由 MergeSessionToPersistent 批量写入；
     * 此方法供特殊场景（如教程强制解锁）使用。
     *
     * @param FlagName   标志名
     * @param bValue     标志值
     *
     * [S-045] [S03 GDD §5.2] PersistentFlags 直接写入
     */
    UFUNCTION(BlueprintCallable, Category = "Narrative|Flags",
        meta = (ToolTip = "直接向 PersistentFlags 写入持久标志（跨局有效）"))
    void SetPersistentFlag(FName FlagName, bool bValue);

    /**
     * 章节成功结算：将 SessionFlags 全部合并入 PersistentFlags。
     *
     * 合并规则：SessionFlags 中的值覆盖 PersistentFlags 中同名键。
     * 合并完成后 SessionFlags 被清空（本次 Run 的临时状态全部提升为持久状态）。
     *
     * [S-045] [S03 GDD §5.3] Chapter Settlement — 成功路径
     * 对应旧接口 CommitSessionFlags()
     */
    UFUNCTION(BlueprintCallable, Category = "Narrative|Flags",
        meta = (ToolTip = "章节成功：合并 SessionFlags → PersistentFlags，然后清空 SessionFlags"))
    void MergeSessionToPersistent();

    /**
     * 新 Run 开始或 Run 失败：清空所有 SessionFlags。
     *
     * SessionFlags 被丢弃，不写入 PersistentFlags 或存档。
     * SeenNodeIDs 不受影响（节点进入时已持久化）。
     *
     * [S-045] [S03 GDD §5.3] Chapter Settlement — 失败/新开 Run 路径
     * 对应旧接口 DiscardSessionFlags()
     */
    UFUNCTION(BlueprintCallable, Category = "Narrative|Flags",
        meta = (ToolTip = "新 Run 开始或 Run 失败：清空 SessionFlags（SeenNodeIDs 不受影响）"))
    void ClearSessionFlags();

    // ─────────────────────────────────────────────────────────────────────────
    // S-045: Two-Tier Flag System — Query API
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * 查询布尔表达式是否成立（两层标志系统综合查询）。
     *
     * 表达式语法（按优先级从低到高）:
     *   · AND : TArray 中的多个元素均为 true（默认语义，入参为元素数组）
     *   · OR  : 单个元素内用 "|" 分隔，任意一项为 true 即可（如 "FLAG_A|FLAG_B"）
     *   · NOT : 单个标志名以 "!" 开头表示取反（如 "!FLAG_BETRAYED"）
     *
     * 查询顺序：先查 SessionFlags，若不存在则查 PersistentFlags；
     *           两层均不存在则视为 false。
     *
     * 空数组 Prerequisites 无条件返回 true（无前置条件）。
     *
     * 示例:
     *   Prerequisites = []                    → true（无条件）
     *   Prerequisites = ["FLAG_A"]            → FLAG_A == true
     *   Prerequisites = ["FLAG_A", "FLAG_B"]  → FLAG_A AND FLAG_B
     *   Prerequisites = ["FLAG_A|FLAG_B"]     → FLAG_A OR FLAG_B
     *   Prerequisites = ["!FLAG_BETRAYED"]    → NOT FLAG_BETRAYED
     *   Prerequisites = ["FLAG_A", "!FLAG_B"] → FLAG_A AND (NOT FLAG_B)
     *
     * @param Prerequisites  前置条件数组（每个元素为一个 AND 子项，子项内部可用 "|" OR）
     * @return               所有 AND 子项均满足时返回 true；空数组返回 true
     *
     * [S-045] [S03 GDD §5] CheckPrerequisites 布尔表达式求值
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Narrative|Flags",
        meta = (ToolTip = "布尔表达式求值：AND(多元素)/OR('|'分隔)/NOT('!'前缀)；空数组=true"))
    bool CheckPrerequisites(const TArray<FString>& Prerequisites) const;

    /**
     * 查询单个标志的当前值（两层标志系统综合查询）。
     *
     * 查询顺序：先查 SessionFlags，若不存在则查 PersistentFlags；
     *           两层均不存在则返回 false（标志不存在视为 false）。
     *
     * @param FlagName   标志名（大小写敏感）
     * @return           标志当前值；不存在返回 false
     *
     * [S-045] 两层标志综合查询
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Narrative|Flags",
        meta = (ToolTip = "查询标志值：先查 SessionFlags，再查 PersistentFlags；不存在返回 false"))
    bool GetFlag(FName FlagName) const;

    // ─────────────────────────────────────────────────────────────────────────
    // S-045: SeenNodeIDs Management (S11 CommitSeenNode 集成)
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * 标记节点为已访问（立即持久化，不受 Run 成败影响）。
     *
     * 此方法由叙事推进逻辑在节点进入时调用（S11 CommitSeenNode 对应接口）。
     * SeenNodeIDs 在 GetNarrativeSaveData() 快照中始终包含，存档时落盘。
     *
     * @param NodeID   已进入的节点 ID
     *
     * [S-045] [S03 GDD §5.1] SeenNodeIDs 立即持久化策略
     * [S11] CommitSeenNode 集成接口
     */
    UFUNCTION(BlueprintCallable, Category = "Narrative|SeenNodes",
        meta = (ToolTip = "标记节点为已访问（立即持久化；Run 失败不回滚）"))
    void CommitSeenNode(FName NodeID);

    /**
     * 查询节点是否已被访问过。
     *
     * @param NodeID   节点 ID
     * @return         true = 该节点曾被进入过（跨局持久）；false = 从未访问
     *
     * [S-045] [S03 GDD §5.1] SeenNodeIDs 查询
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Narrative|SeenNodes",
        meta = (ToolTip = "查询节点是否已被访问（跨局持久）"))
    bool IsNodeSeen(FName NodeID) const;

    /**
     * 获取叙事状态完整快照，供 SaveSystem 持久化。
     *
     * 快照包含：SeenNodeIDs、PersistentFlags、CanonicalChoices、CharacterRelationships。
     * 注意：SessionFlags 不包含在快照中（临时数据不持久化）。
     *
     * @return 可序列化的叙事存档数据结构（值拷贝）
     *
     * [ADR-005] SaveSystem 调用约定：PostInit(GetNarrativeSaveData()) 用于状态恢复
     * [S03 GDD §5] 存档数据结构定义
     */
    UFUNCTION(BlueprintCallable, Category = "Narrative|State",
        meta = (ToolTip = "获取叙事状态完整快照，供 SaveSystem 持久化"))
    FNarrativeSaveData GetNarrativeSaveData() const;

    // ─────────────────────────────────────────────────────────────────────────
    // Delegates (S03 — Defined in ObserverCore/ObserverDelegates.h)
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * 叙事节点链开始时广播（DialogueNode 进入）。
     * Payload: NodeID — 当前 DialogueNode 的唯一标识符。
     *
     * Consumers: DialogueWidget（显示对话内容）、AudioSystem（播放配音）
     * [S03 GDD §3.1] DialogueNode 进入事件
     */
    UPROPERTY(BlueprintAssignable, Category = "Narrative|Delegates",
        meta = (ToolTip = "DialogueNode 进入时广播，Payload: NodeID"))
    FOnDialogueStart OnDialogueStart;

    /**
     * 玩家需要做出选择时广播（ChoiceNode 进入）。
     * Payload: NodeID — 当前 ChoiceNode 的唯一标识符，UI 据此查询选项列表。
     *
     * Consumers: ChoiceWidget（显示选项 UI）
     * [S03 GDD §3.2] ChoiceNode 进入事件
     */
    UPROPERTY(BlueprintAssignable, Category = "Narrative|Delegates",
        meta = (ToolTip = "ChoiceNode 进入时广播，Payload: NodeID"))
    FOnChoiceRequired OnChoiceRequired;

    /**
     * 新章节解锁时广播。
     * Payload: CharacterID（角色标识符）、ChapterIndex（章节索引，0-based）。
     *
     * Consumers: ChapterSelectUI（更新章节选择界面）、SaveSystem（标记存档需保存）
     * [S03 GDD §5.4] 章节解锁条件
     */
    UPROPERTY(BlueprintAssignable, Category = "Narrative|Delegates",
        meta = (ToolTip = "章节解锁时广播，Payload: CharacterID + ChapterIndex"))
    FOnChapterUnlocked OnChapterUnlocked;

    /**
     * 语音台词触发时广播（TriggerNode 触发语音事件）。
     * Payload: LineID — 语音台词的唯一标识符，AudioSystem 据此播放对应音频。
     *
     * Consumers: AudioSystem（定位并播放语音资源）
     * [S03 GDD §3.3] TriggerNode 语音触发事件
     */
    UPROPERTY(BlueprintAssignable, Category = "Narrative|Delegates",
        meta = (ToolTip = "TriggerNode 语音台词触发时广播，Payload: LineID"))
    FOnVoiceLineTrigger OnVoiceLineTrigger;

    // ─────────────────────────────────────────────────────────────────────────
    // S-044: S08 → S03 回调委托（NodeExecutor 绑定目标）
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * S08 对话播放完毕时广播（玩家确认或自动推进结束）。
     * Consumer: UNarrativeNodeExecutor（绑定 OnDialogueFinishedInternal）
     *
     * 广播方：S08 DialogueWidget
     * [S-044] DialogueNode 异步等待回调
     */
    UPROPERTY(BlueprintAssignable, Category = "Narrative|Delegates",
        meta = (ToolTip = "S08 对话播放完毕时广播，NodeExecutor 监听以推进节点链"))
    FOnDialogueFinished OnDialogueFinished;

    /**
     * S08 玩家做出选择时广播（携带 OptionID）。
     * Consumer: UNarrativeNodeExecutor（绑定 OnChoiceSelectedInternal）
     *
     * 广播方：S08 ChoiceWidget
     * [S-044] ChoiceNode 异步等待回调
     */
    UPROPERTY(BlueprintAssignable, Category = "Narrative|Delegates",
        meta = (ToolTip = "S08 玩家选择选项时广播，NodeExecutor 监听以处理分支跳转"))
    FOnChoiceSelected OnChoiceSelected;

    // ─────────────────────────────────────────────────────────────────────────
    // S-044: 叙事节点执行入口
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * 启动指定角色的指定章节（委托给 UNarrativeNodeExecutor）。
     *
     * 调用链: StartChapter → Executor→StartChapter(CharacterID, ChapterIndex)
     *         → DataLoader 加载章节数据 → AdvanceToNode(EntryNodeID)
     *
     * 若 IsNarrativeLocked() == true，请求被拒绝并记录 Warning 日志。
     *
     * @param CharacterID   角色唯一标识
     * @param ChapterIndex  章节索引（1-based）
     *
     * [ADR-007] NarrativeLocked 时拒绝启动
     * [S03 GDD §3] 章节执行入口
     */
    UFUNCTION(BlueprintCallable, Category = "Narrative|Execution",
        meta = (ToolTip = "启动指定角色章节；NarrativeLocked 时拒绝，由 NodeExecutor 执行"))
    void StartChapter(FName CharacterID, int32 ChapterIndex);

    /**
     * S02 AI 系统通知：目标 NPC 抵达叙事触发点（由 S02 广播的 FOnNarrativeTriggerReached 触发）。
     *
     * 接收到 TriggerID 后，Executor 负责定位对应节点并执行 AdvanceToNode。
     * 若 IsNarrativeLocked() == true，请求排队等候（TODO: 实现挂起队列）。
     *
     * @param TriggerID  触发点唯一标识（对应 FNarrativeTriggerConfig::TriggerID）
     *
     * [S03 GDD §6.4] S02 → S03 叙事触发点集成
     */
    UFUNCTION(BlueprintCallable, Category = "Narrative|Execution",
        meta = (ToolTip = "S02 AI 通知叙事触发点到达，Executor 推进对应节点"))
    void HandleNarrativeTriggerReached(FName TriggerID);

private:

    // ─────────────────────────────────────────────────────────────────────────
    // Internal State
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * NarrativeSystem 可调参数 DataAsset（在 Initialize() 中加载）。
     * 若资源加载失败，系统使用 CDO 硬编码默认值继续运行（降级模式）。
     *
     * [S03 GDD §7] Tuning Knobs via DataAsset
     */
    UPROPERTY()
    UNarrativeConfig* NarrativeConfig = nullptr;

    /**
     * JSON 叙事数据加载器（在 Initialize() 中创建）。
     * 负责从磁盘加载 nodes.json 并缓存解析结果，支持 PIE 热重载。
     *
     * [S-043] JSON 叙事数据加载
     */
    UPROPERTY()
    UNarrativeDataLoader* DataLoader = nullptr;

    /**
     * 叙事节点状态机执行引擎（在 Initialize() 中创建并绑定）。
     * 持有当前章节数据缓存和执行状态，驱动 Dialogue/Choice/Trigger 节点链。
     *
     * [S-044] 节点执行引擎
     */
    UPROPERTY()
    UNarrativeNodeExecutor* NodeExecutor = nullptr;

    /** [ADR-005] PostInit() 是否已被调用的守卫标志。 */
    bool bPostInitCalled = false;

    /** [ADR-007] 叙事锁定状态。true 时所有叙事推进请求被拒绝。 */
    bool bNarrativeLocked = false;

    // ─────────────────────────────────────────────────────────────────────────
    // Runtime State (从 SaveData 恢复 + 运行时更新)
    // ─────────────────────────────────────────────────────────────────────────

    /** 已访问节点 ID 集合。节点进入时立即更新，Run 失败不回滚。 [S03 GDD §5.1] */
    TSet<FName> SeenNodeIDs;

    /** 跨局持久旗标。仅章节成功结算后通过 CommitSessionFlags() 更新。 [S03 GDD §5.2] */
    TMap<FName, bool> PersistentFlags;

    /** 单局临时旗标。Run 结束时丢弃（失败）或合并（成功）。 [S03 GDD §5.3] */
    TMap<FName, bool> SessionFlags;

    /** 典范选择记录（NodeID → ChoiceID）。记录玩家在每个 ChoiceNode 的选择。 [S03 GDD §5] */
    TMap<FName, FName> CanonicalChoices;

    /** 角色关系状态（CharacterID → RelationshipTag）。 [S03 GDD §5] */
    TMap<FName, FName> CharacterRelationships;

    // ─────────────────────────────────────────────────────────────────────────
    // Private Helpers
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * 尝试加载 UNarrativeConfig DataAsset。
     * 按三级回退顺序查找：
     *   1. 项目配置指定路径
     *   2. NarrativeDataBasePath + "/DA_NarrativeConfig.uasset"（约定路径）
     *   3. CDO 硬编码默认值（降级模式）
     *
     * [ADR-005] DataAsset 加载回退策略
     */
    void LoadConfigAsset();

    /**
     * 初始化 UNarrativeDataLoader 实例。
     * 在 Initialize() 中调用，确保 DataLoader 在 PostInit 前就绪。
     *
     * [S-043] DataLoader 初始化
     */
    void InitDataLoader();

    /**
     * 初始化 UNarrativeNodeExecutor 实例，并绑定到 this。
     * 在 Initialize() 中调用（DataLoader 初始化之后）。
     *
     * [S-044] NodeExecutor 初始化
     */
    void InitNodeExecutor();

    /**
     * 内部辅助：查询单个标志名（不含 "|" 和 "!" 的原子标志）的当前值。
     *
     * 查询顺序：SessionFlags 优先，PersistentFlags 兜底；均不存在返回 false。
     *
     * @param FlagName  原子标志名（不含前缀/分隔符）
     * @return          标志当前值；不存在返回 false
     *
     * [S-045] 内部标志查询辅助（供 CheckPrerequisites 调用）
     */
    bool GetFlagInternal(FName FlagName) const;
};
