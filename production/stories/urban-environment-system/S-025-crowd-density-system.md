# S-025: 人群密度系统 (高斯网格 + 0.5s 刷新)

## Meta
- **Epic**: E-004 城市环境系统
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: L
- **Status**: Ready

## GDD Requirements
- GDD S06 Section 3.3.1: ACrowdZoneActor 定义，FCrowdZoneConfig 结构体
- GDD S06 Section 3.3.2: 路人 NPC 代理（Crowd Agents）规则 — 最大 60 个，LOD at 1500cm, Cull at 3000cm
- GDD S06 Section 3.3.3: CrowdDensityMap 均匀网格实现（CellSize=200cm, 0.5s 刷新）
- GDD S06 Section 4.1: 人群密度网格计算公式（格子坐标转换 + CellDensity + 高斯加权采样）
- GDD S06 Section 4.2: 密度数据输出 rho_crowd（[0.0, 1.0]）
- GDD S06 Section 4.4: 白天/夜晚人群生成数量公式（含 NightOverride + Variance）
- GDD S06 EC-05 ~ EC-07: 人群密度边界情况（Cull 冻结、越界查询、总上限 60）
- GDD S06 AC-CRD-01 ~ AC-CRD-09: 人群密度系统验收标准
- TR-ID: 无直接（被 S01 的 F_crowd 消费）

## ADR Guidance
- ADR-003: UCrowdConfig DataAsset 存储所有人群参数

## Control Manifest Rules
- GetCrowdDensityAtLocation() 是 S01 查询人群密度的唯一接口
- S06 仅输出原始密度值 rho_crowd，不计算遮蔽加成

## Description
实现人群密度子系统：
1. ACrowdZoneActor 实现：编辑器可放置，包含 FCrowdZoneConfig 配置
2. CrowdDensityGrid 初始化：根据 NavMeshBoundsVolume 自动计算网格尺寸
3. 密度刷新逻辑（0.5s Timer）：统计每格子 NPC 数量，计算 CellDensity
4. GetCrowdDensityAtLocation(FVector) 接口：高斯加权采样（sigma=CellSize, radius=2格）
5. 路人 NPC 生成逻辑：按 TimeOfDay × DayCoeff/NightCoeff 计算 TargetAgentCount
6. NPC 总数上限管理：全局 60 个硬限制，按距离优先级分配
7. LOD 策略：>1500cm 降频 Tick，>3000cm 暂停 Tick
8. 边界情况：格子越界返回 0.0（EC-06），Cull 区域冻结密度值（EC-05）

## Acceptance Criteria
- [ ] AC-1: CrowdZone 内 12 个 NPC，查询中心密度 >= 0.70（AC-CRD-01）
- [ ] AC-2: 空旷区域（无 NPC）查询返回 0.0（AC-CRD-02）
- [ ] AC-3: DAY 模式 NPC 数量在 MaxAgentCount × DayCoeff ±10% 内（AC-CRD-03）
- [ ] AC-4: NIGHT 模式 NPC 数量在 MaxAgentCount × NightCoeff ±10% 内（AC-CRD-04）
- [ ] AC-5: NightOverride=0.80 的区域夜晚 NPC 数在 MaxAgentCount × 0.80 ±10%（AC-CRD-05）
- [ ] AC-6: 所有 CrowdZone 激活时总 NPC <= 60（AC-CRD-06）
- [ ] AC-7: 60 NPC 激活时目标硬件帧率 >= 60 FPS（AC-CRD-07）
- [ ] AC-8: GetCrowdDensityAtLocation 单次调用 < 0.5ms（AC-CRD-08）
- [ ] AC-9: 格子索引越界查询返回 0.0 不崩溃（AC-CRD-09）

## Test Evidence
- **Type**: Unit + Integration + Performance
- **Path**: tests/unit/urban-environment/crowd_density_grid_test.cpp, tests/integration/urban-environment/crowd_system_integration_test.cpp

## Dependencies
- Blocked by: S-022（AUrbanLevelManager 骨架）, S-023（NavMeshBoundsVolume 提供网格范围）
- Blocks: S-028（S01 空间查询接口依赖本 Story 的 GetCrowdDensityAtLocation）
- Cross-Epic: E-006 S-037 的 F_crowd 因子消费本 Story 的 rho_crowd 输出; E-005 S-034 路人 NPC 依赖本 Story 的 CrowdZone 定义
