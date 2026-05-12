# S-052: 任务结果界面 (评级动画 + 分数明细)

## Meta
- **Epic**: E-010 UI/HUD 系统
- **Type**: Visual/Feel
- **Priority**: P1
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- GDD S08 Section 3.8: MissionResultScreen 完整规则（黑屏淡入、评级字母动画、新纪录标记、分数明细展开、解锁通知、继续按钮、AutoSkip）
- GDD S08 Section 4.4: AutoSkip 进度条公式
- GDD S08 Section 4.5: 解锁通知展示间隔公式
- GDD S08 EC-04: AutoSkip 期间收到新解锁 → 重置倒计时
- GDD S08 EC-06: UnlockedItems 为空 → 跳过等待直接显示继续按钮
- GDD S08 AC-06: 任务结算评分展示
- TR-S08-006: 评级动画 0.4s，分数 breakdown，解锁卡片，AutoSkip 5s

## ADR Guidance
- ADR-002: 接收 S05 RESULT 状态推送 + OnUnlockTriggered; 回调 OnResultDismissed + OnResultScreenReady
- ADR-003: ResultAutoSkipSeconds, 动画时长参数来自 DA_UIHUDConfig
- ADR-012（待创建）: S10/S08 分数 breakdown 字段命名统一

## Control Manifest Rules
- P-01: Widget 只展示，不持有游戏逻辑
- S08-06: 禁止修改游戏状态
- P-04: 帧预算 <=1.0ms

## Description
实现全屏任务结果界面的完整展示流程：

1. **WBP_MissionResult**:
   - RESULT 状态进入时显示（Z-Order 40）

2. **展示序列**:
   - Phase 1: 全屏黑色背景淡入(0.5s)
   - Phase 2: 评级字母显示
     - 居中位置，从 0% 缩放至 100%，弹性缓出(EaseOutBack)，动画 0.4s
     - 颜色映射: S=#FFD700(金)+光效, A=#88CCFF(蓝白), B=#44BB44(绿), C=#AAAAAA(灰)
     - FAIL/ABANDONED: 不显示评级字母，显示"任务失败"/"任务放弃" 文字
   - Phase 3: 新纪录标记（bIsNewBestRating=true 时）
     - 字母旁金色 "★ 新纪录" 标签，淡入 0.2s
   - Phase 4: 分数明细展开（字母动画完成后 0.3s 开始）
     - 逐行从上至下淡入，每行间隔 0.1s:
       - 基础分: "+{BaseScore}" (白色)
       - 被发现惩罚: "{DetectionPenalty}" (红色, =0 时隐藏)
       - 时间奖励: "+{TimeBonus}" (绿色, =0 时隐藏)
       - 情报奖励: "+{IntelBonus}" (蓝色, =0 时隐藏)
       - 合计: "= {FinalScore}" (白色, 字号 120%)
   - Phase 5: 解锁通知（分数明细完成后触发 OnResultScreenReady → S05 开始推送）
     - 每条 FUnlockData 以卡片形式从右侧滑入(120px→0, 0.3s 缓出)
     - 显示解锁名称 + 图标
     - S05 控制推送间隔(1.5s)
   - Phase 6: 继续按钮
     - 所有解锁展示完毕后"继续"按钮淡入(0.3s)
     - AutoSkip 进度条（满→空，时长 ResultAutoSkipSeconds=5s）
     - 玩家按确认 或 AutoSkip 归零 → 回调 OnResultDismissed() → S05

3. **AutoSkip 逻辑**:
   - 进度条: Percent = 1.0 - (ElapsedSinceReady / ResultAutoSkipSeconds)
   - AutoSkip 期间收到新 FUnlockData → 重置倒计时(EC-04)
   - UnlockedItems 为空 → 跳过 Phase 5，直接 Phase 6(EC-06)

4. **FAIL/ABANDONED 特殊展示**:
   - 不显示评级字母
   - 不显示分数明细（无分数可展示）
   - 显示 "任务失败" 或 "任务放弃" 文字
   - 跳过解锁通知（失败无解锁）
   - 直接显示继续按钮 + AutoSkip

5. **FMissionResultData 数据绑定**:
   - Grade → 评级字母颜色+动画
   - ScoreBreakdown → 明细各行
   - UnlockedItems → 解锁卡片队列
   - bIsNewBestRating → 新纪录标记
   - bIsFail / bIsAbandoned → 失败/放弃展示路径

## Acceptance Criteria
- [ ] AC-1: 全屏黑色背景淡入约 0.5s（AC-06 步骤 2）
- [ ] AC-2: 评级字母弹性缩放动画约 0.4s，颜色与评级匹配（AC-06 步骤 3）
- [ ] AC-3: 分数明细逐行淡入（AC-06 步骤 4）
- [ ] AC-4: DetectionPenalty=0 时该行不显示（AC-06 步骤 5）
- [ ] AC-5: AutoSkip 进度条约 5s 后触发 OnResultDismissed（AC-06 步骤 6）
- [ ] AC-6: 新解锁到达时 AutoSkip 倒计时重置（EC-04）
- [ ] AC-7: UnlockedItems 为空时直接显示继续按钮（EC-06）
- [ ] AC-8: FAIL 运行时不显示评级字母和分数明细，显示"任务失败"
- [ ] AC-9: ABANDONED 运行时显示"任务放弃"（区别于失败）
- [ ] AC-10: OnResultScreenReady 在明细展示完成后被广播到 S05
- [ ] AC-11: 解锁卡片从右侧滑入动画可见

## Test Evidence
- **Type**: Visual/Feel (Manual + Screenshots)
- **Path**: production/qa/evidence/S-052-mission-result-screenshots.md
- **Required**: S/A/B/C 评级动画截图, FAIL 界面截图, AutoSkip 进度条截图, 解锁卡片截图

## Dependencies
- Blocked by: S-049（UIHUD 骨架 + RESULT 状态定义）, S-048（ScoringSystem 提供 FRatingData）
- Blocks: 无直接
- Cross-Epic: E-008 S10（OnRatingCalculated 提供 FRatingData）, E-003 S05（RESULT 宏状态 + OnUnlockTriggered + OnResultDismissed/OnResultScreenReady 接收方）
