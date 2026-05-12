# Epic: 评分与评价系统 (Scoring & Rating System)

## Epic ID
E-008

## Module
ScoringSystem (S10)

## GDD Source
- `design/gdd/scoring-rating-system.md`

## Governing ADRs
- **ADR-001**: GameInstanceSubsystem Pattern -- S10 实现为 `UScoringRatingSubsystem`
- **ADR-002**: Event Bus -- OnRatingCalculated Delegate; 订阅 S01 OnSuspicionEvent, S05 OnRunStarted/OnRunEnded
- **ADR-003**: DataAsset Configuration -- UScoringConfig DataAsset
- **ADR-004**: ObserverCore Shared Types -- ERatingGrade, FRatingData
- **ADR-005**: Initialization Order -- S10 PostInit Step 4（依赖 S05 恢复 BestRatings）

## Scope

### 包含
- `UScoringRatingSubsystem` 实现
- 运行时指标追踪 (FCurrentRunMetrics):
  - CautionCount（CAUTION 状态触发次数）
  - DangerCount（DANGER 状态触发次数）
  - ExposureTimeSeconds（非 SAFE 状态累计时间）
  - DurationSeconds（运行总时长）
  - PerfectPhases（完美跟踪阶段数）
  - PERIPHERAL_NOTICE 计数（仅记录不计分）
- 评分公式实现:
  - FinalScore = W_s*Stealth + W_e*Efficiency + W_x*Exposure + W_p*PerfectBonus
  - 权重之和 = 1.0
  - 零阶段配置: PerfectBonus 默认 100
- 评级判定:
  - FAIL 由 ERunResult 决定，非分数（成功运行保证 >= C）
  - 阈值: S >= 90, A >= 75, B >= 55, C >= 30
- BestRatings 管理（每角色每章节历史最佳）
- ScoringCalculator 组件（纯数学，可独立单元测试）
- UScoringConfig DataAsset 定义（权重、阈值参数）
- HandleSuspicionEvent() -- 订阅 S01 OnSuspicionEvent 累积统计
- HandleRunStarted() -- 重置 FCurrentRunMetrics
- HandleRunEnded() -- 触发评分计算
- OnRatingCalculated Delegate 广播（通知 S08 显示评级）
- RatingResult 回调（通知 S05 用于解锁检查）
- GetRatingDataForSave() / RestoreRatingData() -- S11 接口
- PostInit() 实现（恢复历史 BestRatings）

### 不包含
- 排行榜/在线排名
- 评分历史详细统计（仅保留最佳）
- 分数 Replay/重放
- 难度系数对评分的修正（MVP 固定难度）
- 评分界面动画（属于 E-010 UI Epic）

## Dependencies
- **E-001** (ObserverCore): ERatingGrade, FRatingData 类型 + Delegate
- **E-002** (Save System): S11 存储/恢复 BestRatings
- **E-003** (Run Loop): S05 OnRunStarted/OnRunEnded 事件
- **E-006** (Stealth Tracking): S01 OnSuspicionEvent 事件提供实时检测数据

## MVP Required
是 -- 评分是玩家表现反馈的核心，驱动重玩动力（追求更高评级）

## Estimated Effort
**S** (Small)
- 约 3-4 天
- 评分公式实现（纯数学，直接翻译 GDD）
- 运行时指标追踪（事件订阅 + 累加器）
- DataAsset 配置
- 单元测试（ScoringCalculator 覆盖所有边界条件）
- 与 S01/S05/S11 的集成

## Untraced Requirements
- OQ-06 (D-WARN-04): S10/S08 score breakdown 字段命名不一致 -- ADR-012 尚未创建
- TR-S10-004: PERIPHERAL_NOTICE "计数但不计分" -- 其用途未明确（是否影响叙事解锁？未来 patch 计入？）
- 零阶段配置（无 PhaseDefinitions 时）的完整行为：FRunConfig.PhaseDefinitions 为空数组时的评分逻辑
