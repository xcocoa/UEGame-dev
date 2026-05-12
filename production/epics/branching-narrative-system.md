# Epic: 分支叙事系统 (Branching Narrative System)

## Epic ID
E-007

## Module
NarrativeSystem (S03)

## GDD Source
- `design/gdd/branching-narrative-system.md`

## Governing ADRs
- **ADR-001**: GameInstanceSubsystem Pattern -- S03 实现为 `UNarrativeManager`
- **ADR-002**: Event Bus -- OnDialogueStart, OnChoiceRequired, OnChapterUnlocked, OnChapterCompleted, OnEndingUnlocked, OnVoiceLineTrigger Delegate
- **ADR-003**: DataAsset Configuration -- JSON 数据驱动内容（assets/data/narrative/）
- **ADR-004**: ObserverCore Shared Types -- EChapterState, ENarrativeNodeType, FNarrativeSaveData
- **ADR-005**: Initialization Order -- S03 PostInit Step 3（依赖 S05 ChapterState 已恢复）
- **ADR-007**: Narrative Lock Protocol -- **S03 是 NarrativeLock 的唯一所有者和控制者**

## Scope

### 包含
- `UNarrativeManager` 实现（UGameInstanceSubsystem）
- 三种节点类型实现:
  - DialogueNode（对话节点 -- 触发 NarrativeLock）
  - ChoiceNode（选择节点 -- 触发 NarrativeLock + UI 输入阻断）
  - TriggerNode（触发节点 -- 无 UI，不锁定）
- NarrativeLock 机制:
  - bIsNarrativeLocked 标记管理
  - IsNarrativeLocked() 公开查询接口
  - SetNarrativeLocked() 内部方法
  - OnNarrativeLockChanged Delegate 广播
  - ForceUnlockNarrative() 安全兜底（S05 OnRunEnded 调用）
- 双层 Flag 存储:
  - SessionFlags（本次运行，失败时丢弃）
  - PersistentFlags（跨运行持久化，成功时合并）
- SeenNodeIDs 管理:
  - 节点激活时立即通过 S11.CommitSeenNode() 原子写入
  - 独立于运行成功/失败（始终保留）
- 节点链执行引擎:
  - ActivateNode() / CompleteNodeChain()
  - Prerequisites 布尔逻辑（AND, OR pipe, NOT ! 前缀）
  - MaxNodeChainDepth = 50 安全截断
- JSON 数据加载:
  - NarrativeJsonLoader 组件
  - assets/data/narrative/ 目录结构
  - 热重载支持（开发期无需重编译）
- NarrativeFlagEvaluator 组件（条件表达式解析）
- 章节结算 (Chapter Settlement):
  - 成功时 SessionFlags -> PersistentFlags 合并
  - 失败时 SessionFlags 丢弃
  - 默认结局回退（无结局条件满足时）
- CharacterStoryState / CharacterRelationshipMap 管理
- GetNarrativeStateForSave() / RestoreNarrativeState() -- S11 接口
- GetActiveTriggerConfigs() -- S02 接口（提供当前可激活的触发点）
- GetNarrativeDiscoveryProgress() -- 进度查询
- PostInit() 实现（恢复 PersistentFlags + SeenNodeIDs）
- 1 角色 x 3 章 x 2 分支选择点的 JSON 数据内容

### 不包含
- 叙事内容编辑器/可视化工具
- 多语言本地化
- 角色语音录制和集成（S09 负责播放）
- 完整的多角色故事内容（MVP 仅 1 角色）
- 角色关系变化的 UI 表现

## Dependencies
- **E-001** (ObserverCore): 共享类型和 Delegate
- **E-002** (Save System): S11 CommitSeenNode() 接口 + 叙事状态存档/恢复
- **E-003** (Run Loop): S05 OnRunStarted/OnRunEnded 事件 + ChapterState 数据
- **E-005** (Character AI): S02 OnNarrativeTriggerReached 事件触发叙事节点

## MVP Required
是 -- 叙事是核心奖励系统，验证"跟踪->触发剧情->推进故事"循环

## Estimated Effort
**L** (Large)
- 约 8-12 天
- 节点执行引擎（含递归链和安全截断）
- 双层 Flag 系统 + 布尔条件解析器
- NarrativeLock 完整协议实现
- JSON 数据格式定义和加载器
- 章节结算逻辑
- 1 角色 3 章的叙事数据编写
- 与 S02/S05/S08/S11 的多系统集成

## Untraced Requirements
- OQ-05: S03 的 10 步 chapter settlement 是同步还是异步 -- ADR-010 尚未创建
- 对话文本的呈现格式（支持富文本标记？颜色？）-- UI 侧未在 S03 GDD 中明确
- 节点链中错误恢复策略：如果 JSON 数据格式错误或节点引用缺失，S03 应如何降级
- 多语言支持的数据结构预留：MVP 不需要但 JSON 格式是否应预留 locale 字段
