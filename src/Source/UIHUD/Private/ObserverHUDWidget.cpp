// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-049 — UIHUD 模块骨架 + 屏幕状态机
// File:  UIHUD/Private/ObserverHUDWidget.cpp
//
// STUB 实现 — 所有函数为最小空实现，待 S-050/S-051/S-052/S-053 中填充。
// 本文件由脚手架生成，提供链接所需的最小 .cpp，不含业务逻辑。

#include "ObserverHUDWidget.h"
#include "UIHUDManager.h"
#include "UIHUDConfig.h"
#include "Engine/GameInstance.h"
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogObserverHUDWidget, Log, All);

// ---------------------------------------------------------------------------
// 构造函数
// ---------------------------------------------------------------------------
UObserverHUDWidget::UObserverHUDWidget(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
    , bWidgetReady(false)
{
}

// ---------------------------------------------------------------------------
// UUserWidget 生命周期
// ---------------------------------------------------------------------------
void UObserverHUDWidget::NativeConstruct()
{
    Super::NativeConstruct();
    bWidgetReady = true;
}

void UObserverHUDWidget::NativeDestruct()
{
    bWidgetReady = false;
    Super::NativeDestruct();
}

void UObserverHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
}

// ---------------------------------------------------------------------------
// 屏幕状态机接口
// ---------------------------------------------------------------------------
void UObserverHUDWidget::TransitionToState(EScreenState NewState)
{
    // TODO: 转发至 UIHUDManager::TransitionToState
}

EScreenState UObserverHUDWidget::GetCurrentScreenState() const
{
    return static_cast<EScreenState>(0);
}

// ---------------------------------------------------------------------------
// 状态切换回调（BlueprintNativeEvent 基类默认实现）
// ---------------------------------------------------------------------------
void UObserverHUDWidget::OnScreenStateEnter_Implementation(EScreenState NewState, EScreenState PrevState)
{
    // 基类默认实现为空；子类重写后可调用 Super::
}

void UObserverHUDWidget::OnScreenStateExit_Implementation(EScreenState OldState, EScreenState NextState)
{
    // 基类默认实现为空；子类重写后可调用 Super::
}

// ---------------------------------------------------------------------------
// 配置与管理器访问
// ---------------------------------------------------------------------------
UUIHUDConfig* UObserverHUDWidget::GetUIHUDConfig() const
{
    // TODO: 从 GetUIHUDManager() 获取并返回 Config
    return nullptr;
}

UUIHUDManager* UObserverHUDWidget::GetUIHUDManager() const
{
    // TODO: 从 GameInstance 获取 UUIHUDManager Subsystem
    return nullptr;
}
