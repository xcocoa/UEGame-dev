// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-050 — Detection Meter HUD（完整实现）
// File:  UIHUD/Public/Components/UDetectionMeterWidget.h
//
// UDetectionMeterWidget — 被发现度仪表 Widget（HUD_ACTIVE / DIALOGUE 状态显示）
// [GDD S08 Section 3.2] 被发现度仪表显示规则
// [GDD S08 Section 3.3] TrackingStateOverlay（晕影效果整合在此 Widget）
// [GDD S08 Section 3.4] DetectedFlashOverlay（Z-Order 50，最顶层）
// 数据源: S01 OnDetectionLevelChanged(float) + OnTrackingStateChanged + OnNearDetection
// 帧预算: ≤ 1.0ms（仪表动画占 ≤ 0.3ms）[P-04]

#pragma once

#include "CoreMinimal.h"
#include "ObserverHUDWidget.h"
#include "Types/ObserverEnums.h"
#include "UDetectionMeterWidget.generated.h"

/**
 * UDetectionMeterWidget
 *
 * 被发现度仪表，位于屏幕左下角。
 * 弧形进度条（弧长 90°，线宽 6px），颜色随追踪状态变化（HSV 插值）。
 *
 * 激活条件: 屏幕状态 HUD_ACTIVE / DIALOGUE（HUD 持续显示）[GDD EC-01]。
 *
 * 事件订阅:
 *   - S01 OnDetectionLevelChanged → 更新仪表填充量
 *   - S01 OnTrackingStateChanged  → 触发颜色插值目标切换
 *   - S01 OnNearDetection         → 触发外发光效果（1.5s 正弦曲线）
 *
 * 设计约束 [TR-S08-002]: 不持有任何检测计算逻辑，仅渲染外部推送数据。
 */
UCLASS(BlueprintType, Blueprintable)
class UIHUD_API UDetectionMeterWidget : public UObserverHUDWidget
{
    GENERATED_BODY()

public:
    UDetectionMeterWidget(const FObjectInitializer& ObjectInitializer);

    // =========================================================
    // 外部数据推送接口（由 UIHUDManager 调用）
    // =========================================================

    /**
     * 更新仪表填充量。
     * MeterFill(%) = DetectionLevel × 100 [GDD 4.1]
     *
     * @param NewLevel  新的检测等级 [0.0, 1.0]
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Detection")
    void SetDetectionLevel(float NewLevel);

    /**
     * 触发追踪状态颜色切换（0.2s HSV 插值）。
     *
     * @param OldState  旧追踪状态
     * @param NewState  新追踪状态（决定目标颜色）
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Detection")
    void SetTrackingState(ETrackingState OldState, ETrackingState NewState);

    /**
     * 触发近危险外发光效果（持续 NearDetectionGlowDurationSeconds，正弦曲线）。
     * [GDD 3.2] DetectionLevel > 0.8 且上升时触发。
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Detection")
    void TriggerNearDetectionGlow();

    /**
     * 触发 DETECTED 全屏红色闪光动画（Z-Order 50，覆盖所有 UI）。
     * [GDD EC-02] 对话期间被 DETECTED 时闪光叠加在对话之上。
     * 动画: 透明度 0 → 0.6 → 0，缓入缓出，时长 DetectedFlashDurationSeconds。
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Detection")
    void PlayDetectedFlash();

    // =========================================================
    // 状态查询
    // =========================================================

    /** 返回当前显示的检测等级（上次 SetDetectionLevel 的值）*/
    UFUNCTION(BlueprintCallable, Category = "UI|Detection")
    float GetCurrentDetectionLevel() const { return CurrentDetectionLevel; }

    /** 返回当前追踪状态 */
    UFUNCTION(BlueprintCallable, Category = "UI|Detection")
    ETrackingState GetCurrentTrackingState() const { return CurrentTrackingState; }

    /** 返回当前计算出的脉冲透明度（供 Blueprint 绑定到 Widget 的 RenderOpacity）*/
    UFUNCTION(BlueprintCallable, Category = "UI|Detection")
    float GetCurrentPulseOpacity() const { return CurrentPulseOpacity; }

    /** 返回近危险外发光强度 [0, 1]（正弦曲线，供 Blueprint 绑定 GlowIntensity）*/
    UFUNCTION(BlueprintCallable, Category = "UI|Detection")
    float GetNearDetectionGlowIntensity() const { return NearDetectionGlowIntensity; }

    /** 返回 DETECTED 全屏闪光当前透明度 [0, 0.6]（供 Blueprint 绑定 FlashOverlay Alpha）*/
    UFUNCTION(BlueprintCallable, Category = "UI|Detection")
    float GetDetectedFlashAlpha() const { return DetectedFlashAlpha; }

    /** 返回晕影叠加层当前颜色（SAFE/CAUTION=透明, DANGER=红, LOST=蓝）*/
    UFUNCTION(BlueprintCallable, Category = "UI|Detection")
    FLinearColor GetVignetteColor() const { return CurrentVignetteColor; }

