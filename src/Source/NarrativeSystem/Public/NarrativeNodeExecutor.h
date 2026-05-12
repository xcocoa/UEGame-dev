// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-044 — 叙事节点执行引擎 (Dialogue/Choice/Trigger)
// File:  NarrativeSystem/Public/NarrativeNodeExecutor.h
//
// [ADR-007] Narrative Lock Protocol:
//   DialogueNode / ChoiceNode 执行时持有 NarrativeLock：
//     进入节点 → SetNarrativeLocked(true) → 等待 S08 回调 → SetNarrativeLocked(false)
//   TriggerNode 执行时 **不** 调用 NarrativeLock（静默同步执行，ADR-007 明确豁免）
// [S03 GDD §3] 三类节点执行流程
// [S03 GDD §4.5] 链深度保护: MAX_CHAIN_DEPTH = 50，超限强制终止防无限循环
// [S03 GDD §5.1] AdvanceToNode 进入节点时立即调用 CommitSeenNode（不受 Run 成败影响）

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "NarrativeTypes.h"
#include "NarrativeNodeExecutor.generated.h"

// Forward declarations
class UNarrativeSubsystem;

/**
 * UNarrativeNodeExecutor — 叙事节点状态机执行引擎
 *
 * Owner:    UNarrativeSubsystem（在 Initialize() 中创建，作为 UPROPERTY 持有）
 * Consumers: UNarrativeSubsystem（调用 StartChapter / AdvanceToNode）
 *            S02 AI 系统（通过 Subsystem.HandleNarrativeTriggerReached → AdvanceToNode）
 *
 * 执行流 — StartChapter:
 *   StartChapter(CharacterID, ChapterIndex)
 *   → 检查 NarrativeLock → 加载章节数据 → 重置 ChainDepth
 *   → AdvanceToNode(EntryNodeID)
 *
 * 执行流 — AdvanceToNode:
 *   AdvanceToNode(NodeID)
 *   → 链深度检查（> MAX_CHAIN_DEPTH → Error + 终止）
 *   → 查找节点 → CommitSeenNode → CheckNodePrerequisites
 *   → 分发到 ExecuteDialogueNode / ExecuteChoiceNode / ExecuteTriggerNode
 *
 * DialogueNode 流:
 *   SetNarrativeLocked(true) → Broadcast OnDialogueStart(NodeID)
 *   → 绑定 OnDialogueFinished 单次回调 → 等待 S08 广播
 *   → 解绑 → SetNarrativeLocked(false) → AdvanceToNode(NextNodeID)
 *
 * ChoiceNode 流:
 *   SetNarrativeLocked(true) → Broadcast OnChoiceRequired(NodeID)
 *   → 绑定 OnChoiceSelected 单次回调 → 等待玩家选择
 *   → OnChoiceSelectedInternal → HandlePlayerChoice(OptionID)
 *     → 写 FlagsOnSelect → RecordCanonicalChoice → 解绑
 *     → SetNarrativeLocked(false) → AdvanceToNode(NextNodeID)
 *
 * TriggerNode 流（无 NarrativeLock）:
 *   写 FlagsToSet → SessionFlags
 *   → 若 NarrativeTriggerID 非空 → Broadcast OnVoiceLineTrigger
 *   → AdvanceToNode(NextNodeID)
 *
 * [ADR-007] TriggerNode 不调用 NarrativeLock（规则来源：ADR-007 §TriggerNode Exemption）
 */
