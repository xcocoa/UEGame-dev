// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-051 — 对话界面（完整实现）
// File:  UIHUD/Public/Components/UDialoguePanelWidget.h
//
// UDialoguePanelWidget — 对话面板 Widget（DIALOGUE 状态显示）
// [GDD S08 Section 3.6] 对话面板显示规则
// 数据源: S03 OnDialogueStart → UIHUDManager::HandleDialogueStart → BeginDialogueNode
// 回调:   UIHUDManager.OnDialogueFinished → S03
//
// 打字机公式: CharsThisFrame = TypewriterCharsPerSecond × DeltaTime [GDD 4.2]
// 交互规则:
//   - 首次确认: 打字机未完成 → SkipTypewriterAnimation（不推进）
//   - 再次确认: 打字机已完成 → AdvanceToNextLine（推进或结束）
//   - 防抖: InputDebounceDurationMs [GDD EC-07]

#pragma once

#include "CoreMinimal.h"
#include "ObserverHUDWidget.h"
#include "UDialoguePanelWidget.generated.h"

// FDialogueEventData / FDialogueLine 定义在 NarrativeSystem 模块，
// Build.cs 规定 UIHUD 不得依赖 NarrativeSystem [AC-11]。
// 因此对话数据通过 UIHUDManager 解包后，以基础类型（FText、FString、float）
// 逐字段传入，不直接引用 NarrativeSystem 类型。

/**
 * FHUDDialogueLine
 *
 * UIHUDManager 从 S03 FDialogueLine 中提取的纯展示数据。
 * UIHUD 模块不依赖 NarrativeSystem，故在此定义镜像结构体 [AC-11, Build.cs]。
 *
 * UIHUDManager::HandleDialogueStart 负责将 FDialogueEventData.Lines 映射到此类型。
 */
USTRUCT(BlueprintType)
struct UIHUD_API FHUDDialogueLine
{
    GENERATED_BODY()

    /** 本地化显示文本（由 S03 FDialogueLine.DisplayText 映射）*/
    UPROPERTY(BlueprintReadOnly, Category = "UI|Dialogue")
    FText DisplayText;

    /** 说话者显示名称（由 S03 FDialogueLine.SpeakerID 映射，NARRATOR 显示为空或旁白标签）*/
    UPROPERTY(BlueprintReadOnly, Category = "UI|Dialogue")
    FString SpeakerID;

    /**
     * 自动推进时长（秒）。-1 = 等待玩家确认；>0 = 自动推进。
     * 来自 S03 FDialogueLine.Duration。
     */
    UPROPERTY(BlueprintReadOnly, Category = "UI|Dialogue")
    float Duration = -1.0f;
};

/**
 * UDialoguePanelWidget
 *
 * 对话面板，覆盖屏幕下方 25% 区域，背景半透明黑 (#00000080)。
 * 实现打字机效果逐字显示对话文字（RichTextBlock）。
 *
 * 激活条件: 屏幕状态 DIALOGUE [GDD EC-01: HUD 同时持续显示]。
 *
 * 数据驱动:
 *   UIHUDManager 收到 S03 OnDialogueStart 后调用 BeginDialogueLines()，
 *   传入已从 FDialogueEventData 解包的 TArray<FHUDDialogueLine>。
 *
 * 交互规则 [GDD 3.6]:
 *   1. 打字机进行中 + 按确认键 → SkipTypewriterAnimation（显示完整文字，不推进）
 *   2. 打字机已完成 + 按确认键 → AdvanceToNextLine（推进或触发 OnLastLineCompleted）
 *   3. Duration > 0 时，打字机完成后自动计时推进（或确认键提前跳过）
 *   4. 防抖间隔: Config.InputDebounceDurationMs [GDD EC-07]
 *
 * 设计约束 [TR-S08-002]:
 *   - 不持有叙事分支逻辑
 *   - 不直接引用 NarrativeSystem 类型（通过 FHUDDialogueLine 镜像结构体）
 */
UCLASS(BlueprintType, Blueprintable)
class UIHUD_API UDialoguePanelWidget : public UObserverHUDWidget
{
    GENERATED_BODY()

public:
    UDialoguePanelWidget(const FObjectInitializer& ObjectInitializer);

    // =========================================================
    // 外部数据推送接口（由 UIHUDManager 调用）
    // =========================================================

