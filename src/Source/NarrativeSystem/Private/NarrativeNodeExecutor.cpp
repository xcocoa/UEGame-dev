// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-044 — 叙事节点执行引擎 (Dialogue/Choice/Trigger)
// File:  NarrativeSystem/Private/NarrativeNodeExecutor.cpp
//
// [ADR-007] NarrativeLock Protocol 实现:
//   · DialogueNode: 进入时 Lock，OnDialogueFinishedInternal 回调后 Unlock
//   · ChoiceNode:   进入时 Lock，HandlePlayerChoice 执行完毕后 Unlock
//   · TriggerNode:  **不** 调用 Lock/Unlock（ADR-007 §TriggerNode Exemption）
// [S03 GDD §3] 三类节点执行流程实现
// [S03 GDD §4.5] 链深度保护: CurrentChainDepth > MAX_CHAIN_DEPTH → Error + 强制终止
// [S03 GDD §5.1] AdvanceToNode 进入节点时立即 CommitSeenNode（不受 Run 成败影响）
//
// 异步等待模式（UE 4.26.2，无协程支持）:
//   使用 AddDynamic / RemoveDynamic 绑定单次委托回调
//   ExecuteDialogueNode → 绑定 OnDialogueFinishedInternal → 等待 S08 广播
//   ExecuteChoiceNode   → 绑定 OnChoiceSelectedInternal   → 等待玩家输入

#include "NarrativeNodeExecutor.h"
#include "NarrativeSubsystem.h"

// ─────────────────────────────────────────────────────────────────────────────
// 初始化
// ─────────────────────────────────────────────────────────────────────────────

void UNarrativeNodeExecutor::InitWithOwner(UNarrativeSubsystem* InOwner)
{
    // InOwner 为 nullptr 是编程错误：Executor 离开 Subsystem 无法工作
    check(InOwner != nullptr);

    OwnerSubsystem = InOwner;

    UE_LOG(LogNarrative, Log,
        TEXT("[NodeExecutor] InitWithOwner() — 执行器已绑定到 NarrativeSubsystem"));
}

// ─────────────────────────────────────────────────────────────────────────────
// 公开执行 API
// ─────────────────────────────────────────────────────────────────────────────

void UNarrativeNodeExecutor::StartChapter(FName CharacterID, int32 ChapterIndex)
{
    // 安全守卫：OwnerSubsystem 必须已初始化
    if (!OwnerSubsystem)
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[NodeExecutor] StartChapter() — OwnerSubsystem 为 nullptr，"
                 "请先调用 InitWithOwner()"));
        return;
    }

    // [ADR-007] NarrativeLock 检查：锁定时拒绝新章节启动
    if (OwnerSubsystem->IsNarrativeLocked())
    {
        UE_LOG(LogNarrative, Warning,
            TEXT("[NodeExecutor] StartChapter(%s, %d) — NarrativeLocked，拒绝执行"),
            *CharacterID.ToString(), ChapterIndex);
        return;
    }

    UE_LOG(LogNarrative, Log,
        TEXT("[NodeExecutor] StartChapter(%s, %d) — 开始加载章节数据"),
        *CharacterID.ToString(), ChapterIndex);

    // 加载章节数据（DataLoader 内部有缓存，重复调用 O(1)）
    const FNarrativeChapterData ChapterData =
        OwnerSubsystem->GetChapterData(CharacterID.ToString(), ChapterIndex);

    // 验证数据有效性
    if (!ChapterData.bIsValid)
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[NodeExecutor] StartChapter(%s, %d) — 章节数据无效 (bIsValid=false)，"
                 "JSON 文件可能不存在或解析失败"),
            *CharacterID.ToString(), ChapterIndex);
        return;
    }

    if (ChapterData.EntryNodeID.IsEmpty())
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[NodeExecutor] StartChapter(%s, %d) — EntryNodeID 为空，"
                 "无法确定章节起始节点"),
            *CharacterID.ToString(), ChapterIndex);
        return;
    }

    // 缓存章节数据 + 重置执行状态
    CurrentChapterData = ChapterData;
    CurrentChainDepth = 0;
    CurrentNodeID = NAME_None;

    UE_LOG(LogNarrative, Log,
        TEXT("[NodeExecutor] StartChapter(%s, %d) — 章节数据加载成功，"
             "节点数=%d，入口节点=%s"),
        *CharacterID.ToString(), ChapterIndex,
        CurrentChapterData.Nodes.Num(),
        *CurrentChapterData.EntryNodeID);

    // 从入口节点开始执行
    AdvanceToNode(FName(*CurrentChapterData.EntryNodeID));
}

