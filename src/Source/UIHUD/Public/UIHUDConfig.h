// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-049 — UIHUD 模块骨架 + 屏幕状态机
// File:  UIHUD/Public/UIHUDConfig.h
//
// DA_UIHUDConfig — UDataAsset，存储 S08 所有可调 UI 参数
// [ADR-003] 所有 UI 参数来自 DataAsset，禁止在 Widget 中硬编码
// [S08-05]  UI 配置来自 DataAsset
// [GDD S08 Section 7] 全部 Tuning Knobs 参数

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UIHUDConfig.generated.h"

/**
 * UUIHUDConfig
 *
 * S08 UI/HUD 系统全局配置资产。
 * 在编辑器中创建 DA_UIHUDConfig 实例，通过 UIHUDManager 加载后分发给各 Widget。
 *
 * 设计约束 [TR-S08-002]: 本类仅存储展示层参数，不得包含任何游戏逻辑。
 * 所有参数均附带 ClampMin/ClampMax/ToolTip，便于设计师在编辑器安全调整。
 */
UCLASS(BlueprintType, Blueprintable)
class UIHUD_API UUIHUDConfig : public UDataAsset
{
    GENERATED_BODY()

public:
    UUIHUDConfig();

    // =========================================================
    // 对话系统参数 [GDD S08 Section 7]
    // =========================================================

