// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-042 — NarrativeSystem 模块骨架 + UNarrativeSubsystem
//        S-043 — JSON 叙事数据加载（UNarrativeDataLoader 集成）
//        S-045 — 两层标志系统（SessionFlags/PersistentFlags 完整实现）
// File:  NarrativeSystem/Private/NarrativeSubsystem.cpp
//
// [ADR-005] 双阶段初始化实现：Initialize()（配置+数据加载） + PostInit()（存档恢复）
// [ADR-007] Narrative Lock Protocol 实现
// [S03 GDD §3] 节点类型处理骨架（DialogueNode / ChoiceNode / TriggerNode）
// [S03 GDD §5] 旗标系统（SessionFlags / PersistentFlags / SeenNodeIDs）
//
// S-045 标志查询优先级:
//   SessionFlags 优先（单局临时，最新写入） → PersistentFlags 兜底（跨局持久）
//   两层均不存在 → 返回 false（标志不存在视为 false）
//
// S-045 CheckPrerequisites 表达式求值:
//   输入: TArray<FString> — 每个元素为一个 AND 子项
//   AND: 数组多元素，所有子项均为 true
//   OR:  单个元素内 "|" 分隔，任意一个原子标志为 true
//   NOT: 原子标志以 "!" 开头，取反

#include "NarrativeSubsystem.h"
#include "NarrativeConfig.h"
#include "NarrativeDataLoader.h"
#include "Engine/Engine.h"

// ─────────────────────────────────────────────────────────────────────────────
// Log Category
// ─────────────────────────────────────────────────────────────────────────────

DEFINE_LOG_CATEGORY(LogNarrative);

// ─────────────────────────────────────────────────────────────────────────────
// Internal Constants
// ─────────────────────────────────────────────────────────────────────────────

/** NarrativeConfig DataAsset 的约定内容路径（回退层级 2）。 */
static const FString kNarrativeConfigDefaultPath =
    TEXT("/Game/Data/Narrative/DA_NarrativeConfig.DA_NarrativeConfig");

// ─────────────────────────────────────────────────────────────────────────────
// UGameInstanceSubsystem Interface
// ─────────────────────────────────────────────────────────────────────────────

void UNarrativeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    UE_LOG(LogNarrative, Log, TEXT("[NarrativeSubsystem] Initialize() — begin"));

    // 加载 NarrativeConfig DataAsset（三级回退策略）[ADR-005]
    LoadConfigAsset();

    // 初始化 JSON 数据加载器 [S-043]
    InitDataLoader();

    UE_LOG(LogNarrative, Log, TEXT("[NarrativeSubsystem] Initialize() — complete"));
}

void UNarrativeSubsystem::Deinitialize()
{
    UE_LOG(LogNarrative, Log, TEXT("[NarrativeSubsystem] Deinitialize() — begin"));

    // 清理运行时缓存
    SeenNodeIDs.Empty();
    PersistentFlags.Empty();
    SessionFlags.Empty();
    CanonicalChoices.Empty();
    CharacterRelationships.Empty();

    NarrativeConfig = nullptr;
    DataLoader = nullptr;
    bPostInitCalled = false;
    bNarrativeLocked = false;

    UE_LOG(LogNarrative, Log, TEXT("[NarrativeSubsystem] Deinitialize() — complete"));

    Super::Deinitialize();
}

// ─────────────────────────────────────────────────────────────────────────────
// ADR-005: Two-Phase Init
// ─────────────────────────────────────────────────────────────────────────────

void UNarrativeSubsystem::PostInit(const FNarrativeSaveData& InSaveData)
{
    // [ADR-005] 确保 Initialize() 已完成（NarrativeConfig 已加载）
    check(!bPostInitCalled); // 防止重复调用
    bPostInitCalled = true;

    UE_LOG(LogNarrative, Log,
        TEXT("[NarrativeSubsystem] PostInit() — restoring save data: "
             "%d SeenNodes, %d PersistentFlags, %d CanonicalChoices"),
        InSaveData.SeenNodeIDs.Num(),
        InSaveData.PersistentFlags.Num(),
        InSaveData.CanonicalChoices.Num());

    // [S03 GDD §5.1] SeenNodeIDs — 节点进入时立即持久化，不受 Run 成败影响
    SeenNodeIDs = InSaveData.SeenNodeIDs;

    // [S03 GDD §5.2] PersistentFlags — 仅章节成功结算后更新
    PersistentFlags = InSaveData.PersistentFlags;

    // [S03 GDD §5] CanonicalChoices + CharacterRelationships
    CanonicalChoices = InSaveData.CanonicalChoices;
    CharacterRelationships = InSaveData.CharacterRelationships;

    // SessionFlags 不从存档恢复（单局临时数据）[S03 GDD §5.3]
    SessionFlags.Empty();

    UE_LOG(LogNarrative, Log, TEXT("[NarrativeSubsystem] PostInit() — complete"));
}

