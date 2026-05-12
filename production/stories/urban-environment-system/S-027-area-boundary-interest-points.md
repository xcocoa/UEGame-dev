# S-027: 区域边界和兴趣点

## Meta
- **Epic**: E-004 城市环境系统
- **Type**: Logic
- **Priority**: P1
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- GDD S06 Section 3.5: 区域边界触发器系统（AAreaTriggerActor, EAreaTriggerType, FAreaTriggerData）
- GDD S06 Section 3.5.2: 4 种触发器类型（MISSION_BOUNDARY, NARRATIVE_SPATIAL, CROWD_PRIORITY, ZONE_TRANSITION）
- GDD S06 Section 3.5: 任务边界失败流程（越界→3s超时→OnMissionBoundaryFailed）
- GDD S06 Section 3.6: 兴趣点系统（AInterestPointActor, EInterestPointType, FInterestPointData）
- GDD S06 Section 7.3: 任务边界参数（WarningDistance=500cm, FailDelay=3s, InitGracePeriod=3s）
- GDD S06 EC-10: 玩家出生在边界外（3s GracePeriod + 传送到 DefaultSpawnPoint）
- GDD S06 EC-11: 两个 MISSION_BOUNDARY 同时触发（仅处理最先触发的）
- GDD S06 AC-TRG-01 ~ AC-TRG-05: 区域触发器验收标准
- TR-ID: 无直接

## ADR Guidance
- ADR-002: OnPlayerExitMissionBoundary, OnMissionBoundaryFailed Delegate
- ADR-005: 初始化时 AreaTriggerActor 有 3s GracePeriod

## Control Manifest Rules
- S08 订阅 OnPlayerExitMissionBoundary 显示 HUD 警告
- S05 订阅 OnMissionBoundaryFailed 处理任务失败

## Description
实现区域边界和兴趣点子系统：
1. AAreaTriggerActor 实现：Box/Sphere 碰撞体，4 种 EAreaTriggerType
2. MISSION_BOUNDARY 逻辑：玩家离开→广播→计时 3s→超时广播 OnMissionBoundaryFailed
3. NARRATIVE_SPATIAL 逻辑：玩家/目标进入→广播 OnSpatialNarrativeTrigger(TriggerID)
4. InitGracePeriod（3s）：关卡开始时禁用触发器
5. 边界情况：出生越界传送（EC-10），双触发器仅处理首个（EC-11）
6. AInterestPointActor 实现：6 种 EInterestPointType，FInterestPointData 数据
7. GetInterestPointsInRadius(Center, Radius) 接口
8. InterestPointRegistry 和 AreaTriggerRegistry 注册逻辑

## Acceptance Criteria
- [ ] AC-1: 玩家越界后 HUD 警告信号可被 S08 接收（OnPlayerExitMissionBoundary 广播）（AC-TRG-01）
- [ ] AC-2: 越界 3s 未返回触发 OnMissionBoundaryFailed，S05 可接收（AC-TRG-02）
- [ ] AC-3: 越界 2s 后返回，计时取消，任务继续（AC-TRG-03）
- [ ] AC-4: 出生越界时 3s GracePeriod 不触发失败，玩家被传送到 DefaultSpawnPoint（AC-TRG-04）
- [ ] AC-5: 进入 NARRATIVE_SPATIAL 触发器广播 OnSpatialNarrativeTrigger（AC-TRG-05）
- [ ] AC-6: GetInterestPointsInRadius 返回半径内正确的兴趣点列表
- [ ] AC-7: 两个 MISSION_BOUNDARY 同时越界时仅第一个计时生效

## Test Evidence
- **Type**: Integration
- **Path**: tests/integration/urban-environment/area_trigger_test.cpp, tests/unit/urban-environment/interest_point_query_test.cpp

## Dependencies
- Blocked by: S-022（AUrbanLevelManager 骨架）
- Blocks: 无直接阻塞（兴趣点被 S-034 路人 NPC 消费但为弱依赖）
- Cross-Epic: E-005 S-034 路人 NPC 使用 GetInterestPointsInRadius 获取游荡目的地
