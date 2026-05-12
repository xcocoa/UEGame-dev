# S-028: S01/S02 空间查询接口

## Meta
- **Epic**: E-004 城市环境系统
- **Type**: Integration
- **Priority**: P0 (blocker)
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- GDD S06 Section 6.2 S01 接口: GetOccupiedCoverPoint(), QueryBestCoverPoint(), GetCrowdDensityAtLocation(), IsLineOfSightBlocked(), IsWithinMissionBoundary()
- GDD S06 Section 6.2 S02 接口: GetWaypointsForSchedule(), GetInterestPointsInRadius(), FindPath(), ProjectToNavMesh()
- GDD S06 Section 6.2 S07 接口: GetNearestCandidateCoverPoint()
- GDD S06 AC-INT-01 ~ AC-INT-05: 整体系统集成验收标准
- TR-ID: 无直接（集成接口层）

## ADR Guidance
- ADR-001: 所有接口通过 AUrbanLevelManager 单例暴露
- ADR-005: S02 必须等待 OnEnvironmentReady 后才可调用导航接口

## Control Manifest Rules
- S01 以 0.1s 间隔调用 IsLineOfSightBlocked()
- 所有空间查询接口必须线程安全或限定在 GameThread 调用
- 接口失败时返回安全默认值（nullptr/0.0/false），不得崩溃

## Description
集成并暴露 S06 对外的完整空间查询接口层：
1. IsLineOfSightBlocked(From, To, Channel) 实现：LineTraceSingleByChannel 封装
2. IsWithinMissionBoundary(WorldPos) 实现：遍历 MISSION_BOUNDARY 触发器检查
3. GetNearestCandidateCoverPoint(PlayerPos, MaxDistance) 实现
4. 接口稳定性保障：所有接口在子系统未就绪时返回安全默认值
5. OnEnvironmentReady 广播时机验证：所有 Registry 填充完毕后才广播
6. 完整集成测试：S01 模拟每帧调用全部接口 5 分钟无崩溃

## Acceptance Criteria
- [ ] AC-1: DAY 模式完整场景中 S01 每帧调用全部空间查询接口 5 分钟无崩溃无 Fatal 日志（AC-INT-01）
- [ ] AC-2: NIGHT 模式同上，SHADOW_ZONE 正确激活（AC-INT-02）
- [ ] AC-3: IsLineOfSightBlocked 正确检测实墙遮挡（返回 true）和空旷视线（返回 false）
- [ ] AC-4: IsWithinMissionBoundary 对边界内坐标返回 true，边界外返回 false
- [ ] AC-5: GetNearestCandidateCoverPoint 在无 CANDIDATE 状态点时返回 nullptr 不崩溃
- [ ] AC-6: AUrbanLevelManager BeginPlay 完成后所有 Registry 已填充，OnEnvironmentReady 已广播（AC-INT-05）
- [ ] AC-7: MVP 场景 10 分钟采样平均帧率 >= 60FPS（AC-INT-04）

## Test Evidence
- **Type**: Integration + Performance
- **Path**: tests/integration/urban-environment/spatial_query_stress_test.cpp

## Dependencies
- Blocked by: S-023（NavMesh/路径点）, S-024（隐蔽点）, S-025（人群密度）, S-026（昼夜）, S-027（边界/兴趣点）
- Blocks: 无（本 Story 是 E-004 的收尾集成）
- Cross-Epic: E-006 S-036/S-037 依赖本 Story 完成后才可执行完整的检测计算; E-005 S-029 依赖 OnEnvironmentReady 信号