UCLASS()
class NARRATIVESYSTEM_API UNarrativeNodeExecutor : public UObject
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────────
    // 链深度常量
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * 单次叙事链（StartNode → 递归 Next）允许的最大节点跳转深度。
     * 与 UNarrativeConfig::MaxNodeChainDepth 对应；
     * 此处为硬编码守卫，Config 可在 DataAsset 中覆盖运行时警告阈值。
     *
     * [S03 GDD §4.5] 链深度安全守卫
     */
    static constexpr int32 MAX_CHAIN_DEPTH = 50;

    // ─────────────────────────────────────────────────────────────────────────
    // 初始化
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * 绑定到所属 NarrativeSubsystem。
     * 必须在 UNarrativeSubsystem::Initialize() 内、任何执行方法之前调用。
     * 调用后 OwnerSubsystem 指针有效，执行器可访问 Subsystem 的所有公开 API。
     *
     * @param InOwner  拥有此执行器的 UNarrativeSubsystem 实例（不得为 nullptr）
     */
    void InitWithOwner(UNarrativeSubsystem* InOwner);

    // ─────────────────────────────────────────────────────────────────────────
    // 公开执行 API
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * 启动指定角色的指定章节，从章节入口节点开始执行节点链。
     *
     * 执行步骤:
     *   1. 检查 IsNarrativeLocked()（锁定时拒绝，记录 Warning 日志）
     *   2. 通过 OwnerSubsystem→DataLoader 加载章节数据
     *   3. 验证 bIsValid 和 EntryNodeID（任一失败则 Error 日志 + 返回）
     *   4. 重置 CurrentChainDepth = 0
     *   5. 缓存 CurrentChapterData
     *   6. 调用 AdvanceToNode(FName(EntryNodeID))
     *
     * @param CharacterID   角色唯一标识（FName，大小写敏感）
     * @param ChapterIndex  章节索引（1-based，与 GDD 章节编号一致）
     *
     * [ADR-007] NarrativeLocked 状态下不启动新章节
     * [S03 GDD §3] 章节入口节点驱动首帧执行
     */
    UFUNCTION(BlueprintCallable, Category = "Narrative|Executor",
        meta = (ToolTip = "启动指定章节；NarrativeLocked 时拒绝，数据无效时 Error 日志"))
    void StartChapter(FName CharacterID, int32 ChapterIndex);

    /**
     * 推进到指定节点，执行链深度检查后按节点类型分发执行。
     *
     * 执行步骤:
     *   1. NodeID 为 None → 正常终止（链结束），重置 ChainDepth
     *   2. ++CurrentChainDepth > MAX_CHAIN_DEPTH → Error 日志 + 强制终止
     *   3. 在 CurrentChapterData.Nodes 中查找 NodeID（线性查找）
     *   4. 更新 CurrentNodeID
     *   5. CommitSeenNode(NodeID) — 立即持久化 [S03 GDD §5.1]
     *   6. CheckNodePrerequisites — 不满足则 Warning 日志 + 终止链
     *   7. 按 NodeData.NodeType 分发到对应执行方法
     *
     * @param NodeID  目标节点 ID（None 表示链正常终止）
     *
     * [S03 GDD §5.1] CommitSeenNode 在节点进入时立即调用，无论后续执行结果
     * [S03 GDD §4.5] 链深度保护：超限强制终止 + Error 日志
     */
    UFUNCTION(BlueprintCallable, Category = "Narrative|Executor",
        meta = (ToolTip = "推进到指定节点；自动分发节点类型、执行链深度保护和前置条件检查"))
    void AdvanceToNode(FName NodeID);

    /**
     * 处理玩家的选项选择（由内部 OnChoiceSelectedInternal 回调触发）。
     *
     * 执行步骤:
     *   1. 查找 CurrentNodeID 对应的节点数据
     *   2. 在 Choices 中匹配 OptionID → FNarrativeChoiceData
     *   3. 遍历 FlagsOnSelect → SetSessionFlag（逐项写入 SessionFlags）
     *   4. RecordCanonicalChoice(CurrentNodeID, OptionID)
     *   5. RemoveDynamic OnChoiceSelected 回调
     *   6. SetNarrativeLocked(false)
     *   7. 若 NextNodeID 非空则 AdvanceToNode(NextNodeID)；否则 ChainDepth=0 终止
     *
     * @param OptionID  玩家选择的选项 ID（对应 FNarrativeChoiceData.OptionID）
     *
     * [ADR-007] ChoiceNode 解锁后立即恢复叙事推进
     * [S03 GDD §5] CanonicalChoices 记录规则：覆盖同节点的旧记录
     */
    UFUNCTION(BlueprintCallable, Category = "Narrative|Executor",
        meta = (ToolTip = "处理玩家选项选择；由 OnChoiceSelectedInternal 委托回调触发"))
    void HandlePlayerChoice(FName OptionID);