// ─────────────────────────────────────────────────────────────────────────────
// ADR-007: Narrative Lock Protocol
// ─────────────────────────────────────────────────────────────────────────────

bool UNarrativeSubsystem::IsNarrativeLocked() const
{
    return bNarrativeLocked;
}

void UNarrativeSubsystem::SetNarrativeLocked(bool bLocked)
{
    if (bNarrativeLocked == bLocked)
    {
        // 状态未变化，忽略（防止重复锁定/解锁日志刷屏）
        return;
    }

    bNarrativeLocked = bLocked;

    UE_LOG(LogNarrative, Log,
        TEXT("[NarrativeSubsystem] Narrative lock state changed: %s"),
        bNarrativeLocked ? TEXT("LOCKED") : TEXT("UNLOCKED"));

    // TODO (S-044): 若解锁时有挂起的叙事请求，恢复执行
}

// ─────────────────────────────────────────────────────────────────────────────
// State Accessors
// ─────────────────────────────────────────────────────────────────────────────

const TSet<FName>& UNarrativeSubsystem::GetSeenNodeIDs() const
{
    return SeenNodeIDs;
}

const TMap<FName, bool>& UNarrativeSubsystem::GetPersistentFlags() const
{
    return PersistentFlags;
}

const TMap<FName, bool>& UNarrativeSubsystem::GetSessionFlags() const
{
    return SessionFlags;
}

FNarrativeSaveData UNarrativeSubsystem::GetNarrativeSaveData() const
{
    FNarrativeSaveData SaveData;

    // 组装存档快照（仅持久化数据，不含 SessionFlags）
    SaveData.SeenNodeIDs = SeenNodeIDs;
    SaveData.PersistentFlags = PersistentFlags;
    SaveData.CanonicalChoices = CanonicalChoices;
    SaveData.CharacterRelationships = CharacterRelationships;
    // 注意：SessionFlags 不包含在快照中 [S03 GDD §5.3]

    return SaveData;
}

// ─────────────────────────────────────────────────────────────────────────────
// S-043: Data Loader Public API
// ─────────────────────────────────────────────────────────────────────────────

UNarrativeDataLoader* UNarrativeSubsystem::GetDataLoader() const
{
    return DataLoader;
}

FNarrativeChapterData UNarrativeSubsystem::GetChapterData(
    const FString& CharacterID, int32 ChapterIndex)
{
    if (!DataLoader)
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[NarrativeSubsystem] GetChapterData() 调用时 DataLoader 未初始化 "
                 "(CharacterID=%s, Chapter=%d)"),
            *CharacterID, ChapterIndex);
        return FNarrativeChapterData{};
    }

    return DataLoader->LoadChapterData(CharacterID, ChapterIndex);
}

void UNarrativeSubsystem::ReloadNarrativeData()
{
    if (!DataLoader)
    {
        UE_LOG(LogNarrative, Warning,
            TEXT("[NarrativeSubsystem] ReloadNarrativeData() — DataLoader 未初始化，跳过"));
        return;
    }

    DataLoader->ReloadAllData();
    UE_LOG(LogNarrative, Log,
        TEXT("[NarrativeSubsystem] ReloadNarrativeData() — 热重载完成"));
}

// ─────────────────────────────────────────────────────────────────────────────
// S-045: Two-Tier Flag System — Write API
// ─────────────────────────────────────────────────────────────────────────────

void UNarrativeSubsystem::SetSessionFlag(FName FlagName, bool bValue)
{
    if (FlagName.IsNone())
    {
        UE_LOG(LogNarrative, Warning,
            TEXT("[NarrativeSubsystem] SetSessionFlag() — FlagName 为空，跳过"));
        return;
    }

    SessionFlags.FindOrAdd(FlagName) = bValue;

    UE_LOG(LogNarrative, Verbose,
        TEXT("[NarrativeSubsystem] SessionFlag 设置: %s = %s"),
        *FlagName.ToString(), bValue ? TEXT("true") : TEXT("false"));
}