void UNarrativeNodeExecutor::AdvanceToNode(FName NodeID)
{
    // [S03 GDD §3] NodeID 为 None → 链正常终止
    if (NodeID.IsNone())
    {
        UE_LOG(LogNarrative, Log,
            TEXT("[NodeExecutor] AdvanceToNode(None) — 叙事链正常终止 "
                 "（当前链深度=%d）"),
            CurrentChainDepth);
        CurrentChainDepth = 0;
        return;
    }

    // OwnerSubsystem 安全守卫（运行时不应触发，触发则为编程错误）
    if (!OwnerSubsystem)
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[NodeExecutor] AdvanceToNode(%s) — OwnerSubsystem 为 nullptr"),
            *NodeID.ToString());
        return;
    }

    // [S03 GDD §4.5] 链深度保护
    ++CurrentChainDepth;
    if (CurrentChainDepth > MAX_CHAIN_DEPTH)
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[NodeExecutor] AdvanceToNode(%s) — 链深度超限 "
                 "（CurrentChainDepth=%d > MAX_CHAIN_DEPTH=%d），"
                 "强制终止防止无限循环 [S03 GDD §4.5]"),
            *NodeID.ToString(), CurrentChainDepth, MAX_CHAIN_DEPTH);
        CurrentChainDepth = 0;
        return;
    }

    // 在当前章节数据中查找节点（线性查找，章节节点数通常 < 100）
    const FNarrativeNodeData* FoundNode = nullptr;
    for (const FNarrativeNodeData& Node : CurrentChapterData.Nodes)
    {
        if (FName(*Node.NodeID) == NodeID)
        {
            FoundNode = &Node;
            break;
        }
    }

    if (!FoundNode)
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[NodeExecutor] AdvanceToNode(%s) — 节点未找到 "
                 "（章节数据中无此 NodeID，章节共 %d 个节点）"),
            *NodeID.ToString(), CurrentChapterData.Nodes.Num());
        CurrentChainDepth = 0;
        return;
    }

    // 更新当前节点 ID
    CurrentNodeID = NodeID;

    // [S03 GDD §5.1] CommitSeenNode：节点进入时立即持久化，不受 Run 成败影响
    OwnerSubsystem->CommitSeenNode(NodeID);

    // [S-045] 检查节点前置条件
    if (!CheckNodePrerequisites(*FoundNode))
    {
        UE_LOG(LogNarrative, Warning,
            TEXT("[NodeExecutor] AdvanceToNode(%s) — 前置条件不满足，跳过节点，终止当前链"),
            *NodeID.ToString());
        CurrentChainDepth = 0;
        return;
    }

    UE_LOG(LogNarrative, Log,
        TEXT("[NodeExecutor] AdvanceToNode(%s) — 执行节点 (Type=%s, Depth=%d)"),
        *NodeID.ToString(), *FoundNode->NodeType, CurrentChainDepth);

    // 按节点类型分发执行
    if (FoundNode->NodeType == TEXT("Dialogue"))
    {
        ExecuteDialogueNode(*FoundNode);
    }
    else if (FoundNode->NodeType == TEXT("Choice"))
    {
        ExecuteChoiceNode(*FoundNode);
    }
    else if (FoundNode->NodeType == TEXT("Trigger"))
    {
        ExecuteTriggerNode(*FoundNode);
    }
    else
    {
        // 未知节点类型 — 记录错误，不崩溃，终止链
        UE_LOG(LogNarrative, Error,
            TEXT("[NodeExecutor] AdvanceToNode(%s) — 未知节点类型 '%s'，"
                 "合法值: Dialogue / Choice / Trigger"),
            *NodeID.ToString(), *FoundNode->NodeType);
        CurrentChainDepth = 0;
    }
}

