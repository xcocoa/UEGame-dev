// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-049 — UIHUD 模块骨架 + 屏幕状态机
// File:  UIHUD/Public/Components/UChoicePanelWidget.h
//
// UChoicePanelWidget — 选择面板 Widget（CHOICE 状态显示）
// [GDD S08 Section 3.7] 选择界面显示规则
// 数据源: S03 OnChoiceRequired(FName NodeID)
// 回调: UIHUDManager.OnChoiceSelected(OptionID) → S03
// CHOICE 进入时锁定移动输入 → S07 [GDD 3.1, AC-8]
//
// 实现留白: 本文件为 S-049 骨架，完整实现在 S-051 中完成

#pragma once

#include "CoreMinimal.h"
#include "ObserverHUDWidget.h"
#include "UChoicePanelWidget.generated.h"

/**
 * UChoicePanelWidget
 *
 * 选择面板，覆盖屏幕下方 40% 区域（替换 DialoguePanel）。
 * 最多显示 4 个选项，支持键盘/手柄导航与鼠标操作。
 *
 * 激活条件: 屏幕状态 CHOICE。
 *
 * 选项状态 [GDD 3.7]:
 *   - bIsHiddenUntilFlag=true 且 RequiredFlags 未满足 → 完全不渲染
 *   - bIsHiddenUntilFlag=false 且 RequiredFlags 未满足 → 灰显不可选 (#888888)
 *   - RequiredFlags 全满足 → 白色可选 (#FFFFFF)
 *
 * 防止卡死 [GDD EC-03]:
 *   若可见选项数量为 0 → 立即回调 OnChoiceSelected(NAME_None) + Warning 日志。
 *
 * 设计约束 [TR-S08-002]: RequiredFlags 满足情况由 S03 在推送数据前已计算完毕，
 *   S08 仅根据收到的数据渲染，不自行查询叙事标记状态。
 */
UCLASS(BlueprintType, Blueprintable)
class UIHUD_API UChoicePanelWidget : public UObserverHUDWidget
{
    GENERATED_BODY()

public:
    UChoicePanelWidget(const FObjectInitializer& ObjectInitializer);

    // =========================================================
    // 外部数据推送接口（由 UIHUDManager 调用）
    // =========================================================

    /**
     * 显示选项列表。
     * 由 UIHUDManager 在收到 S03 OnChoiceRequired 时调用。
     *
     * @param NodeID  选择节点 ID（来自 S03）
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Choice")
    void ShowChoices(FName NodeID);

    /**
     * 移动选项焦点。
     * @param Delta  +1 = 向下，-1 = 向上（跳过不可选项）
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Choice")
    void MoveFocus(int32 Delta);

    /**
     * 确认当前焦点选项。
     * 若当前选项不可选，不执行任何操作。
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Choice")
    void ConfirmSelection();

    // =========================================================
    // 状态查询
    // =========================================================

    /** 返回当前焦点选项索引 */
    UFUNCTION(BlueprintCallable, Category = "UI|Choice")
    int32 GetFocusedOptionIndex() const { return FocusedOptionIndex; }

    /** 返回当前可见选项总数（含灰显，不含隐藏）*/
    UFUNCTION(BlueprintCallable, Category = "UI|Choice")
    int32 GetVisibleOptionCount() const { return VisibleOptionCount; }

protected:
    virtual void OnScreenStateEnter_Implementation(EScreenState NewState, EScreenState PrevState) override;
    virtual void OnScreenStateExit_Implementation(EScreenState OldState, EScreenState NextState) override;

private:
    // =========================================================
    // 运行时状态
    // =========================================================

    /** 当前选择节点 ID */
    FName CurrentNodeID;

    /** 当前焦点选项索引（在可见选项列表中）*/
    int32 FocusedOptionIndex;

    /** 可见选项总数（含灰显）*/
    int32 VisibleOptionCount;

    /** 可选（非灰显）选项的索引列表 */
    TArray<int32> SelectableOptionIndices;
};