    /** 返回仪表当前渲染颜色（HSV 插值中间值）*/
    UFUNCTION(BlueprintCallable, Category = "UI|Detection")
    FLinearColor GetMeterColor() const { return CurrentMeterColor; }

protected:
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual void OnScreenStateEnter_Implementation(EScreenState NewState, EScreenState PrevState) override;
    virtual void OnScreenStateExit_Implementation(EScreenState OldState, EScreenState NextState) override;

    // =========================================================
    // Blueprint 事件通知（供 UMG 动画驱动）
    // =========================================================

    /**
     * 颜色插值完成时触发（CurrentMeterColor 已到达 TargetMeterColor）。
     * Blueprint 可在此时机刷新材质参数。
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "UI|Detection")
    void OnColorLerpCompleted();

    /**
     * DETECTED 闪光动画完成时触发。
     * Blueprint 可在此时机隐藏闪光 Widget。
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "UI|Detection")
    void OnDetectedFlashCompleted();

private:
    // =========================================================
    // 内部辅助
    // =========================================================

    /** 根据 ETrackingState 从 UIHUDConfig 获取对应颜色 */
    FLinearColor GetColorForState(ETrackingState State) const;

    /** 根据 ETrackingState 计算晕影颜色（SAFE/CAUTION=透明, DANGER=红, DETECTED=高强度红, LOST=蓝）*/
    FLinearColor GetVignetteColorForState(ETrackingState State) const;

    /** 更新颜色 HSV 插值（每帧调用）*/
    void TickColorLerp(float DeltaTime);

    /** 更新脉冲透明度（每帧调用，CAUTION/DANGER 时激活）*/
    void TickPulse(float DeltaTime);

    /** 更新近危险外发光强度（每帧调用）*/
    void TickNearDetectionGlow(float DeltaTime);

    /** 更新 DETECTED 全屏闪光（每帧调用）*/
    void TickDetectedFlash(float DeltaTime);

    /** 更新晕影叠加颜色（状态切换时调用，0.2s 线性淡入淡出）*/
    void TickVignette(float DeltaTime);

    // =========================================================
    // 运行时状态（仅存储显示数据，无游戏逻辑）
    // =========================================================

    /** 当前仪表填充量 [0.0, 1.0]（由 SetDetectionLevel 更新）*/
    float CurrentDetectionLevel;

    /** 当前追踪状态（决定颜色目标和脉冲频率）*/
    ETrackingState CurrentTrackingState;

    // --- 颜色 HSV 插值 [GDD 3.2, ADR-003 DetectionColorLerpSeconds=0.2s] ---

    /** 当前渲染颜色（每帧向 TargetMeterColor 做 HSV 插值）*/
    FLinearColor CurrentMeterColor;

    /** 目标颜色（由 TrackingState 从 DA_UIHUDConfig 取得）*/
    FLinearColor TargetMeterColor;

    /** 颜色插值已经过时间（秒）[0, DetectionColorLerpSeconds]*/
    float ColorLerpElapsed;

    /** 颜色插值总时长（秒，从 Config 缓存）*/
    float ColorLerpDuration;

    /** 插值起始颜色（新插值开始时记录的 CurrentMeterColor）*/
    FLinearColor ColorLerpStartColor;

    // --- 脉冲动画 [GDD 3.2] ---
    // CAUTION: 2.0s 周期 ±10% 透明度；DANGER: 0.5s 周期 ±20% 透明度

    /** 脉冲相位累积器（秒，跨帧累积）*/
    float PulseAccumulator;

    /** 当前计算出的脉冲透明度 [0.0, 1.0]*/
    float CurrentPulseOpacity;

    // --- 近危险外发光 [GDD 3.2, OnNearDetection] ---

    /** 外发光效果剩余时间（秒，0 表示不激活）*/
    float NearDetectionGlowRemaining;

    /** 外发光总时长（秒，从 Config 缓存）*/
    float NearDetectionGlowDuration;

    /** 当前外发光强度 [0, 1]（正弦曲线计算）*/
    float NearDetectionGlowIntensity;

    // --- DETECTED 全屏闪光 [GDD EC-02, Z-Order 50] ---

    /** 闪光是否正在播放 */
    bool bDetectedFlashPlaying;

    /** 闪光动画已经过时间（秒）*/
    float DetectedFlashElapsed;

    /** 闪光动画总时长（秒，从 Config 缓存）*/
    float DetectedFlashDuration;

    /** 当前闪光叠加层透明度 [0.0, 0.6] */
    float DetectedFlashAlpha;

    // --- 晕影叠加（TrackingStateOverlay）[GDD 3.3, 0.2s 淡入淡出] ---

    /** 当前晕影颜色（渲染用，每帧向 TargetVignetteColor 插值）*/
    FLinearColor CurrentVignetteColor;

    /** 目标晕影颜色（由 TrackingState 决定）*/
    FLinearColor TargetVignetteColor;

    /** 晕影插值已经过时间（秒）*/
    float VignetteLerpElapsed;
};
