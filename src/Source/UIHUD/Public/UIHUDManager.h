// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-049 — UIHUD 模块骨架 + 屏幕状态机
// File:  UIHUD/Public/UIHUDManager.h
//
// UUIHUDManager — S08 主管理器，Presentation 层唯一入口
// [ADR-002] 订阅 S01/S02/S03/S05 事件总线，暴露 6 个回调至下游系统
// [ADR-005] PostInit Step 6（最后初始化）
// [TR-S08-002] 纯展示架构，零游戏逻辑
// [P-01]    只能订阅事件总线，禁止直接查询游戏状态或调用 Core/Feature 写操作
// [P-03]    PostInit 最后执行（Step 6）
// [S08-01]  只通过订阅事件获取数据，禁止主动轮询（S02 TargetIndicator 例外）

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Types/ObserverEnums.h"
#include "Types/ObserverStructs.h"
#include "Types/ObserverDelegates.h"
#include "UIHUDManager.generated.h"

class UUIHUDConfig;
class UScreenStateManager;
class UObserverHUDWidget;
class UDetectionMeterWidget;
class UDialoguePanelWidget;
class UChoicePanelWidget;
class UResultScreenWidget;
class ULobbyMenuWidget;

/**
 * UUIHUDManager
 *
 * S08 UI/HUD 系统的主管理器，作为 GameInstance Subsystem 运行。
 * 生命周期与 GameInstance 绑定，PostInit() 由外部协调器（GameInstance）
 * 在 Step 6（所有其他子系统就绪后）调用 [ADR-005, AC-7]。
 *
 * 职责:
 *   1. 创建并持有所有 Widget 实例（Widget 工厂）
 *   2. 持有 UScreenStateManager，转发状态转换请求
 *   3. 订阅上游事件（S01/S03/S05），驱动 Widget 更新
 *   4. 暴露回调接口供下游系统（S03/S05/S07）消费
 *   5. 加载并分发 DA_UIHUDConfig 配置资产
 *
 * 架构约束 [TR-S08-002]:
 *   - 本类不持有任何游戏逻辑
 *   - 所有 Widget 只负责渲染，不写入游戏状态
 *   - 跨系统通信仅通过 ObserverCore 委托完成
 */
