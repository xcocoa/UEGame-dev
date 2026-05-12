# S-033: 日程路线系统 (DataAsset 驱动)

## Meta
- **Epic**: E-005 角色 AI 行为系统
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- GDD S02 Section 3.2.1: UDA_TargetSchedule DataAsset 结构（CharacterID, ChapterIndex, Waypoints）
- GDD S02 Section 3.2.1: FScheduleWaypoint 结构体（WaypointID, WorldPosition, BehaviorType, PauseDuration, LookDirections, MovementSpeed, NarrativeTriggerID, IsLoopEnd）
- GDD S02 Section 3.2.1: EWaypointBehavior 枚举（PASS_THROUGH, PAUSE, LOOK_AROUND, INTERACT_WITH_PROP, NARRATIVE_WAIT）
- GDD S02 Section 3.2.2: 路线跟随规则（从 0 开始、依次执行、IsLoopEnd 回到 0）
- GDD S02 Section 3.2.3: NavMesh 移动（WALK=120cm/s, FAST_WALK=180cm/s, 路径失败重试机制）
- GDD S02 EC-02: 路点不可达处理（等待3s重试×3，失败跳过）
- GDD S02 EC-07: IsLoopEnd=true 路线末端处理
- GDD S02 EC-09: 章节切换时重载 DataAsset
- GDD S02 AC-01: 路点跟随基础功能
- TR-ID: 无直接

## ADR Guidance
- ADR-003: UDA_TargetSchedule DataAsset 每角色每章节一套
- ADR-005: S02 在 OnRunStarted 时从 RunConfig 加载对应 TargetSchedule

## Control Manifest Rules
- 路点数据由关卡 AWaypointActor 提供世界坐标，ScheduleComponent 运行时绑定
- 路线固定，MVP 不支持条件分支

## Description
实现 UScheduleComponent 完整逻辑：
1. OnRunStarted 处理：从 S05 RunConfig 加载对应 UDA_TargetSchedule
2. 路点索引管理：CurrentWaypointIndex 依次递增，IsLoopEnd 时归零
3. 路点世界坐标绑定：从 S06 GetWaypointsForSchedule 获取实际坐标
4. 移动速度控制：EMovementSpeed 枚举映射（WALK=120, FAST_WALK=180）
5. 各 BehaviorType 执行逻辑：
   - PASS_THROUGH：到达即完成
   - PAUSE：等待 PauseDuration 秒
   - LOOK_AROUND：依次转向 LookDirections 列表中各方向
   - INTERACT_WITH_PROP：播放交互动画占位
   - NARRATIVE_WAIT：等待 S03 解锁
6. NarrativeTriggerID 检查：非空时广播 OnNarrativeTriggerReached
7. NavMesh 路径失败处理：3s 重试×3，失败跳过（EC-02）
8. ALERT/SEARCHING 时自动切换 FAST_WALK
9. 1 角色 3 章的测试 DataAsset 创建

## Acceptance Criteria
- [ ] AC-1: 目标按路点顺序移动，不跳过任何路点（AC-01）
- [ ] AC-2: PAUSE 路点停留时间在 PauseDuration ±0.5s 内（AC-01）
- [ ] AC-3: LOOK_AROUND 路点依次转向指定方向(±5deg 容差)后继续（AC-01）
- [ ] AC-4: IsLoopEnd=true 到达后成功导航回路点 0（AC-01）
- [ ] AC-5: 完整循环 3 次无 NavMesh 路径失败或卡死（AC-01）
- [ ] AC-6: 路点不可达时等待 3s 后重试，3 次失败后跳过并记录警告日志（EC-02）
- [ ] AC-7: 章节切换时 CurrentWaypointIndex=0, AlertLevel=0, AIState=ROUTINE（EC-09）
- [ ] AC-8: NarrativeTriggerID 非空的路点到达时广播 OnNarrativeTriggerReached

## Test Evidence
- **Type**: Integration
- **Path**: tests/integration/character-ai/schedule_following_test.cpp

## Dependencies
- Blocked by: S-029（UScheduleComponent 占位）, S-030（BTT_MoveToWaypoint 实现）
- Blocks: S-035（叙事触发依赖日程路线中的 NarrativeTriggerID）
- Cross-Epic: E-004 S-023（GetWaypointsForSchedule 接口提供路点坐标）, E-003 RunLoop（OnRunStarted 事件提供 RunConfig）
