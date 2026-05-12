// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-049 — UIHUD 模块骨架 + 屏幕状态机
// File:  UIHUD/Private/ScreenStateManager.cpp
//
// UScreenStateManager — 屏幕状态机实现
// [TR-S08-001] LOBBY/HUD_ACTIVE/DIALOGUE/CHOICE/RESULT 五态状态机
// [AC-2]  初始状态为 LOBBY
// [AC-3]  TransitionTo(HUD_ACTIVE) 成功切换，旧 Widget 隐藏新 Widget 显示
// [AC-4]  TransitionTo(CHOICE) 时 OnUIStateChanged(true) 被广播
// [AC-5]  TransitionTo 离开 CHOICE 时 OnUIStateChanged(false) 被广播
// [AC-6]  非法状态转换被拒绝并输出 Warning
// [GDD S08 Section 3.1] 状态切换规则

#include "ScreenStateManager.h"
#include "UIHUDConfig.h"
#include "Blueprint/UserWidget.h"
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogScreenState, Log, All);

// ---------------------------------------------------------------------------
// 合法转换表（静态构建，首次调用时初始化）
// GDD S08 Section 3.1 中定义的合法路径：
//
//   LOBBY       → {HUD_ACTIVE}
//   HUD_ACTIVE  → {DIALOGUE, CHOICE, RESULT}
//   DIALOGUE    → {CHOICE, HUD_ACTIVE, RESULT}
//   CHOICE      → {HUD_ACTIVE, RESULT}
//   RESULT      → {LOBBY}
// ---------------------------------------------------------------------------
const TMap<EScreenState, TArray<EScreenState>>& UScreenStateManager::GetValidTransitions()
{
    static TMap<EScreenState, TArray<EScreenState>> ValidTransitions;
    static bool bInitialized = false;

    if (!bInitialized)
    {
        ValidTransitions.Add(EScreenState::SS_Lobby,      { EScreenState::SS_HudActive });
        ValidTransitions.Add(EScreenState::SS_HudActive,  { EScreenState::SS_Dialogue,
                                                             EScreenState::SS_Choice,
                                                             EScreenState::SS_Result });
        ValidTransitions.Add(EScreenState::SS_Dialogue,   { EScreenState::SS_Choice,
                                                             EScreenState::SS_HudActive,
                                                             EScreenState::SS_Result });
        ValidTransitions.Add(EScreenState::SS_Choice,     { EScreenState::SS_HudActive,
                                                             EScreenState::SS_Result });
        ValidTransitions.Add(EScreenState::SS_Result,     { EScreenState::SS_Lobby });
        bInitialized = true;
    }

    return ValidTransitions;
}

// ---------------------------------------------------------------------------
// 构造函数
// ---------------------------------------------------------------------------
UScreenStateManager::UScreenStateManager()
    : CurrentState(EScreenState::SS_Lobby)  // [AC-2] 初始状态为 LOBBY
{
}

// ---------------------------------------------------------------------------
// Initialize
// ---------------------------------------------------------------------------
void UScreenStateManager::Initialize(UUIHUDConfig* InConfig)
{
    Config = InConfig;
    CurrentState = EScreenState::SS_Lobby;  // [AC-2] 重置为 LOBBY

    UE_LOG(LogScreenState, Log,
        TEXT("[ScreenStateManager] Initialized. Initial state: LOBBY."));
}

// ---------------------------------------------------------------------------
// GetCurrentScreenState
// ---------------------------------------------------------------------------
EScreenState UScreenStateManager::GetCurrentScreenState() const
{
    return CurrentState;
}

// ---------------------------------------------------------------------------
// TransitionTo — 核心状态切换逻辑
// ---------------------------------------------------------------------------
bool UScreenStateManager::TransitionTo(EScreenState NewState)
{
    const EScreenState OldState = CurrentState;

    // ---- Step 1: 合法性验证 [AC-6] ----------------------------------------
    if (!IsTransitionValid(OldState, NewState))
    {
        UE_LOG(LogScreenState, Warning,
            TEXT("[ScreenStateManager] ILLEGAL transition rejected: %d → %d. "
                 "Check GDD S08 Section 3.1 for valid transitions."),
            static_cast<int32>(OldState),
            static_cast<int32>(NewState));
        return false;
    }

    UE_LOG(LogScreenState, Log,
        TEXT("[ScreenStateManager] Transitioning: %d → %d"),
        static_cast<int32>(OldState),
        static_cast<int32>(NewState));

    // ---- Step 2: 隐藏旧状态根 Widget [GDD 3.1] -----------------------------
    // 中间帧间隔 ≤ 1 帧（≤ 16.7ms）— 同帧完成，无延迟
    ApplyWidgetVisibility(OldState, false);

    // ---- Step 3: 执行旧状态的退出副作用 ------------------------------------
    // （如 CHOICE 退出时广播 UIStateChanged(false) [AC-5]）
    ExecuteExitActions(OldState);

    // ---- Step 4: 更新当前状态 ----------------------------------------------
    CurrentState = NewState;

    // ---- Step 5: 执行新状态的进入副作用 ------------------------------------
    // （如 CHOICE 进入时广播 UIStateChanged(true) [AC-4]）
    ExecuteEnterActions(NewState);

    // ---- Step 6: 显示新状态根 Widget [AC-3] --------------------------------
    ApplyWidgetVisibility(NewState, true);

    return true;
}

// ---------------------------------------------------------------------------
// IsTransitionValid — 查询合法转换表
// ---------------------------------------------------------------------------
bool UScreenStateManager::IsTransitionValid(EScreenState OldState, EScreenState NewState) const
{
    const TMap<EScreenState, TArray<EScreenState>>& ValidTransitions = GetValidTransitions();
    const TArray<EScreenState>* ValidTargets = ValidTransitions.Find(OldState);

    if (!ValidTargets)
    {
        return false;
    }

    return ValidTargets->Contains(NewState);
}

