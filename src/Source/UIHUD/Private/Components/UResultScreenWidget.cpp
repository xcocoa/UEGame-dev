// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-049 — UIHUD 模块骨架 + 屏幕状态机
// File:  UIHUD/Private/Components/UResultScreenWidget.cpp
//
// STUB 实现 — 所有函数为最小空实现，待 S-052 中填充。
// 本文件由脚手架生成，提供链接所需的最小 .cpp，不含业务逻辑。
// [GDD S08 Section 3.8] 任务结算界面完整实现见 S-052
// EC-04: AutoSkip 倒计时中途收到新解锁 → 重置倒计时
// EC-06: UnlockedItems 为空 → 跳过步骤 6，直接进入步骤 7

#include "Components/UResultScreenWidget.h"
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogResultScreen, Log, All);

// ---------------------------------------------------------------------------
// 构造函数
// ---------------------------------------------------------------------------
UResultScreenWidget::UResultScreenWidget(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
    , bAllUnlocksPresented(false)
    , bAutoSkipRunning(false)
    , AutoSkipRemaining(0.0f)
    , PresentationPhase(0)
{
}

// ---------------------------------------------------------------------------
// 外部数据推送接口
// ---------------------------------------------------------------------------
void UResultScreenWidget::BeginResultPresentation(const FMissionResultDisplayData& ResultData)
{
    // TODO: 存储结算数据，启动展示序列（淡入 → 评级动画 → 分数明细 → OnResultScreenReady）
    CurrentResultData    = ResultData;
    PresentationPhase    = 0;
    bAllUnlocksPresented = false;
}

void UResultScreenWidget::AddUnlockNotification(const FUnlockData& Data)
{
    // TODO: 加入 PendingUnlockNotifications 队列
    // TODO: EC-04：若 bAutoSkipRunning == true，重置 AutoSkipRemaining
    PendingUnlockNotifications.Add(Data);

    if (bAutoSkipRunning)
    {
        // AutoSkip 倒计时重置（待 S-052 填充具体时长）
        AutoSkipRemaining = 0.0f;
    }
}

void UResultScreenWidget::OnContinueButtonClicked()
{
    // TODO: 调用 GetUIHUDManager()->BroadcastResultDismissed()
    // TODO: 切换至 LOBBY 状态
    bAutoSkipRunning = false;
}

// ---------------------------------------------------------------------------
// UUserWidget 生命周期
// ---------------------------------------------------------------------------
void UResultScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // TODO: AutoSkip 倒计时逻辑
    // TODO: 展示序列阶段推进（PresentationPhase）
    if (bAutoSkipRunning && AutoSkipRemaining > 0.0f)
    {
        AutoSkipRemaining -= InDeltaTime;
        if (AutoSkipRemaining <= 0.0f)
        {
            OnContinueButtonClicked();
        }
    }
}

// ---------------------------------------------------------------------------
// 状态切换回调
// ---------------------------------------------------------------------------
void UResultScreenWidget::OnScreenStateEnter_Implementation(EScreenState NewState, EScreenState PrevState)
{
    Super::OnScreenStateEnter_Implementation(NewState, PrevState);
    // TODO: RESULT 进入时启动展示序列
}

void UResultScreenWidget::OnScreenStateExit_Implementation(EScreenState OldState, EScreenState NextState)
{
    Super::OnScreenStateExit_Implementation(OldState, NextState);
    // TODO: 清理待展示队列，停止 AutoSkip
    bAutoSkipRunning = false;
    PendingUnlockNotifications.Empty();
}
