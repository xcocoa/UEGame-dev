# S-044: 叙事节点执行引擎 (Dialogue/Choice/Trigger)

## Meta
- **Epic**: E-007 分支叙事系统
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: L
- **Status**: Ready

## GDD Requirements
- GDD S03 Section 3.1.1: DialogueNode 行为规则（写入 SeenNodeIDs → 广播 OnDialogueStart → 等待 OnDialogueFinished → 设置 FlagsToSet → 跳转 NextNodeID）
- GDD S03 Section 3.1.2: ChoiceNode 行为规则（写入 SeenNodeIDs → 播放 IntroLines → 构建选项可用性 → 广播 OnChoiceRequired → 等待 OnChoiceSelected → 写入 SessionFlags → 跳转）
- GDD S03 Section 3.1.3: TriggerNode 行为规则（无 UI → 设置 Flags → CHAPTER_END/VOICE_CUE → 跳转）
- GDD S03 Section 3.1.4: 节点执行约束（同一运行不可重复执行，CompletedNodesInSession）
- GDD S03 Section 3.5.2: SeenNodeIDs 即时写入机制（ActivateNode 时立即 CommitSeenNode）
- GDD S03 Section 3.7.2: 节点激活触发路径（路径 A: S02→S03 世界触发, 路径 B: 链式执行）
- GDD S03 Section 3.7.3: 对话节点执行序列
- GDD S03 Section 3.7.4: 选择节点执行序列
- GDD S03 EC-05: S02 触发已禁用触发点 → 静默丢弃
- GDD S03 EC-06: 同一运行重复触发同一节点 → 静默跳过
- GDD S03 AC-08: S02 触发点配置接口正确性
- GDD S03 AC-10: 节点链路深度超限安全降级
- TR-S03-001: 三种节点类型
- TR-S03-004: SeenNodeIDs 激活时立即写入
- TR-S03-007: MaxNodeChainDepth=50 安全截断

## ADR Guidance
- ADR-002: 通过 Delegate 与 S08 通信（OnDialogueStart, OnChoiceRequired），接收 S08 回调（OnDialogueFinished, OnChoiceSelected）
- ADR-007: DialogueNode 和 ChoiceNode 进入时触发 NarrativeLock（SetNarrativeLocked(true)），TriggerNode 不触发锁定

## Control Manifest Rules
- Fe-01: S03 是 bIsNarrativeLocked 唯一所有者
- Fe-02: EnterNarrativeNode() 广播 OnNarrativeLockAcquired
- Fe-03: 禁止直接调用 S01/S02 暂停
- S03-02: EnterNarrativeNode 设置 lock=true + 广播
- S03-03: ExitNarrativeNode 设置 lock=false + 广播
- S03-04: 禁止直接调用 S01/S02 方法
- G-05: 跨系统通信通过事件总线

## Description
实现叙事节点执行引擎核心逻辑，处理三种节点类型的完整生命周期：

1. **ActivateNode(NodeID) 主入口**:
   - 深度计数器检查（CurrentDepth >= MaxNodeChainDepth → 强制中断 + Error 日志）
   - CompletedNodesInSession 重复检查（已执行 → 静默跳过）
   - SeenNodeIDs 即时写入（调用 S11.CommitSeenNode）
   - 根据 NodeType 分发到对应执行器
   - CurrentDepth++

2. **DialogueNodeExecutor**:
   - SetNarrativeLocked(true) → 广播 OnNarrativeLockAcquired
   - 构建 FDialogueData（Lines 数组 + 元数据）
   - 广播 OnDialogueStart(DialogueData) → S08
   - 注册 S08 的 OnDialogueFinished 回调
   - 回调触发后：执行 FlagsToSet → SetNarrativeLocked(false) → 链式跳转 NextNodeID

