# S-046: 章节完成结算和 SeenNodeIDs 集成

## Meta
- **Epic**: E-007 分支叙事系统
- **Type**: Logic
- **Priority**: P1
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- GDD S03 Section 3.4.3: 章节完成结算流程（10 步序列）
- GDD S03 Section 3.4.1: 章节状态机（LOCKED→AVAILABLE→COMPLETED→MASTERED）
- GDD S03 Section 3.4.2: 章节解锁条件公式
- GDD S03 Section 3.4.4: 章节重玩规则（PersistentFlags 追加不删除，CanonicalChoices 更新）
- GDD S03 Section 3.5.1: 失败处理流程（6 步）
- GDD S03 Section 3.5.2: SeenNodeIDs 即时写入机制
- GDD S03 Section 3.6.2: 结局激活规则
- GDD S03 Section 4.1: 章节解锁条件公式
- GDD S03 Section 4.2: 结局解锁条件公式
- GDD S03 Section 4.3: 叙事发现进度公式 NDP(c) = |SEN[c] ∩ SNI[c]| / |SNI[c]|
- GDD S03 EC-04: 无结局条件满足时默认结局回退
- GDD S03 AC-02: 成功运行后章节标志持久化
- GDD S03 AC-03: 失败运行后章节标志不持久化
- GDD S03 AC-04: 失败运行后 SeenNodeIDs 持久化
- GDD S03 AC-06: 正确结局在第3章触发
- GDD S03 AC-09: S05 章节解锁信号触达
- TR-S03-003: 成功→SessionFlags 合并 PersistentFlags；失败→丢弃
- TR-S03-004: SeenNodeIDs 节点激活时即时写入
- TR-S03-008: 章节状态 LOCKED/AVAILABLE/COMPLETED/MASTERED；>= COMPLETED 检查
- TR-S03-009: 默认结局回退

## ADR Guidance
- ADR-002: 广播 OnChapterUnlocked、OnChapterCompleted、OnEndingUnlocked Delegate
- ADR-005: S03 结算完成后 S05 继续 RUN_END Step 5+（ADR-010 待创建）
- ADR-011: 章节状态枚举统一使用 S05 的 4 值枚举，S03 检查 >= COMPLETED

## Control Manifest Rules
- G-05: 章节解锁通知通过 Delegate 广播
- Fe-04: PostInit 恢复叙事进度
- S03-05: PostInit 顺序在 S05 之后、S10 之前

## Description
实现章节完成结算逻辑、失败处理、结局判定和 SeenNodeIDs 持久化集成：

1. **章节完成结算（ChapterSettlement — 10 步序列）**:
   - Step 1: 验证 RunResult = SUCCESS（S05 确认）
   - Step 2: MergeSessionToPersistent()（调用 FlagManager）
   - Step 3: SessionChoiceHistory → PlayerChoiceHistory（追加，标记 bRunSucceeded=true）
   - Step 4: 更新 CanonicalChoices（最新选择覆盖旧记录）
   - Step 5: 章节状态 AVAILABLE → COMPLETED（若 S 评级 → MASTERED）
   - Step 6: 检查下一章解锁条件 → 若满足 LOCKED → AVAILABLE
   - Step 7: 广播 OnChapterUnlocked(CharacterID, NextChapterIndex) → S05
   - Step 8: 遍历结局定义，检查解锁条件 → 满足时广播 OnEndingUnlocked
   - Step 9: 推送 NarrativeStateForSave → S11
   - Step 10: 广播 OnChapterCompleted(CharacterID, ChapterIndex) → S08

2. **失败处理（FailureSettlement）**:
   - Step 1: ClearSessionFlags()（丢弃，不合并）
   - Step 2: SessionChoiceHistory 追加到 PlayerChoiceHistory（标记 bRunSucceeded=false）
   - Step 3: 章节状态不变（保持 AVAILABLE）
   - Step 4: SeenNodeIDs 增量保持（已在节点激活时即时写入，无需额外操作）
   - Step 5: 推送 NarrativeStateForSave → S11（仅 SeenNodeIDs 增量）

3. **结局判定逻辑**:
   - 加载 character-config.json 中的 endings 定义
   - 对每个结局检查: ChapterStatus[requiredChapterCompleted] >= COMPLETED AND 所有 RequiredFlags 在 PersistentFlags 中
   - 满足时: 写入 UnlockedEndings + 广播 OnEndingUnlocked + 激活 endingNodeId 节点
   - 无结局满足时: 若 DefaultEndingFallbackEnabled=true → 激活 ENDING_DEFAULT（EC-04）

4. **SeenNodeIDs 集成**:
   - ActivateNode() 中调用 S11.CommitSeenNode(CharacterID, NodeID) — 同步原子写入
   - 已在 SeenNodeIDs 中的 NodeID → 跳过 CommitSeenNode（幂等）
   - GetNarrativeDiscoveryProgress(CharacterID) → NDP 公式计算

5. **章节解锁条件评估**:
   - ChapterAvailable(c, n) = (n==1) OR (CS[c,n-1] >= COMPLETED AND 所有 ChapterRequiredFlags 满足)
   - 使用 FlagEvaluator 评估 ChapterRequiredFlags

6. **GetNarrativeStateForSave() 输出**:
   - FNarrativeSaveData 包含: PersistentFlags, SeenNodeIDs (per char), ChapterStatuses, CanonicalChoices, UnlockedEndings, PlayerChoiceHistory

## Acceptance Criteria
- [ ] AC-1: 成功完成第1章后 FLAG_CA_C01_COMPLETE 存在于 PersistentFlags（AC-02）
- [ ] AC-2: 成功完成第1章后第2章状态变为 AVAILABLE
- [ ] AC-3: 失败运行后 SessionFlags 中的标志不出现在 PersistentFlags（AC-03）
- [ ] AC-4: 失败运行后 SeenNodeIDs 增量保留（AC-04）
- [ ] AC-5: 成功完成第3章且 FLAG_CA_C02_EXPOSED 已设置 → ENDING_ALPHA_EXPOSURE 被解锁（AC-06）
- [ ] AC-6: OnChapterUnlocked("CHARACTER_ALPHA", 2) 被广播到 S05（AC-09）
- [ ] AC-7: 无结局条件满足时 DefaultEndingFallbackEnabled=true → 默认结局激活
- [ ] AC-8: GetNarrativeDiscoveryProgress 计算正确（12/30=0.4）
- [ ] AC-9: 重玩已完成章节时 PersistentFlags 追加新标志不删除旧标志
- [ ] AC-10: CanonicalChoices 在成功重玩后更新为最新选择
- [ ] AC-11: GetNarrativeStateForSave() 返回完整可序列化数据

## Test Evidence
- **Type**: Unit + Integration
- **Path**: tests/unit/narrative/chapter_settlement_test.cpp, tests/unit/narrative/ending_unlock_test.cpp, tests/unit/narrative/seen_nodes_test.cpp, tests/unit/narrative/discovery_progress_test.cpp, tests/integration/narrative/narrative_s05_settlement_test.cpp

## Dependencies
- Blocked by: S-042（NarrativeManager 框架）, S-043（JSON 加载 character-config 和结局定义）, S-044（节点执行引擎产出 CHAPTER_END 触发）, S-045（Flag 系统 MergeSessionToPersistent）
- Blocks: 无直接（本 Story 是 E-007 的收尾 Story）
- Cross-Epic: E-002 S11（CommitSeenNode, NarrativeStateForSave/Restore）, E-003 S05（OnChapterUnlocked 接收方, RUN_END 结算顺序）, E-008 S10（S 评级驱动 MASTERED 状态）
