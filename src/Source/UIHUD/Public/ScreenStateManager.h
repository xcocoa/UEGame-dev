// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-049 — UIHUD 模块骨架 + 屏幕状态机
// File:  UIHUD/Public/ScreenStateManager.h
//
// UScreenStateManager — 屏幕状态机核心，管理 EScreenState 枚举当前值
// [TR-S08-001] 实现 LOBBY/HUD_ACTIVE/DIALOGUE/CHOICE/RESULT 五态状态机
// [TR-S08-002] 纯展示架构，零游戏逻辑
// [GDD S08 Section 3.1] 状态切换规则（触发条件 + 退出条件）
// [AC-2] 初始状态为 LOBBY
// [AC-6] 非法状态转换被拒绝并输出 Warning

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "Types/ObserverEnums.h"
#include "Types/ObserverDelegates.h"
#include "ScreenStateManager.generated.h"

class UUIHUDConfig;
class UUserWidget;

/**
 * 合法状态转换表（参考 GDD S08 Section 3.1）:
 *
 *   LOBBY       → HUD_ACTIVE        (RunStartCommand 触发)
 *   HUD_ACTIVE  → DIALOGUE          (S03 OnDialogueStart)
 *   HUD_ACTIVE  → CHOICE            (S03 OnChoiceRequired)
 *   HUD_ACTIVE  → RESULT            (S05 GMS_Result 宏状态)
 *   DIALOGUE    → CHOICE            (S03 OnChoiceRequired)
 *   DIALOGUE    → HUD_ACTIVE        (OnDialogueFinished 回调)
 *   DIALOGUE    → RESULT            (S05 RUN_END 异常终止)
 *   CHOICE      → HUD_ACTIVE        (OnChoiceSelected 回调)
 *   CHOICE      → RESULT            (S05 RUN_END 异常终止)
 *   RESULT      → LOBBY             (OnResultDismissed 或 AutoSkip 超时)
 *
 * 任何未列出的转换均为非法，将被拒绝并输出 UE_LOG Warning。
 */
UCLASS(NotBlueprintable)
class UIHUD_API UScreenStateManager : public UObject
{
    GENERATED_BODY()

public:
    UScreenStateManager();

    // -----------------------------------------------------------------
    // 初始化
    // -----------------------------------------------------------------

    /**
     * 初始化状态机，注入配置资产与 Widget 引用表。
     * 由 UIHUDManager::PostInit() 调用（Step 6，最后执行）。
     *
     * @param InConfig       DA_UIHUDConfig 数据资产，提供 Z-Order 等常量
     */
    void Initialize(UUIHUDConfig* InConfig);

    // -----------------------------------------------------------------
    // 状态查询 [AC-2, GDD 3.1]
    // -----------------------------------------------------------------

    /**
     * 返回当前屏幕状态。
     * 线程安全：仅在 GameThread 调用。
     */
    UFUNCTION(BlueprintCallable, Category = "UI|ScreenState")
    EScreenState GetCurrentScreenState() const;

    // -----------------------------------------------------------------
    // 状态转换 [AC-3, AC-4, AC-5, AC-6]
    // -----------------------------------------------------------------

    /**
     * 请求转换到新屏幕状态。
     *
     * 执行顺序:
     *   1. 验证转换合法性（非法 → Warning 日志 + 返回 false）
     *   2. 隐藏旧状态根 Widget
     *   3. 执行离开动作（如 CHOICE 退出时恢复移动输入）
     *   4. 更新 CurrentState
     *   5. 执行进入动作（如 CHOICE 进入时锁定移动输入）
     *   6. 显示新状态根 Widget
     *   7. 广播 OnScreenStateChanged
     *
     * 中间帧间隔 ≤ 1 帧（≤ 16.7ms）[GDD 3.1]。
     *
     * @param NewState  目标状态
     * @return          转换成功返回 true，非法转换返回 false
     */
    bool TransitionTo(EScreenState NewState);

    // -----------------------------------------------------------------
    // Widget 注册（由 UIHUDManager 在 Widget 创建后调用）
    // -----------------------------------------------------------------

    /** 注册 LOBBY 状态的根 Widget */
    void RegisterLobbyWidget(UUserWidget* Widget);

    /** 注册 HUD_ACTIVE 状态的根容器 Widget */
    void RegisterHUDRootWidget(UUserWidget* Widget);

    /** 注册 DIALOGUE 状态的 DialoguePanel Widget */
    void RegisterDialoguePanelWidget(UUserWidget* Widget);

    /** 注册 CHOICE 状态的 ChoicePanel Widget */
    void RegisterChoicePanelWidget(UUserWidget* Widget);

    /** 注册 RESULT 状态的根 Widget */
    void RegisterResultWidget(UUserWidget* Widget);

    // -----------------------------------------------------------------
    // 委托输出 [ADR-002, GDD 6.2]
    // S07 监听 OnUIStateChanged 以控制移动输入 [AC-4, AC-5]
    // -----------------------------------------------------------------

    /**
     * 当前状态发生变更时广播（NewState 为转换后的状态）。
     * 内部使用，UIHUDManager 订阅以触发子 Widget 动画。
     */
    UPROPERTY(BlueprintAssignable, Category = "UI|ScreenState")
    FOnUIStateChanged OnUIStateChanged;

private:
    // -----------------------------------------------------------------
    // 内部实现
    // -----------------------------------------------------------------

    /** 验证 OldState → NewState 是否在合法转换表中 */
    bool IsTransitionValid(EScreenState OldState, EScreenState NewState) const;

    /** 对给定状态执行"进入"副作用（如 CHOICE 进入时广播 UIStateChanged(true)）*/
    void ExecuteEnterActions(EScreenState NewState);

    /** 对给定状态执行"退出"副作用（如 CHOICE 退出时广播 UIStateChanged(false)）*/
    void ExecuteExitActions(EScreenState OldState);

    /** 根据状态设置对应 Widget 可见性 */
    void ApplyWidgetVisibility(EScreenState State, bool bVisible);

    // -----------------------------------------------------------------
    // 状态
    // -----------------------------------------------------------------

    /** 当前屏幕状态，初始为 LOBBY [AC-2] */
    EScreenState CurrentState;

    /** 配置资产引用（不持有所有权，由 UIHUDManager 保持生命周期）*/
    UPROPERTY()
    TWeakObjectPtr<UUIHUDConfig> Config;

    // -----------------------------------------------------------------
    // Widget 引用（弱引用，Widget 由 UIHUDManager 持有所有权）
    // -----------------------------------------------------------------

    UPROPERTY()
    TWeakObjectPtr<UUserWidget> LobbyWidget;

    UPROPERTY()
    TWeakObjectPtr<UUserWidget> HUDRootWidget;

    UPROPERTY()
    TWeakObjectPtr<UUserWidget> DialoguePanelWidget;

    UPROPERTY()
    TWeakObjectPtr<UUserWidget> ChoicePanelWidget;

    UPROPERTY()
    TWeakObjectPtr<UUserWidget> ResultWidget;

    // -----------------------------------------------------------------
    // 合法转换表（静态，构建一次）
    // Key: OldState | Value: 合法 NewState 集合
    // -----------------------------------------------------------------
    static const TMap<EScreenState, TArray<EScreenState>>& GetValidTransitions();
};