void UNarrativeSubsystem::SetPersistentFlag(FName FlagName, bool bValue)
{
    if (FlagName.IsNone())
    {
        UE_LOG(LogNarrative, Warning,
            TEXT("[NarrativeSubsystem] SetPersistentFlag() — FlagName 为空，跳过"));
        return;
    }

    PersistentFlags.FindOrAdd(FlagName) = bValue;

    UE_LOG(LogNarrative, Verbose,
        TEXT("[NarrativeSubsystem] PersistentFlag 设置: %s = %s"),
        *FlagName.ToString(), bValue ? TEXT("true") : TEXT("false"));
}

void UNarrativeSubsystem::MergeSessionToPersistent()
{
    if (SessionFlags.Num() == 0)
    {
        UE_LOG(LogNarrative, Log,
            TEXT("[NarrativeSubsystem] MergeSessionToPersistent() — SessionFlags 为空，无需合并"));
        return;
    }

    const int32 MergeCount = SessionFlags.Num();

    // SessionFlags 中的值覆盖 PersistentFlags 同名键
    for (const TPair<FName, bool>& Pair : SessionFlags)
    {
        PersistentFlags.FindOrAdd(Pair.Key) = Pair.Value;
    }

    // 合并后清空 SessionFlags（临时状态已提升为持久状态）
    SessionFlags.Empty();

    UE_LOG(LogNarrative, Log,
        TEXT("[NarrativeSubsystem] MergeSessionToPersistent() — 合并 %d 个标志，"
             "PersistentFlags 总计 %d 个"),
        MergeCount, PersistentFlags.Num());
}

void UNarrativeSubsystem::ClearSessionFlags()
{
    const int32 ClearedCount = SessionFlags.Num();
    SessionFlags.Empty();

    UE_LOG(LogNarrative, Log,
        TEXT("[NarrativeSubsystem] ClearSessionFlags() — 丢弃 %d 个临时标志 "
             "（SeenNodeIDs 不受影响）"),
        ClearedCount);
}

// ─────────────────────────────────────────────────────────────────────────────
// S-045: Two-Tier Flag System — Query API
// ─────────────────────────────────────────────────────────────────────────────

bool UNarrativeSubsystem::GetFlag(FName FlagName) const
{
    return GetFlagInternal(FlagName);
}

