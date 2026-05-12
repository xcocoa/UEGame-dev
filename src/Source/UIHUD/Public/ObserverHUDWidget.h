// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-049 — UIHUD 模块骨架 + 屏幕状态机
// File:  UIHUD/Public/ObserverHUDWidget.h
//
// UObserverHUDWidget — UUserWidget 基类，供所有 S08 Widget 继承
// [TR-S08-001] 5 态屏幕状态机: LOBBY/HUD_ACTIVE/DIALOGUE/CHOICE/RESULT
// [TR-S08-002] 纯展示架构: 零游戏逻辑
// [ADR-004]    EScreenState 注册在 ObserverCore
//
// 子类职责:
//   - 重写 OnScreenStateEnter / OnScreenStateExit 响应状态切换
//   - 通过 GetUIHUDManager() 广播回调（禁止直接调用下游系统接口）
//   - 禁止持有游戏逻辑引用（AI、物理、存档等）

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Types/ObserverEnums.h"
#include "ObserverHUDWidget.generated.h"

class UUIHUDManager;
class UUIHUDConfig;

/**
 * UObserverHUDWidget
 *
 * 《观察者协议》UI/HUD 系统所有 Widget 的 C++ 基类。
 *
 * 设计原则 [TR-S08-002]:
 *   - Widget 只负责渲染其他系统推送的数据
 *   - 不持有任何游戏逻辑（AI 决策、检测计算、叙事分支、存档 I/O）
 *   - 所有数据来源均为外部委托回调或只读查询函数
 *   - 每帧预算不超过 1.0ms [P-04]
 *
 * 屏幕状态机集成:
 *   - TransitionToState(EScreenState) → 转发给 UIHUDManager
 *   - OnScreenStateEnter/OnScreenStateExit → 子类重写以响应状态切换
 *
 * 生命周期:
 *   - NativeConstruct: 初始化，通过 GameInstance 获取 UIHUDManager
 *   - NativeDestruct:  清理委托绑定
 *   - NativeTick:      仅在有实际 Tick 需求时启用（默认关闭以节省预算）
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class UIHUD_API UObserverHUDWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UObserverHUDWidget(const FObjectInitializer& ObjectInitializer);

    // =========================================================
    // 屏幕状态机接口 [TR-S08-001]
    // =========================================================

    /**
     * 请求屏幕状态转换。
     * 转发给 UIHUDManager → ScreenStateManager，执行合法性验证。
     *
     * [S08-06] 本函数仅发起 UI 状态切换请求，不直接修改任何游戏状态。
     *
     * @param NewState  目标屏幕状态
     */
    UFUNCTION(BlueprintCallable, Category = "UI|ScreenState")
    void TransitionToState(EScreenState NewState);

    /**
     * 返回当前屏幕状态。
     */
    UFUNCTION(BlueprintCallable, Category = "UI|ScreenState")
    EScreenState GetCurrentScreenState() const;

    // =========================================================
    // 状态切换回调（子类重写）
    // =========================================================

    /**
     * 当屏幕状态机进入某状态时调用。
     * 子类重写此函数以执行显示动画、数据绑定等初始化操作。
     *
     * 调用时机: ScreenStateManager.TransitionTo() 内部，显示此 Widget 之前。
     *
     * @param NewState    刚刚进入的新状态
     * @param PrevState   刚刚离开的旧状态
     */
    UFUNCTION(BlueprintNativeEvent, Category = "UI|ScreenState")
    void OnScreenStateEnter(EScreenState NewState, EScreenState PrevState);
    virtual void OnScreenStateEnter_Implementation(EScreenState NewState, EScreenState PrevState);

    /**
     * 当屏幕状态机离开某状态时调用。
     * 子类重写此函数以执行隐藏动画、清理操作。
     *
     * 调用时机: ScreenStateManager.TransitionTo() 内部，隐藏此 Widget 之前。
     *
     * @param OldState    即将离开的状态
     * @param NextState   即将进入的状态
     */
    UFUNCTION(BlueprintNativeEvent, Category = "UI|ScreenState")
    void OnScreenStateExit(EScreenState OldState, EScreenState NextState);
    virtual void OnScreenStateExit_Implementation(EScreenState OldState, EScreenState NextState);

    // =========================================================
    // 配置访问 [ADR-003]
    // =========================================================

    /**
     * 返回 DA_UIHUDConfig 配置资产。
     * 所有 Widget 通过此接口获取动画时长、颜色等参数，禁止硬编码。
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Config")
    UUIHUDConfig* GetUIHUDConfig() const;

    // =========================================================
    // UIHUDManager 访问（用于广播回调）
    // =========================================================

    /**
     * 返回 UIHUDManager 实例。
     * 子类通过此接口调用 BroadcastDialogueFinished() 等回调方法。
     *
     * [S08-06] 子类只能调用 UIHUDManager 的 Broadcast* 方法，
     *           禁止通过此引用修改游戏状态。
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Manager")
    UUIHUDManager* GetUIHUDManager() const;

protected:
    // =========================================================
    // UUserWidget 生命周期
    // =========================================================

    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

    /**
     * Tick 默认禁用（bIsTickableWhenPaused = false）。
     * 需要每帧更新的子 Widget（如 DetectionMeterWidget）须调用
     * SetCanTick(true) 并在重写的 NativeTick 中处理更新逻辑。
     * 每帧预算上限 1.0ms [P-04]。
     */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

    // =========================================================
    // 工具方法（供子类使用）
    // =========================================================

    /** 当前 Widget 是否已完成初始化（NativeConstruct 已执行）*/
    bool IsWidgetReady() const { return bWidgetReady; }

private:
    // =========================================================
    // 缓存引用
    // =========================================================

    /** UIHUDManager 缓存（NativeConstruct 时获取）*/
    UPROPERTY()
    mutable TWeakObjectPtr<UUIHUDManager> CachedUIHUDManager;

    /** Widget 就绪标志 */
    bool bWidgetReady;
};