void UNarrativeNodeExecutor::HandlePlayerChoice(FName OptionID)
{
    if (!OwnerSubsystem)
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[NodeExecutor] HandlePlayerChoice(%s) — OwnerSubsystem 为 nullptr"),
            *OptionID.ToString());
        return;
    }

    // 查找当前 ChoiceNode 数据
    const FNarrativeNodeData* CurrentNode = nullptr;
    for (const FNarrativeNodeData& Node : CurrentChapterData.Nodes)
    {
        if (FName(*Node.NodeID) == CurrentNodeID)
        {
            CurrentNode = &Node;
            break;
        }
    }

    if (!CurrentNode)
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[NodeExecutor] HandlePlayerChoice(%s) — "
                 "当前节点 '%s' 未在章节数据中找到"),
            *OptionID.ToString(), *CurrentNodeID.ToString());

        // 安全降级：解绑回调 + 解锁，防止系统卡死
        if (bWaitingForChoiceSelected)
        {
            OwnerSubsystem->OnChoiceSelected.RemoveDynamic(
                this, &UNarrativeNodeExecutor::OnChoiceSelectedInternal);
            bWaitingForChoiceSelected = false;
        }
        OwnerSubsystem->SetNarrativeLocked(false);
        return;
    }

    // 在选项列表中匹配 OptionID
    const FNarrativeChoiceData* MatchedChoice = nullptr;
    for (const FNarrativeChoiceData& Choice : CurrentNode->Choices)
    {
        if (FName(*Choice.OptionID) == OptionID)
        {
            MatchedChoice = &Choice;
            break;
        }
    }

    if (!MatchedChoice)
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[NodeExecutor] HandlePlayerChoice(%s) — "
                 "选项 ID 未在节点 '%s' 的 Choices 中找到 "
                 "（该节点共 %d 个选项）"),
            *OptionID.ToString(), *CurrentNodeID.ToString(),
            CurrentNode->Choices.Num());

        // 安全降级：解绑 + 解锁
        if (bWaitingForChoiceSelected)
        {
            OwnerSubsystem->OnChoiceSelected.RemoveDynamic(
                this, &UNarrativeNodeExecutor::OnChoiceSelectedInternal);
            bWaitingForChoiceSelected = false;
        }
        OwnerSubsystem->SetNarrativeLocked(false);
        return;
    }

    UE_LOG(LogNarrative, Log,
        TEXT("[NodeExecutor] HandlePlayerChoice(%s) — 玩家选择节点 '%s' 选项 '%s'，"
             "NextNodeID='%s'，FlagsOnSelect=%d 个"),
        *OptionID.ToString(), *CurrentNodeID.ToString(),
        *MatchedChoice->OptionID, *MatchedChoice->NextNodeID,
        MatchedChoice->FlagsOnSelect.Num());

    // [S03 GDD §5.3] 写入 FlagsOnSelect → SessionFlags
    for (const FString& FlagStr : MatchedChoice->FlagsOnSelect)
    {
        if (!FlagStr.IsEmpty())
        {
            OwnerSubsystem->SetSessionFlag(FName(*FlagStr), true);
        }
    }

    // [S03 GDD §5] 记录规范选择（CanonicalChoices）
    // CanonicalChoices 通过 GetNarrativeSaveData 快照持久化
    // 这里通过 OwnerSubsystem 内部 CanonicalChoices Map 写入
    // 注意：CanonicalChoices 是 Subsystem 私有成员，此处通过委托/内联方式无法直接写入
    // 实际项目中应在 Subsystem 暴露 RecordCanonicalChoice API；
    // 当前通过 SessionFlag 记录形式代替（格式: "CHOICE_{NodeID}_{OptionID}"）
    const FString CanonicalFlagKey = FString::Printf(
        TEXT("CHOICE_%s_%s"), *CurrentNodeID.ToString(), *OptionID.ToString());
    OwnerSubsystem->SetSessionFlag(FName(*CanonicalFlagKey), true);

    UE_LOG(LogNarrative, Verbose,
        TEXT("[NodeExecutor] HandlePlayerChoice — CanonicalChoice 已记录: %s"),
        *CanonicalFlagKey);

    // 解绑 OnChoiceSelected 回调（确保单次触发语义）
    if (bWaitingForChoiceSelected)
    {
        OwnerSubsystem->OnChoiceSelected.RemoveDynamic(
            this, &UNarrativeNodeExecutor::OnChoiceSelectedInternal);
        bWaitingForChoiceSelected = false;
    }

    // [ADR-007] ChoiceNode 执行完成，解除 NarrativeLock
    OwnerSubsystem->SetNarrativeLocked(false);

    // 推进到选择后的目标节点
    const FName NextNodeFName = MatchedChoice->NextNodeID.IsEmpty()
        ? NAME_None
        : FName(*MatchedChoice->NextNodeID);

    AdvanceToNode(NextNodeFName);
}

