# S-050: Detection Meter HUD (被发现度仪表)

## Meta
- **Epic**: E-010 UI/HUD 系统
- **Type**: Visual/Feel
- **Priority**: P0 (blocker)
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- GDD S08 Section 3.2: DetectionMeterWidget 完整规则（弧形进度条、颜色映射、脉冲效果、近危警告）
- GDD S08 Section 3.3: TargetIndicatorWidget 规则（屏幕内菱形标记、屏幕外箭头、LOST 状态特殊显示）
- GDD S08 Section 3.4: TrackingStateOverlay 规则（全屏晕影、DETECTED 红光、0.2s 淡入淡出）
- GDD S08 Section 3.5: LOSTCountdownWidget 规则（倒计时文字、颜色变化、闪烁、淡出）
- GDD S08 Section 4.1: 仪表填充公式 MeterFill = DetectionLevel * 100
- GDD S08 Section 4.3: LOST 倒计时颜色阈值
- GDD S08 AC-01: HUD 仪表颜色与追踪状态同步
- GDD S08 AC-02: DETECTED 全屏红色闪光
- GDD S08 AC-03: LOST 倒计时显示与颜色变化
- GDD S08 EC-01: 运行中触发对话时 HUD 持续显示
- GDD S08 EC-02: 对话期间 DETECTED 覆盖所有 UI
- TR-S08-003: 弧形进度条，颜色映射 TrackingState，0.2s 颜色 lerp
- TR-S08-007: DETECTED 覆盖所有 Z-Order 50

## ADR Guidance
- ADR-002: 订阅 S01 OnDetectionLevelChanged/OnTrackingStateChanged/OnNearDetection
- ADR-003: 颜色、脉冲参数、动画时长来自 DA_UIHUDConfig

## Control Manifest Rules
- P-01: Widget 只订阅事件，禁止主动轮询或写入游戏状态
- P-04: S08 每帧 <=1.0ms（本 Widget 组应占 <=0.3ms）
- S08-01: 通过事件获取数据
- S08-06: 禁止修改游戏状态

## Description
实现运行中 HUD 的 4 个核心 Widget（DetectionMeter + TargetIndicator + TrackingStateOverlay + LOSTCountdown）：

1. **WBP_DetectionMeter (弧形仪表)**:
   - UMG 自定义绘制: 弧形进度条（90 度弧，线宽 6px，屏幕左下角）
   - 填充: Percent = DetectionLevel（S01 OnDetectionLevelChanged 驱动）
   - 颜色: 根据 TrackingState 映射（SAFE=#22DD44, CAUTION=#FFCC00, DANGER=#FF3300, LOST=#0088FF）
   - 颜色过渡: LerpUsingHSV，时长 DetectionColorLerpSeconds(0.2s)
   - 脉冲: CAUTION 时慢脉冲(2.0s周期,±10%透明度), DANGER 时快脉冲(0.5s周期,±20%透明度)
   - 近危警告: OnNearDetection() → 橙色外发光 1.5s（正弦曲线强度）

2. **WBP_TargetIndicator (目标指示器)**:
   - 数据源: 每帧轮询 S02 GetTargetIndicatorData()（架构允许的例外）
   - 屏幕内: 菱形标记(8x8px) 在 ScreenPosition，颜色 #FFFFFF80
   - 屏幕外: 三角箭头(12x16px) 在屏幕边缘指向目标方向
   - LOST 状态: 强制蓝色箭头(#0088FF) + 距离标签("XXm")
   - 目标不存在: 隐藏整个 Widget

3. **WBP_TrackingStateOverlay (状态叠加层)**:
   - Z-Order 10（游戏画面之上，HUD Widget 之下）
   - SAFE/CAUTION: Hidden
   - DANGER: 四角红色晕影(15%透明度)
   - LOST: 四角蓝色晕影(10%透明度)
   - DETECTED: 全屏红色叠加(60%峰值) + "被发现" 文字(0.3s)
   - 状态切换: 0.2s 线性淡入淡出（DETECTED 除外——即时触发）

4. **WBP_LOSTCountdown (LOST 倒计时)**:
   - 位置: 屏幕中央上方
   - 格式: "目标失踪 XX.X 秒"
   - 颜色规则:
     - RemainingSeconds > BlinkThreshold(T_lost_grace*0.5): 蓝色(#0088FF)
     - RemainingSeconds <= BlinkThreshold: 蓝/白 0.5s 闪烁
     - RemainingSeconds <= 5.0: 橙色(#FF6600) + 字号120%
   - 目标找回: 0.5s 淡出消失

5. **DetectedFlashOverlay (DETECTED 特殊层)**:
   - Z-Order 50（最顶层，覆盖所有 UI）
   - 单次动画: 透明度 0→0.6→0，缓入缓出，总时长 DetectedFlashDurationSeconds(0.3s)
   - 覆盖对话/选项/所有其他 UI（EC-02）

6. **对话期间 HUD 不隐藏（EC-01）**:
   - DIALOGUE 状态切换时不调用 HUD Widget 的 SetVisibility(Hidden)
   - DetectionMeter/TargetIndicator/Overlay 持续渲染

## Acceptance Criteria
- [ ] AC-1: DetectionLevel=0.65 → 仪表填充 65%
- [ ] AC-2: TrackingState SAFE→CAUTION 时仪表颜色在 0.2s 内从绿色过渡到黄色（AC-01）
- [ ] AC-3: DANGER 状态下仪表脉冲频率约 2次/秒（0.5s 周期）
- [ ] AC-4: OnNearDetection 触发时仪表出现橙色外发光效果
- [ ] AC-5: 目标在屏幕外时显示方向箭头; LOST 状态显示蓝色箭头+距离
- [ ] AC-6: DETECTED 时全屏红色闪光在信号发出后 0.5s 内触发，Z-Order 高于所有其他 UI（AC-02）
- [ ] AC-7: LOST 状态进入时倒计时显示蓝色; 剩余15s时开始闪烁; 剩余5s时变橙色放大（AC-03）
- [ ] AC-8: 目标找回后倒计时 0.5s 淡出
- [ ] AC-9: DIALOGUE 状态下 HUD 仪表继续显示（EC-01）
- [ ] AC-10: 对话期间被 DETECTED 时闪光叠加在对话之上（EC-02）

## Test Evidence
- **Type**: Visual/Feel (Manual)
- **Path**: production/qa/evidence/S-050-detection-meter-screenshots.md
- **Required**: 截图展示 5 种状态下的仪表颜色、DETECTED 闪光、LOST 倒计时各阶段

## Dependencies
- Blocked by: S-049（UIHUD 骨架 + ScreenStateManager + Widget 空壳）
- Blocks: 无直接（可与 S-051/S-052/S-053 并行开发）
- Cross-Epic: E-006 S01（OnDetectionLevelChanged, OnTrackingStateChanged, OnNearDetection 事件源）, E-005 S02（GetTargetIndicatorData 轮询接口）
