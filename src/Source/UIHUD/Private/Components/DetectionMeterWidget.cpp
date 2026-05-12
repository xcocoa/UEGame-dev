// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-050 — Detection Meter HUD（完整实现）
// File:  UIHUD/Private/Components/DetectionMeterWidget.cpp
//
// 设计约束 [TR-S08-002]:
//   - 零游戏逻辑：不持有检测计算、AI 决策、存档 I/O
//   - 所有参数来自 DA_UIHUDConfig [ADR-003]
//   - 数据来源仅为 UIHUDManager 推送（事件订阅，禁止主动轮询）[P-01]
//   - 帧预算 ≤ 0.3ms（属于 S08 1.0ms 总预算的仪表子部分）[P-04]
//
// 功能实现:
//   [GDD 3.2]  弧形进度条 + HSV 颜色插值（0.2s）+ 脉冲动画（CAUTION 2s / DANGER 0.5s）
//   [GDD 3.2]  近危险橙色外发光（1.5s 正弦曲线）
//   [GDD 3.3]  TrackingStateOverlay 晕影（DANGER=红 15%，LOST=蓝 10%，DETECTED=红 60%）
//   [GDD EC-02] DetectedFlashOverlay（Z-Order 50，透明度 0→0.6→0，0.3s 缓入缓出）
//   [GDD EC-01] DIALOGUE 状态下仪表持续显示（OnScreenStateEnter 不隐藏）

#include "Components/UDetectionMeterWidget.h"
#include "UIHUDConfig.h"
#include "Logging/LogMacros.h"
#include "Math/UnrealMathUtility.h"

DEFINE_LOG_CATEGORY_STATIC(LogDetectionMeter, Log, All);