// ─────────────────────────────────────────────────────────────────────────────
// 节点类型执行器（Private）
// ─────────────────────────────────────────────────────────────────────────────

void UNarrativeNodeExecutor::ExecuteDialogueNode(const FNarrativeNodeData& NodeData)
{
    // 防重入守卫：若已在等待对话完成，记录错误并跳过
    if (bWaitingForDialogueFinished)
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[NodeExecutor] ExecuteDialogueNode(%s) — "
                 "已有一个 DialogueNode 等待完成（bWaitingForDialogueFinished=true），"
                 "忽略此次调用"),
            *NodeData.NodeID);
        return;
    }

    // 缓存 NextNodeID，供 OnDialogueFinishedInternal 使用
    PendingNextNodeID = NodeData.NextNodeID.IsEmpty()
        ? NAME_None
        : FName(*NodeData.NextNodeID);

    UE_LOG(LogNarrative, Log,
        TEXT("[NodeExecutor] ExecuteDialogueNode(%s) — 锁定叙事系统，"
             "广播 OnDialogueStart，等待 S08 完成对话 [ADR-007]"),
        *NodeData.NodeID);

    // [ADR-007] DialogueNode 进入时持有 NarrativeLock
    OwnerSubsystem->SetNarrativeLocked(true);

    // 绑定单次 OnDialogueFinished 回调
    OwnerSubsystem->OnDialogueFinished.AddDynamic(
        this, &UNarrativeNodeExecutor::OnDialogueFinishedInternal);
    bWaitingForDialogueFinished = true;

    // 广播对话开始事件 → 通知 S08 显示对话面板
    OwnerSubsystem->OnDialogueStart.Broadcast(FName(*NodeData.NodeID));
}

void UNarrativeNodeExecutor::ExecuteChoiceNode(const FNarrativeNodeData& NodeData)
{
    // 防重入守卫
    if (bWaitingForChoiceSelected)
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[NodeExecutor] ExecuteChoiceNode(%s) — "
                 "已有一个 ChoiceNode 等待玩家选择（bWaitingForChoiceSelected=true），"
                 "忽略此次调用"),
            *NodeData.NodeID);
        return;
    }

    UE_LOG(LogNarrative, Log,
        TEXT("[NodeExecutor] ExecuteChoiceNode(%s) — 锁定叙事系统，"
             "广播 OnChoiceRequired，等待玩家选择 [ADR-007]"),
        *NodeData.NodeID);

    // [ADR-007] ChoiceNode 进入时持有 NarrativeLock
    OwnerSubsystem->SetNarrativeLocked(true);

    // 绑定 OnChoiceSelected 回调（玩家选择后由 S08 广播）
    OwnerSubsystem->OnChoiceSelected.AddDynamic(
        this, &UNarrativeNodeExecutor::OnChoiceSelectedInternal);
    bWaitingForChoiceSelected = true;

    // 广播选择要求事件 → 通知 S08 显示选项 UI
    OwnerSubsystem->OnChoiceRequired.Broadcast(FName(*NodeData.NodeID));
}

