// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-049 — UIHUD 模块骨架 + 屏幕状态机
// File:  UIHUD/Private/UIHUDManager.cpp
//
// STUB 实现 — 所有函数为最小空实现，待后续 Story 填充。
// 本文件由脚手架生成，提供链接所需的最小 .cpp，不含业务逻辑。
// [ADR-005] PostInit Step 6（最后初始化）
// [TR-S08-002] 纯展示架构，零游戏逻辑

#include "UIHUDManager.h"
#include "UIHUDConfig.h"
#include "ScreenStateManager.h"
#include "ObserverHUDWidget.h"
#include "Components/UDetectionMeterWidget.h"
#include "Components/UDialoguePanelWidget.h"
#include "Components/UChoicePanelWidget.h"
#include "Components/UResultScreenWidget.h"
#include "Components/ULobbyMenuWidget.h"
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogUIHUDManager, Log, All);

// ---------------------------------------------------------------------------
// 构造函数
// ---------------------------------------------------------------------------
UUIHUDManager::UUIHUDManager()
    : Config(nullptr)
    , ScreenStateManager(nullptr)
    , DetectionMeterWidget(nullptr)
    , DialoguePanelWidget(nullptr)
    , ChoicePanelWidget(nullptr)
    , ResultScreenWidget(nullptr)
    , LobbyMenuWidget(nullptr)
    , bPostInitialized(false)
    , bLobbyDataPending(false)
    , LobbyDataRetryCount(0)
{
}

// ---------------------------------------------------------------------------
// UGameInstanceSubsystem 生命周期
// ---------------------------------------------------------------------------
void UUIHUDManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
}

void UUIHUDManager::Deinitialize()
{
    UnbindAllEvents();
    Super::Deinitialize();
}

// ---------------------------------------------------------------------------
// PostInit — Step 6
// ---------------------------------------------------------------------------
void UUIHUDManager::PostInit()
{
    // TODO: 加载 DA_UIHUDConfig
    // TODO: 创建 ScreenStateManager
    // TODO: 创建所有 Widget 实例（CreateAndAddWidgets）
    // TODO: 向 ScreenStateManager 注册 Widget 引用
    // TODO: 绑定上游事件（BindS01Events / BindS03Events / BindS05Events）
    // TODO: ScreenStateManager 初始化（初始状态 LOBBY）
    bPostInitialized = true;
}

// ---------------------------------------------------------------------------
// 状态机接口
// ---------------------------------------------------------------------------
bool UUIHUDManager::TransitionToState(EScreenState NewState)
{
    return false;
}

EScreenState UUIHUDManager::GetCurrentScreenState() const
{
    return static_cast<EScreenState>(0);
}

// ---------------------------------------------------------------------------
// 广播回调方法
// ---------------------------------------------------------------------------
void UUIHUDManager::BroadcastRunStartCommand(FName CharacterID, int32 ChapterIdx)
{
    OnRunStartCommand.Broadcast(CharacterID, ChapterIdx);
}

void UUIHUDManager::BroadcastDialogueFinished()
{
    OnDialogueFinished.Broadcast();
}

void UUIHUDManager::BroadcastChoiceSelected(FName OptionID)
{
    OnChoiceSelected.Broadcast(OptionID);
}

void UUIHUDManager::BroadcastResultDismissed()
{
    OnResultDismissed.Broadcast();
}

void UUIHUDManager::BroadcastResultScreenReady()
{
    OnResultScreenReady.Broadcast();
}

// ---------------------------------------------------------------------------
// 事件绑定（上游订阅）
// ---------------------------------------------------------------------------
void UUIHUDManager::BindS01Events()
{
    // TODO: 订阅 S01 StealthTrackingSubsystem 事件
}

void UUIHUDManager::BindS03Events()
{
    // TODO: 订阅 S03 NarrativeSubsystem 事件
}

void UUIHUDManager::BindS05Events()
{
    // TODO: 订阅 S05 RunLoopSubsystem 事件
}

void UUIHUDManager::UnbindAllEvents()
{
    // TODO: 遍历 BoundDelegateHandles，解绑所有已绑定委托
    BoundDelegateHandles.Empty();
}

// ---------------------------------------------------------------------------
// S01 事件处理函数
// ---------------------------------------------------------------------------
void UUIHUDManager::HandleDetectionLevelChanged(float NewLevel)
{
    // TODO: 转发至 DetectionMeterWidget->SetDetectionLevel(NewLevel)
}

void UUIHUDManager::HandleTrackingStateChanged(ETrackingState OldState, ETrackingState NewState)
{
    // TODO: 转发至 DetectionMeterWidget->SetTrackingState(OldState, NewState)
}

void UUIHUDManager::HandleNearDetection()
{
    // TODO: 转发至 DetectionMeterWidget->TriggerNearDetectionGlow()
}

// ---------------------------------------------------------------------------
// S03 事件处理函数
// ---------------------------------------------------------------------------
void UUIHUDManager::HandleDialogueStart(FName NodeID)
{
    // TODO: TransitionToState(DIALOGUE) + 通知 DialoguePanelWidget
}

void UUIHUDManager::HandleChoiceRequired(FName NodeID)
{
    // TODO: TransitionToState(CHOICE) + 通知 ChoicePanelWidget
}

// ---------------------------------------------------------------------------
// S05 事件处理函数
// ---------------------------------------------------------------------------
void UUIHUDManager::HandleRunStarted(FRunConfig InConfig)
{
    // TODO: 同步宏状态至 HUD_ACTIVE
}

void UUIHUDManager::HandleRunEnded(ERunResult Result, FRunConfig RunConfig)
{
    // TODO: 同步宏状态至 RESULT
}

void UUIHUDManager::HandleUnlockTriggered(FUnlockData Data)
{
    // TODO: 转发至 ResultScreenWidget->AddUnlockNotification(Data)
}

// ---------------------------------------------------------------------------
// Widget 工厂
// ---------------------------------------------------------------------------
void UUIHUDManager::CreateAndAddWidgets()
{
    // TODO: 根据 Config 中的 WidgetClass 软引用创建所有 Widget 实例
    // TODO: AddToViewport 并分配 Z-Order [GDD 3.10]
}
