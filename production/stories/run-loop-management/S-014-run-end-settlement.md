# S-014: RUN_END 10 步结算序列

## Meta
- **Epic**: E-003 Run Loop Management
- **Type**: Logic
- **Priority**: P0
- **Effort**: L
- **Status**: Ready

## GDD Requirements
- TR-S05-006: RUN_END 结算 Steps 1-10，S03 settlement 必须在 Step 7 之前完成
- TR-S05-001: RUN_END -> RESULT 转换在结算完成后自动触发

## ADR Guidance
- ADR-002: OnRunEnded(ERunResult, FRunConfig) 广播给 S03 和 S10
- ADR-005: S05 等待 S10 RatingResult 回调后再继续 Step 5+

## Control Manifest Rules
- G-05: 跨系统通信通过 Multicast Delegate
- G-06: FOnRunEnded, FOnUnlockTriggered 命名规范
- S05-02: 运行参数来自 DataAsset
- S05-03: 运行状态变更广播事件
- N-15: 禁止硬编码（如解锁条件阈值）

## Description
实现 RUN_END 状态的完整 10 步结算序列：
1. **Step 1**: 记录运行结果类型 (SUCCESS / FAIL / ABANDONED) 到临时变量
2. **Step 2**: TotalRunsAttempted[CharID][ChapterIdx] += 1
3. **Step 3**: 广播 OnRunEnded(Result, RunConfig) → 通知 S03 叙事推进、S10 计算评分
4. **Step 4**: 等待 S10 RatingResult 回调（设超时保护 5s，超时默认为 C 级）
5. **Step 5**: if SUCCESS: CompletionCount++, BestRating 更新, ObservationProgress += BaseIntelOnSuccess
6. **Step 6**: 更新 ChapterState（Available -> Completed，或 Completed -> Mastered 若 Rating == S）
7. **Step 7**: 等待 S03 settlement 完成后检查 UnlockDefinitions → 填充 PendingUnlockQueue
   - 必须确认 S03 settlement 完成（通过回调或轮询），再执行解锁检查
8. **Step 8**: 广播 OnUnlockTriggered 事件（对每个新解锁项）
9. **Step 9**: 调用 S11 存档接口（GetProgressDataForSave → S11.SaveToSlot）
   - 设 bRunInProgress=false，StopAutoSaveTimer()
10. **Step 10**: 状态机转换 RUN_END -> RESULT

关键设计点：
- 整个序列不跨帧，除了等待 S10 回调和 S03 settlement 完成
- 使用状态标志位追踪哪些步骤已完成（防止重入）
- 超时保护：若 S10 或 S03 超过 5s 未响应，使用默认值继续

## Acceptance Criteria
- [ ] AC-1: SUCCESS 运行后 CompletionCount 正确递增
- [ ] AC-2: FAIL 运行后 CompletionCount 不变，TotalRunsAttempted 递增
- [ ] AC-3: S 评级成功运行将 ChapterState 从 Completed 升级为 Mastered
- [ ] AC-4: S10 RatingResult 超时 5s 后结算继续进行（使用 C 评级默认值）
- [ ] AC-5: 多个解锁条件同时满足时，PendingUnlockQueue 按优先级排序（章节 > 服装）
- [ ] AC-6: 结算完成后状态机转为 RESULT，OnUnlockTriggered 对每个解锁项广播一次
- [ ] AC-7: S11 存档在 Step 9 被调用，bRunInProgress 标记被清除
- [ ] AC-8: ABANDONED 运行视同 FAIL 处理（CompletionCount 不变，ObservationProgress 保留已有增量）

## Test Evidence
- **Type**: Integration
- **Path**: tests/integration/run-loop/run_end_settlement_test.cpp

## Dependencies
- Blocked by: S-012 (状态机), S-013 (RunConfig)
- Blocks: S-016 (ChapterState 管理)
