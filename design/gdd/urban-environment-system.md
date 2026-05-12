# S06 — 城市环境系统 GDD (Urban Environment System)

*系统 ID*: S06
*层级*: Foundation
*创建时间*: 2026-04-29
*状态*: Draft v1.0
*引擎*: Unreal Engine 4.26.2 · C++ + Blueprint · UE4 Navigation System
*依据*: `design/gdd/game-concept.md` · `design/gdd/systems-index.md`

---

## 目录

1. [概述](#1-概述)
2. [玩家幻想](#2-玩家幻想)
3. [详细规则](#3-详细规则)
4. [公式](#4-公式)
5. [边界情况](#5-边界情况)
6. [依赖关系](#6-依赖关系)
7. [调节旋钮](#7-调节旋钮)
8. [验收标准](#8-验收标准)

---

## 1. 概述

S06 城市环境系统是《观察者协议》整个游戏世界的空间骨架——它拥有并维护关卡中所有运行时空间数据：导航网格、隐蔽点数据库、实时人群密度图、昼夜时间状态和区域边界触发器。本系统是 S01（潜行跟踪）执行空间查询和 S02（角色 AI）执行路径寻路的唯一权威数据源；任何其他系统不得绕过 S06 直接操作关卡空间数据。MVP 范围为 **1 个中等复杂度城市街区**，支持 **白天/夜晚两种静态状态**，目标是将城市空间构建为一张可被玩家战术性阅读和利用的立体资产。

---

## 2. 玩家幻想

> **"这个城市是我的伪装，每一个角落都是工具。"**

城市环境系统应当向玩家传达以下三层感受：

### 2.1 空间即战术资源

玩家应能在几秒内扫视一段街道，**立刻识别**哪些位置可以藏身、哪里人群密集可以混入、哪个方向的阴影能遮蔽身形。城市不是中立的布景，而是随时可以被"阅读"和利用的战术地图。

**设计测试**：在没有任何 UI 提示的情况下，让新玩家在测试场景站立 10 秒，再问他们"你觉得去哪里最安全"——如果 70% 的玩家指向了实际存在隐蔽点的位置，环境设计合格。

### 2.2 白天与夜晚是两种截然不同的游戏

- **白天**：城市喧嚣、人群涌动——最好的隐蔽是融入人群，拥挤的十字路口比黑暗的小巷更安全
- **夜晚**：街道稀疏、霓虹闪烁——人群优势消失，阴影成为主要掩护，每一个路灯的光圈都是需要穿越的危险地带

两种状态应当在**视觉直觉**和**可用战术**上都形成鲜明对比，让玩家感受到"同一块地方，白天和夜晚是两关不同的游戏"。

### 2.3 城市是"活着"的

路人 NPC 游荡、人群在广场聚集又散开、建筑灯光亮起又熄灭——玩家是这个运转中的城市里的幽灵观察者。环境的生命感是代入感的基石，它让跟踪行为感觉真实，而非在一个假布景里按按键。

---

## 3. 详细规则

### 3.1 导航网格与路径点系统

#### 3.1.1 导航网格（NavMesh）

- **技术实现**：使用 UE4 `ARecastNavMesh`，关卡设计阶段手工设置 `NavMeshBoundsVolume` 覆盖整个可行走区域
- **烘焙策略**：MVP 阶段静态预烘焙（Static Bake），不支持运行时动态重烘；障碍物和封闭区域通过 `ANavModifierVolume` 标记为不可通过
- **代理尺寸配置（AgentProperties）**：
  - `AgentRadius`：34cm（标准人形体积）
  - `AgentHeight`：180cm
  - `MaxStepHeight`：35cm（可上台阶高度）
  - `MaxSlopeAngle`：45°

| 区域类型（NavArea） | 用途 | 移动代价 |
|---|---|---|
| `NavArea_Default` | 普通街道/人行道 | 1.0 |
| `NavArea_LowCeiling` | 门廊/拱道（目标可走但需弯腰） | 1.5 |
| `NavArea_Obstacle` | 封闭区域/不可进入建筑内部 | Infinity（不可通过） |
| `NavArea_CrowdDense` | 人群密集区（AI优先避让） | 2.0 |

> **设计意图**：为 AI 路径设置代价差异，使目标角色在正常状态下优先走开阔的主街道，在人群密集区绕路，从而自然产生"目标走了偏僻路线"的叙事机会。

#### 3.1.2 路径点（Waypoint）

路径点是关卡设计师手工放置的 `AWaypointActor`，用于定义 AI 的目标路线节点和兴趣行为触发点，是比 NavMesh 更高语义层级的导航数据。

**路径点类型（`EWaypointType` 枚举）**：

| 类型 | 描述 | AI 行为 |
|---|---|---|
| `WAYPOINT_TRANSIT` | 途经点，AI 路过不停留 | 到达后立即前往下一路径点 |
| `WAYPOINT_STOP` | 停驻点，AI 到达后停留 | 停留 `StopDuration`（秒），可触发动画（接电话/看窗橱） |
| `WAYPOINT_LOOK_AROUND` | 环顾点，AI 到达后观察环境 | 停留并随机转动视线 2–4 次（提升跟踪难度的设计节点） |
| `WAYPOINT_INTEREST_TRIGGER` | 剧情触发路径点 | 到达后向 S02 发出 `OnWaypointReached` 信号，供 S03 叙事系统响应 |

**路径点数据结构（`FWaypointData`）**：

```cpp
USTRUCT(BlueprintType)
struct FWaypointData
{
    UPROPERTY() FName     WaypointID;          // 唯一 ID，格式 "wp_[ScheduleID]_[Index]"
    UPROPERTY() FVector   WorldPosition;       // 世界坐标
    UPROPERTY() EWaypointType Type;            // 类型枚举
    UPROPERTY() float     StopDuration;        // WAYPOINT_STOP 时的停留秒数（0 = 不停留）
    UPROPERTY() FName     LinkedScheduleID;    // 所属目标角色日程 ID（对应 S02 的 TargetSchedule）
    UPROPERTY() FName     LinkedNarrativeID;   // 可选：关联叙事触发 ID（WAYPOINT_INTEREST_TRIGGER 专用）
    UPROPERTY() int32     OrderIndex;          // 在日程中的顺序索引
};
```

---

### 3.2 隐蔽点系统（Cover Point System）

> **这是 S06 最核心的子系统，直接决定潜行体验的质量。**

#### 3.2.1 隐蔽点类型（`ECoverPointType`）

| 类型 | 视觉形态 | 基础遮蔽率 | 站立有效？ | 蹲伏有效？ | 夜晚专属？ |
|---|---|---|---|---|---|
| `WALL_CORNER` | 建筑墙角/柱子侧面 | 0.85 | ✅ | ✅ | ❌ |
| `LOW_WALL` | 矮墙/栏杆/路障 | 站立 0.10 / 蹲伏 0.75 | 部分 | ✅ | ❌ |
| `DOORWAY_ALCOVE` | 凹壁门廊/建筑门洞 | 0.80 | ✅ | ✅ | ❌ |
| `LARGE_OBJECT` | 货车/报刊亭/公交站牌 | 0.65 | ✅ | ✅ | ❌ |
| `CROWD_ZONE` | 人群聚集区 | 动态（见公式） | ✅ | ❌ | ❌ |
| `SHADOW_ZONE` | 建筑阴影/无灯区域 | 0.0（白天）/ 0.55（夜晚） | ✅ | ✅ | ✅ |

> **CROWD_ZONE 说明**：CROWD_ZONE 类型的隐蔽点没有固定遮蔽率，其遮蔽效果完全由实时人群密度决定（见第 4 节公式）。这意味着玩家需要主动判断"此刻人群是否足够密集"才能使用。

> **SHADOW_ZONE 说明**：日景模式下 SHADOW_ZONE 遮蔽率为 0，系统仍然注册此类隐蔽点，但 S01 查询时返回值为 0（视为无效隐蔽）。切换到夜景模式后立即激活。

#### 3.2.2 隐蔽点数据结构（`FCoverPointData`）

```cpp
USTRUCT(BlueprintType)
struct FCoverPointData
{
    UPROPERTY() uint32          CoverID;               // 唯一整数 ID
    UPROPERTY() FVector         WorldPosition;         // 隐蔽点世界坐标（Actor 位置）
    UPROPERTY() ECoverPointType Type;                  // 类型枚举
    UPROPERTY() TArray<FVector> CoverDirections;       // 遮蔽方向法线数组（指向"被遮挡方向"）
    UPROPERTY() float           CoverArcHalfAngle;     // 遮蔽方向的扇区半角（度），默认 60°
    UPROPERTY() float           BaseOcclusionRating;   // 基础遮蔽率（0.0–1.0）
    UPROPERTY() float           CrouchOcclusionRating; // 蹲伏时遮蔽率（LOW_WALL 专用）
    UPROPERTY() float           InteriorRadius;        // 玩家在此半径内视为"在隐蔽点内"（默认 75cm）
    UPROPERTY() FVector         ApproachVector;        // 建议玩家从此方向接近（用于 UI 提示）
    UPROPERTY() bool            RequiresCrouch;        // true = 站立时遮蔽率降级到 BaseOcclusionRating×0.15
    UPROPERTY() bool            IsNightOnly;           // true = 白天遮蔽率强制为 0（SHADOW_ZONE）
    UPROPERTY() int32           Capacity;              // 同时容纳的角色数（MVP 固定为 1）
};
```

#### 3.2.3 隐蔽点状态机

每个运行时 `ACoverPointActor` 维护以下状态枚举：

```
IDLE       — 空闲，可被玩家激活
CANDIDATE  — 玩家进入 InteriorRadius，等待玩家确认
OCCUPIED   — 玩家已占用，S01 正在读取遮蔽数据
BLOCKED    — 被路人 NPC 占用（MVP 中路人不使用 Cover，此状态预留）
INVALID    — 条件不满足（如 SHADOW_ZONE 在白天），S01 查询忽略
```

**状态转换规则**：

1. `IDLE → CANDIDATE`：玩家坐标与 `WorldPosition` 的距离 ≤ `InteriorRadius`
2. `CANDIDATE → OCCUPIED`：玩家按下附着键（或自动附着模式下停留 > 0.3 秒）
3. `OCCUPIED → IDLE`：玩家坐标与 `WorldPosition` 的距离 > `InteriorRadius × 1.5`（带迟滞防止抖动）
4. `IDLE/CANDIDATE → INVALID`：TimeOfDay 切换导致 `IsNightOnly == true` 的隐蔽点在白天变为 INVALID
5. `INVALID → IDLE`：TimeOfDay 切换为 NIGHT，`IsNightOnly` 隐蔽点重新激活

#### 3.2.4 方向性遮蔽（Directional Occlusion）

隐蔽点的遮蔽**不是全方向有效的**——它只能遮挡来自特定方向的视线。这是设计的核心挑战之一：玩家藏在墙角时，如果目标从侧面绕过来，隐蔽点就失效了。

每个隐蔽点记录一个或多个 `CoverDirections`（遮蔽方向法线），表示"此隐蔽点能阻挡来自该方向观察者的视线"。S01 每帧检查目标角色相对于隐蔽点的方向是否落在任意一个 `CoverDirection` 的 `CoverArcHalfAngle` 扇区内。

**关卡设计师工作流**：
- 在编辑器中为每个 `ACoverPointActor` 设置 `CoverDirections` 箭头（可视化 Gizmo）
- 箭头指向"此点能对抗的来袭方向"（通常垂直于遮蔽物表面，指向外侧）
- 建筑墙角通常需要 2 个方向（L 形遮蔽，覆盖两侧方向）
- LARGE_OBJECT 类型通常设置 4 个方向（360° 分 4 扇区覆盖）

---

### 3.3 实时人群密度系统（Crowd Density System）

#### 3.3.1 CrowdZone（人群区域 Actor）

关卡设计师在场景中放置 `ACrowdZoneActor`，定义人群聚集的空间范围和生成参数。

**`FCrowdZoneConfig` 数据结构**：

```cpp
USTRUCT(BlueprintType)
struct FCrowdZoneConfig
{
    UPROPERTY() FName  ZoneID;
    UPROPERTY() float  SpawnRadius;         // NPC 生成半径（cm），默认 400cm
    UPROPERTY() float  WanderRadius;        // NPC 游荡半径（cm），默认 300cm
    UPROPERTY() int32  MaxAgentCount;       // 区域最大路人 NPC 数量
    UPROPERTY() float  DayCoefficient;      // 白天密度系数，默认 0.90
    UPROPERTY() float  NightCoefficient;    // 夜晚密度系数，默认 0.25
    UPROPERTY() float  NightOverride;       // 特殊区域夜晚覆盖值（如酒吧门口 = 0.80），-1 = 不覆盖
};
```

**特殊夜晚密度区域**（关卡设计时通过 `NightOverride` 配置）：
- 便利店/小吃摊周边：夜晚密度 0.60
- 酒吧/夜店入口：夜晚密度 0.80
- 地铁出口：夜晚密度 0.50（下班通勤时间）

#### 3.3.2 路人 NPC 代理（Crowd Agents）

路人 NPC **不参与 S02 的 AI 状态机**，使用简化 Blueprint AI：
- `WanderTask`：在 `WanderRadius` 内随机选取新目标点，到达后等待 2–8 秒再移动
- `AvoidObstacles`：使用 UE4 内置 `DetourCrowd` 代理自动避让其他 NPC 和玩家
- **不感知玩家**：路人 NPC 无视野锥，不会主动发现玩家（这是 S02 目标角色的职责）
- **物理碰撞**：路人 NPC 的 Capsule 碰撞体为 `WorldDynamic` 通道，参与人群密度统计但不阻挡导航

**性能约束**：
- MVP 场景中路人 NPC 总数上限：**60 个**
- 超出此数量时暂停最远处 CrowdZone 的 NPC Tick（基于玩家距离的 LOD 策略）
- 超过 1500cm 的路人 NPC 降低 Tick 频率至 0.5 Hz（减少 AI 计算开销）

#### 3.3.3 密度图（CrowdDensityMap）

密度图是 S01 查询人群遮蔽效果的底层数据结构，采用**均匀网格（Uniform Grid）** 实现：

- 关卡启动时根据 `NavMeshBoundsVolume` 尺寸自动初始化网格
- 每个格子（Cell）尺寸：`CellSize × CellSize`（默认 200cm × 200cm）
- 格子存储值：当前帧内落在该格子内的路人 NPC 数量
- **更新频率**：每 0.5 秒刷新一次（非每帧，避免性能开销）
- **查询接口**：`GetCrowdDensityAtLocation(FVector)` 对查询点周围 `SampleRadius` 内的格子做加权平均

---

### 3.4 昼夜时间系统（Time of Day System）

#### 3.4.1 时间状态（`ETimeOfDay`）

MVP 采用静态时间状态——每个关卡在启动时固定为白天或夜晚，**运行过程中不发生昼夜切换**。未来扩展时可升级为动态时间轴。

```cpp
UENUM(BlueprintType)
enum class ETimeOfDay : uint8
{
    DAY     UMETA(DisplayName = "白天"),
    NIGHT   UMETA(DisplayName = "夜晚")
};
```

**时间状态的全局影响清单**：

| 影响维度 | 白天（DAY） | 夜晚（NIGHT） |
|---|---|---|
| 定向光（DirectionalLight） | 强度 3.0，暖白色 (6500K) | 强度 0.05，冷蓝色 (4200K) |
| 天空光（SkyLight） | 强度 1.0 | 强度 0.08 |
| 路灯/霓虹灯点光源 | 全部关闭 | 全部激活 |
| SHADOW_ZONE 隐蔽点 | INVALID（遮蔽率 = 0） | IDLE（遮蔽率 = 配置值） |
| 各 CrowdZone 代理数量 | MaxAgentCount × DayCoefficient | MaxAgentCount × NightCoefficient（含 NightOverride） |
| S02 目标 AI 警觉阈值 | 正常（见 S02 GDD） | 略低（夜晚目标更警觉，S02 配置项） |
| S09 环境音效层 | 城市喧嚣层（交通、人声） | 夜晚静谧层（虫鸣、远处汽车） |

#### 3.4.2 时间系统初始化流程

```
1. S05（运行循环管理）在关卡加载时提供 RunConfig，其中包含 TimeOfDay 配置
2. S06 的 AUrbanLevelManager（关卡管理 Actor）读取 TimeOfDay 值
3. 调用 ApplyTimeOfDayPreset(TimeOfDay)：
   a. 设置 DirectionalLight 和 SkyLight 的强度/颜色参数
   b. 遍历所有场景中的路灯 PointLight Actor，根据时间状态设置可见性
   c. 遍历所有 ACoverPointActor，将 IsNightOnly == true 的点设置为 INVALID 或 IDLE
   d. 遍历所有 ACrowdZoneActor，按时间系数生成对应数量的路人 NPC
   e. 广播 TimeOfDaySet(ETimeOfDay) 事件（S09 订阅）
4. 初始化完成，游戏开始
```

---

### 3.5 区域边界触发器（Area Trigger System）

#### 3.5.1 触发器数据结构（`FAreaTriggerData`）

```cpp
USTRUCT(BlueprintType)
struct FAreaTriggerData
{
    UPROPERTY() FName          TriggerID;         // 唯一 ID
    UPROPERTY() EAreaTriggerType Type;            // 类型枚举（见下）
    UPROPERTY() FVector        Center;            // 触发体中心世界坐标
    UPROPERTY() FVector        Extent;            // 触发体半尺寸（Box 模式）
    UPROPERTY() float          SphereRadius;      // 触发体半径（Sphere 模式）
    UPROPERTY() FName          LinkedZoneID;      // 可选：切换到的关联区域 ID
    UPROPERTY() FName          LinkedNarrativeID; // 可选：关联叙事触发 ID（S03 处理）
};
```

#### 3.5.2 触发器类型（`EAreaTriggerType`）

| 类型 | 触发时机 | 触发后行为 |
|---|---|---|
| `MISSION_BOUNDARY` | 玩家离开触发体时 | 显示 UI 警告；超时未返回则通知 S05 任务失败 |
| `NARRATIVE_SPATIAL` | 玩家/目标进入触发体时 | 广播 `OnSpatialNarrativeTrigger(TriggerID)` 给 S03 |
| `CROWD_PRIORITY` | 玩家进入触发体时 | 提升该区域人群密度计算优先级（防止远处 NPC 被 Cull 导致密度为 0） |
| `ZONE_TRANSITION` | 玩家进入触发体时 | 预留扩展，MVP 不使用；未来用于多区域流式加载 |

**任务边界失败流程**：

```
玩家越界 → TriggerActor 检测到 → 
  ├─ 立即：S06 广播 OnPlayerExitMissionBoundary(TriggerID)
  ├─ S08 HUD 显示边界警告（红色边缘闪烁 + 文字提示）
  ├─ 等待 MissionBoundaryFailDelay 秒（默认 3.0s）
  ├─ 若玩家已返回边界内：取消计时，关闭警告
  └─ 若超时：S06 广播 OnMissionBoundaryFailed() → S05 接收并处理任务失败
```

---

### 3.6 兴趣点系统（Points of Interest）

兴趣点是关卡中有语义意义的固定位置标记，同时服务于：
1. **叙事空间锚点**：为 S03 提供可在世界中激活的触发位置
2. **NPC 行为目标**：为路人 NPC 提供自然的游荡目的地（让人群行为有动机感）
3. **隐蔽点附加标记**：部分兴趣点本身也是隐蔽加成位置（如大型报摊）

**兴趣点类型（`EInterestPointType`）**：

| 类型 | 示例物件 | NPC 行为 | 隐蔽加成 |
|---|---|---|---|
| `BENCH` | 公园长椅 | NPC 坐下停留 5–30s | 无 |
| `NEWSSTAND` | 报摊/小卖部 | NPC 驻足查看 3–10s | 有（视为 LARGE_OBJECT 隐蔽点） |
| `BUILDING_ENTRANCE` | 建筑正门 | NPC 进入/离开（消失/生成） | 无 |
| `PHONE_BOOTH` | 电话亭/快递柜 | NPC 使用动画 10–20s | 有（单方向 WALL_CORNER 效果） |
| `CROSSWALK_WAIT` | 斑马线等待区 | NPC 等待红灯（同步到 TrafficLight 状态） | 动态（人群聚集时提供 CROWD_ZONE 加成） |
| `NARRATIVE_ANCHOR` | 特定叙事道具位置 | 无 NPC 行为 | 无（纯叙事标记） |

**`FInterestPointData` 数据结构**：

```cpp
USTRUCT(BlueprintType)
struct FInterestPointData
{
    UPROPERTY() FName              PointID;
    UPROPERTY() EInterestPointType Type;
    UPROPERTY() FVector            WorldPosition;
    UPROPERTY() FName              LinkedNarrativeID;  // 可选，NARRATIVE_ANCHOR 专用
    UPROPERTY() bool               IsInteractable;     // 玩家是否可交互（MVP 全部为 false，预留）
    UPROPERTY() float              CoverBonus;         // 附加隐蔽加成，叠加到对应 CoverPoint 之上（0.0 = 无加成）
    UPROPERTY() int32              MaxNPCCapacity;     // 同时可使用此兴趣点的 NPC 数量上限
};
```

---

### 3.7 关卡管理器（AUrbanLevelManager）

以上所有子系统通过一个单例 `AUrbanLevelManager` Actor 统一管理。它是 S06 对外暴露接口的入口类。

**职责**：
- 持有关卡内所有 `ACoverPointActor`、`ACrowdZoneActor`、`AAreaTriggerActor`、`AWaypointActor`、`AInterestPointActor` 的引用注册表
- 在 `BeginPlay` 时完成 TimeOfDay 初始化
- 每 0.5 秒刷新 `CrowdDensityGrid`
- 向外暴露 S01 和 S02 所需的全部查询接口（见第 6 节接口合同）

---

## 4. 公式

### 4.1 人群密度网格计算

**格子坐标转换**（世界坐标 → 格子索引）：

```
GridX = Floor((WorldX - GridOriginX) / CellSize)
GridY = Floor((WorldY - GridOriginY) / CellSize)
```

**格子密度值**（每次刷新时更新，刷新间隔 0.5s）：

```
CellDensity[x, y] = Clamp(NPC_Count_In_Cell[x, y] / CellExpectedMax, 0.0, 1.0)

其中：
  NPC_Count_In_Cell[x, y]  = 当前在该格子内（距格子中心 ≤ CellSize/2）的路人 NPC 数
  CellExpectedMax          = 4（一个 200cm×200cm 格子预期最多 4 个人）
```

**查询点密度（加权平均采样）**：

```
LocalDensity(pos) = Σ [ CellDensity[x, y] × W(d) ]  /  Σ W(d)

其中对 pos 的 SampleRadius（默认 400cm）内所有格子进行采样：
  d     = distance(pos, Cell_Center[x, y])
  W(d)  = exp( -(d²) / (2 × σ²) )   （高斯权重，σ = CellSize = 200cm）
  采样范围：以 pos 为中心，格子距离 ≤ 2 格（即 400cm 内）
```

### 4.2 人群密度数据输出（供 S01 使用）

S06 仅输出原始人群密度值 `ρ_crowd`（即 `LocalDensity`），不在本系统内计算遮蔽加成：

```
ρ_crowd(pos) = LocalDensity(pos)    // 范围 [0.0, 1.0]，0.0 = 无人，1.0 = 最密集
```

> **设计说明**：人群对潜行的效果由 S01 使用 F_crowd 公式统一计算。S06 仅提供密度数据作为输入。

### 4.3 隐蔽点方向性遮蔽率（供 S01 使用）

**步骤 1：判断遮蔽方向是否有效**

```
DirectionFromCoverToTarget = Normalize(TargetPos - CoverPoint.WorldPosition)

对 CoverPoint.CoverDirections 中的每个方向 CoverNormal：
  CosAngle = Dot(CoverNormal, DirectionFromCoverToTarget)
  CoverAngle = Degrees(Acos(Clamp(CosAngle, -1.0, 1.0)))
  
  IsDirectionCovered = (CoverAngle < CoverPoint.CoverArcHalfAngle)
  
若任意一个 CoverNormal 满足 IsDirectionCovered == true：方向遮蔽有效
```

**步骤 2：计算最终遮蔽率**

```
// 普通隐蔽点（非 LOW_WALL）
EffectiveOcclusion =
  若 IsDirectionCovered 且 PlayerState != CROUCHING:
      CoverPoint.BaseOcclusionRating
  若 IsDirectionCovered 且 PlayerState == CROUCHING:
      Max(CoverPoint.BaseOcclusionRating, CoverPoint.CrouchOcclusionRating)
  若 !IsDirectionCovered:
      0.0

// LOW_WALL 特殊处理（RequiresCrouch == true）
EffectiveOcclusion =
  若 IsDirectionCovered 且 PlayerState == CROUCHING:
      CoverPoint.CrouchOcclusionRating      // = 0.75
  若 IsDirectionCovered 且 PlayerState != CROUCHING:
      CoverPoint.BaseOcclusionRating        // = 0.10（仅轻微遮蔽）
  若 !IsDirectionCovered:
      0.0

// SHADOW_ZONE 特殊处理（IsNightOnly == true）
EffectiveOcclusion =
  若 TimeOfDay == NIGHT 且 IsDirectionCovered:
      CoverPoint.BaseOcclusionRating        // = 0.55
  否则:
      0.0
```

**步骤 3：方向临界迟滞（防止遮蔽率抖动）**

```
若上一帧 IsDirectionCovered == true：
  CoverAngleThreshold = CoverArcHalfAngle + 5.0°  （进入时用标准角，退出时需超过 5° 才失效）
若上一帧 IsDirectionCovered == false：
  CoverAngleThreshold = CoverArcHalfAngle          （进入时用标准角）
```

### 4.4 白天/夜晚人群生成数量

```
TargetAgentCount(zone) =
  若 zone.NightOverride > 0 且 TimeOfDay == NIGHT：
      Floor(zone.MaxAgentCount × zone.NightOverride + Random(-Variance, +Variance))
  若 TimeOfDay == DAY：
      Floor(zone.MaxAgentCount × zone.DayCoefficient + Random(-Variance, +Variance))
  若 TimeOfDay == NIGHT：
      Floor(zone.MaxAgentCount × zone.NightCoefficient + Random(-Variance, +Variance))
      
Variance = zone.MaxAgentCount × 0.10  （±10% 随机浮动，引入自然变化感）
TargetAgentCount = Clamp(TargetAgentCount, 0, zone.MaxAgentCount)
```

### 4.5 最优隐蔽点评分（供 QueryBestCoverPoint 接口使用）

```
CoverScore(cp) = 
    EffectiveOcclusion(cp) × 0.60      // 遮蔽效果权重 60%
  + (1.0 - NormalizedDistance(cp)) × 0.30   // 距离越近分数越高，权重 30%
  + DirectionalAlignment(cp) × 0.10   // 与威胁方向对齐度，权重 10%

其中：
  NormalizedDistance(cp) = Clamp(Distance(PlayerPos, cp.WorldPosition) / MaxSearchRadius, 0.0, 1.0)
  DirectionalAlignment(cp) = MaxOf(Dot(CoverNormal_i, ThreatDir)) over all cp.CoverDirections
  
QueryBestCoverPoint 返回 CoverScore 最高的隐蔽点（满足 CoverScore > 0 的前提下）
```

---

## 5. 边界情况

### 5.1 隐蔽点相关

**E01 — 玩家同时处于多个隐蔽点重叠区域**
- 情境：两个不同类型的隐蔽点 `InteriorRadius` 区域重叠，玩家同时处于两者内
- 规则：S01 读取时取 `EffectiveOcclusion` 最高的隐蔽点数据；若相等则取离玩家更近的点
- 实现：`GetOccupiedCoverPoint()` 接口内部对所有 CANDIDATE/OCCUPIED 状态点排序后返回最优

**E02 — 遮蔽方向恰好在临界角度（角度飘移）**
- 情境：目标角色在 `CoverArcHalfAngle ± 3°` 范围内移动，导致每帧遮蔽状态反复切换
- 规则：使用 5° 迟滞（Hysteresis）——进入遮蔽需 CoverAngle < HalfAngle，退出遮蔽需 CoverAngle > HalfAngle + 5°
- 效果：防止被发现度仪表在临界情况下跳动，保持合理的游戏体验

**E03 — LOW_WALL 隐蔽点玩家站立/蹲伏反复切换**
- 情境：玩家在 LOW_WALL 前快速交替站立和蹲伏，导致遮蔽率急速变化
- 规则：遮蔽率切换添加 0.3 秒平滑插值（Lerp），而非立即跳变
- 目的：防止被发现度仪表视觉跳动；给玩家操作留出合理的反应窗口

**E04 — 夜晚专属隐蔽点在白天关卡中被激活**
- 情境：关卡配置错误，将 `IsNightOnly == true` 的隐蔽点放置在白天场景中
- 规则：S06 在初始化时强制将所有 `IsNightOnly` 隐蔽点状态设为 INVALID，遮蔽率返回 0
- 无需报错：这是合法状态，仅在运行时无效，编辑器 Validate 时应发出警告提示设计师

### 5.2 人群密度相关

**E05 — CrowdZone 内路人 NPC 全部被 Cull（性能 LOD）**
- 情境：玩家距离 CrowdZone 超过 LOD 距离，该区域 NPC 的 Tick 被暂停
- 规则：被 Cull 区域的 CrowdDensityGrid 格子密度**冻结在最后一次更新值**，不归零
- 原因：若玩家突然进入该区域，密度应快速恢复到正常值而非从 0 开始重建
- 实现：玩家进入该区域 100cm 范围时强制触发一次完整密度刷新

**E06 — 密度查询位置在 NavMeshBoundsVolume 外（越界查询）**
- 情境：S01 传入的查询位置超出了 CrowdDensityGrid 的网格范围
- 规则：返回值强制为 0.0，不崩溃
- 实现：格子索引计算前做边界检查 `GridX < 0 || GridX >= GridWidth → return 0.0`

**E07 — 人群生成数超出总上限 60 个**
- 情境：多个 CrowdZone 计算出的总 TargetAgentCount 超出场景最大上限
- 规则：按 CrowdZone 距离玩家的远近排优先级；优先保证玩家周围（< 2000cm）区域的 NPC 生成
- 实现：`AUrbanLevelManager` 维护全局 NPC 计数器，CrowdZone 在生成前检查剩余配额

### 5.3 时间系统相关

**E08 — 关卡启动时未收到 S05 的 TimeOfDay 配置**
- 情境：S05 初始化延迟，S06 在 BeginPlay 时未收到时间状态
- 规则：S06 默认使用 DAY 作为 Fallback 值；并在 `Tick` 的前 5 帧持续检查 S05 是否提供了覆盖值
- 日志：记录 Warning 日志：`"[S06] TimeOfDay not received from S05, defaulting to DAY"`

**E09 — 关卡配置了 TimeOfDay = NIGHT 但场景中无任何 PointLight 路灯**
- 情境：美术资产遗漏，夜晚场景一片漆黑
- 规则：这是美术配置问题，S06 不处理，但编辑器 Validation 时检查 NIGHT 模式下是否存在至少一个激活的 PointLight 或 SpotLight，不满足时发出 Error 级别提示

### 5.4 边界触发器相关

**E10 — 关卡加载完成时玩家已在任务边界触发器外**
- 情境：出生点配置错误，玩家 Spawn 位置在边界外
- 规则：任务边界触发器在初始化后的前 3 秒内不激活（`InitGracePeriod = 3.0s`），给关卡正确初始化时间
- 同时：强制将玩家传送到 `DefaultSpawnPoint`（关卡中标记的出生点 Actor 位置）

**E11 — 两个 MISSION_BOUNDARY 触发器同时失效（玩家同时越出两个边界）**
- 情境：关卡设计了内外两层边界触发器（不推荐，但可能存在）
- 规则：只处理最先触发的那个；后续触发的同类型触发器在失败计时结束前不累加效果

### 5.5 路径点与导航相关

**E12 — AI 路径寻路返回 Partial Path（无法到达目标路径点）**
- 情境：路径点被临时障碍物（如人群聚集）阻挡，AI 无法找到完整路径
- 规则：S06 的 `FindPath` 接口返回 Partial Path 时在结果中标记 `bIsPartialPath = true`；S02 收到后等待 2.0s 后重试；若三次重试仍失败，跳过该路径点前往下一个
- 目的：防止 AI 卡死在一个无法到达的路径点前

**E13 — 导航网格烘焙后场景中有未被正确标记为 NavObstacle 的物件**
- 情境：新增场景道具（如垃圾桶、自行车）未设置碰撞通道，AI 穿越它们
- 规则：S06 不在运行时检测此问题；这是关卡设计的 QA 责任
- 预防：编辑器 Validation 脚本检查所有 Static Mesh Actor 是否正确设置了 `BlocksNavigation` 属性

---

## 6. 依赖关系

### 6.1 S06 依赖（输入）

| 来源系统 | 提供数据 | 使用时机 |
|---|---|---|
| **S05 运行循环管理** | `CurrentRunConfig`（含 `AreaID` 和 `TimeOfDay`） | 关卡启动时初始化整个环境状态 |

> S06 是 Foundation 层，仅依赖 S05（通过配置驱动），不依赖任何 Core 层及以上系统。

### 6.2 S06 被依赖（输出 — 接口合同）

#### 为 S01（潜行跟踪系统 — 空间查询）提供的接口

```cpp
// ──────────────────────────────────────────────
// S01 所需的全部空间查询接口
// 实现于: AUrbanLevelManager (C++)
// ──────────────────────────────────────────────

/** 查询玩家当前占用的隐蔽点（若不在任何隐蔽点内，返回 nullptr） */
const FCoverPointData* GetOccupiedCoverPoint(const AActor* Player) const;

/** 查询指定位置附近评分最高的隐蔽点
 *  @param QueryPos      查询中心（通常为玩家位置）
 *  @param ThreatDir     威胁方向（从玩家指向目标的向量）
 *  @param MaxDistance   搜索半径（cm），默认 400cm
 *  @return 最优隐蔽点数据指针；若无有效隐蔽点，返回 nullptr
 */
const FCoverPointData* QueryBestCoverPoint(
    FVector QueryPos,
    FVector ThreatDir,
    float   MaxDistance = 400.0f) const;

/** 查询指定位置的实时人群密度（原始密度值 ρ_crowd，范围 [0.0, 1.0]，0.0 = 无人，1.0 = 最密集）
 *  @note 使用高斯加权格子采样，每 0.5s 刷新一次
 *  @note 返回未加工的原始密度值；S01 负责将其转换为 F_crowd 遮蔽因子。
 *        S06 不在内部计算任何遮蔽加成。
 */
float GetCrowdDensityAtLocation(FVector WorldPos) const;

/** 视线遮挡检测（物理射线）
 *  @param From         射线起点（目标角色眼部位置）
 *  @param To           射线终点（玩家角色头部位置）
 *  @param Channel      碰撞通道（通常为 ECC_Visibility）
 *  @return true = 视线被建筑/遮蔽物阻断（玩家不在视线内）
 */
bool IsLineOfSightBlocked(
    FVector From,
    FVector To,
    ECollisionChannel Channel = ECC_Visibility) const;

/** 检查指定坐标是否在任务边界内
 *  @return true = 在边界内（安全），false = 越界
 */
bool IsWithinMissionBoundary(FVector WorldPos) const;

// ── 事件（Delegate），S01 订阅 ──────────────────
/** 玩家越出任务边界（S01 通过此事件间接通知 S05） */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnPlayerExitMissionBoundary, FName /*TriggerID*/);
FOnPlayerExitMissionBoundary OnPlayerExitMissionBoundary;

/** 任务边界超时（S05 直接订阅此事件处理失败） */
DECLARE_MULTICAST_DELEGATE(FOnMissionBoundaryFailed);
FOnMissionBoundaryFailed OnMissionBoundaryFailed;
```

#### 为 S02（角色 AI 行为系统 — 导航）提供的接口

```cpp
// ──────────────────────────────────────────────
// S02 所需的导航与路径点查询接口
// 实现于: AUrbanLevelManager (C++)
// ──────────────────────────────────────────────

/** 获取指定日程 ID 的全部路径点（按 OrderIndex 排序）
 *  @param ScheduleID  对应 S02 中 TargetSchedule 的 ScheduleID 键
 *  @return 排序后的路径点数据数组
 */
TArray<FWaypointData> GetWaypointsForSchedule(FName ScheduleID) const;

/** 获取指定半径内的所有兴趣点（供路人 NPC 选择游荡目标）
 *  @param Center   搜索中心
 *  @param Radius   搜索半径（cm）
 */
TArray<FInterestPointData> GetInterestPointsInRadius(
    FVector Center,
    float   Radius) const;

/** UE4 NavSystem 封装：从起点到终点寻路
 *  @param OutPathPoints  输出路径点序列（世界坐标）
 *  @param bOutIsPartial  true = 仅找到部分路径
 *  @return true = 找到完整路径；false = 寻路失败
 */
bool FindPath(
    FVector          StartPos,
    FVector          EndPos,
    TArray<FVector>& OutPathPoints,
    bool&            bOutIsPartial) const;

/** UE4 NavSystem 封装：将世界坐标投影到最近的导航网格点 */
bool ProjectToNavMesh(FVector WorldPos, FNavLocation& OutNavLocation) const;
```

#### 为 S07（输入与相机系统 — 碰撞/隐蔽点附着）提供的接口

```cpp
/** 获取指定位置附近状态为 CANDIDATE 的隐蔽点（用于 UI 提示和自动附着） */
const FCoverPointData* GetNearestCandidateCoverPoint(
    FVector PlayerPos,
    float   MaxDistance = 75.0f) const;
```

#### 为 S09（音频系统 — 时间状态）提供的事件

```cpp
/** 时间状态初始化完成时广播（S09 订阅以激活对应环境音效层） */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnTimeOfDaySet, ETimeOfDay);
FOnTimeOfDaySet OnTimeOfDaySet;
```

---

## 7. 调节旋钮

所有调节旋钮以 `UPROPERTY(EditDefaultsOnly)` 形式暴露在 `AUrbanLevelManager` 的 `UCoverSystemConfig`、`UCrowdConfig`、`UTimeOfDayConfig` 三个子配置数据资产（`UDataAsset`）中，方便在编辑器中调整而无需重新编译。

### 7.1 隐蔽点参数

| 参数名 | 默认值 | 建议范围 | 说明 |
|---|---|---|---|
| `WallCorner_BaseOcclusion` | 0.85 | 0.70 – 1.00 | 墙角基础遮蔽率 |
| `LowWall_StandOcclusion` | 0.10 | 0.00 – 0.25 | 矮墙站立遮蔽率（仅轻微遮挡） |
| `LowWall_CrouchOcclusion` | 0.75 | 0.60 – 0.90 | 矮墙蹲伏遮蔽率（完全隐蔽） |
| `Doorway_BaseOcclusion` | 0.80 | 0.65 – 0.95 | 门廊/凹壁遮蔽率 |
| `LargeObject_BaseOcclusion` | 0.65 | 0.50 – 0.80 | 大型遮蔽物（货车/报刊亭）遮蔽率 |
| `ShadowZone_NightOcclusion` | 0.55 | 0.35 – 0.70 | 夜晚阴影区遮蔽率 |
| `Cover_InteriorRadius` | 75.0 cm | 50 – 120 cm | 玩家触发"进入隐蔽点"的检测半径 |
| `Cover_ExitHysteresis` | 1.5× | 1.2× – 2.0× | 退出检测半径 = InteriorRadius × 此系数（防抖） |
| `Cover_ArcHalfAngle` | 60.0° | 45° – 90° | 遮蔽方向扇区半角（越大越宽容） |
| `Cover_DirectionHysteresis` | 5.0° | 3° – 10° | 方向遮蔽迟滞角（防止临界抖动） |
| `Cover_OcclusionTransitionTime` | 0.3 s | 0.1 – 0.5 s | 遮蔽率切换时的平滑插值时长 |

### 7.2 人群密度参数

| 参数名 | 默认值 | 建议范围 | 说明 |
|---|---|---|---|
| `Crowd_CellSize` | 200.0 cm | 100 – 400 cm | 密度网格格子尺寸（越小精度越高、代价越高） |
| `Crowd_SampleRadius` | 400.0 cm | 200 – 800 cm | `GetCrowdDensityAtLocation` 的采样半径 |
| `Crowd_GaussianSigma` | 200.0 cm | = CellSize 为基准 | 高斯权重标准差（控制密度的空间平滑度） |
| `Crowd_OcclusionMaxBonus` | 0.50 | 0.30 – 0.65 | 最密集人群提供的最大遮蔽加成上限 |
| `Crowd_UpdateInterval` | 0.5 s | 0.2 – 1.0 s | 密度图刷新频率（越低性能越好，延迟越高） |
| `Crowd_MaxTotalAgents` | 60 | 30 – 100 | 场景中路人 NPC 总数硬上限 |
| `Crowd_LODDistance` | 1500.0 cm | 1000 – 2500 cm | 超过此距离的 NPC 降低 Tick 频率 |
| `Crowd_CullDistance` | 3000.0 cm | 2000 – 5000 cm | 超过此距离的 NPC 暂停 Tick |
| `DefaultCrowd_DayCoeff` | 0.90 | 0.60 – 1.00 | 全局默认白天人群密度系数 |
| `DefaultCrowd_NightCoeff` | 0.25 | 0.10 – 0.50 | 全局默认夜晚人群密度系数 |
| `Crowd_AgentVariance` | 0.10 | 0.05 – 0.20 | 代理数量随机浮动系数（±10%） |

### 7.3 任务边界参数

| 参数名 | 默认值 | 建议范围 | 说明 |
|---|---|---|---|
| `Boundary_WarningDistance` | 500.0 cm | 300 – 800 cm | 距边界多近时 HUD 开始警告 |
| `Boundary_FailDelay` | 3.0 s | 1.5 – 5.0 s | 越界后多少秒触发任务失败 |
| `Boundary_InitGracePeriod` | 3.0 s | 2.0 – 5.0 s | 关卡启动后触发器的冷却保护时间 |

### 7.4 昼夜光照参数

| 参数名 | 默认值 | 说明 |
|---|---|---|
| `Day_DirLightIntensity` | 3.0 lux | 白天定向光强度 |
| `Day_DirLightColor` | (1.0, 0.97, 0.85) | 白天定向光颜色（暖白） |
| `Day_SkyLightIntensity` | 1.0 | 白天天空光强度 |
| `Night_DirLightIntensity` | 0.05 lux | 夜晚定向光强度（月光感） |
| `Night_DirLightColor` | (0.7, 0.8, 1.0) | 夜晚定向光颜色（冷蓝） |
| `Night_SkyLightIntensity` | 0.08 | 夜晚天空光强度 |
| `StreetLight_Radius` | 800.0 cm | 路灯点光源照射半径 |
| `StreetLight_Intensity` | 2000.0 lux | 路灯点光源强度 |

### 7.5 隐蔽点查询权重

| 参数名 | 默认值 | 说明 |
|---|---|---|
| `CoverScore_OcclusionWeight` | 0.60 | 遮蔽效果在评分中的权重 |
| `CoverScore_DistanceWeight` | 0.30 | 距离近度在评分中的权重 |
| `CoverScore_AlignmentWeight` | 0.10 | 方向对齐度在评分中的权重 |
| `CoverQuery_MaxSearchRadius` | 400.0 cm | `QueryBestCoverPoint` 的最大搜索半径 |

---

## 8. 验收标准

所有测试在 UE4.26.2 编辑器内 Play-In-Editor（PIE）模式下执行，或通过 GDUnit4 的 C++ 单元测试运行（接口层逻辑部分）。

### 8.1 隐蔽点系统验收

| ID | 测试场景 | 预期结果 | 类型 | 门槛 |
|---|---|---|---|---|
| AC-COV-01 | 玩家站在 `WALL_CORNER` 点内，目标从正面（CoverDirection 扇区内）看向玩家 | `GetOccupiedCoverPoint().EffectiveOcclusion ≥ 0.85` | 集成 | **阻断** |
| AC-COV-02 | 同一 `WALL_CORNER` 点，目标从侧后方（扇区外 > 65°）接近 | `EffectiveOcclusion = 0.0` | 集成 | **阻断** |
| AC-COV-03 | 玩家站立时站在 `LOW_WALL` 点内（RequiresCrouch = true） | `EffectiveOcclusion ≤ 0.15` | 集成 | **阻断** |
| AC-COV-04 | 同一 `LOW_WALL` 点，玩家切换为蹲伏姿态 | `EffectiveOcclusion ≥ 0.70` | 集成 | **阻断** |
| AC-COV-05 | 在白天状态下查询 `SHADOW_ZONE` 隐蔽点遮蔽率 | `EffectiveOcclusion = 0.0`；隐蔽点状态 = INVALID | 集成 | **阻断** |
| AC-COV-06 | 时间切换为夜晚后查询同一 `SHADOW_ZONE` 隐蔽点 | `EffectiveOcclusion ≥ 0.50`；隐蔽点状态 = IDLE | 集成 | **阻断** |
| AC-COV-07 | 玩家同时处于两个重叠隐蔽点内（一个 WALL_CORNER，一个 DOORWAY_ALCOVE） | 返回 BaseOcclusionRating 更高的那个 | 单元 | **阻断** |
| AC-COV-08 | 目标方向在 CoverArcHalfAngle ± 3° 临界区来回移动 10 次 | `EffectiveOcclusion` 不发生逐帧跳变（同一帧内变化 < 0.1） | 集成 | 建议 |
| AC-COV-09 | `QueryBestCoverPoint` 在半径内有 5 个不同类型隐蔽点时 | 返回 CoverScore 最高的点，函数调用 < 0.5ms | 单元 | **阻断** |
| AC-COV-10 | `QueryBestCoverPoint` 在半径内无任何有效隐蔽点时 | 返回 nullptr，不崩溃 | 单元 | **阻断** |

### 8.2 人群密度系统验收

| ID | 测试场景 | 预期结果 | 类型 | 门槛 |
|---|---|---|---|---|
| AC-CRD-01 | CrowdZone 内生成 12 个路人 NPC，查询区域中心密度 | 返回值 ≥ 0.70 | 集成 | **阻断** |
| AC-CRD-02 | 空旷区域（无路人 NPC），查询任意位置密度 | 返回值 = 0.0 | 单元 | **阻断** |
| AC-CRD-03 | DAY 模式启动，检查 CrowdZone 内实际生成的 NPC 数量 | NPC 数量在 `MaxAgentCount × DayCoeff ± 10%` 范围内 | 集成 | **阻断** |
| AC-CRD-04 | NIGHT 模式启动，同一 CrowdZone 内的 NPC 数量 | NPC 数量在 `MaxAgentCount × NightCoeff ± 10%` 范围内 | 集成 | **阻断** |
| AC-CRD-05 | `NightOverride = 0.80` 的 CrowdZone（酒吧门口），NIGHT 模式 | NPC 数量在 `MaxAgentCount × 0.80 ± 10%` 范围内 | 集成 | 建议 |
| AC-CRD-06 | 同时激活所有 CrowdZone，总 NPC 数量超过 60 | 实际生成 NPC 总数 ≤ 60；优先保证玩家周围区域 | 集成 | **阻断** |
| AC-CRD-07 | 60 个路人 NPC 全部激活时，在目标硬件（GTX 1060 / i7-8700）上的帧率 | 帧率 ≥ 60 FPS（PIE 模式） | 性能 | **阻断** |
| AC-CRD-08 | `GetCrowdDensityAtLocation` 在最差情况（60 NPC + 10次/帧查询）下的调用耗时 | 单次调用 < 0.5ms | 性能 | **阻断** |
| AC-CRD-09 | 格子索引越界查询（传入 NavMeshBounds 外的坐标） | 返回 0.0，不崩溃，不输出 Error 日志 | 单元 | **阻断** |

### 8.3 导航系统验收

| ID | 测试场景 | 预期结果 | 类型 | 门槛 |
|---|---|---|---|---|
| AC-NAV-01 | `FindPath` 从关卡出生点到最远路径点（距离 > 3000cm）寻路 | 返回 true，路径点数量 > 3，`bOutIsPartial = false` | 集成 | **阻断** |
| AC-NAV-02 | `FindPath` 目标点被 NavArea_Obstacle 完全封闭（不可达） | 返回 false 或 `bOutIsPartial = true`，不崩溃 | 单元 | **阻断** |
| AC-NAV-03 | 建筑墙体、垃圾桶、长椅等场景物件的导航网格剔除 | AI 路径不穿越任何实体遮蔽物（目测验证 + 导航网格可视化截图） | 集成 | **阻断** |
| AC-NAV-04 | `GetWaypointsForSchedule` 查询存在的日程 ID | 返回排序正确的路径点数组，数量与编辑器设置一致 | 单元 | **阻断** |
| AC-NAV-05 | `GetWaypointsForSchedule` 查询不存在的日程 ID | 返回空数组，不崩溃 | 单元 | **阻断** |

### 8.4 昼夜时间系统验收

| ID | 测试场景 | 预期结果 | 类型 | 门槛 |
|---|---|---|---|---|
| AC-TOD-01 | 关卡以 DAY 模式启动 | DirectionalLight 强度 ≈ 3.0；所有路灯 PointLight 不可见；所有 SHADOW_ZONE 状态 = INVALID | 集成 | **阻断** |
| AC-TOD-02 | 关卡以 NIGHT 模式启动 | DirectionalLight 强度 ≈ 0.05；路灯 PointLight 可见；所有 SHADOW_ZONE 状态 = IDLE | 集成 | **阻断** |
| AC-TOD-03 | NIGHT 模式启动，S09 音频系统收到 `OnTimeOfDaySet(NIGHT)` 事件 | 音频系统日志中记录"夜晚环境音效层已激活"（需要与 S09 联调） | 集成 | 建议 |
| AC-TOD-04 | S05 延迟提供 TimeOfDay 配置（延迟 2 秒） | S06 默认使用 DAY，并在收到配置后正确更新状态；Warning 日志记录 | 集成 | 建议 |

### 8.5 区域边界触发器验收

| ID | 测试场景 | 预期结果 | 类型 | 门槛 |
|---|---|---|---|---|
| AC-TRG-01 | 玩家走出 MISSION_BOUNDARY 触发器范围 | HUD 边界警告立即显示（需与 S08 联调确认） | 集成 | 建议 |
| AC-TRG-02 | 玩家越界后 3 秒内未返回 | `OnMissionBoundaryFailed` 事件触发，S05 接收到任务失败信号 | 集成 | **阻断** |
| AC-TRG-03 | 玩家越界 2 秒后返回边界内 | 失败计时取消，HUD 警告消失，任务继续正常进行 | 集成 | **阻断** |
| AC-TRG-04 | 关卡加载时玩家出生在边界外（配置错误） | 3 秒 GracePeriod 内不触发失败；玩家被传送到 DefaultSpawnPoint | 集成 | **阻断** |
| AC-TRG-05 | 玩家进入 NARRATIVE_SPATIAL 触发器 | `OnSpatialNarrativeTrigger(TriggerID)` 广播，S03 可正确接收（需联调） | 集成 | 建议 |

### 8.6 整体系统集成验收

| ID | 测试场景 | 预期结果 | 类型 | 门槛 |
|---|---|---|---|---|
| AC-INT-01 | 完整 MVP 场景（DAY 模式）中，S01 每帧调用全部空间查询接口 | 运行 5 分钟内无空引用崩溃，无 Fatal/Error 日志 | 集成 | **阻断** |
| AC-INT-02 | 完整 MVP 场景（NIGHT 模式）中，同上 | 同上；SHADOW_ZONE 隐蔽点正确激活 | 集成 | **阻断** |
| AC-INT-03 | S02 使用导航接口执行完整巡逻路线（5 个路径点循环） | AI 正确按序到达所有路径点，无卡死或无限等待 | 集成 | **阻断** |
| AC-INT-04 | 在 MVP 场景中采集 10 分钟的帧率样本 | 平均帧率 ≥ 60 FPS；1% 低帧率 ≥ 45 FPS（目标硬件：GTX 1060） | 性能 | 建议 |
| AC-INT-05 | `AUrbanLevelManager` 在 BeginPlay 完成初始化后的状态 | 所有 CoverPoint/WaypointActor/CrowdZone 已注册；CrowdDensityGrid 已分配；TimeOfDay 已应用 | 单元 | **阻断** |

---

## 附录 A — MVP 关卡设计指南

### 城市街区规模参考

MVP 场景推荐尺寸：**200m × 150m 矩形区域**（2,000 UU × 1,500 UU，UE4 默认 1 UU = 1cm）

| 设计元素 | 推荐数量 | 备注 |
|---|---|---|
| 隐蔽点 Actor | 40–60 个 | 平均每 500 平方米 1–2 个，确保玩家始终有备选隐蔽点 |
| CrowdZone Actor | 5–8 个 | 覆盖主要街道、广场、十字路口；每个最大代理数 8–15 |
| 路径点（目标日程） | 8–12 个 | 3–4 段巡逻路线，含 2–3 个 WAYPOINT_STOP |
| 兴趣点 Actor | 15–25 个 | 各类型均匀分布，增加环境叙事密度 |
| 任务边界触发体 | 1–2 个 | 覆盖整个场景；考虑给玩家 30m 以上的"安全缓冲带" |
| 叙事空间触发体 | 3–5 个 | 对应 S03 中的关键叙事节点 |

### 隐蔽点布置原则

1. **永远保证备选**：在目标的任意巡逻路段旁边 10 米以内，至少有 2 个不同方向的有效隐蔽点
2. **构建隐蔽点链**：玩家可以通过连续利用隐蔽点从出生点"跟到"目标终点，不存在强制暴露的空白区域超过 30 米
3. **夜晚变换布局**：SHADOW_ZONE 和有路灯覆盖的空旷区域应当形成"夜晚专属地图"——白天最安全的人群区域在夜晚变成相对暴露，而白天无用的建筑阴影在夜晚成为最佳掩体

---

## 附录 B — 系统状态索引

| 子系统 | 关键运行时状态 | 维护者 |
|---|---|---|
| CoverDensityGrid | `TArray<float>` (格子密度值) | `AUrbanLevelManager` |
| CoverPointRegistry | `TMap<uint32, ACoverPointActor*>` | `AUrbanLevelManager` |
| WaypointRegistry | `TMap<FName, TArray<FWaypointData>>` | `AUrbanLevelManager` |
| CrowdZoneRegistry | `TArray<ACrowdZoneActor*>` | `AUrbanLevelManager` |
| AreaTriggerRegistry | `TArray<AAreaTriggerActor*>` | `AUrbanLevelManager` |
| CurrentTimeOfDay | `ETimeOfDay` (静态，关卡生命周期不变) | `AUrbanLevelManager` |
| TotalActiveAgents | `int32` (当前场景路人 NPC 总数) | `AUrbanLevelManager` |

---

*文档版本: v1.0*
*下一步: 运行 `/design-review design/gdd/urban-environment-system.md` 进行设计评审*
*关联文档: `design/gdd/stealth-tracking-system.md`（S01，消费本系统数据）、`design/gdd/character-ai-system.md`（S02，消费本系统数据）*
