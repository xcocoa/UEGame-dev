# Epic: 城市环境系统 (Urban Environment System)

## Epic ID
E-004

## Module
UrbanEnvironment (S06)

## GDD Source
- `design/gdd/urban-environment-system.md`

## Governing ADRs
- **ADR-001**: GameInstanceSubsystem Pattern -- S06 作为 AActor 单例（`AUrbanLevelManager`），非 Subsystem
- **ADR-002**: Event Bus -- OnTimeOfDaySet, OnPlayerExitMissionBoundary, OnMissionBoundaryFailed Delegate
- **ADR-003**: DataAsset Configuration -- UCoverSystemConfig, UCrowdConfig, UTimeOfDayConfig
- **ADR-004**: ObserverCore Shared Types -- ETimeOfDay, ECoverType, FCoverPointData, FWaypointData
- **ADR-005**: Initialization Order -- S06 在关卡 BeginPlay 中初始化，通过 OnEnvironmentReady 通知 S02

## Scope

### 包含
- `AUrbanLevelManager` 实现（关卡 Actor 单例，BeginPlay 注册到 S05）
- ARecastNavMesh 配置（AgentRadius=34cm, AgentHeight=180cm, 静态烘焙）
- CoverPoint 系统:
  - `ACoverPointActor` 实现（6 种掩体类型）
  - 方向性遮挡（CoverDirections + ArcHalfAngle）
  - EffectiveOcclusion 输出 [0, 1]
  - SHADOW_ZONE: DAY 遮挡=0, NIGHT 遮挡=0.55
  - QueryBestCoverPoint() 查询接口
  - GetOccupiedCoverPoint() 查询接口
- CrowdDensityGrid 系统:
  - 均匀 200cm 网格
  - 高斯加权采样
  - 0.5s 刷新周期
  - GetCrowdDensityAtLocation() 接口
  - 输出原始密度 [0, 1]
- Crowd NPC 系统:
  - `ACrowdZoneActor` 生成区域定义
  - 最大 60 个 Crowd NPC
  - LOD at 1500cm, cull at 3000cm
  - ADetourCrowdAIController
- TimeOfDay 系统:
  - 静态每关卡（DAY/NIGHT）
  - ApplyTimeOfDayPreset() 接口
  - 影响 Cover、Crowd 系数、光照
- 任务边界系统:
  - `AAreaTriggerActor` 实现
  - 3s 超时 -> OnMissionBoundaryFailed
  - 关卡开始 3s 宽限期
- Waypoint 系统:
  - `AWaypointActor` 实现
  - GetWaypointsForSchedule() 接口
  - `AInterestPointActor` 实现
- Navigation 接口:
  - FindPath() 路径查询
  - ProjectToNavMesh() 投影
  - IsLineOfSightBlocked() LOS 检测（S01 以 0.1s 间隔调用）
  - IsWithinMissionBoundary() 边界检查
- OnEnvironmentReady Delegate（通知 S02 可开始）
- UCoverSystemConfig / UCrowdConfig / UTimeOfDayConfig DataAsset 定义
- 1 个完整区域关卡（Map_DistrictA_Day + Map_DistrictA_Night）

### 不包含
- 多区域支持（MVP 仅 1 区域）
- 程序化城市生成
- 动态天气系统
- 交通车辆系统
- 建筑物内部空间
- Nanite/Lumen 渲染优化（UE5 阶段）

## Dependencies
- **E-001** (ObserverCore): 共享类型（ETimeOfDay, ECoverType, FCoverPointData, FWaypointData）
- **E-003** (Run Loop): S06 在 BeginPlay 中读取 S05 的 CurrentRunConfig 获取 TimeOfDay 和 AreaID

## MVP Required
是 -- Foundation 层系统，S01 和 S02 的空间查询完全依赖 S06

## Estimated Effort
**XL** (Extra Large)
- 约 12-15 天
- NavMesh 配置和关卡白盒布局
- CoverPoint Actor 系统 + 6 种类型逻辑
- CrowdDensityGrid 实现（网格计算 + 高斯采样）
- Crowd NPC 生成和管理（DetourCrowd, LOD, Culling）
- 1 个完整关卡布局（Day/Night 变体）
- 大量关卡设计和空间布置工作

## Untraced Requirements
- Crowd NPC 的视觉表现标准：GDD 未定义 NPC 模型复杂度/LOD 级数的具体要求
- 关卡加载时间预算：Architecture 文档未明确关卡加载允许的最大时间
- NavMesh 动态修改能力：GDD 仅提及静态烘焙，但 CrowdZone 是否可能在运行时影响可行走区域未完全定义
- Day/Night 视觉差异的光照方案：TimeOfDay 系统定义了参数切换，但实际的光照/后处理配置未在 GDD 中详细描述