UCLASS()
class UIHUD_API UUIHUDManager : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    UUIHUDManager();

    // =========================================================
    // UGameInstanceSubsystem 生命周期
    // =========================================================

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // =========================================================
    // PostInit — Step 6（所有系统就绪后最后调用）[ADR-005, AC-7]
    // =========================================================

    /**
     * 执行 UI 系统的完整初始化序列:
     *   1. 加载 DA_UIHUDConfig
     *   2. 创建 ScreenStateManager
     *   3. 创建所有 Widget 实例并分配 Z-Order
     *   4. 向 ScreenStateManager 注册 Widget 引用
     *   5. 绑定上游事件（S01/S03/S05）
     *   6. ScreenStateManager 初始化（初始状态 LOBBY）
     *
     * [AC-7] 必须在所有其他子系统的 PostInit 之后调用。
     * [P-03] S08 PostInit 最后执行（Step 6）。
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Lifecycle")
    void PostInit();

    // =========================================================
    // 状态机接口（转发至 ScreenStateManager）
    // =========================================================

    /**
     * 请求屏幕状态转换。
     * 合法性验证由 ScreenStateManager 执行。
     *
     * @param NewState 目标状态
     * @return 转换成功返回 true
     */
    UFUNCTION(BlueprintCallable, Category = "UI|ScreenState")
    bool TransitionToState(EScreenState NewState);

    /**
     * 返回当前屏幕状态。
     */
    UFUNCTION(BlueprintCallable, Category = "UI|ScreenState")
    EScreenState GetCurrentScreenState() const;

    // =========================================================
    // S08 输出回调接口 [GDD S08 Section 6.2]
    // 这些回调由 Widget 内部事件触发，通过委托广播至下游系统
    // =========================================================

    /**
     * FOnDialogueFinished 委托实例。
     * 所有对话行展示完毕后广播 → S03 推进叙事图。
     * [S08-06] 禁止修改游戏状态，仅广播通知。
     */
    UPROPERTY(BlueprintAssignable, Category = "UI|Callbacks")
    FOnDialogueFinished OnDialogueFinished;

    /**
     * FOnChoiceSelected 委托实例。
     * 玩家确认选项后广播 → S03 记录选择并跳转分支。
     */
    UPROPERTY(BlueprintAssignable, Category = "UI|Callbacks")
    FOnChoiceSelected OnChoiceSelected;

    /**
     * FOnUIStateChanged 委托实例。
     * CHOICE 状态进入/退出时广播 → S07 控制移动输入。
     * bIsOpen=true: 禁用移动输入；bIsOpen=false: 恢复移动输入。
     */
    UPROPERTY(BlueprintAssignable, Category = "UI|Callbacks")
    FOnUIStateChanged OnUIStateChanged;

    /**
     * FOnResultDismissed 委托实例。
     * 玩家点击"继续"或 AutoSkip 超时后广播 → S05 切换回 LOBBY。
     */
    UPROPERTY(BlueprintAssignable, Category = "UI|Callbacks")
    FOnResultDismissed OnResultDismissed;

    /**
     * FOnResultScreenReady 委托实例。
     * 结算 UI 就绪后广播 → S05 开始推送解锁队列。
     */
    UPROPERTY(BlueprintAssignable, Category = "UI|Callbacks")
    FOnResultScreenReady OnResultScreenReady;

    // =========================================================
    // 直接回调方法（Widget 调用，转发至对应委托）
    // =========================================================

    /**
     * 大厅章节确认：发起运行。
     * 由 LobbyMenuWidget 在玩家确认章节时调用 [GDD 3.9]。
     * → 广播至 S05 RunStartCommand，然后切换至 HUD_ACTIVE。
     *
     * [S08-06] 仅通知 S05，不直接修改游戏状态。
     *
     * @param CharacterID  选中的角色 ID
     * @param ChapterIdx   选中的章节索引（0-based）
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Callbacks")
    void BroadcastRunStartCommand(FName CharacterID, int32 ChapterIdx);

    /** Widget 层调用：通知对话完成 */
    UFUNCTION(BlueprintCallable, Category = "UI|Callbacks")
    void BroadcastDialogueFinished();

    /** Widget 层调用：通知选项已选 */
    UFUNCTION(BlueprintCallable, Category = "UI|Callbacks")
    void BroadcastChoiceSelected(FName OptionID);

    /** Widget 层调用：通知结算界面关闭 */
    UFUNCTION(BlueprintCallable, Category = "UI|Callbacks")
    void BroadcastResultDismissed();

    /** Widget 层调用：通知结算界面就绪 */
    UFUNCTION(BlueprintCallable, Category = "UI|Callbacks")
    void BroadcastResultScreenReady();

    // =========================================================
    // RunStartCommand 委托（非标准 ObserverDelegate，仅 S08 → S05）
    // =========================================================

    /**
     * 运行启动命令委托。
     * UIHUDManager 广播此事件，S05 RunLoopSubsystem 监听并启动新运行。
     * 注: 此委托在 ObserverDelegates.h 中没有对应定义，S08→S05 的专属路径。
     */
    DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnRunStartCommand, FName, CharacterID, int32, ChapterIdx);

    UPROPERTY(BlueprintAssignable, Category = "UI|Callbacks")
    FOnRunStartCommand OnRunStartCommand;

    // =========================================================
    // 配置与子组件访问
    // =========================================================

    /** 返回 DA_UIHUDConfig 配置资产引用 [AC-9] */
    UFUNCTION(BlueprintCallable, Category = "UI|Config")
    UUIHUDConfig* GetConfig() const { return Config; }

    /** 返回 ScreenStateManager 引用 */
    UScreenStateManager* GetScreenStateManager() const { return ScreenStateManager; }

    // =========================================================
    // Widget 访问接口（供测试与子 Widget 使用）
    // =========================================================

    UFUNCTION(BlueprintCallable, Category = "UI|Widgets")
    UDetectionMeterWidget* GetDetectionMeterWidget() const { return DetectionMeterWidget; }

    UFUNCTION(BlueprintCallable, Category = "UI|Widgets")
    UDialoguePanelWidget* GetDialoguePanelWidget() const { return DialoguePanelWidget; }

    UFUNCTION(BlueprintCallable, Category = "UI|Widgets")
    UChoicePanelWidget* GetChoicePanelWidget() const { return ChoicePanelWidget; }

    UFUNCTION(BlueprintCallable, Category = "UI|Widgets")
    UResultScreenWidget* GetResultScreenWidget() const { return ResultScreenWidget; }

    UFUNCTION(BlueprintCallable, Category = "UI|Widgets")
    ULobbyMenuWidget* GetLobbyMenuWidget() const { return LobbyMenuWidget; }

