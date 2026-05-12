// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-049 — UIHUD 模块骨架 + 屏幕状态机
// File:  UIHUD/Private/Components/ULobbyMenuWidget.cpp
//
// STUB 实现 — 所有函数为最小空实现，待 S-053 中填充。
// 本文件由脚手架生成，提供链接所需的最小 .cpp，不含业务逻辑。
// [GDD S08 Section 3.9] 大厅菜单完整实现见 S-053
// EC-08 防御: AvailableCharacters 为空 → 显示占位 + 最多重试 3 次

#include "Components/ULobbyMenuWidget.h"
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogLobbyMenu, Log, All);

// ---------------------------------------------------------------------------
// 构造函数
// ---------------------------------------------------------------------------
ULobbyMenuWidget::ULobbyMenuWidget(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
    , bLobbyDataPending(false)
    , bFocusOnChapterList(false)
    , SelectedCharacterIndex(0)
    , SelectedChapterIndex(0)
{
}

// ---------------------------------------------------------------------------
// 外部数据推送接口
// ---------------------------------------------------------------------------
void ULobbyMenuWidget::SetLobbyData(const FLobbyMenuData& MenuData)
{
    // TODO: EC-08 防御：检查 MenuData.AvailableCharacters 是否为空
    // TODO: 全量刷新角色列表和章节卡片列表
    CurrentMenuData   = MenuData;
    bLobbyDataPending = false;
}

// ---------------------------------------------------------------------------
// 焦点导航接口
// ---------------------------------------------------------------------------
void ULobbyMenuWidget::MoveFocus(int32 Delta)
{
    // TODO: bFocusOnChapterList == true → 移动 SelectedChapterIndex
    // TODO: bFocusOnChapterList == false → 移动 SelectedCharacterIndex
}

void ULobbyMenuWidget::SwitchFocusPanel()
{
    // TODO: 在角色列表与章节列表之间切换焦点区域
    bFocusOnChapterList = !bFocusOnChapterList;
}

void ULobbyMenuWidget::ConfirmChapterSelection()
{
    // TODO: 检查选中章节 ChapterState != CS_Locked
    // TODO: 广播 RunStartCommand(CharacterID, ChapterIndex) 至 UIHUDManager
}

// ---------------------------------------------------------------------------
// 状态切换回调
// ---------------------------------------------------------------------------
void ULobbyMenuWidget::OnScreenStateEnter_Implementation(EScreenState NewState, EScreenState PrevState)
{
    Super::OnScreenStateEnter_Implementation(NewState, PrevState);
    // TODO: LOBBY 进入时刷新显示（防止数据在非 LOBBY 时已更新）
}

void ULobbyMenuWidget::OnScreenStateExit_Implementation(EScreenState OldState, EScreenState NextState)
{
    Super::OnScreenStateExit_Implementation(OldState, NextState);
    // TODO: LOBBY 退出时重置焦点状态
}
