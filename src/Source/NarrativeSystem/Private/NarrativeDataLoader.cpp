// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-043 — JSON 叙事数据加载
// File:  NarrativeSystem/Private/NarrativeDataLoader.cpp
//
// [S-043] UNarrativeDataLoader 实现
//
// JSON 解析策略:
//   · 使用 FJsonSerializer::Deserialize 手动映射，而非 FJsonObjectConverter::JsonObjectToUStruct，
//     因为节点数据中 FNarrativeChoiceData 嵌套数组需要逐层手动解析才能获得精确的错误信息。
//   · 每个必填字段（node_id）缺失时仅 Warning 并跳过该节点，不影响其余节点解析。
//   · JSON 格式错误（非法 JSON 字符串）时整个章节标记 bIsValid=false。
//
// 路径约定:
//   {FPaths::ProjectDir()}/../../assets/data/narrative/characters/{CharacterID}/chapter-{N}/nodes.json
//   PIE 模式下 ProjectDir 指向 .uproject 所在目录；打包后需按实际部署调整路径。

#include "NarrativeDataLoader.h"
#include "NarrativeSubsystem.h"      // LogNarrative
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

// ─────────────────────────────────────────────────────────────────────────────
// Public API
// ─────────────────────────────────────────────────────────────────────────────

FNarrativeChapterData UNarrativeDataLoader::LoadChapterData(
    const FString& CharacterID, int32 ChapterIndex)
{
    // Guard: 参数合法性（1-based 章节索引；CharacterID 非空）
    if (CharacterID.IsEmpty())
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[DataLoader] LoadChapterData() — CharacterID 为空，跳过加载"));
        return FNarrativeChapterData{};
    }
    if (ChapterIndex < 1)
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[DataLoader] LoadChapterData() — ChapterIndex=%d 非法（需 >= 1），CharacterID=%s"),
            ChapterIndex, *CharacterID);
        return FNarrativeChapterData{};
    }

    // 缓存命中：直接返回已解析数据（O(1)，避免重复 IO）
    const FString CacheKey = MakeCacheKey(CharacterID, ChapterIndex);
    if (const FNarrativeChapterData* Cached = ChapterCache.Find(CacheKey))
    {
        UE_LOG(LogNarrative, Verbose,
            TEXT("[DataLoader] 缓存命中: %s (Nodes=%d, Valid=%d)"),
            *CacheKey, Cached->Nodes.Num(), Cached->bIsValid ? 1 : 0);
        return *Cached;
    }

    // 缓存未命中：从磁盘加载并解析
    const FString FilePath = BuildJsonFilePath(CharacterID, ChapterIndex);
    UE_LOG(LogNarrative, Log,
        TEXT("[DataLoader] 加载章节数据: %s"), *FilePath);

    FNarrativeChapterData ChapterData = ParseJsonFile(FilePath, CharacterID, ChapterIndex);

    // 无论解析成功与否，均写入缓存（避免重复 IO 重试同一失败文件）
    ChapterCache.Add(CacheKey, ChapterData);

    if (ChapterData.bIsValid)
    {
        UE_LOG(LogNarrative, Log,
            TEXT("[DataLoader] 章节加载成功: CharacterID=%s Chapter=%d "
                 "Nodes=%d EntryNode=%s"),
            *CharacterID, ChapterIndex,
            ChapterData.Nodes.Num(), *ChapterData.EntryNodeID);
    }

    return ChapterData;
}

void UNarrativeDataLoader::ReloadAllData()
{
    const int32 PrevCount = ChapterCache.Num();
    ChapterCache.Empty();

    UE_LOG(LogNarrative, Log,
        TEXT("[DataLoader] ReloadAllData() — 清空 %d 条缓存，下次请求将重新从磁盘读取"),
        PrevCount);
}

bool UNarrativeDataLoader::IsChapterCached(const FString& CharacterID, int32 ChapterIndex) const
{
    return ChapterCache.Contains(MakeCacheKey(CharacterID, ChapterIndex));
}

int32 UNarrativeDataLoader::GetCachedChapterCount() const
{
    return ChapterCache.Num();
}

// ─────────────────────────────────────────────────────────────────────────────
// Private Helpers
// ─────────────────────────────────────────────────────────────────────────────

FString UNarrativeDataLoader::BuildJsonFilePath(
    const FString& CharacterID, int32 ChapterIndex) const
{
    // 路径: {ProjectDir}/../../assets/data/narrative/characters/{CharacterID}/chapter-{N}/nodes.json
    // FPaths::ProjectDir() 返回以 "/" 结尾的路径（含 .uproject 所在目录）
    const FString ProjectDir = FPaths::ProjectDir();
    const FString RelativePath = FString::Printf(
        TEXT("../../assets/data/narrative/characters/%s/chapter-%d/nodes.json"),
        *CharacterID, ChapterIndex);

    return FPaths::ConvertRelativePathToFull(ProjectDir / RelativePath);
}

