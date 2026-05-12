# S-045: 两层标志系统 (SessionFlags + PersistentFlags)

## Meta
- **Epic**: E-007 分支叙事系统
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- GDD S03 Section 3.3.1: 标志存储层级（L1 SessionFlags 单次运行 + L2 PersistentFlags 跨运行）
- GDD S03 Section 3.3.1: 评估规则 FlagIsSet(flagId) := (flagId in SessionFlags) OR (flagId in PersistentFlags)
- GDD S03 Section 3.3.1: Roguelite 核心原则 — 成功合并 SessionFlags→PersistentFlags，失败丢弃 SessionFlags
- GDD S03 Section 3.3.2: Prerequisites 条件语法（AND / OR pipe / NOT 前缀）
- GDD S03 Section 3.3.3: 全局标志 (GLOBAL CharacterID)
- GDD S03 Section 3.5.1: 失败处理流程步骤 1（丢弃 SessionFlags）
- GDD S03 EC-02: Prerequisites 引用不存在 FlagID → Warning + 视为永远未设置
- TR-S03-002: 两层 Flag 存储
- TR-S03-003: 成功合并，失败丢弃
- TR-S03-006: Prerequisites 支持 AND, OR (pipe), NOT (! prefix)

## ADR Guidance
- ADR-003: Flag 注册表从 JSON 数据文件加载（flag-registry.json），非硬编码
- ADR-004: FNarrativeFlag 结构体已在 ObserverCore 共享

## Control Manifest Rules
- G-09: 标志默认值和配置来自外部数据文件
- G-18: 游戏数值禁止内联魔法数字
- Fe-01: S03 是 bIsNarrativeLocked 唯一所有者（Flag 状态也由 S03 独占管理）

## Description
实现两层叙事标志管理系统和条件解析器：

1. **NarrativeFlagManager 组件**（NarrativeManager 的内部组件）:
   - SessionFlags: TMap<FString, int32>（本次运行临时标志，key=FlagID, value=计数值）
   - PersistentFlags: TMap<FString, int32>（持久化标志，跨运行保存）
   - FlagRegistry: TMap<FString, FNarrativeFlag>（所有注册标志的元数据）

2. **标志操作接口**:
   - SetSessionFlag(FlagID, Value=1): 写入 SessionFlags
   - SetPersistentFlag(FlagID, Value=1): 直接写入 PersistentFlags（仅章节结算时调用）
   - FlagIsSet(FlagID) → bool: 同时查询 L1 和 L2，任一包含即返回 true
   - GetFlagValue(FlagID) → int32: 返回 SessionFlags 优先，否则 PersistentFlags，都没有返回 0
   - ClearSessionFlags(): 清空 SessionFlags（运行结束时调用）
   - MergeSessionToPersistent(): SessionFlags 全部合并到 PersistentFlags（追加/覆盖）
   - GetPersistentFlagsForSave() → TMap<FString, int32>: 序列化用
   - RestorePersistentFlags(Data): 从存档恢复

3. **NarrativeFlagEvaluator 组件**（条件解析器）:
   - EvaluatePrerequisites(TArray<FString> Prerequisites) → bool:
     - 空数组 → 返回 true（无前置条件）
     - 数组元素间为 AND 关系
     - 单元素内含 `|` → split 为 OR 组，任一满足即可
     - 前缀 `!` → NOT（该标志必须未设置）
     - 调用 FlagManager.FlagIsSet() 评估每个原子条件
   - 示例解析: ["FLAG_A", "FLAG_B|FLAG_C", "!FLAG_D"]
     → FLAG_A AND (FLAG_B OR FLAG_C) AND NOT FLAG_D

4. **运行生命周期集成**:
   - InitializeForRun(): ClearSessionFlags()，重建 SessionFlags 空状态
   - FinalizeRun(SUCCESS): MergeSessionToPersistent() + 推送 S11 存档
   - FinalizeRun(FAIL/ABANDONED): ClearSessionFlags()（丢弃，不合并）

5. **错误处理**:
   - FlagIsSet 查询未注册 FlagID: 返回 false + [NARRATIVE WARNING] 日志（EC-02）
   - SetSessionFlag 未注册 FlagID: 仍允许设置（宽容策略）但输出 Debug 日志
   - 全局标志 (CharacterID="GLOBAL"): 存储在同一 PersistentFlags map 中，通过 FlagID 前缀区分

## Acceptance Criteria
- [ ] AC-1: SetSessionFlag("FLAG_A") 后 FlagIsSet("FLAG_A") 返回 true
- [ ] AC-2: 仅 PersistentFlags 包含 "FLAG_B" 时，FlagIsSet("FLAG_B") 返回 true
- [ ] AC-3: ClearSessionFlags() 后原 SessionFlags 中的标志不再通过 FlagIsSet 返回 true（但 PersistentFlags 不受影响）
- [ ] AC-4: MergeSessionToPersistent() 后原 SessionFlags 标志出现在 PersistentFlags 中
- [ ] AC-5: EvaluatePrerequisites(["FLAG_A", "FLAG_B|FLAG_C"]) — FLAG_A=set, FLAG_B=unset, FLAG_C=set → 返回 true
- [ ] AC-6: EvaluatePrerequisites(["!FLAG_D"]) — FLAG_D=set → 返回 false
- [ ] AC-7: EvaluatePrerequisites(["!FLAG_D"]) — FLAG_D=unset → 返回 true
- [ ] AC-8: EvaluatePrerequisites([]) — 空数组 → 返回 true
- [ ] AC-9: FlagIsSet 查询未注册 FlagID → 返回 false，输出 Warning 日志
- [ ] AC-10: FinalizeRun(FAIL) 后 SessionFlags 为空，PersistentFlags 不变
- [ ] AC-11: FinalizeRun(SUCCESS) 后 SessionFlags 已合并到 PersistentFlags

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/narrative/flag_manager_test.cpp, tests/unit/narrative/flag_evaluator_test.cpp, tests/unit/narrative/flag_merge_test.cpp

## Dependencies
- Blocked by: S-042（NarrativeManager 骨架提供宿主）, S-043（FlagRegistry 从 JSON 加载）
- Blocks: S-044（节点执行引擎需要 EvaluatePrerequisites 检查节点激活条件）, S-046（章节结算需要 MergeSessionToPersistent）
- Cross-Epic: E-002 S11（PersistentFlags 序列化和恢复）
