# S-043: JSON 叙事数据加载和热重载

## Meta
- **Epic**: E-007 分支叙事系统
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- GDD S03 Section 3.2.2: JSON 数据文件格式（nodes.json, trigger-config.json, character-config.json, flag-registry.json, voice-manifest.json）
- GDD S03 Section 3.7.1: 运行开始初始化步骤 1（根据 CharacterID+ChapterIndex 加载 nodes.json 和 trigger-config.json）
- GDD S03 AC-07: JSON 内容修改后热重载（无代码变更）
- TR-S03-005: JSON 数据驱动内容在 assets/data/narrative/，热重载无需重编译

## ADR Guidance
- ADR-003: DataAsset 配置原则 — JSON 文件路径和加载参数存储在配置中，非硬编码
- G-05: 禁止在 Tick 中同步加载（N-05）
- G-12: 加载实现三级回退（指定路径 → 默认路径 → CDO + Error 日志）

## Control Manifest Rules
- G-09: 可调游戏数值必须存储在外部配置，禁止内联魔法数字
- N-05: 禁止在 Tick 函数中同步加载 DataAsset / JSON
- S03-06: 叙事节点配置必须来自 DataAsset（此处为 JSON 数据文件）

## Description
实现 NarrativeJsonLoader 组件，负责从磁盘加载 JSON 叙事数据并转化为内存结构体：

1. **NarrativeJsonLoader 类**:
   - LoadCharacterConfig(CharacterID) → FCharacterConfig（角色元数据、章节列表、结局定义）
   - LoadChapterNodes(CharacterID, ChapterIndex) → TArray<FNarrativeNode>（章节节点集合）
   - LoadTriggerConfig(CharacterID, ChapterIndex) → TArray<FNarrativeTriggerConfig>
   - LoadFlagRegistry() → TMap<FString, FNarrativeFlag>（全局标志注册表）
   - ValidateNodeReferences(Nodes, FlagRegistry) → TArray<FString> Warnings（引用验证）

2. **JSON 解析规则**:
   - 使用 FJsonSerializer / TJsonReader 解析
   - 字段名与 GDD 3.2.2 中定义的 JSON key 完全一致（camelCase）
   - 缺失必须字段时：输出 Warning 日志，使用安全默认值，不崩溃
   - 未知字段时：静默忽略（前向兼容性）

3. **热重载机制**:
   - 开发期（WITH_EDITOR）：注册 FDirectoryWatcher 监控 assets/data/narrative/ 目录
   - 文件变更时：标记对应 CharacterID+Chapter 数据为 dirty
   - 下次 InitializeForRun() 时自动重加载 dirty 数据
   - 非编辑器构建：不启用 DirectoryWatcher（节省开销）

4. **验证与错误处理**:
   - 加载时遍历所有节点的 Prerequisites，检查 FlagID 是否存在于 flag-registry
   - 未注册 FlagID：[NARRATIVE WARNING] 日志，运行时视为永远未设置（EC-02）
   - 循环引用检测：构建节点图，检测是否存在环路，存在则输出 Error 日志

5. **目录结构约定**:
   ```
   assets/data/narrative/
   ├── characters/{character_id}/
   │   ├── character-config.json
   │   └── chapter-{NN}/
   │       ├── nodes.json
   │       ├── trigger-config.json
   │       └── voice-manifest.json
   ├── flags/flag-registry.json
   └── global/milestone-config.json
   ```

6. **NarrativeManager 集成**:
   - InitializeForRun() 调用 Loader 加载当前章节数据
   - PostInit() 调用 Loader 加载 FlagRegistry 和所有角色配置

## Acceptance Criteria
- [ ] AC-1: LoadChapterNodes("CHARACTER_ALPHA", 1) 正确解析 GDD 中示例 nodes.json 的 3 个节点（Dialogue + Choice + Trigger）
- [ ] AC-2: DialogueNode 解析后 Lines 数组非空，每行 LineID/SpeakerID/DisplayText/Duration 字段正确
- [ ] AC-3: ChoiceNode 解析后 Choices 数组包含 2 个选项，每选项 OptionID/OptionText/RequiredFlags/FlagsOnSelect/NextNodeID 正确
- [ ] AC-4: TriggerNode 解析后 TriggerType = ChapterEnd，Prerequisites 包含 OR 条件（含 | 分隔符）
- [ ] AC-5: flag-registry.json 加载后可通过 FlagID 查询到 CharacterID、isPersistent、defaultValue
- [ ] AC-6: 引用不存在 FlagID 的节点加载时输出 Warning 日志但不崩溃
- [ ] AC-7: 编辑器模式下修改 nodes.json 后，下次 InitializeForRun 自动使用新数据
- [ ] AC-8: 非编辑器构建中 DirectoryWatcher 不启用（无性能开销）
- [ ] AC-9: JSON 文件不存在时输出 Error 日志并返回空结果，不崩溃
- [ ] AC-10: 循环引用检测（A→B→C→A）输出 Error 日志

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/narrative/json_loader_parse_test.cpp, tests/unit/narrative/json_loader_validation_test.cpp, tests/unit/narrative/json_loader_error_test.cpp

## Dependencies
- Blocked by: S-042（NarrativeManager 骨架 + 所有结构体定义）
- Blocks: S-044（节点执行引擎需要加载后的节点数据）, S-045（Flag 系统需要 FlagRegistry）
- Cross-Epic: 无直接跨 Epic 依赖