    /**
     * 开始显示对话行序列（主入口，S-051 新增）。
     * UIHUDManager 从 FDialogueEventData 解包后调用此接口。
     *
     * @param NodeID   对话节点 ID（S03 提供，仅用于 OnDialogueFinished 回调携带）
     * @param Lines    按顺序播放的台词列表
     * @param SpeakerDisplayName  首行说话者显示名称（为空则使用 Lines 中各行的 SpeakerID）
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Dialogue")
    void BeginDialogueLines(FName NodeID,
                            const TArray<FHUDDialogueLine>& Lines,
                            const FString& SpeakerDisplayName);

    /**
     * 旧接口兼容：仅传入 NodeID（骨架期接口保留）。
     * 完整实现请使用 BeginDialogueLines。
     *
     * @param NodeID  对话节点 ID（S03 提供）
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Dialogue")
    void BeginDialogueNode(FName NodeID);

    /**
     * 处理玩家确认键输入（统一入口）。
     * 内部根据打字机状态决定执行 Skip 还是 Advance。
     * 由 UIHUDManager 或 PlayerController 调用。
     *
     * [GDD EC-07] 防抖：InputDebounceDurationMs 内的重复调用被忽略。
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Dialogue")
    void HandleConfirmInput();

    /**
     * 强制立即完成打字机动画（不推进到下一条）。
     * [GDD 3.6] 打字机未完成时第一次按确认键触发。
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Dialogue")
    void SkipTypewriterAnimation();

    /**
     * 推进到下一条对话行（打字机已完成时按确认键触发）。
     * 若已是最后一行，调用 OnLastLineCompleted()。
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Dialogue")
    void AdvanceToNextLine();

    // =========================================================
    // 状态查询
    // =========================================================

    /** 打字机动画是否正在进行（true = 动画未完成）*/
    UFUNCTION(BlueprintCallable, Category = "UI|Dialogue")
    bool IsTypewriterRunning() const { return bTypewriterRunning; }

    /** 当前是否正在防抖冷却中 */
    UFUNCTION(BlueprintCallable, Category = "UI|Dialogue")
    bool IsInputDebouncing() const;

    /** 返回当前行索引（0-based）*/
    UFUNCTION(BlueprintCallable, Category = "UI|Dialogue")
    int32 GetCurrentLineIndex() const { return CurrentLineIndex; }

    /** 返回当前行总行数 */
    UFUNCTION(BlueprintCallable, Category = "UI|Dialogue")
    int32 GetTotalLineCount() const { return DialogueLines.Num(); }

    /** 返回当前显示的文本（截断到 CurrentDisplayedChars 的版本，供 RichTextBlock 绑定）*/
    UFUNCTION(BlueprintCallable, Category = "UI|Dialogue")
    FText GetCurrentDisplayText() const;

    /** 返回当前说话者 ID */
    UFUNCTION(BlueprintCallable, Category = "UI|Dialogue")
    FString GetCurrentSpeakerID() const;

protected:
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual void OnScreenStateEnter_Implementation(EScreenState NewState, EScreenState PrevState) override;
    virtual void OnScreenStateExit_Implementation(EScreenState OldState, EScreenState NextState) override;

    /**
     * 当最后一行对话显示完毕（打字机完成且用户推进）时调用。
     * C++ 实现通知 UIHUDManager 广播 OnDialogueFinished() [GDD 3.6]。
     * Blueprint 可重写以添加淡出动画。
     */
    UFUNCTION(BlueprintNativeEvent, Category = "UI|Dialogue")
    void OnLastLineCompleted();
    virtual void OnLastLineCompleted_Implementation();

    /**
     * 每次推进到新行时调用（供 Blueprint 播放行切换动画）。
     * @param NewLineIndex  新行的索引（0-based）
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "UI|Dialogue")
    void OnLineAdvanced(int32 NewLineIndex);

    /**
     * 打字机完成当前行时调用（供 Blueprint 显示"按键继续"提示符）。
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "UI|Dialogue")
    void OnTypewriterCompleted();

private:
    // =========================================================
    // 内部逻辑
    // =========================================================

    /** 开始播放当前行（重置打字机）*/
    void StartCurrentLine();

    /** 更新打字机累积器（NativeTick 内调用）*/
    void TickTypewriter(float DeltaTime);

    /** 更新自动推进计时（Duration > 0 时）*/
    void TickAutoProceed(float DeltaTime);

    // =========================================================
    // 运行时状态（仅存储显示数据，无游戏逻辑）
    // =========================================================

    /** 当前对话节点 ID（来自 S03，仅用于 OnDialogueFinished 回调携带）*/
    FName CurrentNodeID;

    /** 台词列表（由 UIHUDManager 推送，S08 仅展示）*/
    TArray<FHUDDialogueLine> DialogueLines;

    /** 当前显示的行索引（0-based）*/
    int32 CurrentLineIndex;

    /** 打字机字符推进小数累积器（跨帧保留精度）*/
    float TypewriterAccumulator;

    /** 当前行已显示的字符数（整数）*/
    int32 CurrentDisplayedChars;

    /** 当前行的全文字符数（Unicode 字符数）*/
    int32 TotalCharsInCurrentLine;

    /** 当前行的全文字符串（用于截断生成 GetCurrentDisplayText）*/
    FString CurrentLineFullText;

    /** 打字机是否正在运行（false = 完成或未开始）*/
    bool bTypewriterRunning;

    /** 上次确认键按下时间戳（GetWorld()->GetTimeSeconds()，用于防抖）*/
    float LastConfirmInputTime;

    /** 自动推进剩余等待时间（秒，仅 Duration > 0 时有效）*/
    float AutoProceedRemaining;

    /** 当前行是否处于自动推进等待中（打字机已完成，倒计时中）*/
    bool bAutoProceeding;
};
