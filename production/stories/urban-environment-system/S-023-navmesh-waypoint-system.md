# S-023: NavMesh 和路径点系统

## Meta
- **Epic**: E-004 城市环境系统
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- GDD S06 Section 3.1.1: ARecastNavMesh 配置（AgentRadius=34cm, AgentHeight=180cm, MaxStepHeight=35cm, MaxSlopeAngle=45deg）
- GDD S06 Section 3.1.1: NavArea 类型定义（Default=1.0, LowCeiling=1.5, Obstacle=Infinity, CrowdDense=2.0）
- GDD S06 Section 3.1.2: AWaypointActor 实现，EWaypointType 枚举，FWaypointData 结构体
- GDD S06 Section 6.2 S02 接口: GetWaypointsForSchedule(), FindPath(), ProjectToNavMesh()
- GDD S06 AC-NAV-01 ~ AC-NAV-05: 导航系统验收标准
- TR-ID: 无直接（基础设施，被 S02 消费）

## ADR Guidance
- ADR-004: FWaypointData 结构体定义在 ObserverCore（共享类型）
- ADR-005: S06 初始化完成后广播 OnEnvironmentReady，S02 等待此信号后才可调用导航接口

## Control Manifest Rules
- G-16: S02 通过 AUrbanLevelManager 公开接口调用导航查询，不直接访问 ARecastNavMesh

## Description
实现导航和路径点子系统：
1. ARecastNavMesh 配置：设置 AgentProperties，定义 4 种 NavArea 及其代价
2. AWaypointActor 实现：编辑器可放置的 Actor，包含 FWaypointData 数据
3. WaypointRegistry 注册逻辑：BeginPlay 时自动收集关卡内所有 AWaypointActor
4. GetWaypointsForSchedule(FName ScheduleID) 接口实现
5. FindPath() 封装：调用 UNavigationSystemV1，输出路径点序列和 bIsPartialPath 标记
6. ProjectToNavMesh() 封装
7. 边界情况处理：EC-12（Partial Path 重试机制描述在注释中，实际重试由 S02 负责）

## Acceptance Criteria
- [ ] AC-1: ARecastNavMesh 的 AgentRadius=34, AgentHeight=180, MaxStepHeight=35, MaxSlopeAngle=45（GDD 3.1.1）
- [ ] AC-2: 4 种 NavArea 类型注册且代价正确：Default=1.0, LowCeiling=1.5, Obstacle=MAX_FLT, CrowdDense=2.0
- [ ] AC-3: AWaypointActor 可在编辑器中放置，包含完整的 FWaypointData 属性暴露
- [ ] AC-4: GetWaypointsForSchedule 返回按 OrderIndex 排序的数组；空 ScheduleID 返回空数组不崩溃（AC-NAV-04, AC-NAV-05）
- [ ] AC-5: FindPath 从出生点到 3000cm+ 距离目标点返回 true 且 bIsPartialPath=false（AC-NAV-01）
- [ ] AC-6: FindPath 目标点被 NavArea_Obstacle 封闭时返回 false 或 bIsPartialPath=true，不崩溃（AC-NAV-02）
- [ ] AC-7: ProjectToNavMesh 对有效/无效坐标均不崩溃

## Test Evidence
- **Type**: Integration
- **Path**: tests/integration/urban-environment/navmesh_waypoint_test.cpp

## Dependencies
- Blocked by: S-022（模块骨架 + AUrbanLevelManager）
- Blocks: S-024（隐蔽点依赖 NavMesh 验证位置有效性）, S-027（兴趣点依赖路径点框架）
- Cross-Epic: E-005 S-029/S-033 依赖本 Story 的 GetWaypointsForSchedule 接口
