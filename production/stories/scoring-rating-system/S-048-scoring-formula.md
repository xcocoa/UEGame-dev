# S-048: 4维评分公式和 S/A/B/C/FAIL 等级计算

## Meta
- **Epic**: E-008 评分与评价系统
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- GDD S10 Section 4.1: FinalScore = W_s*StealthScore + W_e*EfficiencyScore + W_x*ExposureScore + W_p*PerfectBonus
- GDD S10 Section 4.2: StealthScore = max(0, 100 - CautionPenalty - DangerPenalty)
- GDD S10 Section 4.3: EfficiencyScore = CLAMP(TargetDuration/ActualDuration * 100, 0, 100)
- GDD S10 Section 4.4: ExposureScore = max(0, 100*(1 - TotalExposureTime/MaxExposureTime))
- GDD S10 Section 4.5: PerfectBonus = (TotalPhaseCount==0 ? 100 : 100*PerfectPhaseCount/TotalPhaseCount)
- GDD S10 Section 4.6: 评级阈值 S>=90, A>=75, B>=55, C>=30; FinalScore<30+SUCCESS → 仍输出 C
- GDD S10 Section 5.1: ABANDONED 视同 FAIL
- GDD S10 Section 5.2: ZeroDuration → ActualDuration 强制为 1.0f
- GDD S10 Section 5.3: NoPhases → PerfectBonus=100
- GDD S10 Section 5.4: 连续 SuspicionEvent 不去重
- GDD S10 Section 5.7: 边界值 >= Threshold 归属较高评级
- GDD S10 AC (S10-AUTO-01 ~ S10-AUTO-10): 全部自动化测试场景
- TR-S10-001: 加权公式
- TR-S10-002: FAIL 由 ERunResult 决定
- TR-S10-003: 阈值定义
- TR-S10-004: PERIPHERAL_NOTICE 不计分
- TR-S10-005: 零阶段 PerfectBonus=100
- TR-S10-006: 所有参数来自 UScoringConfig DataAsset

## ADR Guidance
- ADR-003: 权重、惩罚值、阈值全部来自 UScoringConfig DataAsset
- ADR-002: 计算完成后广播 OnRatingCalculated(FRatingData) + 执行 RatingResultCallback

## Control Manifest Rules
- S10-02: 评分公式和权重完全来自 DataAsset
- S10-03: 评分结果广播 OnRatingUpdated
- G-09: 禁止硬编码数值
- N-15: 禁止在 C++ 中硬编码游戏数值常量

## Description
实现 ScoringCalculator 纯数学类和完整的评分→评级计算流程：

1. **ScoringCalculator 类（纯数学，无状态，可独立单测）**:
   - CalculateStealthScore(CautionCount, DangerCount, P_c, P_d) → float [0,100]
   - CalculateEfficiencyScore(TargetDuration, ActualDuration) → float [0,100]
   - CalculateExposureScore(TotalExposureTime, MaxExposureTime) → float [0,100]
   - CalculatePerfectBonus(PerfectPhaseCount, TotalPhaseCount) → float [0,100]
   - CalculateFinalScore(StealthScore, EfficiencyScore, ExposureScore, PerfectBonus, Weights) → float [0,100]
   - DetermineGrade(FinalScore, Thresholds) → ERatingGrade (S/A/B/C)
   - 所有输入参数化（无全局状态、无 DataAsset 直接引用 — 由 Subsystem 传入）

2. **UScoringRatingSubsystem::HandleRunEnded 完整流程**:
   - Step 1: FAIL 判定 — ERunResult 非 RUN_SUCCESS → 输出 FAIL，跳过计算
   - Step 2: 记录 MissionEndTime
   - Step 3: ActualDuration 计算 + ZeroDuration 保护（强制 1.0f）
   - Step 4: 从 UScoringConfig 读取所有参数
   - Step 5: 调用 ScoringCalculator 四维计算
   - Step 6: 调用 CalculateFinalScore
   - Step 7: 调用 DetermineGrade（含边界值处理: FinalScore<30+SUCCESS → C）
   - Step 8: 构建 FRatingData（Grade, bIsFail, bIsAbandoned, FinalScore, CautionCount, DangerCount, ActualDuration, PerfectPhases, TotalPhases）
   - Step 9: 广播 OnRatingCalculated(FRatingData)
   - Step 10: 执行 RatingResultCallback（返回 ERatingGrade 给 S05）
   - Step 11: 广播 OnRatingDataForSave（给 S11）

3. **FAIL/ABANDONED 特殊处理**:
   - ERunResult == ABANDONED: bIsAbandoned=true, bIsFail=true
   - ERunResult != RUN_SUCCESS: bIsFail=true, 不计算分数
   - 仍广播 OnRatingCalculated（S08 需要知道 FAIL/ABANDONED）

4. **浮点精度处理**:
   - 阈值比较: FinalScore >= Threshold - KINDA_SMALL_NUMBER
   - 权重验证: |sum - 1.0| < KINDA_SMALL_NUMBER

## Acceptance Criteria
- [ ] AC-1: 完美运行（0 CAUTION, 0 DANGER, Duration=Target, 0 曝露, 3/3 完美阶段）→ FinalScore=100, Grade=S（S10-AUTO-01）
- [ ] AC-2: 2 CAUTION + 1 DANGER + Duration=400s/300s + 曝露20s + 2/3完美 → FinalScore≈70.5, Grade=B（S10-AUTO-02）
- [ ] AC-3: ERunResult=REASON_DETECTED → 返回 FAIL, 不执行分数计算（S10-AUTO-03）
- [ ] AC-4: ERunResult=ABANDONED → bIsAbandoned=true, bIsFail=true（S10-AUTO-04）
- [ ] AC-5: ActualDuration=0 → 强制为 1.0f, 不崩溃, 输出 Warning（S10-AUTO-05）
- [ ] AC-6: TotalPhaseCount=0 → PerfectBonus=100（S10-AUTO-06）
- [ ] AC-7: FinalScore=90.0 → Grade=S（边界归属高评级）（S10-AUTO-07）
- [ ] AC-8: FinalScore=29.9 + RUN_SUCCESS → Grade=C（成功运行不输出 FAIL）（S10-AUTO-08）
- [ ] AC-9: 权重之和!=1.0 → Error 日志 + 使用默认权重（S10-AUTO-09）
- [ ] AC-10: 连续 3 次 SuspicionEvent(CAUTION_ENTER)（间隔<=0.05s）→ CautionEnterCount=3（S10-AUTO-10）
- [ ] AC-11: 完整流程：S01 广播 2 次 SuspicionEvent → S05 广播 OnRunEnded(RUN_SUCCESS) → OnRatingCalculated 被广播 + RatingResult 回调被执行（S10-INT-01）
- [ ] AC-12: PERIPHERAL_NOTICE 累计但不影响 StealthScore 计算

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/scoring/scoring_formula_test.cpp, tests/unit/scoring/scoring_fail_test.cpp, tests/unit/scoring/scoring_edge_test.cpp, tests/unit/scoring/scoring_threshold_test.cpp, tests/unit/scoring/scoring_config_test.cpp, tests/unit/scoring/scoring_event_test.cpp

## Dependencies
- Blocked by: S-047（ScoringSystem 骨架 + UScoringConfig + Metrics 累积）
- Blocks: E-010 S-052（任务结果界面需要 FRatingData 数据驱动）
- Cross-Epic: E-003 S05（RatingResult 回调触发 S05 Step 5 BestRating 更新）, E-010 S08（OnRatingCalculated 驱动结果界面显示）, E-002 S11（OnRatingDataForSave 持久化）
