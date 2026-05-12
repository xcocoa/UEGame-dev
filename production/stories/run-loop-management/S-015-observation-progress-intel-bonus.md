# S-015: ObservationProgress 和 IntelBonus 系统

## Meta
- **Epic**: E-003 Run Loop Management
- **Type**: Logic
- **Priority**: P1
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- TR-S05-003: ObservationProgress [0, 100] 累积（trigger reach 时增加），满额重置
- TR-S05-004: IntelBonusModifier = 0.15 when ObservationProgress >= 100; Phase1 检测降低 15%

## ADR Guidance
- ADR-002: 订阅 S03 的 OnNarrativeTriggerReached(TriggerID, TriggerWeight) 事件
- ADR-003: BaseIntelPerTrigger, BaseIntelOnSuccess, IntelBonusReduction 来自 URunLoopConfig DataAsset

## Control Manifest Rules
- G-05: 通过事件总线接收 S03 的触发点到达通知
- G-09: 情报参数来自 DataAsset
- G-18: 游戏数值数据驱动
- N-15: 禁止硬编码 BaseIntelPerTrigger 等数值

## Description
实现观察进度和情报优势的完整机制：

### 观察进度累积
1. 订阅 S03 的 OnNarrativeTriggerReached(TriggerID, TriggerWeight) 事件
2. 每次运行维护 VisitedTriggerSet（同一触发点每次运行仅计一次）
3. 计算增量：ΔProgress = BaseIntelPerTrigger × TriggerWeight
4. 累积公式：ObservationProgress = MIN(100.0, Old + Δ)
5. 运行成功时额外增加 BaseIntelOnSuccess

### 情报优势触发
1. 在 FRunConfig 构建时（S-013）检查 ObservationProgress >= 100.0
2. 若满额：IntelBonusModifier = IntelBonusReduction (默认 0.15)
3. 满额触发后立即重置 ObservationProgress = 0.0（在运行开始时）
4. S01 读取 RunConfig.IntelBonusModifier 降低 Phase1 检测速率

### 自动存档集成
1. ObservationProgress 增量每 AutoSaveIntervalSeconds (30s) 通过 S11 存档
2. 游戏崩溃后恢复时保留最近一次自动存档的进度

## Acceptance Criteria
- [ ] AC-1: 到达 1 个触发点（Weight=1.0）后 ObservationProgress 增加 15.0（BaseIntelPerTrigger 默认值）
- [ ] AC-2: 同一触发点在同一次运行中重复到达不叠加
- [ ] AC-3: 3 个触发点全部到达 + 成功完成 = 进度增加 70.0（45 + 25）
- [ ] AC-4: ObservationProgress 不超过 100.0（上限截断）
- [ ] AC-5: ObservationProgress >= 100.0 时，下次 RunConfig.IntelBonusModifier = 0.15
- [ ] AC-6: 情报优势触发后 ObservationProgress 重置为 0.0
- [ ] AC-7: 失败运行后触发点情报保留（不因失败丢失）
- [ ] AC-8: DataAsset 中修改 BaseIntelPerTrigger 后进度计算立即反映新值

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/run-loop/observation_progress_test.cpp

## Dependencies
- Blocked by: S-011 (RunLoop 骨架), S-013 (RunConfig 构建逻辑)
- Blocks: S-016 (ChapterState 管理依赖进度数据完整性)
