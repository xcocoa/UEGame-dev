# S-047: ScoringSystem 模块骨架 + UScoringRatingSubsystem

## Meta
- **Epic**: E-008 评分与评价系统
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: S
- **Status**: Ready

## GDD Requirements
- GDD S10 Section 3.1: FCurrentRunMetrics 结构体定义（CautionEnterCount, DangerEnterCount, PeripheralNoticeCount, TotalExposureTime, MissionStartTime, MissionEndTime, TotalPhaseCount, PerfectPhaseCount）
- GDD S10 Section 3.1.1: SuspicionEvent 处理规则（CAUTION_ENTER/DANGER_ENTER/PERIPHERAL_NOTICE → 对应计数器++）
- GDD S10 Section 3.1.2: 曝露时长追踪规则（CAUTION/DANGER 状态时每帧累加 DeltaTime）
- GDD S10 Section 3.1.3: 阶段完美判定规则
- GDD S10 Section 3.1.4: 运行时长计算规则
- GDD S10 Section 3.2: 评级触发规则（OnRunEnded 后 Step 1→2→3）
- GDD S10 Section 3.3: ERatingGrade 枚举复用 S05 定义
- GDD S10 Section 6.1: 上游依赖 S01 OnSuspicionEvent + S05 OnRunStarted/OnRunEnded
- GDD S10 Section 6.2: 下游输出 OnRatingCalculated(FRatingData) + RatingResult 回调 + OnRatingDataForSave
- Architecture Section 4 S10: UGameInstanceSubsystem (UScoringRatingSubsystem)
- TR-S10-001~TR-S10-006: 全部技术需求

## ADR Guidance
- ADR-001: 实现为 UGameInstanceSubsystem（UScoringRatingSubsystem）
- ADR-002: 订阅 S01 OnSuspicionEvent + S05 OnRunStarted/OnRunEnded；广播 OnRatingCalculated
- ADR-003: 所有权重和阈值封装在 UScoringConfig DataAsset
- ADR-004: ERatingGrade, FRatingData, FCurrentRunMetrics 注册到 ObserverCore
- ADR-005: PostInit Step 4（依赖 S05 恢复 BestRatings）

## Control Manifest Rules
- S10-01: PostInit 接收存档数据，在 S03 PostInit 之后
- S10-02: 评分公式和权重完全来自 DataAsset
- S10-03: 评分结果变更时广播 OnRatingUpdated 事件
- S10-04: 实现为 UGameInstanceSubsystem
- G-01: 通过 GetGameInstance()->GetSubsystem<T>() 发现
- G-05: 跨系统通信通过事件总线
- G-09: 所有数值来自 DataAsset
- G-11: DataAsset UPROPERTY 包含 Category/ClampMin/ClampMax/ToolTip

## Description
创建 ScoringSystem 模块骨架和 UScoringRatingSubsystem 基础框架：

1. **ObserverCore 共享类型注册**:
   - ObserverEnums.h: 确认 ERatingGrade 已存在（C=1, B=2, A=3, S=4）
   - ObserverStructs.h: 添加 FCurrentRunMetrics, FRatingData, FRatingDataForSave, FScoreBreakdown（如未存在）
   - ObserverDelegates.h: 添加 FOnRatingCalculated

2. **ScoringSystem.Build.cs**:
   - 模块依赖: ObserverCore + UE4 Engine modules
   - 禁止依赖其他游戏模块

3. **UScoringRatingSubsystem (UGameInstanceSubsystem)**:
   - Initialize(): 订阅 S01 OnSuspicionEvent, S05 OnRunStarted, S05 OnRunEnded
   - Deinitialize(): 解除所有委托绑定
   - PostInit(const FProgressSaveData&): 恢复历史数据（MVP 为空壳）
   - HandleSuspicionEvent(FSuspicionEventData): 累加对应计数器
   - HandleRunStarted(FRunConfig): 重置 FCurrentRunMetrics + 记录 MissionStartTime + 记录 TotalPhaseCount
   - HandleRunEnded(ERunResult, FRunConfig): FAIL 判定 → 评分计算 → 广播结果
   - Tick(DeltaTime): 曝露时长追踪（查询 S01 当前 TrackingState）
   - FCurrentRunMetrics 成员变量
   - RatingResultCallback（S05 注册的回调）

4. **UScoringConfig (UDataAsset)**:
   - Weight_Stealth (0.45), Weight_Efficiency (0.25), Weight_Exposure (0.20), Weight_PerfectPhase (0.10)
   - CautionEnterPenalty (8.0), DangerEnterPenalty (20.0)
   - MaxExposureTimeSeconds (60.0)
   - Threshold_S (90), Threshold_A (75), Threshold_B (55), Threshold_C (30)
   - 所有字段带 ClampMin/ClampMax/ToolTip
   - Initialize 时验证权重和=1.0 + 阈值递减

5. **GetRatingDataForSave() / RestoreRatingData()**: S11 接口空壳

6. **目录结构**:
   ```
   Source/ScoringSystem/
   ├── ScoringSystem.Build.cs
   ├── Public/
   │   ├── ScoringRatingSubsystem.h
   │   └── ScoringConfig.h
   └── Private/
       ├── ScoringRatingSubsystem.cpp
       └── ScoringCalculator.h/.cpp (空壳)
   ```

## Acceptance Criteria
- [ ] AC-1: ScoringSystem 模块编译通过
- [ ] AC-2: UScoringRatingSubsystem 可通过 GetGameInstance()->GetSubsystem<UScoringRatingSubsystem>() 获取
- [ ] AC-3: HandleSuspicionEvent(CAUTION_ENTER) 后 Metrics.CautionEnterCount=1
- [ ] AC-4: HandleSuspicionEvent(DANGER_ENTER) 后 Metrics.DangerEnterCount=1
- [ ] AC-5: HandleSuspicionEvent(PERIPHERAL_NOTICE) 后 Metrics.PeripheralNoticeCount=1（仅记录）
- [ ] AC-6: HandleRunStarted 后 FCurrentRunMetrics 全部重置为 0
- [ ] AC-7: UScoringConfig 加载时权重和 !=1.0 → Error 日志 + 使用默认值
- [ ] AC-8: UScoringConfig 加载时阈值非递减 → Error 日志 + 使用默认值
- [ ] AC-9: ScoringSystem.Build.cs 不依赖 StealthSystem/AIBehavior 等其他游戏模块

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/scoring/scoring_subsystem_lifecycle_test.cpp, tests/unit/scoring/scoring_event_accumulate_test.cpp, tests/unit/scoring/scoring_config_validation_test.cpp

## Dependencies
- Blocked by: E-001 ObserverCore（共享类型，已完成）, E-006 StealthSystem S01（OnSuspicionEvent 事件源，已完成 Sprint 3）, E-003 RunLoop S05（OnRunStarted/OnRunEnded，已完成 Sprint 2）
- Blocks: S-048（评分公式计算依赖骨架和 Metrics 累积）
- Cross-Epic: E-006 S01（订阅 OnSuspicionEvent）, E-003 S05（订阅 OnRunStarted/OnRunEnded, RatingResult 回调）
