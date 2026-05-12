// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-043 — JSON 叙事数据加载
// File:  NarrativeSystem/Public/NarrativeDataLoader.h
//
// [S-043] UNarrativeDataLoader — JSON 叙事章节数据加载器
//
// 职责:
//   · 将 assets/data/narrative/characters/{CharacterID}/chapter-{N}/nodes.json
//     反序列化为 FNarrativeChapterData，供 NarrativeSubsystem 查询节点。
//   · 内存缓存：(CharacterID + ChapterIndex) → FNarrativeChapterData，避免重复 IO。
//   · 热重载（PIE）：ReloadAllData() 清空缓存并强制重新从磁盘读取所有已加载章节。
//   · 容错：JSON 解析失败时返回 bIsValid=false 的空结构体，记录 Error 日志，不崩溃。
//
// JSON 文件路径约定:
//   assets/data/narrative/characters/{CharacterID}/chapter-{N}/nodes.json
//   其中 {N} 为 1-based 章节索引（chapter-1、chapter-2 ...）。
//
// 使用示例:
//   UNarrativeDataLoader* Loader = NewObject<UNarrativeDataLoader>();
//   FNarrativeChapterData Data = Loader->LoadChapterData(TEXT("ALEXEI"), 1);
//   if (Data.bIsValid) { /* 使用 Data.Nodes */ }
//
// 热重载（PIE）:
//   // PIE 中修改 JSON 后调用:
//   Loader->ReloadAllData();

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "NarrativeTypes.h"
#include "NarrativeDataLoader.generated.h"

// ─────────────────────────────────────────────────────────────────────────────
// UNarrativeDataLoader
// ─────────────────────────────────────────────────────────────────────────────

/**
 * UNarrativeDataLoader — JSON 叙事章节数据加载与缓存管理器
 *
 * Owner:    UNarrativeSubsystem（在 Initialize() 中创建并持有）
 * Consumers: UNarrativeSubsystem（通过 LoadChapterData 按需加载章节）
 *
 * [S-043] JSON 路径约定:
 *   {ProjectContentDir}/../../assets/data/narrative/characters/{CharacterID}/chapter-{N}/nodes.json
 *
 * 缓存策略:
 *   · 首次请求某章节时从磁盘读取并解析，结果缓存在 ChapterCache。
 *   · 后续请求直接返回缓存，不重复 IO。
 *   · ReloadAllData() 清空缓存，所有后续请求重新从磁盘读取（PIE 热重载）。
 *
 * 错误处理规范:
 *   · 文件不存在：返回 bIsValid=false，UE_LOG Error 含文件路径。
 *   · JSON 解析失败：返回 bIsValid=false，UE_LOG Error 含文件路径 + 错误信息。
 *   · 必填字段缺失（node_id 为空等）：跳过该节点，继续解析其余节点，UE_LOG Warning。
 *   · 任何情况下均不调用 check() / ensure() 崩溃进程。
 */
