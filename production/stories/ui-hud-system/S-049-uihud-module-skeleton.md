# S-049: UIHUD 模块骨架 + 屏幕状态机

## Meta
- **Epic**: E-010 UI/HUD 系统
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- GDD S08 Section 3.1: 屏幕状态机（LOBBY / HUD_ACTIVE / DIALOGUE / CHOICE / RESULT）
- GDD S08 Section 3.1: 状态切换规则（触发条件 + 退出条件）
- GDD S08 Section 3.1: CHOICE 状态输入锁定（S07 SetMovementInputEnabled）
- GDD S08 Section 3.1: 异常终止时强制跳转 RESULT
- GDD S08 Section 3.10: Z-Order 层级定义
- GDD S08 Section 6.1: 输入依赖（订阅 S01/S02/S03/S05/S10 事件）
- GDD S08 Section 6.2: 输出依赖（回调 S03/S05/S07）
- Architecture Section 4 S08: UIHUDManager, ScreenStateManager
- TR-S08-001: Screen 状态机 LOBBY/HUD_ACTIVE/DIALOGUE/CHOICE/RESULT
- TR-S08-002: 纯展示架构 — 零游戏逻辑

## ADR Guidance
- ADR-002: S08 订阅多系统事件（S01/S02/S03/S05），暴露 OnUIStateChanged/OnDialogueFinished/OnChoiceSelected/RunStartCommand/OnResultDismissed
- ADR-003: DA_UIHUDConfig DataAsset 存储所有 UI 参数
- ADR-004: EScreenState 注册到 ObserverCore
- ADR-005: S08 PostInit Step 6（最后初始化）

## Control Manifest Rules
- P-01: S08 只能订阅事件总线，禁止直接查询游戏状态或调用 Core/Feature 写操作
- P-02: S08 是允许订阅高层事件的唯一 Presentation 层组件
- P-03: S08 PostInit 最后执行（Step 6）
- P-04: S08 每帧预算不超过 1.0ms
- P-06: Presentation 层不得修改任何游戏状态枚举
- S08-01: 只通过订阅事件获取数据，禁止主动轮询（S02 TargetIndicator 例外）
- S08-02: 允许订阅所有层级事件
- S08-05: UI 配置来自 DataAsset
- S08-06: 禁止修改游戏状态或调用写操作
- N-03/N-04: Foundation/Core 层不订阅 Presentation 事件

## Description
创建 UIHUD 模块骨架，实现屏幕状态机和全局 Widget 生命周期管理：

1. **ObserverCore 共享类型**:
   - ObserverEnums.h: 添加 EScreenState (LOBBY, HUD_ACTIVE, DIALOGUE, CHOICE, RESULT)
   - ObserverDelegates.h: 添加 FOnUIStateChanged, FOnDialogueFinished, FOnChoiceSelected, FOnResultDismissed, FOnResultScreenReady

2. **UIHUD.Build.cs**:
   - 模块依赖: ObserverCore + UMG + Slate + UE4 Engine
   - 禁止依赖其他游戏模块

3. **ScreenStateManager 类**:
   - 管理 EScreenState 枚举当前值
   - TransitionTo(NewState): 执行状态切换（隐藏旧 Widget → 显示新 Widget，间隔<=1 帧）
   - 状态转换规则强制（非法转换 → Warning 日志 + 拒绝）
   - CHOICE 进入时: 广播 OnUIStateChanged(true) → S07 禁用输入
   - CHOICE 退出时: 广播 OnUIStateChanged(false) → S07 恢复输入
   - DETECTED 覆盖: 任何状态下收到 DETECTED → Z-Order 50 闪光叠加