private:

    // ─────────────────────────────────────────────────────────────────────────
    // 节点类型执行器
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * 执行 DialogueNode（有对话文本的节点）。
     *
     * 流程:
     *   SetNarrativeLocked(true)
     *   → 记录 PendingNextNodeID = NodeData.NextNodeID
     *   → 绑定 OnDialogueFinishedInternal 到 OwnerSubsystem→OnDialogueFinished
     *   → bWaitingForDialogueFinished = true
     *   → Broadcast OnDialogueStart(NodeID) ← 通知 S08 显示对话
     *
     *   [异步等待 S08 广播 OnDialogueFinished]
     *
     *   OnDialogueFinishedInternal():
     *   → RemoveDynamic
     *   → bWaitingForDialogueFinished = false
     *   → SetNarrativeLocked(false)
     *   → AdvanceToNode(PendingNextNodeID)（若 PendingNextNodeID 非空）
     *
     * @param NodeData  当前 DialogueNode 数据
     *
     * [ADR-007] DialogueNode 持有 NarrativeLock 直到对话完成
     */
    void ExecuteDialogueNode(const FNarrativeNodeData& NodeData);

    /**
     * 执行 ChoiceNode（分叉选择节点）。
     *
     * 流程:
     *   SetNarrativeLocked(true)
     *   → 绑定 OnChoiceSelectedInternal 到 OwnerSubsystem→OnChoiceSelected
     *   → bWaitingForChoiceSelected = true
     *   → Broadcast OnChoiceRequired(NodeID) ← 通知 S08 显示选项 UI
     *
     *   [异步等待玩家通过 S08 广播 OnChoiceSelected(OptionID)]
     *
     *   OnChoiceSelectedInternal(FName OptionID):
     *   → RemoveDynamic（在 HandlePlayerChoice 内执行）
     *   → HandlePlayerChoice(OptionID)（写 Flags + 记录 Canonical + 解锁 + 推进）
     *
     * @param NodeData  当前 ChoiceNode 数据
     *
     * [ADR-007] ChoiceNode 持有 NarrativeLock 直到玩家做出选择
     */
    void ExecuteChoiceNode(const FNarrativeNodeData& NodeData);

    /**
     * 执行 TriggerNode（静默后台节点）。
     *
     * 流程（**无** NarrativeLock）:
     *   → 遍历 NodeData.FlagsToSet → SetSessionFlag(FlagName, true)
     *   → 若 NarrativeTriggerID 非空 → Broadcast OnVoiceLineTrigger(NarrativeTriggerID)
     *   → 若 NodeData.NextNodeID 非空 → AdvanceToNode(NextNodeID)
     *   → 否则 CurrentChainDepth = 0（链正常终止）
     *
     * @param NodeData  当前 TriggerNode 数据
     *
     * [ADR-007] TriggerNode 豁免 NarrativeLock（静默同步执行，不阻塞叙事流）
     */
    void ExecuteTriggerNode(const FNarrativeNodeData& NodeData);

    /**
     * 检查节点前置条件是否满足（委托给 OwnerSubsystem::CheckPrerequisites）。
     *
     * @param NodeData  待检查节点数据
     * @return          true = 前置条件满足，可执行；false = 不满足，AdvanceToNode 将终止当前链
     *
     * [S-045] CheckPrerequisites 布尔表达式求值：AND/OR/NOT
     */
    bool CheckNodePrerequisites(const FNarrativeNodeData& NodeData) const;

    // ─────────────────────────────────────────────────────────────────────────
    // S08 → S03 委托回调（UFUNCTION，AddDynamic 绑定目标）
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * OnDialogueFinished 委托回调（由 S08 广播后触发）。
     * 绑定方式: AddDynamic(this, &UNarrativeNodeExecutor::OnDialogueFinishedInternal)
     * 触发后立即 RemoveDynamic（确保单次触发语义）。
     *
     * [S03 GDD §3.1] DialogueNode 完成后推进到 NextNodeID
     */
    UFUNCTION()
    void OnDialogueFinishedInternal();

    /**
     * OnChoiceSelected 委托回调（由 S08 广播后触发）。
     * 绑定方式: AddDynamic(this, &UNarrativeNodeExecutor::OnChoiceSelectedInternal)
     * 触发后在 HandlePlayerChoice 内 RemoveDynamic（确保单次触发语义）。
     *
     * @param OptionID  玩家选择的选项 ID
     *
     * [S03 GDD §3.2] ChoiceNode 玩家选择后路由到对应分支
     */
    UFUNCTION()
    void OnChoiceSelectedInternal(FName OptionID);

    // ─────────────────────────────────────────────────────────────────────────
    // 内部状态
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * 拥有此执行器的 NarrativeSubsystem 反向引用。
     * 生命周期由 Subsystem 保证（Executor 的 Outer = Subsystem，GC 自动管理）。
     * 使用 UPROPERTY 防止悬空指针（GC 置 nullptr）。
     */
    UPROPERTY()
    UNarrativeSubsystem* OwnerSubsystem = nullptr;

    /**
     * 当前正在执行的章节数据缓存（StartChapter 时写入）。
     * AdvanceToNode 和 HandlePlayerChoice 均从此缓存查找节点数据。
     */
    FNarrativeChapterData CurrentChapterData;

    /**
     * 当前节点 ID（AdvanceToNode 进入时更新）。
     * HandlePlayerChoice 依赖此值在 CurrentChapterData 中定位当前节点。
     */
    FName CurrentNodeID = NAME_None;

    /**
     * 当前节点链的跳转深度计数器。
     * StartChapter 时重置为 0；AdvanceToNode 每次调用 +1；
     * 超过 MAX_CHAIN_DEPTH 时强制终止并重置为 0。
     *
     * [S03 GDD §4.5] 链深度安全守卫
     */
    int32 CurrentChainDepth = 0;

    /**
     * DialogueNode 执行后待推进的下一个节点 ID。
     * 在 ExecuteDialogueNode 中写入，在 OnDialogueFinishedInternal 中消费。
     */
    FName PendingNextNodeID = NAME_None;

    /**
     * 是否正在等待 S08 广播 OnDialogueFinished（防止重复绑定）。
     * true 期间不可启动新的 DialogueNode 等待。
     */
    bool bWaitingForDialogueFinished = false;

    /**
     * 是否正在等待玩家广播 OnChoiceSelected（防止重复绑定）。
     * true 期间不可启动新的 ChoiceNode 等待。
     */
    bool bWaitingForChoiceSelected = false;
};
