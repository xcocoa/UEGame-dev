// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-049 — UIHUD 模块骨架 + 屏幕状态机
// File:  UIHUD/Public/Components/ULobbyMenuWidget.h
//
// ULobbyMenuWidget — 大厅菜单 Widget（LOBBY 状态显示）
// [GDD S08 Section 3.9] 大厅菜单布局与规则
// 数据源: S05 每次进入 LOBBY 宏状态时推送 FLobbyMenuData（全量刷新）
// 回调: UIHUDManager.OnRunStartCommand(CharacterID, ChapterIdx) → S05
//
// EC-08 防御: AvailableCharacters 为空 → 显示占位提示 + 最多重试 3 次
//
// 实现留白: 本文件为 S-049 骨架，完整实现在 S-053 中完成

#pragma once

#include "CoreMinimal.h"
#include "ObserverHUDWidget.h"
#include "Types/ObserverStructs.h"
#include "ULobbyMenuWidget.generated.h"

/**
 * ULobbyMenuWidget
 *
 * 大厅全屏菜单，包含角色列表（左 30%）与章节卡片列表（右 70%）。
 *
 * 激活条件: 屏幕状态 LOBBY。
 *
 * 数据刷新机制:
 *   - S05 推送 FLobbyMenuData → SetLobbyData() → 全量刷新 UI
 *   - AvailableCharacters 为空 → bLobbyDataPending=true，最多重试 3 次 [GDD EC-08]
 *
 * 章节状态视觉 [GDD 3.9]:
 *   - Locked:    半透明(60%) + 🔒 + 不可点击
 *   - Available: 正常颜色 + 可点击
 *   - Completed: 正常颜色 + ✓
 *   - Mastered:  金色 #FFD700 + ✓✓
 *
 * 焦点导航 [GDD 3.9]:
 *   - 左右方向键: 在角色列表与章节列表之间切换
 *   - 上下方向键: 在各自列表内移动
 *   - 确认键:     触发 RunStartCommand + 切换至 HUD_ACTIVE
 *
 * 设计约束 [TR-S08-002]: 不持有章节解锁判断逻辑，仅渲染 S05 推送的状态。
 */
UCLASS(BlueprintType, Blueprintable)
class UIHUD_API ULobbyMenuWidget : public UObserverHUDWidget
{
    GENERATED_BODY()

public:
    ULobbyMenuWidget(const FObjectInitializer& ObjectInitializer);

    // =========================================================
    // 外部数据推送接口（由 UIHUDManager 调用）
    // =========================================================

    /**
     * 设置大厅菜单数据并刷新显示。
     * 由 UIHUDManager 在收到 S05 LOBBY 宏状态 + FLobbyMenuData 时调用。
     *
     * @param MenuData  来自 S05 的大厅菜单数据
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Lobby")
    void SetLobbyData(const FLobbyMenuData& MenuData);

    // =========================================================
    // 焦点导航接口（由输入组件调用）
    // =========================================================

    /**
     * 在当前焦点列表中移动焦点。
     * @param Delta  +1 = 向下/右，-1 = 向上/左
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Lobby")
    void MoveFocus(int32 Delta);

    /**
     * 在角色列表和章节列表之间切换焦点区域。
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Lobby")
    void SwitchFocusPanel();

    /**
     * 确认当前焦点章节，发起运行。
     * 广播 OnRunStartCommand(CharacterID, ChapterIndex) 至 UIHUDManager。
     * 仅对 ChapterState != CS_Locked 的章节有效。
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Lobby")
    void ConfirmChapterSelection();

    // =========================================================
    // 状态查询
    // =========================================================

    /** 是否处于等待数据加载状态 [GDD EC-08] */
    UFUNCTION(BlueprintCallable, Category = "UI|Lobby")
    bool IsDataPending() const { return bLobbyDataPending; }

    /** 当前已选中的角色索引 */
    UFUNCTION(BlueprintCallable, Category = "UI|Lobby")
    int32 GetSelectedCharacterIndex() const { return SelectedCharacterIndex; }

    /** 当前已选中的章节索引 */
    UFUNCTION(BlueprintCallable, Category = "UI|Lobby")
    int32 GetSelectedChapterIndex() const { return SelectedChapterIndex; }

protected:
    virtual void OnScreenStateEnter_Implementation(EScreenState NewState, EScreenState PrevState) override;
    virtual void OnScreenStateExit_Implementation(EScreenState OldState, EScreenState NextState) override;

private:
    // =========================================================
    // 运行时状态
    // =========================================================

    /** 当前大厅菜单数据 */
    FLobbyMenuData CurrentMenuData;

    /** 是否处于等待数据加载状态 [GDD EC-08] */
    bool bLobbyDataPending;

    /** 焦点区域: true = 章节列表，false = 角色列表 */
    bool bFocusOnChapterList;

    /** 当前选中角色索引 */
    int32 SelectedCharacterIndex;

    /** 当前选中章节索引 */
    int32 SelectedChapterIndex;
};