4. **UIHUDManager 类（主管理器）**:
   - PostInit(): 在所有系统就绪后最后初始化
   - 事件绑定注册:
     - 订阅 S01: OnDetectionLevelChanged, OnTrackingStateChanged, OnNearDetection
     - 订阅 S03: OnDialogueStart, OnChoiceRequired
     - 订阅 S05: 宏状态变更, OnUnlockTriggered, LobbyMenuData
   - 回调暴露:
     - OnDialogueFinished() → S03
     - OnChoiceSelected(OptionID) → S03
     - RunStartCommand(CharacterID, ChapterIdx) → S05
     - OnResultDismissed() → S05
     - OnResultScreenReady → S05
     - OnUIStateChanged(bIsOpen) → S07
   - Widget 工厂: 创建各 Widget Blueprint 实例并分配 Z-Order

5. **DA_UIHUDConfig (UDataAsset)**:
   - TypewriterCharsPerSecond (30)
   - DialoguePanelFadeInSeconds (0.3)
   - ChoicePanelFadeInSeconds (0.2)
   - ResultAutoSkipSeconds (5.0)
   - DetectionColorLerpSeconds (0.2)
   - 所有 GDD Section 7 参数
   - 带 ClampMin/ClampMax/ToolTip

6. **Z-Order 分配常量（DA_UIHUDConfig 中）**:
   - TrackingStateOverlay: 10
   - HUD Widgets (Meter/Indicator/Countdown): 20
   - DialoguePanel / ChoicePanel: 30
   - MissionResult / LobbyMenu: 40
   - DetectedFlashOverlay: 50

7. **目录结构**:
   ```
   Source/UIHUD/
   ├── UIHUD.Build.cs
   ├── Public/
   │   ├── UIHUDManager.h
   │   └── ScreenStateManager.h
   └── Private/
       ├── UIHUDManager.cpp
       ├── ScreenStateManager.cpp
       └── Widgets/
           ├── WBP_DetectionMeter.h/.cpp (空壳)
           ├── WBP_TargetIndicator.h/.cpp (空壳)
           ├── WBP_DialoguePanel.h/.cpp (空壳)
           ├── WBP_ChoicePanel.h/.cpp (空壳)
           ├── WBP_MissionResult.h/.cpp (空壳)
           └── WBP_LobbyMenu.h/.cpp (空壳)
   ```

## Acceptance Criteria
- [ ] AC-1: UIHUD 模块编译通过
- [ ] AC-2: ScreenStateManager 初始状态为 LOBBY
- [ ] AC-3: TransitionTo(HUD_ACTIVE) 成功切换，旧 Widget 隐藏新 Widget 显示
- [ ] AC-4: TransitionTo(CHOICE) 时 OnUIStateChanged(true) 被广播
- [ ] AC-5: TransitionTo 离开 CHOICE 时 OnUIStateChanged(false) 被广播
- [ ] AC-6: 非法状态转换（如 LOBBY→RESULT）被拒绝并输出 Warning
- [ ] AC-7: UIHUDManager PostInit 在所有其他系统之后执行（Step 6）
- [ ] AC-8: 事件绑定注册后，收到 S01 OnTrackingStateChanged 时不崩溃
- [ ] AC-9: DA_UIHUDConfig 参数可在编辑器中调整
- [ ] AC-10: 所有 Widget 空壳类编译通过且可实例化
- [ ] AC-11: UIHUD.Build.cs 不依赖 StealthSystem/AIBehavior/NarrativeSystem 等游戏模块

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/ui/screen_state_machine_test.cpp, tests/unit/ui/ui_event_binding_test.cpp

## Dependencies
- Blocked by: E-001 ObserverCore（共享类型，已完成）
- Blocks: S-050（DetectionMeter 需要状态机框架）, S-051（Dialogue 需要状态机 DIALOGUE 状态）, S-052（Result 需要 RESULT 状态）, S-053（Lobby 需要 LOBBY 状态）
- Cross-Epic: E-006 S01（OnDetectionLevelChanged 等事件源）, E-007 S03（OnDialogueStart/OnChoiceRequired）, E-003 S05（宏状态 + LobbyMenuData）, E-004 S07（OnUIStateChanged 消费者）