FNarrativeChapterData UNarrativeDataLoader::ParseJsonFile(
    const FString& FilePath,
    const FString& CharacterID,
    int32 ChapterIndex) const
{
    FNarrativeChapterData Result;
    Result.ChapterIndex = ChapterIndex;

    // Step 1: 读取文件内容
    FString JsonContent;
    if (!FFileHelper::LoadFileToString(JsonContent, *FilePath))
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[DataLoader] JSON 文件不存在或无法读取: %s "
                 "(CharacterID=%s, Chapter=%d)"),
            *FilePath, *CharacterID, ChapterIndex);
        // bIsValid 保持 false，直接返回
        return Result;
    }

    // Step 2: 反序列化为 JSON 对象树
    TSharedPtr<FJsonObject> RootObject;
    const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonContent);
    if (!FJsonSerializer::Deserialize(Reader, RootObject) || !RootObject.IsValid())
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[DataLoader] JSON 解析失败（格式错误）: %s "
                 "(CharacterID=%s, Chapter=%d)"),
            *FilePath, *CharacterID, ChapterIndex);
        return Result;
    }

    // Step 3: 解析根字段 chapter_index
    int32 ParsedChapterIndex = 0;
    if (RootObject->TryGetNumberField(TEXT("chapter_index"), ParsedChapterIndex))
    {
        Result.ChapterIndex = ParsedChapterIndex;
    }
    else
    {
        UE_LOG(LogNarrative, Warning,
            TEXT("[DataLoader] 'chapter_index' 字段缺失，使用调用方传入值 %d: %s"),
            ChapterIndex, *FilePath);
        Result.ChapterIndex = ChapterIndex;
    }

    // Step 4: 解析 entry_node_id
    FString EntryNodeID;
    if (RootObject->TryGetStringField(TEXT("entry_node_id"), EntryNodeID))
    {
        Result.EntryNodeID = EntryNodeID;
    }
    else
    {
        UE_LOG(LogNarrative, Warning,
            TEXT("[DataLoader] 'entry_node_id' 字段缺失: %s"), *FilePath);
    }

    // Step 5: 解析 nodes 数组
    const TArray<TSharedPtr<FJsonValue>>* NodesArray = nullptr;
    if (!RootObject->TryGetArrayField(TEXT("nodes"), NodesArray) || !NodesArray)
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[DataLoader] 'nodes' 数组字段缺失或类型错误: %s "
                 "(CharacterID=%s, Chapter=%d)"),
            *FilePath, *CharacterID, ChapterIndex);
        return Result;
    }

    int32 SkippedNodeCount = 0;
    for (int32 i = 0; i < NodesArray->Num(); ++i)
    {
        const TSharedPtr<FJsonValue>& NodeValue = (*NodesArray)[i];
        if (!NodeValue.IsValid() || NodeValue->Type != EJson::Object)
        {
            UE_LOG(LogNarrative, Warning,
                TEXT("[DataLoader] nodes[%d] 不是 JSON Object，跳过: %s"), i, *FilePath);
            ++SkippedNodeCount;
            continue;
        }

        const TSharedPtr<FJsonObject> NodeObject = NodeValue->AsObject();
        FNarrativeNodeData NodeData;

        if (ParseSingleNode(NodeObject, NodeData))
        {
            Result.Nodes.Add(MoveTemp(NodeData));
        }
        else
        {
            UE_LOG(LogNarrative, Warning,
                TEXT("[DataLoader] nodes[%d] 解析失败（NodeID 为空或字段无效），跳过: %s"),
                i, *FilePath);
            ++SkippedNodeCount;
        }
    }

    if (SkippedNodeCount > 0)
    {
        UE_LOG(LogNarrative, Warning,
            TEXT("[DataLoader] 章节加载完成但跳过了 %d 个无效节点: %s"),
            SkippedNodeCount, *FilePath);
    }

    // 至少有一个有效节点且 EntryNodeID 非空才认为有效
    // 注意：允许 EntryNodeID 为空（某些章节可能依赖外部触发而非固定入口）
    Result.bIsValid = (Result.Nodes.Num() > 0);

    return Result;
}

