// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-049 — UIHUD 模块骨架 + 屏幕状态机
// File:  UIHUD/Private/Components/UChoicePanelWidget.cpp
//
// STUB 实现 — 所有函数为最小空实现，待 S-051 中填充。
// 本文件由脚手架生成，提供链接所需的最小 .cpp，不含业务逻辑。
// [GDD S08 Section 3.7] 选择界面完整实现见 S-051

#include "Components/UChoicePanelWidget.h"
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogChoicePanel, Log, All);

// ---------------------------------------------------------------------------
// 构造函数
// ---------------------------------------------------------------------------
UChoicePanelWidget::UChoicePanelWidget(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
    , CurrentNodeID(NAME_None)
    , FocusedOptionIndex(0)
    , VisibleOptionCount(0)
{
}

// ---------------------------------------------------------------------------
// 外部数据推送接口
// ---------------------------------------------------------------------------
void UChoicePanelWidget::ShowChoices(FName NodeID)
{
    // TODO: 查询 S03 获取 NodeID 对应的选项列表，渲染选项卡片
    CurrentNodeID = NodeID;
}

void UChoicePanelWidget::MoveFocus(int32 Delta)
{
    // TODO: 在 SelectableOptionIndices 中移动焦点，跳过不可选项
}

void UChoicePanelWidget::ConfirmSelection()
{
    // TODO: 验证当前焦点选项可选，广播 BroadcastChoiceSelected(OptionID)
    // TODO: EC-03 防御：VisibleOptionCount == 0 时广播 NAME_None + Warning
}

// ---------------------------------------------------------------------------
// 状态切换回调
// ---------------------------------------------------------------------------
void UChoicePanelWidget::OnScreenStateEnter_Implementation(EScreenState NewState, EScreenState PrevState)
{
    Super::OnScreenStateEnter_Implementation(NewState, PrevState);
    // TODO: CHOICE 状态进入时初始化焦点（FocusedOptionIndex = 0）
}

void UChoicePanelWidget::OnScreenStateExit_Implementation(EScreenState OldState, EScreenState NextState)
{
    Super::OnScreenStateExit_Implementation(OldState, NextState);
    // TODO: CHOICE 状态退出时清理选项列表
}