bool UNarrativeSubsystem::CheckPrerequisites(const TArray<FString>& Prerequisites) const
{
    // 空数组 = 无前置条件，无条件通过 [S-045]
    if (Prerequisites.Num() == 0)
    {
        return true;
    }

    // 遍历所有 AND 子项（数组多元素 AND 语义）
    for (const FString& AndItem : Prerequisites)
    {
        if (AndItem.IsEmpty())
        {
            // 空字符串子项视为无条件满足，继续检查后续子项
            continue;
        }

        // 单个 AND 子项内部以 "|" 分隔，实现 OR 语义
        TArray<FString> OrAtoms;
        AndItem.ParseIntoArray(OrAtoms, TEXT("|"), /*bCullEmpty=*/true);

        if (OrAtoms.Num() == 0)
        {
            // 解析后为空（全是分隔符），视为满足，继续
            continue;
        }

        // OR 求值：OrAtoms 中任意一个原子标志为 true 即满足此 AND 子项
        bool bOrResult = false;
        for (const FString& Atom : OrAtoms)
        {
            if (Atom.IsEmpty())
            {
                continue;
            }

            bool bAtomResult = false;

            if (Atom.StartsWith(TEXT("!")))
            {
                // NOT 语义：去掉 "!" 前缀，取反
                const FString ActualFlagStr = Atom.RightChop(1);
                if (ActualFlagStr.IsEmpty())
                {
                    // "!" 后无标志名，视为 false（NOT of nothing = false）
                    UE_LOG(LogNarrative, Warning,
                        TEXT("[NarrativeSubsystem] CheckPrerequisites — "
                             "'!' 后缺少标志名，视为 false"));
                    bAtomResult = false;
                }
                else
                {
                    const FName ActualFlagName(*ActualFlagStr);
                    bAtomResult = !GetFlagInternal(ActualFlagName);
                }
            }
            else
            {
                // 普通标志查询
                const FName FlagNameKey(*Atom);
                bAtomResult = GetFlagInternal(FlagNameKey);
            }

            if (bAtomResult)
            {
                bOrResult = true;
                break; // OR 短路：一个为 true 即可
            }
        }

        // 当前 AND 子项的 OR 结果为 false → 整个表达式为 false（AND 短路）
        if (!bOrResult)
        {
            return false;
        }
    }

    // 所有 AND 子项均满足
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// S-045: SeenNodeIDs Management
// ─────────────────────────────────────────────────────────────────────────────

void UNarrativeSubsystem::CommitSeenNode(FName NodeID)
{
    if (NodeID.IsNone())
    {
        UE_LOG(LogNarrative, Warning,
            TEXT("[NarrativeSubsystem] CommitSeenNode() — NodeID 为空，跳过"));
        return;
    }

    // 幂等性：已存在则不重复添加
    if (!SeenNodeIDs.Contains(NodeID))
    {
        SeenNodeIDs.Add(NodeID);

        UE_LOG(LogNarrative, Verbose,
            TEXT("[NarrativeSubsystem] CommitSeenNode: %s（总计 %d 个已见节点）"),
            *NodeID.ToString(), SeenNodeIDs.Num());
    }
}

bool UNarrativeSubsystem::IsNodeSeen(FName NodeID) const
{
    return SeenNodeIDs.Contains(NodeID);
}

// ─────────────────────────────────────────────────────────────────────────────
// Private Helpers
// ─────────────────────────────────────────────────────────────────────────────

void UNarrativeSubsystem::LoadConfigAsset()
{
    // 三级回退策略 [ADR-005]:
    //   1. 项目配置指定路径（TODO: 接入 Project Settings）
    //   2. 约定路径（kNarrativeConfigDefaultPath）
    //   3. CDO 硬编码默认值（降级模式）

    // 级别 2 — 尝试约定路径加载
    NarrativeConfig = Cast<UNarrativeConfig>(
        StaticLoadObject(UNarrativeConfig::StaticClass(), nullptr, *kNarrativeConfigDefaultPath));

    if (NarrativeConfig)
    {
        UE_LOG(LogNarrative, Log,
            TEXT("[NarrativeSubsystem] NarrativeConfig loaded from: %s"),
            *kNarrativeConfigDefaultPath);
        return;
    }

    // 级别 3 — 降级到 CDO 默认值
    UE_LOG(LogNarrative, Warning,
        TEXT("[NarrativeSubsystem] NarrativeConfig asset not found at '%s'. "
             "Using CDO defaults (MaxNodeChainDepth=%d, DefaultAutoAdvanceDelay=%.1f). "
             "Create DA_NarrativeConfig asset to customize values."),
        *kNarrativeConfigDefaultPath,
        GetDefault<UNarrativeConfig>()->MaxNodeChainDepth,
        GetDefault<UNarrativeConfig>()->DefaultAutoAdvanceDelay);

    // 显式置 nullptr 以明确"未加载资源"状态；调用处通过 GetDefault<UNarrativeConfig>() 访问 CDO
    NarrativeConfig = nullptr;
}

void UNarrativeSubsystem::InitDataLoader()
{
    // 使用 NewObject 创建 DataLoader，将 this 作为 Outer 以便 GC 管理
    DataLoader = NewObject<UNarrativeDataLoader>(this);

    if (!DataLoader)
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[NarrativeSubsystem] InitDataLoader() — 创建 UNarrativeDataLoader 失败"));
        return;
    }

    UE_LOG(LogNarrative, Log,
        TEXT("[NarrativeSubsystem] UNarrativeDataLoader 初始化完成"));
}

bool UNarrativeSubsystem::GetFlagInternal(FName FlagName) const
{
    // 查询顺序：SessionFlags 优先（最新写入） → PersistentFlags 兜底
    // 两层均不存在 → 返回 false [S-045]
    if (const bool* SessionVal = SessionFlags.Find(FlagName))
    {
        return *SessionVal;
    }

    if (const bool* PersistentVal = PersistentFlags.Find(FlagName))
    {
        return *PersistentVal;
    }

    // 标志不存在 → false
    return false;
}

// ============================================================
// S-044/S-045: 缺失函数 STUB 实现
// ============================================================

void UNarrativeSubsystem::StartChapter(FName CharacterID, int32 ChapterIndex)
{
    // TODO(S-044): 委托 NodeExecutor 开始章节叙事流
    // Executor->StartChapter(CharacterID, ChapterIndex)
}

void UNarrativeSubsystem::HandleNarrativeTriggerReached(FName TriggerID)
{
    // TODO(S-045): 处理叙事触发点到达事件
    // 查询当前章节数据，推进叙事节点
}

void UNarrativeSubsystem::InitNodeExecutor()
{
    // TODO(S-044): 创建并初始化节点执行器实例
}
