# S-030: 行为树框架 (BT + Blackboard)

## Meta
- **Epic**: E-005 角色 AI 行为系统
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: L
- **Status**: Ready

## GDD Requirements
- GDD S02 Section 3.5.1: Blackboard 变量定义（AIState, AlertLevel, CurrentWaypointIndex, LastStimulusLocation, HasActiveStimulus, SearchRotationIndex, TargetActor, IsNarrativeLocked）
- GDD S02 Section 3.5.2: 行为树拓扑（5 优先级块：NarrativeLock > Suspicious > Searching > Alert > Routine）
- GDD S02 Section 3.5.2: SVC_PerceptionUpdate (tick=0.05s), SVC_PositionBroadcast (每帧)
- GDD S02 Section 3.5.2: BTT_MoveToWaypoint, BTT_ExecuteWaypointBehavior, BTT_FaceLastStimulusLocation 等 Task 节点
- TR-ID: 无直接

## ADR Guidance
- ADR-007: NarrativeLock 最高优先级块 — IsNarrativeLocked=true 时所有感知暂停

## Control Manifest Rules
- BT 资产存放于 assets/data/ai/ 目录
- Blackboard Keys 命名与 GDD Section 3.5.1 完全一致

## Description
实现完整的行为树框架：
1. BB_Target Blackboard 资产创建：所有 8 个 Key 定义
2. BT_TargetCharacter 行为树资产创建：
   - Root Selector + 5 个 Sequence Block（按优先级）
   - 每个 Block 的 Decorator 条件设置
3. BTT_MoveToWaypoint Task 实现：使用 MoveToLocation + NavMesh
4. BTT_ExecuteWaypointBehavior Task 实现：根据 EWaypointBehavior 执行对应行为
5. BTT_FaceLastStimulusLocation Task 实现：插值旋转面向刺激位置
6. BTT_StopMovement Task 实现
7. BTT_WaitInPlace Task 实现：参数化等待时间
8. BTT_NarrativeIdleWait Task 实现：播放待机动画
9. SVC_PerceptionUpdate Service 骨架（tick=0.05s，内部逻辑由 S-031 填充）
10. SVC_PositionBroadcast Service 实现：每帧广播 TargetPosition/Rotation

## Acceptance Criteria
- [ ] AC-1: BT_TargetCharacter 在 UE4 行为树编辑器中可打开，结构完整（5 Block）
- [ ] AC-2: 5 个优先级块的 Decorator 条件正确：NarrativeLock 检查 IsNarrativeLocked=true，其余检查 AIState 枚举值
- [ ] AC-3: Block_Routine 中 BTT_MoveToWaypoint 可驱动角色移动到指定路点（需 NavMesh）
- [ ] AC-4: BTT_ExecuteWaypointBehavior 对 PASS_THROUGH 立即完成，对 PAUSE 等待指定秒数
- [ ] AC-5: SVC_PositionBroadcast 每帧更新可被外部系统查询验证
- [ ] AC-6: IsNarrativeLocked=true 时行为树切换到 Block_NarrativeLock，其他 Block 不执行
- [ ] AC-7: 行为树运行 5 分钟无崩溃，无 BT Abort 错误日志

## Test Evidence
- **Type**: Integration
- **Path**: tests/integration/character-ai/behavior_tree_structure_test.cpp

## Dependencies
- Blocked by: S-029（AIBehavior 模块骨架 + ATargetCharacter）
- Blocks: S-031（感知系统需要 SVC_PerceptionUpdate 骨架）, S-032（AlertLevel 驱动 BT Block 切换）, S-033（日程路线填充 Block_Routine 逻辑）
- Cross-Epic: E-004 S-023（BTT_MoveToWaypoint 需要 NavMesh 可用）
