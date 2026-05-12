# Epic: UI/HUD 系统 (UI/HUD System)

## Epic ID
E-010

## Module
UIHUD (S08)

## GDD Source
- `design/gdd/ui-hud-system.md`

## Governing ADRs
- **ADR-001**: GameInstanceSubsystem Pattern -- S08 通过 UMG Widget 系统实现（非 Subsystem），由 S05 状态驱动
- **ADR-002**: Event Bus -- S08 订阅 S01/S02/S03/S05/S10 多个 Delegate; S08 暴露 OnUIStateChanged, OnDialogueFinished, OnChoiceSelected, OnResultDismissed
- **ADR-003**: DataAsset Configuration -- DA_UIHUDConfig DataAsset
- **ADR-004**: ObserverCore Shared Types -- EScreenState, FRatingData, FLobbyMenuData, FTargetIndicatorData

## Scope

### 包含
- UIHUDManager / ScreenStateManager 实现
- Screen 状态机: LOBBY / HUD_ACTIVE / DIALOGUE / CHOICE / RESULT
- Widget 实现（全部纯展示，零游戏逻辑）:
  - WBP_DetectionMeter:
    - 弧形进度条
    - 颜色映射到 TrackingState
    - 0.2s 颜色 Lerp 平滑
  - WBP_TargetIndicator:
    - 目标方向/距离指示
    - 屏幕内/屏幕外模式切换
  - WBP_DialoguePanel:
    - 打字机文本效果（30 chars/sec）
    - 第一次确认显示全文，第二次推进
  - WBP_ChoicePanel:
    - 选择项显示
    - S07 移动输入禁用（通过 OnUIStateChanged）
  - WBP_MissionResult:
    - 评级字母动画（0.4s）
    - 分数细分展示
    - 解锁通知（1.5s 间隔）
    - AutoSkip 5s 倒计时 + Continue 按钮
  - WBP_LobbyMenu:
    - 角色/章节选择界面
    - 章节状态可视化（LOCKED/AVAILABLE/COMPLETED/MASTERED）
    - 最佳评级显示
- DETECTED 覆盖层:
  - Z-Order 50 即时闪烁
  - 覆盖所有其他 UI
- OnUIStateChanged Delegate（通知 S07 输入阻断）
- OnDialogueFinished / OnChoiceSelected Delegate（通知 S03）
- RunStartCommand 回调（通知 S05 开始运行）
- OnResultDismissed 回调（通知 S05 关闭结果界面）
- DA_UIHUDConfig DataAsset（TypewriterSpeed, ColorLerpDuration 等参数）
- 事件绑定:
  - 订阅 S01: OnDetectionLevelChanged, OnTrackingStateChanged, OnNearDetection
  - 订阅 S02: GetTargetIndicatorData() 轮询
  - 订阅 S03: OnDialogueStart, OnChoiceRequired
  - 订阅 S05: OnUnlockTriggered, LobbyMenuData, 宏观状态变化
  - 订阅 S10: OnRatingCalculated

### 不包含
- 角色自定义 UI（S04 负责，MVP 最小子集）
- 设置菜单（音频/视频/控制）
- CommonUI 框架（UE5 迁移后考虑）
- 游戏内教程/提示系统
- 过场动画播放器
- 多语言文本框架

## Dependencies
- **E-001** (ObserverCore): 共享类型 + Delegate 定义
- **E-003** (Run Loop): S05 提供 LobbyMenuData、宏观状态
- **E-006** (Stealth Tracking): S01 提供 DetectionLevel, TrackingState 数据
- **E-005** (Character AI): S02 提供 TargetIndicatorData
- **E-007** (Branching Narrative): S03 触发 DialogueStart, ChoiceRequired
- **E-008** (Scoring & Rating): S10 提供 RatingData

## MVP Required
是 -- Presentation 层必需，玩家所有交互的可视化反馈

## Estimated Effort
**L** (Large)
- 约 8-12 天
- 6 个 Widget Blueprint 设计和实现
- Screen 状态机（含所有转换逻辑）
- 打字机文本效果
- 弧形 DetectionMeter（自定义 Slate/UMG 绘制）
- 评级动画和分数细分展示
- 大量事件绑定和数据流通
- UMG 布局和响应式设计
- Blueprint 与 C++ 混合开发

## Untraced Requirements
- OQ-06 (D-WARN-04): S10/S08 score breakdown 字段命名统一 -- ADR-012 尚未创建
- HUD 元素的响应式布局：不同分辨率下的自适应行为（16:9 / 21:9 / 4:3）
- 色盲友好模式：DetectionMeter 的颜色方案是否需要替代色板
- 手柄导航：LOBBY/CHOICE/RESULT 界面的游戏手柄焦点导航逻辑
- 过渡动画：Screen 状态切换之间的过渡效果（淡入淡出/滑动）
- 性能预算：UMG Widget 渲染 Tick 在 1.0ms 帧预算内，大量 Widget 同时可见时的优化策略