// ---------------------------------------------------------------------------
// ExecuteEnterActions — 进入状态时的副作用
// ---------------------------------------------------------------------------
void UScreenStateManager::ExecuteEnterActions(EScreenState NewState)
{
    switch (NewState)
    {
    case EScreenState::SS_Choice:
        // [AC-4][GDD 3.1] CHOICE 进入时向 S07 发送输入锁定信号
        // 通过 OnUIStateChanged(true) 广播，S07 收到后调用 SetMovementInputEnabled(false)
        OnUIStateChanged.Broadcast(true);
        UE_LOG(LogScreenState, Log,
            TEXT("[ScreenStateManager] CHOICE entered — broadcasting UIStateChanged(true) to lock movement input."));
        break;

    case EScreenState::SS_Lobby:
    case EScreenState::SS_HudActive:
    case EScreenState::SS_Dialogue:
    case EScreenState::SS_Result:
    default:
        // 无额外进入副作用
        break;
    }
}

// ---------------------------------------------------------------------------
// ExecuteExitActions — 离开状态时的副作用
// ---------------------------------------------------------------------------
void UScreenStateManager::ExecuteExitActions(EScreenState OldState)
{
    switch (OldState)
    {
    case EScreenState::SS_Choice:
        // [AC-5][GDD 3.1] CHOICE 退出时向 S07 发送输入恢复信号
        // 通过 OnUIStateChanged(false) 广播，S07 收到后调用 SetMovementInputEnabled(true)
        OnUIStateChanged.Broadcast(false);
        UE_LOG(LogScreenState, Log,
            TEXT("[ScreenStateManager] CHOICE exited — broadcasting UIStateChanged(false) to restore movement input."));
        break;

    case EScreenState::SS_Lobby:
    case EScreenState::SS_HudActive:
    case EScreenState::SS_Dialogue:
    case EScreenState::SS_Result:
    default:
        // 无额外退出副作用
        break;
    }
}

// ---------------------------------------------------------------------------
// ApplyWidgetVisibility — 设置对应状态的 Widget 可见性
// ---------------------------------------------------------------------------
void UScreenStateManager::ApplyWidgetVisibility(EScreenState State, bool bVisible)
{
    const ESlateVisibility Visibility = bVisible
        ? ESlateVisibility::Visible
        : ESlateVisibility::Collapsed;

    switch (State)
    {
    case EScreenState::SS_Lobby:
        if (LobbyWidget.IsValid())
        {
            LobbyWidget->SetVisibility(Visibility);
        }
        break;

    case EScreenState::SS_HudActive:
        // HUD_ACTIVE 控制 HUD 根容器
        // 注意: DIALOGUE 状态下 HUD 继续显示 [GDD EC-01]
        // ScreenStateManager 隐藏 HUD 的时机仅为切换至非 HUD 可见状态时
        if (HUDRootWidget.IsValid())
        {
            HUDRootWidget->SetVisibility(Visibility);
        }
        break;

    case EScreenState::SS_Dialogue:
        // DIALOGUE 时 DialoguePanel 显示，HUD 继续显示（不由此处控制）
        if (DialoguePanelWidget.IsValid())
        {
            DialoguePanelWidget->SetVisibility(Visibility);
        }
        break;

    case EScreenState::SS_Choice:
        // CHOICE 时 ChoicePanel 显示，DialoguePanel 隐藏
        if (ChoicePanelWidget.IsValid())
        {
            ChoicePanelWidget->SetVisibility(Visibility);
        }
        if (bVisible && DialoguePanelWidget.IsValid())
        {
            // CHOICE 进入时隐藏 DialoguePanel [GDD 3.1]
            DialoguePanelWidget->SetVisibility(ESlateVisibility::Collapsed);
        }
        break;

    case EScreenState::SS_Result:
        if (ResultWidget.IsValid())
        {
            ResultWidget->SetVisibility(Visibility);
        }
        // RESULT 进入时隐藏所有 HUD 元素
        if (bVisible)
        {
            if (HUDRootWidget.IsValid())
            {
                HUDRootWidget->SetVisibility(ESlateVisibility::Collapsed);
            }
            if (DialoguePanelWidget.IsValid())
            {
                DialoguePanelWidget->SetVisibility(ESlateVisibility::Collapsed);
            }
        }
        break;

    default:
        break;
    }
}

// ---------------------------------------------------------------------------
// Widget 注册
// ---------------------------------------------------------------------------

void UScreenStateManager::RegisterLobbyWidget(UUserWidget* Widget)
{
    LobbyWidget = Widget;
    // 非 LOBBY 状态下初始隐藏
    if (Widget && CurrentState != EScreenState::SS_Lobby)
    {
        Widget->SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UScreenStateManager::RegisterHUDRootWidget(UUserWidget* Widget)
{
    HUDRootWidget = Widget;
    if (Widget && CurrentState != EScreenState::SS_HudActive
               && CurrentState != EScreenState::SS_Dialogue)
    {
        Widget->SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UScreenStateManager::RegisterDialoguePanelWidget(UUserWidget* Widget)
{
    DialoguePanelWidget = Widget;
    if (Widget)
    {
        // 初始隐藏，由状态机控制可见性
        Widget->SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UScreenStateManager::RegisterChoicePanelWidget(UUserWidget* Widget)
{
    ChoicePanelWidget = Widget;
    if (Widget)
    {
        Widget->SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UScreenStateManager::RegisterResultWidget(UUserWidget* Widget)
{
    ResultWidget = Widget;
    if (Widget)
    {
        Widget->SetVisibility(ESlateVisibility::Collapsed);
    }
}