3. **ChoiceNodeExecutor**:
   - SetNarrativeLocked(true) → 广播 OnNarrativeLockAcquired
   - 播放 IntroLines（同 Dialogue 流程）
   - IntroLines 完毕后构建 ChoiceData:
     - 遍历 Choices[]，评估每个选项的 RequiredFlags（使用 FlagEvaluator）
     - 标记 bIsAvailable / bIsHidden
   - 广播 OnChoiceRequired(ChoiceData) → S08
   - 注册 S08 的 OnChoiceSelected(OptionID) 回调
   - 回调触发后：写入 FlagsOnSelect → 记录 SessionChoiceHistory → SetNarrativeLocked(false) → 链式跳转

4. **TriggerNodeExecutor**:
   - 不触发 NarrativeLock（无 UI 表现）
   - 执行 FlagsToSet（写入 SessionFlags）
   - 判断 TriggerType:
     - CHAPTER_END: 广播 OnChapterCompleted → S05
     - VOICE_CUE: 广播 OnVoiceLineTrigger → S09
     - StateChange / RelationShift: 设置 Flag 即可
   - 跳转 NextNodeID

5. **HandleNarrativeTriggerReached(TriggerID) 世界触发入口**:
   - 查询 ActiveTriggerConfigs 中该 TriggerID 的 bIsActive
   - 若 false: 静默丢弃 + Debug 日志（EC-05）
   - 若 true: 获取 TargetNodeID → 检查 Prerequisites → ActivateNode
   - 激活成功后将该触发点标记为 bIsActive=false（本运行内不再响应，EC-06）

6. **链式执行（NextNodeID 跳转）**:
   - NextNodeID 为空 → 节点链结束，等待下一个世界触发
   - NextNodeID 非空 → 递归调用 ActivateNode(NextNodeID)

## Acceptance Criteria
- [ ] AC-1: DialogueNode 激活时 SeenNodeIDs 立即包含该 NodeID（调用 CommitSeenNode）
- [ ] AC-2: DialogueNode 激活时 OnDialogueStart 被广播，payload 包含正确的 Lines 数据
- [ ] AC-3: S08 回调 OnDialogueFinished 后，节点执行 FlagsToSet 并跳转 NextNodeID
- [ ] AC-4: ChoiceNode 激活时先播放 IntroLines，完毕后广播 OnChoiceRequired
- [ ] AC-5: OnChoiceSelected(OptionID) 回调后，对应 FlagsOnSelect 写入 SessionFlags
- [ ] AC-6: TriggerNode(CHAPTER_END) 激活时广播 OnChapterCompleted
- [ ] AC-7: 同一运行中重复触发已完成节点 → 静默跳过，不重复执行
- [ ] AC-8: 节点链深度达到 MaxNodeChainDepth 时强制中断，不崩溃，输出 Error 日志
- [ ] AC-9: HandleNarrativeTriggerReached 对 bIsActive=false 的触发点静默丢弃
- [ ] AC-10: DialogueNode/ChoiceNode 进入时 IsNarrativeLocked()=true，退出时=false
- [ ] AC-11: TriggerNode 执行期间 IsNarrativeLocked() 保持 false（不触发锁定）

## Test Evidence
- **Type**: Unit + Integration
- **Path**: tests/unit/narrative/node_executor_dialogue_test.cpp, tests/unit/narrative/node_executor_choice_test.cpp, tests/unit/narrative/node_executor_trigger_test.cpp, tests/unit/narrative/node_chain_depth_test.cpp, tests/integration/narrative/narrative_s02_trigger_test.cpp

## Dependencies
- Blocked by: S-042（NarrativeManager 骨架）, S-043（JSON 加载提供节点数据）, S-045（Flag 系统评估 Prerequisites）
- Blocks: S-046（章节结算依赖 CHAPTER_END TriggerNode 执行）
- Cross-Epic: E-002 S11（CommitSeenNode 原子写入）, E-005 S02（OnNarrativeTriggerReached 事件来源）, E-010 S08（OnDialogueStart/OnChoiceRequired 消费者, OnDialogueFinished/OnChoiceSelected 回调来源）