// ---------------------------------------------------------------------------
// 构造函数
// ---------------------------------------------------------------------------
UDetectionMeterWidget::UDetectionMeterWidget(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
    , CurrentDetectionLevel(0.0f)
    , CurrentTrackingState(ETrackingState::TS_Safe)
    , CurrentMeterColor(FLinearColor(0.133f, 0.867f, 0.267f, 1.0f))  // Safe 绿色默认
    , TargetMeterColor(FLinearColor(0.133f, 0.867f, 0.267f, 1.0f))
    , ColorLerpElapsed(0.0f)
    , ColorLerpDuration(0.2f)
    , ColorLerpStartColor(FLinearColor(0.133f, 0.867f, 0.267f, 1.0f))
    , PulseAccumulator(0.0f)
    , CurrentPulseOpacity(1.0f)
    , NearDetectionGlowRemaining(0.0f)
    , NearDetectionGlowDuration(1.5f)
    , NearDetectionGlowIntensity(0.0f)
    , bDetectedFlashPlaying(false)
    , DetectedFlashElapsed(0.0f)
    , DetectedFlashDuration(0.3f)
    , DetectedFlashAlpha(0.0f)
    , CurrentVignetteColor(FLinearColor::Transparent)
    , TargetVignetteColor(FLinearColor::Transparent)
    , VignetteLerpElapsed(0.0f)
{
    // Tick 默认关闭，由 NativeConstruct 启用 [ObserverHUDWidget 注释]
}

// ---------------------------------------------------------------------------
// SetDetectionLevel — MeterFill(%) = DetectionLevel × 100 [GDD 4.1]
// ---------------------------------------------------------------------------
void UDetectionMeterWidget::SetDetectionLevel(float NewLevel)
{
    CurrentDetectionLevel = FMath::Clamp(NewLevel, 0.0f, 1.0f);
}

// ---------------------------------------------------------------------------
// SetTrackingState — 触发 HSV 颜色插值目标切换 [GDD 3.2]
// ---------------------------------------------------------------------------
void UDetectionMeterWidget::SetTrackingState(ETrackingState OldState, ETrackingState NewState)
{
    if (CurrentTrackingState == NewState)
    {
        return;
    }

    CurrentTrackingState = NewState;

    // ---- 颜色插值：记录起始颜色，重置计时器 ----
    ColorLerpStartColor = CurrentMeterColor;
    TargetMeterColor    = GetColorForState(NewState);
    ColorLerpElapsed    = 0.0f;

    if (const UUIHUDConfig* Cfg = GetUIHUDConfig())
    {
        ColorLerpDuration = FMath::Max(0.001f, Cfg->DetectionColorLerpSeconds);
    }

    // ---- 晕影：设置目标颜色，0.2s 淡入淡出 [GDD 3.3] ----
    TargetVignetteColor  = GetVignetteColorForState(NewState);
    VignetteLerpElapsed  = 0.0f;

    // ---- DETECTED：即时触发全屏闪光 [GDD EC-02] ----
    if (NewState == ETrackingState::TS_Detected)
    {
        PlayDetectedFlash();
    }

    UE_LOG(LogDetectionMeter, Verbose,
        TEXT("[DetectionMeter] TrackingState → %d, TargetColor=(%.2f,%.2f,%.2f)"),
        static_cast<int32>(NewState),
        TargetMeterColor.R, TargetMeterColor.G, TargetMeterColor.B);
}

// ---------------------------------------------------------------------------
// TriggerNearDetectionGlow [GDD 3.2]
// ---------------------------------------------------------------------------
void UDetectionMeterWidget::TriggerNearDetectionGlow()
{
    if (const UUIHUDConfig* Cfg = GetUIHUDConfig())
    {
        NearDetectionGlowDuration   = Cfg->NearDetectionGlowDurationSeconds;
        NearDetectionGlowRemaining  = NearDetectionGlowDuration;
    }
    else
    {
        NearDetectionGlowRemaining = 1.5f;
        NearDetectionGlowDuration  = 1.5f;
    }

    UE_LOG(LogDetectionMeter, Verbose,
        TEXT("[DetectionMeter] NearDetection glow triggered (%.2fs)."),
        NearDetectionGlowRemaining);
}

// ---------------------------------------------------------------------------
// PlayDetectedFlash [GDD EC-02, Z-Order 50]
// ---------------------------------------------------------------------------
void UDetectionMeterWidget::PlayDetectedFlash()
{
    if (const UUIHUDConfig* Cfg = GetUIHUDConfig())
    {
        DetectedFlashDuration = FMath::Max(0.05f, Cfg->DetectedFlashDurationSeconds);
    }
    else
    {
        DetectedFlashDuration = 0.3f;
    }

    bDetectedFlashPlaying  = true;
    DetectedFlashElapsed   = 0.0f;
    DetectedFlashAlpha     = 0.0f;

    UE_LOG(LogDetectionMeter, Log,
        TEXT("[DetectionMeter] DETECTED flash started (%.2fs)."),
        DetectedFlashDuration);
}

// ---------------------------------------------------------------------------
// OnScreenStateEnter [GDD EC-01] — DIALOGUE 状态下 HUD 持续显示
// ---------------------------------------------------------------------------
void UDetectionMeterWidget::OnScreenStateEnter_Implementation(
    EScreenState NewState, EScreenState PrevState)
{
    Super::OnScreenStateEnter_Implementation(NewState, PrevState);

    // HUD_ACTIVE 和 DIALOGUE 状态下仪表保持可见 [GDD EC-01]
    // RESULT / LOBBY 时隐藏（由父类 ScreenStateManager 控制可见性，此处仅处理 Tick）
    const bool bShouldTick = (NewState == EScreenState::SS_HudActive
                           || NewState == EScreenState::SS_Dialogue);

    SetVisibility(bShouldTick ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

// ---------------------------------------------------------------------------
// OnScreenStateExit
// ---------------------------------------------------------------------------
void UDetectionMeterWidget::OnScreenStateExit_Implementation(
    EScreenState OldState, EScreenState NextState)
{
    Super::OnScreenStateExit_Implementation(OldState, NextState);
}

// ---------------------------------------------------------------------------
// NativeTick — 每帧驱动所有动画（预算 ≤ 0.3ms）
// ---------------------------------------------------------------------------
void UDetectionMeterWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    if (!IsWidgetReady())
    {
        return;
    }

    TickColorLerp(InDeltaTime);
    TickPulse(InDeltaTime);
    TickNearDetectionGlow(InDeltaTime);
    TickDetectedFlash(InDeltaTime);
    TickVignette(InDeltaTime);
}

// ===========================================================================
// Private Tick helpers
// ===========================================================================

// ---------------------------------------------------------------------------
// TickColorLerp — HSV 颜色平滑过渡 [GDD 3.2, DetectionColorLerpSeconds=0.2s]
// ---------------------------------------------------------------------------
void UDetectionMeterWidget::TickColorLerp(float DeltaTime)
{
    if (ColorLerpElapsed >= ColorLerpDuration)
    {
        return;  // 已完成，不再更新
    }

    ColorLerpElapsed += DeltaTime;

    const float Alpha = FMath::Clamp(ColorLerpElapsed / ColorLerpDuration, 0.0f, 1.0f);

    // FLinearColor::LerpUsingHSV 在色调环上短路径插值，避免途经灰色轴 [GDD 3.2]
    CurrentMeterColor = FLinearColor::LerpUsingHSV(ColorLerpStartColor, TargetMeterColor, Alpha);

    if (Alpha >= 1.0f)
    {
        CurrentMeterColor = TargetMeterColor;
        OnColorLerpCompleted();
    }
}

// ---------------------------------------------------------------------------
// TickPulse — 脉冲透明度 [GDD 3.2]
//   SAFE/LOST/DETECTED: 不脉冲（透明度固定 1.0）
//   CAUTION: 2.0s 周期，±10%（范围 0.9 ~ 1.0）
//   DANGER:  0.5s 周期，±20%（范围 0.8 ~ 1.0）
// ---------------------------------------------------------------------------
void UDetectionMeterWidget::TickPulse(float DeltaTime)
{
    float PulsePeriod = 0.0f;
    float PulseAmplitude = 0.0f;

    switch (CurrentTrackingState)
    {
    case ETrackingState::TS_Caution:
        {
            const UUIHUDConfig* Cfg = GetUIHUDConfig();
            PulsePeriod    = Cfg ? Cfg->CautionPulsePeriodSeconds : 2.0f;
            PulseAmplitude = 0.10f;
        }
        break;

    case ETrackingState::TS_Danger:
        {
            const UUIHUDConfig* Cfg = GetUIHUDConfig();
            PulsePeriod    = Cfg ? Cfg->DangerPulsePeriodSeconds : 0.5f;
            PulseAmplitude = 0.20f;
        }
        break;

    default:
        // SAFE / LOST / DETECTED — 重置累积器，固定不透明
        PulseAccumulator   = 0.0f;
        CurrentPulseOpacity = 1.0f;
        return;
    }

    PulseAccumulator += DeltaTime;

    // 正弦波：sin 在 [0, 2π] 一个完整周期，映射到 [0, PulsePeriod]
    const float SinValue = FMath::Sin(2.0f * PI * PulseAccumulator / PulsePeriod);

    // 透明度 = 1.0 - Amplitude * (0.5 + 0.5*sin)，使脉冲从 1.0 下降到 (1-Amplitude)
    CurrentPulseOpacity = 1.0f - PulseAmplitude * (0.5f + 0.5f * SinValue);
    CurrentPulseOpacity = FMath::Clamp(CurrentPulseOpacity, 0.0f, 1.0f);
}

// ---------------------------------------------------------------------------
// TickNearDetectionGlow — 近危险外发光（正弦曲线强度，1.5s）[GDD 3.2]
// ---------------------------------------------------------------------------
void UDetectionMeterWidget::TickNearDetectionGlow(float DeltaTime)
{
    if (NearDetectionGlowRemaining <= 0.0f)
    {
        NearDetectionGlowIntensity = 0.0f;
        return;
    }

    NearDetectionGlowRemaining -= DeltaTime;
    NearDetectionGlowRemaining  = FMath::Max(0.0f, NearDetectionGlowRemaining);

    // 进度 [0, 1]，从 1.0（刚触发）→ 0.0（结束）
    const float Progress = NearDetectionGlowRemaining / NearDetectionGlowDuration;

    // 强度 = sin(Progress * π)，在中段最强，两端收敛为 0（即 0→1→0 曲线）
    NearDetectionGlowIntensity = FMath::Sin(Progress * PI);
    NearDetectionGlowIntensity = FMath::Clamp(NearDetectionGlowIntensity, 0.0f, 1.0f);
}

// ---------------------------------------------------------------------------
// TickDetectedFlash — DETECTED 全屏闪光（Z-Order 50）[GDD EC-02]
//   透明度曲线: 0 → 峰值 0.6（前半程缓入）→ 0（后半程缓出）
// ---------------------------------------------------------------------------
void UDetectionMeterWidget::TickDetectedFlash(float DeltaTime)
{
    if (!bDetectedFlashPlaying)
    {
        return;
    }

    DetectedFlashElapsed += DeltaTime;

    const float Progress = FMath::Clamp(DetectedFlashElapsed / DetectedFlashDuration, 0.0f, 1.0f);

    // 三角波：前 50% 升到峰值，后 50% 降回 0；用 sin(π*t) 形成弧形（缓入缓出）
    // sin(π*t) 在 t=0 → 0，t=0.5 → 1，t=1 → 0
    const float NormalizedAlpha = FMath::Sin(Progress * PI);

    // 峰值透明度 0.6 [GDD EC-02]
    DetectedFlashAlpha = NormalizedAlpha * 0.6f;

    if (Progress >= 1.0f)
    {
        bDetectedFlashPlaying = false;
        DetectedFlashAlpha    = 0.0f;
        OnDetectedFlashCompleted();

        UE_LOG(LogDetectionMeter, Log,
            TEXT("[DetectionMeter] DETECTED flash completed."));
    }
}

// ---------------------------------------------------------------------------
// TickVignette — 晕影叠加层颜色插值（0.2s 线性）[GDD 3.3]
// ---------------------------------------------------------------------------
void UDetectionMeterWidget::TickVignette(float DeltaTime)
{
    if (VignetteLerpElapsed >= ColorLerpDuration)
    {
        return;
    }

    VignetteLerpElapsed += DeltaTime;

    // 重用 ColorLerpDuration（DetectionColorLerpSeconds=0.2s）[GDD 3.3]
    const float Alpha = FMath::Clamp(VignetteLerpElapsed / ColorLerpDuration, 0.0f, 1.0f);

    CurrentVignetteColor = FLinearColor::LerpUsingHSV(
        CurrentVignetteColor, TargetVignetteColor, Alpha);

    if (Alpha >= 1.0f)
    {
        CurrentVignetteColor = TargetVignetteColor;
    }
}

// ===========================================================================
// Private helpers
// ===========================================================================

FLinearColor UDetectionMeterWidget::GetColorForState(ETrackingState State) const
{
    const UUIHUDConfig* Cfg = GetUIHUDConfig();
    if (!Cfg)
    {
        // 降级颜色（无 Config 时使用硬编码默认值作为保护）
        static const FLinearColor Fallbacks[] = {
            FLinearColor(0.133f, 0.867f, 0.267f, 1.0f),  // Safe  #22DD44
            FLinearColor(1.0f,   0.8f,   0.0f,   1.0f),  // Caution #FFCC00
            FLinearColor(1.0f,   0.2f,   0.0f,   1.0f),  // Danger  #FF3300
            FLinearColor(1.0f,   0.0f,   0.0f,   1.0f),  // Detected #FF0000
            FLinearColor(0.0f,   0.533f, 1.0f,   1.0f),  // Lost    #0088FF
        };
        return Fallbacks[FMath::Clamp(static_cast<int32>(State), 0, 4)];
    }

    switch (State)
    {
    case ETrackingState::TS_Safe:      return Cfg->ColorSafe;
    case ETrackingState::TS_Caution:   return Cfg->ColorCaution;
    case ETrackingState::TS_Danger:    return Cfg->ColorDanger;
    case ETrackingState::TS_Detected:  return Cfg->ColorDetected;
    case ETrackingState::TS_Lost:      return Cfg->ColorLost;
    default:                           return Cfg->ColorSafe;
    }
}

FLinearColor UDetectionMeterWidget::GetVignetteColorForState(ETrackingState State) const
{
    // [GDD 3.3] 晕影颜色规则:
    //   SAFE / CAUTION  → 透明（Hidden）
    //   DANGER          → 四角红色晕影 alpha=0.15
    //   DETECTED        → 全屏红色叠加 alpha=0.60（由 TickDetectedFlash 驱动，此处仅设晕影背景）
    //   LOST            → 四角蓝色晕影 alpha=0.10
    switch (State)
    {
    case ETrackingState::TS_Safe:
    case ETrackingState::TS_Caution:
        return FLinearColor(0.0f, 0.0f, 0.0f, 0.0f);   // 透明

    case ETrackingState::TS_Danger:
        return FLinearColor(1.0f, 0.0f, 0.0f, 0.15f);  // 红色 15%

    case ETrackingState::TS_Detected:
        return FLinearColor(1.0f, 0.0f, 0.0f, 0.15f);  // 保持红色（闪光由 DetectedFlashAlpha 驱动）

    case ETrackingState::TS_Lost:
        return FLinearColor(0.0f, 0.533f, 1.0f, 0.10f); // 蓝色 10%

    default:
        return FLinearColor::Transparent;
    }
}