private:
    // =========================================================
    // 事件绑定（上游订阅）[GDD S08 Section 6.1]
    // =========================================================

    /**
     * 订阅 S01 StealthTrackingSubsystem 事件:
     *   - OnDetectionLevelChanged → DetectionMeterWidget
     *   - OnTrackingStateChanged  → DetectionMeterWidget + TrackingStateOverlay
     *   - OnNearDetection         → DetectionMeterWidget（外发光触发）
     */
    void BindS01Events();

    /**
     * 订阅 S03 NarrativeSubsystem 事件:
     *   - OnDialogueStart    → TransitionTo(DIALOGUE), 显示 DialoguePanel
     *   - OnChoiceRequired   → TransitionTo(CHOICE), 显示 ChoicePanel
     */
    void BindS03Events();

    /**
     * 订阅 S05 RunLoopSubsystem 事件:
     *   - 宏状态变更 (GMS_Lobby/GMS_RunActive/GMS_Result) → 屏幕状态同步
     *   - OnUnlockTriggered → ResultScreenWidget 解锁通知
     *   - LobbyMenuData 推送 → LobbyMenuWidget 数据刷新
     */
    void BindS05Events();

    /** 解绑所有已绑定事件（Deinitialize 时调用）*/
    void UnbindAllEvents();

    // =========================================================
    // S01 事件处理函数
    // =========================================================

    UFUNCTION()
    void HandleDetectionLevelChanged(float NewLevel);

    UFUNCTION()
    void HandleTrackingStateChanged(ETrackingState OldState, ETrackingState NewState);

    UFUNCTION()
    void HandleNearDetection();

    // =========================================================
    // S03 事件处理函数
    // =========================================================

    UFUNCTION()
    void HandleDialogueStart(FName NodeID);

    UFUNCTION()
    void HandleChoiceRequired(FName NodeID);

    // =========================================================
    // S05 事件处理函数
    // =========================================================

    UFUNCTION()
    void HandleRunStarted(FRunConfig Config);

    UFUNCTION()
    void HandleRunEnded(ERunResult Result, FRunConfig RunConfig);

    UFUNCTION()
    void HandleUnlockTriggered(FUnlockData Data);

    // =========================================================
    // Widget 工厂
    // =========================================================

    /**
     * 创建所有 Widget 实例并添加到 Viewport。
     * 分配 Z-Order 来自 DA_UIHUDConfig [GDD 3.10]。
     * [AC-10] 所有 Widget 空壳类编译通过且可实例化。
     */
    void CreateAndAddWidgets();

    // =========================================================
    // 成员变量
    // =========================================================

    /** DA_UIHUDConfig 配置资产（由 PostInit 加载）[ADR-003] */
    UPROPERTY()
    UUIHUDConfig* Config;

    /** 屏幕状态机实例 [TR-S08-001] */
    UPROPERTY()
    UScreenStateManager* ScreenStateManager;

    // =========================================================
    // Widget 实例（由 CreateAndAddWidgets 创建，生命周期由本类管理）
    // =========================================================

    UPROPERTY()
    UDetectionMeterWidget* DetectionMeterWidget;

    UPROPERTY()
    UDialoguePanelWidget* DialoguePanelWidget;

    UPROPERTY()
    UChoicePanelWidget* ChoicePanelWidget;

    UPROPERTY()
    UResultScreenWidget* ResultScreenWidget;

    UPROPERTY()
    ULobbyMenuWidget* LobbyMenuWidget;

    // =========================================================
    // 内部状态标志
    // =========================================================

    /** PostInit 是否已执行 */
    bool bPostInitialized;

    /**
     * 大厅数据是否待加载（EC-08 防御性处理）。
     * S05 推送 LobbyMenuData 为空时设为 true，最多重试 3 次。
     */
    bool bLobbyDataPending;

    /** 大厅数据加载重试次数（上限 3 次）[GDD EC-08] */
    int32 LobbyDataRetryCount;

    /** 事件绑定句柄集合（用于 UnbindAllEvents 清理）*/
    TArray<FDelegateHandle> BoundDelegateHandles;
};