bool UNarrativeDataLoader::ParseSingleNode(
    const TSharedPtr<FJsonObject>& NodeObject,
    FNarrativeNodeData& OutNode) const
{
    if (!NodeObject.IsValid())
    {
        return false;
    }

    // 必填字段: node_id
    FString NodeID;
    if (!NodeObject->TryGetStringField(TEXT("node_id"), NodeID) || NodeID.IsEmpty())
    {
        UE_LOG(LogNarrative, Warning,
            TEXT("[DataLoader] 节点缺少 'node_id' 字段，跳过"));
        return false;
    }
    OutNode.NodeID = NodeID;

    // 必填字段: node_type
    FString NodeType;
    if (!NodeObject->TryGetStringField(TEXT("node_type"), NodeType) || NodeType.IsEmpty())
    {
        UE_LOG(LogNarrative, Warning,
            TEXT("[DataLoader] 节点 '%s' 缺少 'node_type' 字段，跳过"), *NodeID);
        return false;
    }
    // 校验合法值
    if (NodeType != TEXT("Dialogue") &&
        NodeType != TEXT("Choice")   &&
        NodeType != TEXT("Trigger"))
    {
        UE_LOG(LogNarrative, Error,
            TEXT("[DataLoader] 节点 '%s' 的 node_type='%s' 非法（合法值: Dialogue/Choice/Trigger），跳过"),
            *NodeID, *NodeType);
        return false;
    }
    OutNode.NodeType = NodeType;

    // 可选字段: speaker_id
    FString SpeakerID;
    NodeObject->TryGetStringField(TEXT("speaker_id"), SpeakerID);
    OutNode.SpeakerID = SpeakerID;

    // 可选字段: dialogue_text
    FString DialogueText;
    NodeObject->TryGetStringField(TEXT("dialogue_text"), DialogueText);
    OutNode.DialogueText = DialogueText;

    // 可选字段: next_node_id
    FString NextNodeID;
    NodeObject->TryGetStringField(TEXT("next_node_id"), NextNodeID);
    OutNode.NextNodeID = NextNodeID;

    // 可选字段: narrative_trigger_id
    FString TriggerID;
    NodeObject->TryGetStringField(TEXT("narrative_trigger_id"), TriggerID);
    OutNode.NarrativeTriggerID = TriggerID;

    // 可选字段: prerequisites（字符串数组）
    const TArray<TSharedPtr<FJsonValue>>* PrereqArray = nullptr;
    if (NodeObject->TryGetArrayField(TEXT("prerequisites"), PrereqArray) && PrereqArray)
    {
        for (const TSharedPtr<FJsonValue>& PrereqVal : *PrereqArray)
        {
            if (PrereqVal.IsValid() && PrereqVal->Type == EJson::String)
            {
                const FString Prereq = PrereqVal->AsString();
                if (!Prereq.IsEmpty())
                {
                    OutNode.Prerequisites.Add(Prereq);
                }
            }
        }
    }

    // 可选字段: choices（仅 Choice 节点使用）
    const TArray<TSharedPtr<FJsonValue>>* ChoicesArray = nullptr;
    if (NodeObject->TryGetArrayField(TEXT("choices"), ChoicesArray) && ChoicesArray)
    {
        for (int32 ci = 0; ci < ChoicesArray->Num(); ++ci)
        {
            const TSharedPtr<FJsonValue>& ChoiceVal = (*ChoicesArray)[ci];
            if (!ChoiceVal.IsValid() || ChoiceVal->Type != EJson::Object)
            {
                UE_LOG(LogNarrative, Warning,
                    TEXT("[DataLoader] 节点 '%s' choices[%d] 不是 JSON Object，跳过"),
                    *NodeID, ci);
                continue;
            }

            FNarrativeChoiceData ChoiceData;
            if (ParseSingleChoice(ChoiceVal->AsObject(), ChoiceData))
            {
                OutNode.Choices.Add(MoveTemp(ChoiceData));
            }
        }
    }

    return true;
}

bool UNarrativeDataLoader::ParseSingleChoice(
    const TSharedPtr<FJsonObject>& ChoiceObject,
    FNarrativeChoiceData& OutChoice) const
{
    if (!ChoiceObject.IsValid())
    {
        return false;
    }

    // 可选字段: choice_text
    FString ChoiceText;
    ChoiceObject->TryGetStringField(TEXT("choice_text"), ChoiceText);
    OutChoice.ChoiceText = ChoiceText;

    // 可选字段: next_node_id
    FString NextNodeID;
    ChoiceObject->TryGetStringField(TEXT("next_node_id"), NextNodeID);
    OutChoice.NextNodeID = NextNodeID;

    // 可选字段: prerequisites（字符串数组）
    const TArray<TSharedPtr<FJsonValue>>* PrereqArray = nullptr;
    if (ChoiceObject->TryGetArrayField(TEXT("prerequisites"), PrereqArray) && PrereqArray)
    {
        for (const TSharedPtr<FJsonValue>& Val : *PrereqArray)
        {
            if (Val.IsValid() && Val->Type == EJson::String)
            {
                const FString Prereq = Val->AsString();
                if (!Prereq.IsEmpty())
                {
                    OutChoice.Prerequisites.Add(Prereq);
                }
            }
        }
    }

    // 可选字段: flags_on_select（字符串数组）
    const TArray<TSharedPtr<FJsonValue>>* FlagsArray = nullptr;
    if (ChoiceObject->TryGetArrayField(TEXT("flags_on_select"), FlagsArray) && FlagsArray)
    {
        for (const TSharedPtr<FJsonValue>& Val : *FlagsArray)
        {
            if (Val.IsValid() && Val->Type == EJson::String)
            {
                const FString Flag = Val->AsString();
                if (!Flag.IsEmpty())
                {
                    OutChoice.FlagsOnSelect.Add(Flag);
                }
            }
        }
    }

    // 选项只要是有效 Object 就认为有效（choice_text 允许为空）
    return true;
}

FString UNarrativeDataLoader::MakeCacheKey(const FString& CharacterID, int32 ChapterIndex)
{
    return FString::Printf(TEXT("%s_%d"), *CharacterID, ChapterIndex);
}