    /**
     * 打字机效果字符推进速度（字/秒）。
     * CharsThisFrame = TypewriterCharsPerSecond × DeltaTime [GDD 4.2]
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue",
        meta = (ClampMin = "10", ClampMax = "100",
                ToolTip = "打字机字符推进速度（字/秒）。过低(<15)等待感强；过高(>60)破坏叙事节奏。默认 30。"))
    float TypewriterCharsPerSecond = 30.0f;

    /**
     * 对话面板淡入时长（秒）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue",
        meta = (ClampMin = "0.1", ClampMax = "0.6",
                ToolTip = "对话面板淡入时长（秒）。过快破坏沉浸感，过慢打断叙事流。默认 0.3。"))
    float DialoguePanelFadeInSeconds = 0.3f;

    /**
     * 对话确认键防抖间隔（毫秒）。
     * 防止玩家手速过快连续跳过多条对话 [GDD EC-07]。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue",
        meta = (ClampMin = "50", ClampMax = "300",
                ToolTip = "对话确认键防抖间隔（毫秒）。过低(<80ms)易导致意外跳过多条对话。默认 150。"))
    int32 InputDebounceDurationMs = 150;

    /**
     * 对话文字最小字号（像素）。
     * 本地化保护：文字超出显示区域时自动缩小至此值 [GDD EC-09]。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dialogue",
        meta = (ClampMin = "10", ClampMax = "18",
                ToolTip = "对话文字最小字号（px），本地化文字溢出时的降级字号保护。默认 12。"))
    int32 MinDialogueFontSize = 12;

    // =========================================================
    // 选择面板参数 [GDD S08 Section 7]
    // =========================================================

    /**
     * 选项面板淡入时长（秒）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice",
        meta = (ClampMin = "0.1", ClampMax = "0.4",
                ToolTip = "选项面板出现速度（秒）。默认 0.2。"))
    float ChoicePanelFadeInSeconds = 0.2f;

    // =========================================================
    // 结算界面参数 [GDD S08 Section 7]
    // =========================================================

    /**
     * 结算界面自动跳过倒计时（秒）。
     * AutoSkipProgress = 1.0 - (ElapsedSinceReady / ResultAutoSkipSeconds) [GDD 4.4]
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Result",
        meta = (ClampMin = "3.0", ClampMax = "15.0",
                ToolTip = "结算界面自动跳过倒计时（秒）。过短玩家来不及阅读，过长影响游戏流畅度。默认 5.0。"))
    float ResultAutoSkipSeconds = 5.0f;

    /**
     * 解锁通知卡片从右侧滑入偏移量（像素）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Result",
        meta = (ClampMin = "60", ClampMax = "240",
                ToolTip = "解锁通知卡片从右侧滑入偏移量（px）。默认 120。"))
    float UnlockCardSlideInPx = 120.0f;

    /**
     * 解锁通知卡片滑入动画时长（秒）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Result",
        meta = (ClampMin = "0.15", ClampMax = "0.6",
                ToolTip = "解锁通知卡片滑入动画时长（秒）。默认 0.3。"))
    float UnlockCardSlideInSeconds = 0.3f;

    // =========================================================
    // 被发现度仪表参数 [GDD S08 Section 7]
    // =========================================================

    /**
     * 被发现度仪表颜色插值时长（秒）。
     * 使用 FLinearColor::LerpUsingHSV 进行颜色过渡，不做突变 [GDD 3.2]。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection",
        meta = (ClampMin = "0.0", ClampMax = "0.5",
                ToolTip = "仪表颜色过渡时长（秒）。0=突变(不推荐)，0.2=平滑，>0.3过渡感明显。默认 0.2。"))
    float DetectionColorLerpSeconds = 0.2f;

    /**
     * CAUTION 状态仪表脉冲周期（秒）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection",
        meta = (ClampMin = "1.0", ClampMax = "4.0",
                ToolTip = "CAUTION 状态仪表脉冲周期（秒）。过快产生压迫感，过慢几乎不易察觉。默认 2.0。"))
    float CautionPulsePeriodSeconds = 2.0f;

    /**
     * DANGER 状态仪表脉冲周期（秒）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection",
        meta = (ClampMin = "0.25", ClampMax = "1.0",
                ToolTip = "DANGER 状态仪表脉冲周期（秒）。<0.25s 会引起视觉疲劳。默认 0.5。"))
    float DangerPulsePeriodSeconds = 0.5f;

    /**
     * DETECTED 全屏红色闪光持续时间（秒）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection",
        meta = (ClampMin = "0.2", ClampMax = "0.6",
                ToolTip = "DETECTED 全屏红色闪光持续时间（秒）。动画：透明度 0→0.6→0，缓入缓出。默认 0.3。"))
    float DetectedFlashDurationSeconds = 0.3f;

    /**
     * 近危险时仪表外发光持续时间（秒）。
     * S01 OnNearDetection() 触发时（DetectionLevel > 0.8 且上升）激活 [GDD 3.2]。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection",
        meta = (ClampMin = "0.5", ClampMax = "3.0",
                ToolTip = "近危险时仪表外发光持续时间（秒），强度 0→1→0（正弦曲线）。默认 1.5。"))
    float NearDetectionGlowDurationSeconds = 1.5f;

    // =========================================================
    // 仪表颜色定义 [GDD S08 Section 3.2]
    // Safe=绿 / Caution=黄 / Danger=红 / Detected=白(闪光)
    // =========================================================

    /** SAFE 状态仪表颜色（绿）。GDD 默认: #22DD44 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Colors",
        meta = (ToolTip = "SAFE 状态仪表颜色。默认 #22DD44（绿）。"))
    FLinearColor ColorSafe = FLinearColor(0.133f, 0.867f, 0.267f, 1.0f);

    /** CAUTION 状态仪表颜色（黄）。GDD 默认: #FFCC00 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Colors",
        meta = (ToolTip = "CAUTION 状态仪表颜色。默认 #FFCC00（黄）。"))
    FLinearColor ColorCaution = FLinearColor(1.0f, 0.8f, 0.0f, 1.0f);

    /** DANGER 状态仪表颜色（红）。GDD 默认: #FF3300 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Colors",
        meta = (ToolTip = "DANGER 状态仪表颜色。默认 #FF3300（红）。"))
    FLinearColor ColorDanger = FLinearColor(1.0f, 0.2f, 0.0f, 1.0f);

    /** LOST 状态仪表颜色（蓝）。GDD 默认: #0088FF */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Colors",
        meta = (ToolTip = "LOST 状态仪表颜色。默认 #0088FF（蓝）。"))
    FLinearColor ColorLost = FLinearColor(0.0f, 0.533f, 1.0f, 1.0f);

    /** DETECTED 全屏闪光颜色（红）。GDD 默认: #FF0000 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Detection|Colors",
        meta = (ToolTip = "DETECTED 全屏闪光颜色。默认 #FF0000（红）。"))
    FLinearColor ColorDetected = FLinearColor(1.0f, 0.0f, 0.0f, 1.0f);

    // =========================================================
    // LOST 倒计时参数 [GDD S08 Section 3.5]
    // =========================================================

    /**
     * LOST 倒计时蓝/白闪烁间隔（秒）。
     * RemainingSeconds ≤ BlinkThreshold (T_lost_grace × 0.5) 时触发 [GDD 4.3]。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lost",
        meta = (ClampMin = "0.25", ClampMax = "1.0",
                ToolTip = "LOST 倒计时蓝/白闪烁间隔（秒）。默认 0.5。"))
    float LOSTCountdownBlinkIntervalSeconds = 0.5f;

    /** LOST 倒计时紧急状态阈值（秒，固定值）。低于此值字号放大 + 橙色高亮。*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lost",
        meta = (ClampMin = "3.0", ClampMax = "10.0",
                ToolTip = "LOST 倒计时紧急阈值（秒）。低于此值：颜色改橙、字号 120%。固定值 5.0。"))
    float LOSTUrgentThresholdSeconds = 5.0f;

    // =========================================================
    // 大厅菜单参数 [GDD S08 Section 7]
    // =========================================================

    /**
     * 大厅章节卡片观察进度条高度（像素）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lobby",
        meta = (ClampMin = "2", ClampMax = "8",
                ToolTip = "章节卡片进度条高度（px），视觉密度调整。默认 4。"))
    int32 LobbyObservationProgressBarHeight = 4;

    // =========================================================
    // Z-Order 层级常量 [GDD S08 Section 3.10]
    // =========================================================

    /** Z-Order: TrackingStateOverlay 层（全屏晕影叠加）*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZOrder",
        meta = (ClampMin = "0", ClampMax = "100",
                ToolTip = "TrackingStateOverlay Z层级。默认 10。"))
    int32 ZOrder_TrackingStateOverlay = 10;

    /** Z-Order: HUD Widgets 层（仪表/指示器/倒计时）*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZOrder",
        meta = (ClampMin = "0", ClampMax = "100",
                ToolTip = "HUD 控件（DetectionMeter/TargetIndicator/LOSTCountdown）Z层级。默认 20。"))
    int32 ZOrder_HUDWidgets = 20;

    /** Z-Order: DialoguePanel / ChoicePanel 层 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZOrder",
        meta = (ClampMin = "0", ClampMax = "100",
                ToolTip = "对话面板/选项面板 Z层级。默认 30。"))
    int32 ZOrder_DialogueChoicePanel = 30;

    /** Z-Order: MissionResult / LobbyMenu 层（全屏覆盖）*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZOrder",
        meta = (ClampMin = "0", ClampMax = "100",
                ToolTip = "任务结算/大厅菜单 Z层级。默认 40。"))
    int32 ZOrder_FullscreenScreens = 40;

    /** Z-Order: DetectedFlashOverlay 层（最顶层 DETECTED 闪光）*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ZOrder",
        meta = (ClampMin = "0", ClampMax = "100",
                ToolTip = "DETECTED 红色全屏闪光叠加层 Z层级（最顶层）。默认 50。"))
    int32 ZOrder_DetectedFlashOverlay = 50;
};
