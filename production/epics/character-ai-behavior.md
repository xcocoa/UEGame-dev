# Epic: 角色 AI 行为系统 (Character AI Behavior System)

## Epic ID
E-005

## Module
AIBehavior (S02)

## GDD Source
- `design/gdd/character-ai-system.md`

## Governing ADRs
- **ADR-002**: Event Bus -- OnTargetAlertStateChanged, OnNarrativeTriggerReached Delegate
- **ADR-003**: DataAsset Configuration -- UDA_AIParameters, UDA_TargetSchedule DataAsset
- **ADR-004**: ObserverCore Shared Types -- ETargetAIState, FTargetPerceptionParams, FTargetIndicatorData
- **ADR-005**: Initialization Order -- S02 在 OnRunStarted 中等待 S06 OnEnvironmentReady 后初始化
- **ADR-006**: Dual Detection Sync -- S02 OnTargetAlertStateChanged 驱动 S01 DetectionFloor
- **ADR-007**: Narrative Lock Protocol -- S02 BT NarrativeLock 最高优先级块，感知暂停

## Scope

### 包含
- `UAIController_Target` 实现（AAIController 子类）
- Behavior Tree 系统:
  - BT_TargetCharacter 5 优先级块（NarrativeLock > Suspicious > Searching > Alert > Routine）
  - BTT_MoveToWaypoint 任务节点
  - BTT_ExecuteWaypointBehavior 任务节点
  - BTT_FaceLastStimulusLocation 任务节点
  - SVC_PerceptionUpdate 服务节点（含 NarrativeLock 守卫）
  - SVC_PositionBroadcast 服务节点
  - BB_Target Blackboard 资产
- AlertStateMachineComponent:
  - 4 状态（ROUTINE/ALERT/SEARCHING/SUSPICIOUS）
  - AlertLevel float 0-1 驱动
  - hysteresis 防抖
  - NarrativeLock 期间冻结
  - OnTargetAlertStateChanged Delegate 广播
- UAIPerceptionComponent 配置:
  - Sight Sense（参数随 AIState 变化）
  - Hearing Sense
  - 个人空间检测（250cm 强制 SUSPICIOUS）
- ScheduleComponent:
  - UDA_TargetSchedule DataAsset 驱动
  - 路径点跟随逻辑
  - 叙事触发路径点识别
  - OnNarrativeTriggerReached 触发
- NPC Crowd 管理:
  - ADetourCrowdAIController 用于路人 NPC
  - 最大 30 个并发 crowd agent
  - LOD at 1500cm 距离
- GetTargetWorldPosition() / GetTargetWorldRotation() / GetTargetEyePosition() 每帧数据接口
- GetCurrentPerceptionParams() 接口（S01 轮询）
- GetTargetIndicatorData() 接口（S08 轮询）
- UDA_AIParameters DataAsset 定义（FOV, Hearing, AlertDecay 等参数）
- UDA_TargetSchedule DataAsset 定义（每角色每章节一套）
- 1 角色 3 章的日程数据资产创建

### 不包含
- NPC 随机变量行为（Vertical Slice 阶段）
- 多目标角色同时在场
- StateTree 替代方案（UE5 考虑）
- 群体 AI 协调决策
- 动态路线重规划（MVP 使用固定日程）

## Dependencies
- **E-001** (ObserverCore): 共享类型和 Delegate
- **E-004** (Urban Environment): S02 依赖 S06 提供 NavMesh、Waypoints、InterestPoints
- **E-003** (Run Loop): S02 监听 OnRunStarted 获取 RunConfig

## MVP Required
是 -- 核心系统，S01 的检测计算依赖 S02 提供目标位置/状态数据

## Estimated Effort
**XL** (Extra Large)
- 约 12-15 天
- Behavior Tree 完整设计和实现（5 优先级块）
- AlertStateMachine 4 状态转换逻辑
- UAIPerceptionComponent 配置和参数调优
- Schedule 系统 + 路径点跟随
- NPC Crowd 管理（DetourCrowd）
- 与 S01/S03/S06 的集成接口
- DataAsset 配置（参数众多）
- 大量调试和行为调优

## Untraced Requirements
- OQ-04: 跨章节 AI 参数难度缩放 -- 无文档定义 Chapter 1 vs Chapter 3 的 AI 参数差异
- Crowd NPC 的碰撞行为：GDD 定义了 crowd agent 数量但未完全指定与玩家的物理碰撞规则
- 目标角色的动画状态机：GDD 定义了 AI 状态但未描述对应的视觉动画表现（如 SEARCHING 时的动画）
- DETECTED 状态的 AI 行为：GDD 定义了 S01 触发 DETECTED，但 S02 在 DETECTED 后的具体行为（追逐？停止？）未在 S02 GDD 中完全描述
