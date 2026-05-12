// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-042 — NarrativeSystem 模块骨架 + UNarrativeSubsystem
// File:  NarrativeSystem/Public/NarrativeConfig.h
//
// [S03 GDD §7 Tuning Knobs] 叙事系统所有可调参数通过此 DataAsset 配置
// [ADR-005] DataAsset 路径由 UNarrativeSubsystem::Initialize() 加载，
//           支持三级回退（ConfigPath → DefaultPath → CDO 硬编码默认值）
// [ADR-004] 配置值仅属于 NarrativeSystem 模块，不在 ObserverCore 中定义

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NarrativeConfig.generated.h"

/**
 * UNarrativeConfig — NarrativeSystem 可调参数 DataAsset
 *
 * Owner:   UNarrativeSubsystem（在 Initialize() 中加载）
 * Consumers: UNarrativeSubsystem（内部读取所有字段）
 *
 * 用法：在 Project Settings → Game → Narrative Config Asset 中指定资源路径，
 *       或将 DataAsset 实例放置于 NarrativeDataBasePath 下命名为 DA_NarrativeConfig。
 *
 * 所有字段均有 CDO 默认值，确保无资源时系统仍可启动（降级模式）。
 *
 * [S03 GDD §7] Tuning Knobs:
 *   MaxNodeChainDepth       : 防止无限循环的链深度上限
 *   DefaultAutoAdvanceDelay : DialogueNode 自动推进等待时间（秒）
 *   NarrativeDataBasePath   : 叙事 JSON 数据的 Content 基础路径
 */
UCLASS(BlueprintType, meta = (DisplayName = "Narrative Config"))
class NARRATIVESYSTEM_API UNarrativeConfig : public UDataAsset
{
    GENERATED_BODY()

public:

    // ─────────────────────────────────────────────────────────────────────────
    // Flow Control
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * 单次叙事链（StartNode → 递归 Next）允许的最大节点跳转深度。
     * 超出此深度时系统记录错误并强制结束当前链，防止无限循环。
     *
     * [S03 GDD §4.5] 安全守卫：MaxNodeChainDepth
     * 安全范围: [10, 200] — 低于 10 则正常故事线无法展开；超过 200 则帧时间风险上升。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow Control",
        meta = (ClampMin = "10", ClampMax = "200",
                ToolTip = "单次叙事链允许的最大节点跳转深度，防止无限循环 (default: 50)"))
    int32 MaxNodeChainDepth = 50;

    /**
     * DialogueNode 自动推进到下一节点前等待的默认时长（秒）。
     * 设为 -1 表示不自动推进（仅由外部调用 AdvanceDialogue() 推进）。
     *
     * [S03 GDD §3.1] DialogueNode 自动推进行为
     * 安全范围: [-1.0, 30.0] — -1.0 = 手动推进；0 = 立即跳过（用于测试）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow Control",
        meta = (ClampMin = "-1.0", ClampMax = "30.0",
                ToolTip = "DialogueNode 自动推进延迟（秒），-1 表示禁用自动推进 (default: 3.0)"))
    float DefaultAutoAdvanceDelay = 3.0f;

    /**
     * ChoiceNode 选项显示的最大时长（秒）。
     * 设为 -1 表示永不超时（等待玩家输入）。
     *
     * [S03 GDD §3.2] ChoiceNode 超时行为：超时时选择默认选项（index 0）
     * 安全范围: [-1.0, 120.0]
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow Control",
        meta = (ClampMin = "-1.0", ClampMax = "120.0",
                ToolTip = "ChoiceNode 选项显示超时（秒），-1 表示永不超时 (default: -1.0)"))
    float ChoiceDisplayDuration = -1.0f;

    // ─────────────────────────────────────────────────────────────────────────
    // Data Paths
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * Content 目录下叙事 JSON 数据文件的基础路径（不含尾部斜杠）。
     * 系统会在此路径下查找 nodes.json、flag-registry.json 等数据文件。
     *
     * [S03 GDD §4.1] 数据驱动架构：叙事数据存储于 JSON，运行时加载解析
     * 示例: "/Game/Data/Narrative/Prologue/nodes.json"
     *       → BasePath = "/Game/Data/Narrative"，子目录 = "Prologue"
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Data Paths",
        meta = (ToolTip = "叙事 JSON 数据的 Content 基础路径 (default: /Game/Data/Narrative/)"))
    FString NarrativeDataBasePath = TEXT("/Game/Data/Narrative/");

    /**
     * flag-registry.json 相对于 NarrativeDataBasePath 的文件名。
     * 旗标注册表定义了所有全局旗标的初始值与描述。
     *
     * [S03 GDD §4.2] Flag Registry 格式
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Data Paths",
        meta = (ToolTip = "旗标注册表文件名，相对于 NarrativeDataBasePath (default: flag-registry.json)"))
    FString FlagRegistryFileName = TEXT("flag-registry.json");

    // ─────────────────────────────────────────────────────────────────────────
    // Cache Limits
    // ─────────────────────────────────────────────────────────────────────────

    /**
     * SeenNodeIDs 内存缓存的最大条目数。
     * 超过此上限时，最旧的条目会被移出缓存（持久化数据不受影响）。
     *
     * [S03 GDD §7] MaxSeenNodeCacheSize Tuning Knob
     * 安全范围: [100, 10000]
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cache Limits",
        meta = (ClampMin = "100", ClampMax = "10000",
                ToolTip = "SeenNodeIDs 内存缓存上限 (default: 500)"))
    int32 MaxSeenNodeCacheSize = 500;

    /**
     * SessionFlags 内存缓存的最大条目数（单局临时旗标）。
     *
     * [S03 GDD §7] MaxSessionFlagCacheSize Tuning Knob
     * 安全范围: [50, 2000]
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cache Limits",
        meta = (ClampMin = "50", ClampMax = "2000",
                ToolTip = "SessionFlags 内存缓存上限（单局临时旗标）(default: 200)"))
    int32 MaxSessionFlagCacheSize = 200;
};