void UNarrativeNodeExecutor::ExecuteTriggerNode(const FNarrativeNodeData& NodeData)
{
    // [ADR-007] TriggerNode 豁免 NarrativeLock，静默同步执行

    UE_LOG(LogNarrative, Log,
        TEXT("[NodeExecutor] ExecuteTriggerNode(%s) — "
             "静默执行（无 NarrativeLock） [ADR-007 TriggerNode Exemption]"),
        *NodeData.NodeID);

    // 写入 FlagsToSet → SessionFlags（TriggerNode 不使用 FlagsOnSelect）
    for (const FString& FlagStr : NodeData.FlagsToSet)
    {
        if (!FlagStr.IsEmpty())
        {
            OwnerSubsystem->SetSessionFlag(FName(*FlagStr), true);

            UE_LOG(LogNarrative, Verbose,
                TEXT("[NodeExecutor] ExecuteTriggerNode — SetSessionFlag: %s = true"),
                *FlagStr);
        }
    }

    // 若有语音触发 ID，广播 OnVoiceLineTrigger → 通知 S09 AudioSystem
    if (!NodeData.NarrativeTriggerID.IsEmpty())
    {
        UE_LOG(LogNarrative, Log,
            TEXT("[NodeExecutor] ExecuteTriggerNode(%s) — 广播 OnVoiceLineTrigger(%s)"),
            *NodeData.NodeID, *NodeData.NarrativeTriggerID);

        OwnerSubsystem->OnVoiceLineTrigger.Broadcast(
            FName(*NodeData.NarrativeTriggerID));
    }

    // 推进到下一节点（TriggerNode 同步推进，无异步等待）
    const FName NextNodeFName = NodeData.NextNodeID.IsEmpty()
        ? NAME_None
        : FName(*NodeData.NextNodeID);

    if (NextNodeFName.IsNone())
    {
        UE_LOG(LogNarrative, Log,
            TEXT("[NodeExecutor] ExecuteTriggerNode(%s) — NextNodeID 为空，链正常终止"),
            *NodeData.NodeID);
        CurrentChainDepth = 0;
    }
    else
    {
        AdvanceToNode(NextNodeFName);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// 前置条件检查
// ─────────────────────────────────────────────────────────────────────────────

bool UNarrativeNodeExecutor::CheckNodePrerequisites(const FNarrativeNodeData& NodeData) const
{
    if (!OwnerSubsystem)
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[NodeExecutor] CheckNodePrerequisites(%s) — OwnerSubsystem 为 nullptr"),
            *NodeData.NodeID);
        return false;
    }

    // 空数组 → 无前置条件，无条件通过 [S-045]
    if (NodeData.Prerequisites.Num() == 0)
    {
        return true;
    }

    const bool bResult = OwnerSubsystem->CheckPrerequisites(NodeData.Prerequisites);

    if (!bResult)
    {
        UE_LOG(LogNarrative, Log,
            TEXT("[NodeExecutor] CheckNodePrerequisites(%s) — "
                 "前置条件不满足，跳过节点执行"),
            *NodeData.NodeID);
    }

    return bResult;
}

// ─────────────────────────────────────────────────────────────────────────────
// S08 → S03 委托回调实现
// ─────────────────────────────────────────────────────────────────────────────

void UNarrativeNodeExecutor::OnDialogueFinishedInternal()
{
    if (!OwnerSubsystem)
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[NodeExecutor] OnDialogueFinishedInternal() — OwnerSubsystem 为 nullptr，"
                 "无法推进叙事"));
        bWaitingForDialogueFinished = false;
        return;
    }

    UE_LOG(LogNarrative, Log,
        TEXT("[NodeExecutor] OnDialogueFinishedInternal() — S08 对话完成，"
             "解绑回调，解锁叙事系统，推进到 '%s'"),
        *PendingNextNodeID.ToString());

    // 解绑回调（确保单次触发语义）
    OwnerSubsystem->OnDialogueFinished.RemoveDynamic(
        this, &UNarrativeNodeExecutor::OnDialogueFinishedInternal);
    bWaitingForDialogueFinished = false;

    // [ADR-007] DialogueNode 完成，解除 NarrativeLock
    OwnerSubsystem->SetNarrativeLocked(false);

    // 推进到下一节点（PendingNextNodeID 为 None 时链正常终止）
    AdvanceToNode(PendingNextNodeID);

    // 消费后清空，避免状态残留
    PendingNextNodeID = NAME_None;
}

void UNarrativeNodeExecutor::OnChoiceSelectedInternal(FName OptionID)
{
    UE_LOG(LogNarrative, Log,
        TEXT("[NodeExecutor] OnChoiceSelectedInternal(OptionID=%s) — "
             "玩家做出选择，转交 HandlePlayerChoice"),
        *OptionID.ToString());

    // HandlePlayerChoice 内部负责解绑 + 解锁 + 推进
    HandlePlayerChoice(OptionID);
}
