# S-051: 对话界面 (Typewriter + Choice Panel)

## Meta
- **Epic**: E-010 UI/HUD 系统
- **Type**: UI
- **Priority**: P0 (blocker)
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- GDD S08 Section 3.6: DialoguePanel 完整规则（打字机效果、Duration=-1 等待确认、Duration>0 自动推进、提前跳过逻辑、OnDialogueFinished 回调）
- GDD S08 Section 3.7: ChoicePanel 完整规则（选项状态、键盘/手柄导航、鼠标支持、确认回调、0选项防御）
- GDD S08 Section 4.2: 打字机推进速度公式 CharsThisFrame = TypewriterCharsPerSecond * DeltaTime
- GDD S08 EC-03: ChoiceData 0 个可见选项 → 立即回调 NAME_None
- GDD S08 EC-07: 连续快按确认的 debounce 规则
- GDD S08 AC-04: 对话打字机效果与跳过逻辑
- GDD S08 AC-05: 选项灰显与隐藏规则
- GDD S08 AC-08: CHOICE 状态输入锁定
- TR-S08-004: 打字机 30 chars/sec，第一次确认显示全文，第二次推进
- TR-S08-005: CHOICE 状态 S07 移动输入禁用（via OnUIStateChanged）

## ADR Guidance
- ADR-002: 接收 S03 OnDialogueStart/OnChoiceRequired 事件; 回调 OnDialogueFinished/OnChoiceSelected 到 S03
- ADR-003: TypewriterCharsPerSecond, InputDebounceDurationMs 等参数来自 DA_UIHUDConfig

## Control Manifest Rules
- P-01: Widget 只订阅事件，不写入游戏状态
- S08-01: 通过订阅事件获取数据
- S08-06: 禁止调用写操作接口
- S08-04: 帧预算 <=1.0ms（对话+选项应占 <=0.3ms）

## Description
实现对话界面和选择界面的完整交互逻辑：

1. **WBP_DialoguePanel**:
   - 覆盖屏幕下方 25%，背景 #00000099
   - **说话人标签**: NARRATOR→"旁白"(#AAAAAA), 其他→角色名(#FFFFFF)
   - **打字机效果**:
     - 每帧推进字符数 = TypewriterCharsPerSecond * DeltaTime
     - 累积余量机制（每帧向下取整，余量累积到下帧）
     - 字符滑入动画（从右 4px 偏移淡入）
   - **Duration=-1（等待确认）**:
     - 打字机完成后显示 ▼ 闪烁图标(1.0s 周期)
     - 等待玩家确认键(Enter/手柄A)
   - **Duration>0（自动推进）**:
     - 打字机完成后自动等 Duration 秒推进
     - 玩家可提前按确认跳过等待
   - **提前跳过打字机**:
     - 打字机未完成时按确认 → 立即显示完整文字（不推进下一条）
     - 已完整时按确认 → 推进下一条
   - **Debounce**: InputDebounceDurationMs(150ms) 间隔内忽略多余按键（EC-07）
   - **最后一条完毕**: 回调 OnDialogueFinished() → S03，面板 0.3s 淡出

2. **WBP_ChoicePanel**:
   - 覆盖屏幕下方 40%（替换 DialoguePanel），背景同上
   - **选项渲染规则**:
     - bIsHiddenUntilFlag=true + 未满足 → 完全不渲染
     - bIsHiddenUntilFlag=false + 未满足 → 灰色(#888888) + LockedHintText(#555555 斜体)，不可选
     - RequiredFlags 满足 → 白色(#FFFFFF)，可选
   - **键盘/手柄导航**:
     - 上下方向键在可选选项间移动焦点（跳过灰显项）
     - Enter/A 键确认
   - **焦点高亮**: 文字加粗 + 背景 #FFFFFF15
   - **鼠标支持**: 悬停触发焦点，点击可选项确认
   - **确认后**: 隐藏面板 → 回调 OnChoiceSelected(OptionID) → S03
   - **0选项防御（EC-03）**: 所有选项被隐藏 → 立即回调 OnChoiceSelected(NAME_None) + Warning 日志
   - 最大显示 4 选项（MVP 上限）

3. **状态机集成**:
   - DIALOGUE 状态进入: ScreenStateManager 显示 DialoguePanel
   - CHOICE 状态进入: 隐藏 DialoguePanel + 显示 ChoicePanel + OnUIStateChanged(true)
   - CHOICE 退出: 隐藏 ChoicePanel + OnUIStateChanged(false) + 恢复 HUD_ACTIVE

4. **输入处理**:
   - DIALOGUE 状态: 确认键处理 → 打字机跳过/下一条
   - CHOICE 状态: 方向键导航 + 确认键选择 + 鼠标交互
   - 非 DIALOGUE/CHOICE 状态: 不响应对话输入

## Acceptance Criteria
- [ ] AC-1: 对话文字以约 30 字/秒速度逐字显示（±5 字容差）（AC-04 步骤 2）
- [ ] AC-2: 打字机未完成时按确认 → 立即显示全文，不推进下一条（AC-04 步骤 3-4）
- [ ] AC-3: 打字机已完成时按确认 → 推进下一条（AC-04 步骤 5-6）
- [ ] AC-4: Duration>0 的对话行在打字机完成后自动等待 Duration 秒推进
- [ ] AC-5: 可选选项显示白色，不可选(灰显)显示 #888888 + 提示文字（AC-05 步骤 4）
- [ ] AC-6: bIsHiddenUntilFlag=true 的未满足选项完全不渲染（AC-05 步骤 3）
- [ ] AC-7: 方向键导航跳过灰显选项，只在可选项间移动
- [ ] AC-8: CHOICE 进入时角色不可移动; 退出时恢复移动（AC-08）
- [ ] AC-9: 0 可见选项时立即回调 OnChoiceSelected(NAME_None)（EC-03）
- [ ] AC-10: InputDebounceDurationMs 内连续快按只响应一次
- [ ] AC-11: 所有对话行播完后 OnDialogueFinished 被回调到 S03

## Test Evidence
- **Type**: UI (Manual walkthrough)
- **Path**: production/qa/evidence/S-051-dialogue-choice-walkthrough.md
- **Required**: 记录打字机效果截图、选项状态截图、输入锁定验证

## Dependencies
- Blocked by: S-049（UIHUD 骨架 + ScreenStateManager + DIALOGUE/CHOICE 状态定义）
- Blocks: 无直接
- Cross-Epic: E-007 S03（OnDialogueStart/OnChoiceRequired 事件源, OnDialogueFinished/OnChoiceSelected 回调目标）, E-004 S07（OnUIStateChanged 消费者）