UCLASS()
class NARRATIVESYSTEM_API UNarrativeDataLoader : public UObject
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────────
    // Core API
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * 加载指定角色的指定章节数据。
     *
     * 首次调用时从磁盘读取并解析 nodes.json，结果缓存至内存。
     * 后续相同参数的调用直接返回缓存（O(1)）。
     *
     * JSON 文件路径: assets/data/narrative/characters/{CharacterID}/chapter-{ChapterIndex}/nodes.json
     *
     * @param CharacterID    角色唯一标识（大小写敏感，对应目录名）
     * @param ChapterIndex   章节索引（1-based，对应 chapter-{N} 目录名）
     * @return               章节数据结构体；解析失败时 bIsValid=false
     *
     * [S-043] JSON 加载容错：解析失败不崩溃，仅记录 Error 日志
     */
    UFUNCTION(BlueprintCallable, Category = "Narrative|DataLoader",
        meta = (ToolTip = "加载指定角色章节的 JSON 数据；失败时返回 bIsValid=false"))
    FNarrativeChapterData LoadChapterData(const FString& CharacterID, int32 ChapterIndex);

    /**
     * 热重载：清空所有缓存，强制下次调用重新从磁盘读取。
     *
     * 主要用途：PIE 中修改 nodes.json 后立即生效，无需重启编辑器。
     * 注意：调用后，所有持有的 FNarrativeChapterData 引用均已失效（数据来自旧缓存）。
     *
     * [S-043] PIE 热重载支持
     */
    UFUNCTION(BlueprintCallable, Category = "Narrative|DataLoader",
        meta = (ToolTip = "热重载：清空缓存，下次请求重新从磁盘读取（PIE 用）"))
    void ReloadAllData();

    /**
     * 查询指定角色章节是否已缓存（无需触发 IO）。
     *
     * @param CharacterID    角色唯一标识
     * @param ChapterIndex   章节索引（1-based）
     * @return               true 表示缓存命中；false 表示未加载或已被热重载清空
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Narrative|DataLoader",
        meta = (ToolTip = "查询章节数据是否已缓存"))
    bool IsChapterCached(const FString& CharacterID, int32 ChapterIndex) const;

    /**
     * 获取当前缓存的章节总数（主要用于调试与测试）。
     *
     * @return 缓存条目数
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Narrative|DataLoader",
        meta = (ToolTip = "获取当前缓存的章节数"))
    int32 GetCachedChapterCount() const;

private:

    // ─────────────────────────────────────────────────────────────────────────
    // Internal Helpers
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * 构建 nodes.json 的绝对文件系统路径。
     *
     * 路径格式: {ProjectDir}/../../assets/data/narrative/characters/{CharacterID}/chapter-{N}/nodes.json
     * 其中 {ProjectDir} 为 FPaths::ProjectDir()（.uproject 所在目录）。
     *
     * @param CharacterID    角色唯一标识
     * @param ChapterIndex   章节索引（1-based）
     * @return               绝对路径字符串
     */
    FString BuildJsonFilePath(const FString& CharacterID, int32 ChapterIndex) const;

    /**
     * 从磁盘读取并解析指定路径的 nodes.json。
     * 解析失败时返回 bIsValid=false 的空结构体，记录 Error 日志，不抛出异常。
     *
     * @param FilePath       nodes.json 的绝对路径
     * @param CharacterID    调用方的角色 ID（用于日志上下文）
     * @param ChapterIndex   调用方的章节索引（用于日志上下文）
     * @return               解析结果；失败时 bIsValid=false
     */
    FNarrativeChapterData ParseJsonFile(const FString& FilePath,
                                        const FString& CharacterID,
                                        int32 ChapterIndex) const;

    /**
     * 从 JSON Object 解析单个 FNarrativeNodeData。
     *
     * @param NodeObject     单个节点的 JSON Object
     * @param OutNode        输出节点数据（解析失败时内容未定义）
     * @return               true = 解析成功且 NodeID 非空；false = 节点无效，应跳过
     */
    bool ParseSingleNode(const TSharedPtr<class FJsonObject>& NodeObject,
                         FNarrativeNodeData& OutNode) const;

    /**
     * 从 JSON Object 解析单个 FNarrativeChoiceData。
     *
     * @param ChoiceObject   单个选项的 JSON Object
     * @param OutChoice      输出选项数据
     * @return               true = 解析成功；false = 选项数据无效，应跳过
     */
    bool ParseSingleChoice(const TSharedPtr<class FJsonObject>& ChoiceObject,
                           FNarrativeChoiceData& OutChoice) const;

    /**
     * 生成章节缓存键（CharacterID + ChapterIndex 的组合键）。
     *
     * @param CharacterID    角色唯一标识
     * @param ChapterIndex   章节索引（1-based）
     * @return               唯一缓存键字符串（格式: "{CharacterID}_{ChapterIndex}"）
     */
    static FString MakeCacheKey(const FString& CharacterID, int32 ChapterIndex);

    // ─────────────────────────────────────────────────────────────────────────
    // State
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * 章节数据内存缓存。
     * Key:   MakeCacheKey(CharacterID, ChapterIndex)（格式: "{CharacterID}_{ChapterIndex}"）
     * Value: 解析完成的章节数据（包括 bIsValid=false 的失败结果，避免重复 IO 重试失败）
     *
     * [S-043] 缓存策略：首次加载后常驻内存；ReloadAllData() 清空后重新填充
     */
    TMap<FString, FNarrativeChapterData> ChapterCache;
};
