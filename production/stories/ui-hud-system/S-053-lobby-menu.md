# S-053: 大厅菜单 (角色/章节选择)

## Meta
- **Epic**: E-010 UI/HUD 系统
- **Type**: UI
- **Priority**: P1
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- GDD S08 Section 3.9: LobbyMenuScreen 完整规则（角色列表、章节卡片、状态视觉、焦点导航、RunStartCommand）
- GDD S08 EC-08: LobbyMenuData.AvailableCharacters 为空 → 加载中占位 + 重试 3 次
- GDD S08 AC-07: 大厅章节状态视觉
- Architecture Section 5.5: Complete Run Loop Flow — LOBBY 状态

## ADR Guidance
- ADR-002: 接收 S05 LobbyMenuData 推送; 发送 RunStartCommand(CharacterID, ChapterIdx) → S05
- ADR-003: UI 布局参数（卡片高度、进度条颜色等）来自 DA_UIHUDConfig

## Control Manifest Rules
- P-01: Widget 只展示 S05 推送的数据，不主动查询
- S08-06: 禁止修改游戏状态
- S08-01: 通过事件获取数据
- P-04: 帧预算 <=1.0ms

## Description
实现大厅菜单界面，显示角色/章节选择并驱动运行开始：

1. **WBP_LobbyMenu 布局**:
   - 左侧 30%: 角色列表
     - 每角色一行: 圆形头像(64x64px) + CharacterDisplayName
     - MVP 仅 1 角色，但布局支持多角色扩展
   - 右侧 70%: 选中角色的章节卡片列表（纵向排布）

2. **章节卡片（每张 80px 高）**:
   - **内容元素**:
     - 标题 ChapterTitle（左, 字号100%）
     - BestRating 字母（右上, 颜色同评分界面; None→"--"）
     - ObservationProgress 进度条（底部, 宽=卡片宽, 高4px, 颜色#2288FF, 背景#222222）
     - CompletionCount（左下, "已通关 {N} 次", #AAAAAA）
     - bIntelBonusReady=true → 进度条旁金色闪烁 ★

3. **章节状态视觉**:
   - **Locked**: 卡片60%透明度 + 标题#666666 + 锁图标 + 不可点击
   - **Available**: 正常颜色 + 无特殊标记 + 可点击
   - **Completed**: 标题#FFFFFF + 绿色 ✓ 右下
   - **Mastered**: 标题#FFD700(金) + 金色 ✓✓ 右下

4. **焦点导航**:
   - 左右方向键: 角色列表 ↔ 章节列表 焦点区域切换
   - 上下方向键: 各自列表内移动
   - Enter/A: 确认选择（在章节列表中触发 RunStartCommand）
   - Locked 章节: 焦点可停留但确认无效（提示音 / 微抖动反馈）

5. **RunStartCommand 发出**:
   - 焦点在 Available/Completed/Mastered 章节卡片时按确认
   - 发送 RunStartCommand(CharacterID, ChapterIndex) → S05
   - 屏幕淡出 → ScreenStateManager 切换至 HUD_ACTIVE

6. **空数据防御（EC-08）**:
   - AvailableCharacters 为空: 显示 "正在加载角色数据..." 占位文字
   - 禁用所有交互
   - 每 0.5s 重新请求 S05 数据，最多重试 3 次
   - 3 次失败: 显示 "数据加载失败，请重启游戏"

7. **数据刷新规则**:
   - 每次进入 LOBBY 状态时 S05 推送全量 FLobbyMenuData
   - 卡片数据绑定: 遍历 Chapters 数组动态生成卡片 Widget

## Acceptance Criteria
- [ ] AC-1: Locked 章节半透明 + 锁图标 + 不可点击（AC-07 步骤 1）
- [ ] AC-2: Available 章节正常颜色，可点击（AC-07 步骤 1）
- [ ] AC-3: Completed 章节显示 ✓ 标记（AC-07 步骤 1）
- [ ] AC-4: Mastered 章节金色标题 + ✓✓（AC-07 步骤 1）
- [ ] AC-5: bIntelBonusReady=true 时显示金色 ★（AC-07 步骤 2）
- [ ] AC-6: ObservationProgress 进度条宽度与数值一致（50%≈半宽,误差<=2px）（AC-07 步骤 3）
- [ ] AC-7: 焦点在 Available 章节按确认 → RunStartCommand 被发送到 S05
- [ ] AC-8: 焦点在 Locked 章节按确认 → 无反应（不发送 RunStartCommand）
- [ ] AC-9: AvailableCharacters 为空时显示加载占位文字（EC-08）
- [ ] AC-10: 左右方向键正确切换焦点区域（角色列表↔章节列表）
- [ ] AC-11: BestRating 显示对应颜色字母; None 显示 "--"

## Test Evidence
- **Type**: UI (Manual walkthrough)
- **Path**: production/qa/evidence/S-053-lobby-menu-walkthrough.md
- **Required**: 截图展示 4 种章节状态视觉、焦点导航流程录屏、RunStartCommand 触发验证

## Dependencies
- Blocked by: S-049（UIHUD 骨架 + LOBBY 状态定义）
- Blocks: 无直接
- Cross-Epic: E-003 S05（FLobbyMenuData 推送, RunStartCommand 接收方, LOBBY 宏状态控制）
