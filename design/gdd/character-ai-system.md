# S02 — 角色 AI 行为系统 (Character AI Behavior System)

*系统 ID*: S02  
*所属游戏*: 观察者协议 (Observer Protocol)  
*创建时间*: 2026-04-29  
*状态*: Draft  
*引擎*: Unreal Engine 4.26.2 · C++ + Blueprint · UE4 Behavior Tree  
*MVP 范围*: 固定路线（无随机变量）  
*依赖*: S06 城市环境系统 · S05 运行循环管理 · S03 分支叙事系统  
*被依赖*: S01 潜行跟踪系统 · S03 分支叙事系统 · S08 UI/HUD 系统 · S09 音频系统  

---

## 1. Overview（概述）

角色 AI 行为系统（S02）是《观察者协议》中目标角色和路人 NPC 智能行为的完整管理系统。它通过 UE4 行为树驱动目标角色按照预定日程路线在城市中移动，同时运行一套由感知输入驱动的四阶段警觉状态机（ROUTINE → ALERT → SEARCHING → SUSPICIOUS），实时控制目标对周围环境刺激（视觉和听觉）的感知与行为反应。系统向 S01 潜行跟踪系统持续输出目标的位置、朝向和警觉状态，供玩家被发现度计算使用；同时在目标到达关键地点时向 S03 分支叙事系统发出触发信号，驱动故事推进。路人 NPC 通过 UE4 Detour Crowd 系统提供城市人群仿真，为玩家提供人群掩护的环境基础。MVP 阶段实现固定路线和完整状态机；随机变量和路线偏差行为推迟至 Vertical Slice 阶段。

---

## 2. Player Fantasy（玩家幻想）

### 目标感受

玩家应感受到：**目标是一个有生命、有规律、有感知能力的真实都市人物**，而非简单的巡逻机器人。

具体体验：

- **紧张的猫鼠游戏**：目标有时会在路口停下来看手机，有时会突然回头，这些自然行为让玩家始终保持紧绷。玩家永远无法完全放松——"他会不会突然转身？"
- **可读懂的威胁信号**：目标开始放慢脚步、频繁向后瞥视，这些视觉线索让玩家能够预判危险并提前反应。感知危险→做出判断→成功规避的过程带来强烈的成就感。
- **真实的城市人群**：路人不是障碍，而是天然的伪装层。挤进人群、随着人流移动的节奏感让玩家真正感受到身处都市的隐形观察者。
- **被发现前的惊险瞬间**：目标在 SEARCHING 状态下的扫视镜头语言配合心跳音效，让"差点被发现"成为令人印象深刻的高光时刻，而非纯粹的惩罚。

### 设计反例（必须避免）

- 目标像走轨道电车一样机械地来回（→ 必须有自然停顿和转向行为）
- 目标突然 180° 瞬间发现玩家，没有任何感知过程（→ 必须有渐进警觉积累）
- 目标对玩家的奔跑声毫无反应（→ 听觉感知是系统核心部分）
- 路人 NPC 穿透彼此或原地抖动（→ Detour Crowd 必须调校到自然避让效果）

---

## 3. Detailed Rules（详细规则）

### 3.1 系统架构概述

S02 由以下四个子系统组成，均挂载在目标角色的 ACharacter 子类上：

```
ATargetCharacter
├── UAIController_Target (C++ AIController 子类)
│   ├── UBehaviorTreeComponent       — 行为树执行引擎
│   ├── UBlackboardComponent         — 状态数据黑板
│   └── UAIPerceptionComponent       — UE4 感知系统
│       ├── UAISenseConfig_Sight     — 视觉感知配置
│       └── UAISenseConfig_Hearing   — 听觉感知配置
├── UScheduleComponent (C++ 自定义组件)  — 日程路线管理
├── UAlertStateMachineComponent (C++)    — 警觉状态机
└── UCrowdManager (Level Actor, BP)      — 路人 NPC 管理（关卡全局）
```

**数据分层原则**：
- **配置数据**（DataAsset）：日程表、感知参数、调节旋钮 → 存放于 `assets/data/ai/`
- **运行时状态**（组件内存）：当前警觉等级、当前路点索引、最后刺激位置等
- **黑板数据**（Blackboard）：行为树读取的决策变量

---

### 3.2 目标角色日程与路线系统

#### 3.2.1 日程 DataAsset 结构

每个目标角色的每个章节对应一个 `UDA_TargetSchedule` DataAsset：

```
UDA_TargetSchedule
├── CharacterID: FName                     — 角色唯一标识
├── ChapterIndex: int32                    — 所属章节
└── Waypoints: TArray<FScheduleWaypoint>   — 有序路点列表
```

`FScheduleWaypoint` 路点结构：

| 字段 | 类型 | 说明 |
|------|------|------|
| `WaypointID` | int32 | 路点唯一编号 |
| `WorldPosition` | FVector | 世界坐标（从关卡 Actor 读取，运行时绑定） |
| `BehaviorType` | EWaypointBehavior | 到达后行为枚举（见下） |
| `PauseDuration` | float | 停留时长（秒），仅 PAUSE/INTERACT 类型有效 |
| `LookDirections` | TArray\<FRotator\> | LOOK_AROUND 时的扫视方向列表（世界旋转） |
| `MovementSpeed` | EMovementSpeed | 到达此路点时的移动速度（WALK / FAST_WALK） |
| `NarrativeTriggerID` | FName | 非空则到达时触发叙事事件（通知 S03） |
| `IsLoopEnd` | bool | 是否是循环的结束点（到达后回到 WaypointID=0） |

`EWaypointBehavior` 枚举：

| 枚举值 | 描述 | 动画状态 |
|--------|------|----------|
| `PASS_THROUGH` | 直接走过，不停留 | 步行 |
| `PAUSE` | 停留 `PauseDuration` 秒 | 站立/看手机 |
| `LOOK_AROUND` | 按顺序扫视 `LookDirections` | 环顾 |
| `INTERACT_WITH_PROP` | 与环境 Actor 交互（长椅/报摊等） | 交互动画 |
| `NARRATIVE_WAIT` | 等待叙事系统接管，不自动继续 | 站立待机 |

#### 3.2.2 路线跟随规则

1. 运行开始时，`UScheduleComponent` 从 S05 读取 `CurrentRunConfig`，加载对应 `UDA_TargetSchedule`。
2. 目标从路点索引 0 开始，依次向后执行。
3. 每次到达路点时：
   - 执行 `BehaviorType` 定义的行为
   - 检查 `NarrativeTriggerID`：非空则广播 `OnNarrativeTriggerReached(ID)`
   - 行为完成后推进到下一路点（`IsLoopEnd=true` 时回到 0）
4. **MVP 约束**：路点顺序固定，不支持条件分支路线。跳转逻辑（如叙事后改变路线）推迟至 Vertical Slice。

#### 3.2.3 NavMesh 移动

- 使用 UE4 `MoveToLocation()` 通过 `RecastNavMesh` 计算路径。
- 移动速度由 `EMovementSpeed` 控制：
  - `WALK`：120 cm/s（日常漫步）
  - `FAST_WALK`：180 cm/s（轻度警觉时）
- ALERT/SEARCHING 状态下，目标移动速度自动切换到 `FAST_WALK`。
- NavMesh 路径失败时（路点被遮挡）：目标停留原地等待 3 秒后重试，连续失败 3 次则跳过该路点并记录调试日志。

---

### 3.3 感知系统 (Perception System)

S02 使用 UE4 原生 `UAIPerceptionComponent` 作为感知基础，配合自定义计算逻辑实现游戏所需的感知模型。

#### 3.3.1 感知范围定义

目标角色具有三个独立的感知区域：

```
                          ↑ 目标朝向 (Forward)
                         /|\
                        / | \
         FOV主视野     /  |  \   FOV主视野
         (±FOVHalfAngle) |   (±FOVHalfAngle)
                       /   |   \
                      /    |    \
   ←──────────────── 目标 ──────────────────→
                      \    |    /
                       \   |   /
    周边视觉区           \  |  /   周边视觉区
    (FOVHalfAngle        \ | /   (FOVHalfAngle
    ~ 周边阈值)            \|/    ~ 90°)
                           ↓
                   [后方区域：纯听觉检测]

    ○——————[个人空间半径]——————○
```

**三个感知区域规则**：

| 区域 | 角度范围 | 检测类型 | 视觉系数 |
|------|----------|----------|----------|
| 主视野 FOV | ±FOVHalfAngle 以内 | 视觉 + 听觉 | 1.0 |
| 周边视觉 | FOVHalfAngle ~ 90° | 视觉（衰减）+ 听觉 | 0.35 |
| 后方盲区 | 90° ~ 180° | 仅听觉 | 0 |
| 个人空间 | 距离 < PersonalSpaceRadius | 强制检测 | — |

#### 3.3.2 视觉感知参数（按 AIState 动态变化）

| AIState | FOVHalfAngle | VisualRange | 周边视野半角 |
|---------|-------------|-------------|-------------|
| ROUTINE | 55° | 18 m | 80° |
| ALERT | 70° | 22 m | 85° |
| SEARCHING | 80° | 25 m | 88° |
| SUSPICIOUS | 90° | 28 m | 90° |

> **设计意图**：目标在日常状态下视野较窄（专注走路），警觉时会主动扩大扫视范围，模拟真实人类行为。

#### 3.3.3 听觉感知参数（按 AIState 动态变化）

| AIState | HearingRadius |
|---------|--------------|
| ROUTINE | 8 m |
| ALERT | 12 m |
| SEARCHING | 16 m |
| SUSPICIOUS | 20 m |

玩家移动状态对应的声音强度（SoundIntensity）：

| 移动状态 | SoundIntensity |
|----------|----------------|
| IDLE（静止） | 0.0 |
| CROUCH（蹲行） | 0.05 |
| WALK（步行） | 0.25 |
| RUN（奔跑） | 1.0 |

> **实现注意**：`SoundIntensity` 数值由 S01 潜行跟踪系统通过 UE4 `UAISystem::MakeNoise()` 机制发出噪音刺激，S02 的 `UAISenseConfig_Hearing` 接收后触发感知更新回调。

#### 3.3.4 个人空间检测

个人空间（Personal Space）是对过近距离的强制检测机制，绕过 FOV 角度判断：

- 当玩家与目标的欧氏距离 `d < PersonalSpaceRadius`（默认 2.5 m）时
- 无论玩家在目标视野的哪个方向，立即产生最高强度感知刺激
- 模拟现实中人对"有人闯入私人空间"的本能感知

---

### 3.4 AI 警觉状态机 (Alert State Machine)

#### 3.4.1 状态定义

系统维护一个内部连续变量 `AlertLevel`（float，范围 [0.0, 1.0]）和一个离散状态 `TargetAIState`（enum）：

| AIState | AlertLevel 阈值 | 行为特征 |
|---------|----------------|----------|
| **ROUTINE** | [0.0, 0.30) | 正常日程跟随，偶尔自然回头 |
| **ALERT** | [0.30, 0.60) | 停步或减速，转向刺激方向，扫视 |
| SEARCHING | [0.60, 0.90) | 偏离路线，主动移向最后刺激点，搜寻扫视 |
| **SUSPICIOUS** | [0.90, 1.00) | 高度警戒，直视玩家方向，慢速移动 |
| **DETECTED** | = 1.0（瞬间事件） | 确认发现，广播检测事件 → 触发 S01 任务失败 |

#### 3.4.2 状态转换规则

**向上升级（Escalation）**：
- `AlertLevel` 突破上表阈值时，立即切换到对应更高状态
- 状态切换时广播 `OnTargetAlertStateChanged(NewState)` 事件

**向下衰减（Decay）**：
- AlertLevel 跌破下行阈值且状态最短持续时间（MinStateDuration）已满足时，才降级
- 引入迟滞防止状态快速振荡：

| 下降方向 | 下行 AlertLevel 阈值 | MinStateDuration |
|----------|-------------------|-----------------|
| SUSPICIOUS → SEARCHING | < 0.85 | 5.0 s |
| SEARCHING → ALERT | < 0.55 | 4.0 s |
| ALERT → ROUTINE | < 0.25 | 3.0 s |

#### 3.4.3 各状态行为细节

**ROUTINE（日常）**
- 执行 `ScheduleComponent` 当前路点导航
- 每 [8, 15] 秒（可调）随机触发一次"自然回头"动画（Δ±30° 视角偏转，持续 1.5 s）
- 自然回头期间，感知系统正常运行（此时 FOV 临时扩展到 120°）
- 在 `PAUSE` / `LOOK_AROUND` 路点时执行对应动画

**ALERT（警觉）**
- 立即停止移动（或减速到 60 cm/s 的"犹豫步伐"）
- 目标朝向转向最后感知刺激方向（插值旋转，2.0 秒完成）
- 播放"停下来看"动画状态
- 驻留 `AlertResidenceTime`（默认 3.5 s），期间持续搜索
- 若 AlertLevel 继续累积则升级，若开始衰减且驻留完成则降回 ROUTINE

**SEARCHING（搜索）**
- 目标放弃当前日程路点，向 `LastStimulusPosition`（最后刺激点）移动
- 到达刺激点附近（半径 3 m 内）后执行"搜索扫视"：依次转向预设搜索角度列表（±45°, ±90°）
- 扫视完成后，若无新刺激，原地等待 `SearchWaitTime`（默认 5.0 s）
- 等待完成后，AlertLevel 满足降级条件时返回路线（插值到最近路点重新衔接）

**SUSPICIOUS（高度怀疑）**
- 目标基本停止或极缓慢移动（30 cm/s）
- 视线直接锁定玩家最后已知位置（或玩家当前位置，如在视野内）
- 若玩家持续在 FOV 内超过 `ConfirmationTime`（默认 1.8 s）：
  - AlertLevel 设为 1.0
  - 广播 `OnTargetDetectedPlayer()` → S01 处理任务失败
- 若在 `ConfirmationTime` 内玩家离开 FOV：AlertLevel 快速衰减（-0.5/s）

---

### 3.5 行为树结构 (UE4 Behavior Tree)

#### 3.5.1 黑板变量（Blackboard Keys）

| Key 名称 | 类型 | 含义 |
|----------|------|------|
| `AIState` | Int（枚举映射） | 当前警觉状态 |
| `AlertLevel` | Float | 当前警觉累积值 |
| `CurrentWaypointIndex` | Int | 当前目标路点索引 |
| `LastStimulusLocation` | Vector | 最后一次感知刺激的世界坐标 |
| `HasActiveStimulus` | Bool | 当前帧是否有活跃感知刺激 |
| `SearchRotationIndex` | Int | 当前搜索扫视方向的索引 |
| `TargetActor` | Object | 玩家 Actor 引用（仅 SUSPICIOUS 时有效） |
| `IsNarrativeLocked` | Bool | 叙事场景锁定期间禁止 AI 行为切换 |

#### 3.5.2 行为树拓扑

```
BT_TargetCharacter
│
├── [SERVICE] SVC_PerceptionUpdate     tick=0.05s
│   └── 读取 UAIPerceptionComponent 感知结果
│       更新 HasActiveStimulus, LastStimulusLocation, AlertLevel（累积/衰减）
│       更新 AIState（依据 AlertLevel 和阈值）
│
├── [SERVICE] SVC_PositionBroadcast    tick=每帧
│   └── 广播 TargetPosition 和 TargetRotation → S01
│
└── [SELECTOR] Root
    │
    ├── [SEQUENCE] Block_NarrativeLock          ← 最高优先级
    │   ├── [DECORATOR] BB_IsBool(IsNarrativeLocked = true)
    │   └── [TASK] BTT_NarrativeIdleWait        (播放待机动画，不做任何事)
    │
    ├── [SEQUENCE] Block_Suspicious
    │   ├── [DECORATOR] BB_IsState(AIState = SUSPICIOUS)
    │   ├── [TASK] BTT_FaceLastStimulusLocation
    │   ├── [TASK] BTT_SetMovementSpeed(VERY_SLOW)
    │   └── [TASK] BTT_ConfirmationCountdown    (计时 ConfirmationTime，超时触发 DETECTED)
    │
    ├── [SEQUENCE] Block_Searching
    │   ├── [DECORATOR] BB_IsState(AIState = SEARCHING)
    │   ├── [TASK] BTT_MoveToStimulusLocation   (NavMesh 移动到 LastStimulusLocation)
    │   ├── [TASK] BTT_ExecuteSearchRotation     (按 SearchRotationIndex 扫视)
    │   └── [TASK] BTT_WaitInPlace(SearchWaitTime)
    │
    ├── [SEQUENCE] Block_Alert
    │   ├── [DECORATOR] BB_IsState(AIState = ALERT)
    │   ├── [TASK] BTT_StopMovement
    │   ├── [TASK] BTT_FaceLastStimulusLocation
    │   └── [TASK] BTT_WaitInPlace(AlertResidenceTime)
    │
    └── [SEQUENCE] Block_Routine
        ├── [DECORATOR] BB_IsState(AIState = ROUTINE)
        ├── [TASK] BTT_GetNextWaypoint           (从 ScheduleComponent 获取目标路点)
        ├── [TASK] BTT_MoveToWaypoint            (NavMesh 移动)
        └── [TASK] BTT_ExecuteWaypointBehavior   (执行 BehaviorType 定义的行为)
```

> **实现注意**：`Block_Searching` 的 `BTT_MoveToStimulusLocation` 应在重复执行时检查 `LastStimulusLocation` 是否已更新，避免反复导航到已到达的旧位置。使用 `IsAtLocation(threshold=300cm)` 判断到达。

---

### 3.6 路人 NPC 行为 (Crowd Agents)

#### 3.6.1 系统定位

路人 NPC 是纯视觉元素，**无感知能力，不参与跟踪检测逻辑**。其存在目的是：
- 为玩家提供人群掩护（S01 通过 S06 的 `CrowdDensityMap` 计算人群遮蔽效果）
- 营造城市氛围（视觉和听觉真实感）
- 与玩家产生物理推挤（阻碍奔跑，增加失误可能性）

#### 3.6.2 实现方案（UE4 Detour Crowd）

- 路人 NPC 使用 `ADetourCrowdAIController` 驱动（UE4 内置）
- 每个 NPC 跟随关卡中预定义的流向路径（Spline 路径）
- `UCrowdManager` Actor（关卡中只有一个）负责：
  - 在指定 SpawnVolume 内生成路人 NPC（数量受 `MaxCrowdAgents` 控制）
  - 为每个 NPC 分配一条流向 Spline 路径
  - 在 NPC 离开关卡边界时回收并复用（对象池）

#### 3.6.3 路人 NPC 行为类型

| 行为类型 | 描述 | 占比（可调） |
|----------|------|------------|
| `PASSERBY_WALKING` | 沿 Spline 路径持续步行 | 70% |
| `PASSERBY_STANDING` | 在兴趣点（S06 InterestPoints）附近站立，随机驻留 [5,30] 秒 | 15% |
| `PASSERBY_SITTING` | 在长椅等坐点停留，较长时间驻留 [30,120] 秒 | 15% |

#### 3.6.4 人群密度上报

- `UCrowdManager` 每 0.5 秒更新一次空间网格中的人群密度统计
- 将 `NPCCrowdAgents[]`（位置列表）广播给 S06，由 S06 更新 `CrowdDensityMap`
- S01 通过 S06 的 `CrowdDensityMap` 计算玩家在人群中的掩护效果

#### 3.6.5 MVP 范围限制

- 路人 NPC **无感知**，不响应玩家行为
- 路人 NPC **不与目标角色产生剧情交互**（如目标与路人对话的场景推迟到 Alpha）
- 最大同时存在数量：`MaxCrowdAgents = 30`（可调）

---

### 3.7 叙事触发点集成

#### 3.7.1 触发机制

1. 目标角色在路线中到达带有 `NarrativeTriggerID` 的路点（非空 FName）
2. `UScheduleComponent` 在 `BTT_ExecuteWaypointBehavior` 执行时检查触发条件
3. 广播委托 `OnNarrativeTriggerReached(TriggerID)`
4. S03 分支叙事系统订阅此委托，接收后控制叙事流程
5. S03 通过设置黑板变量 `IsNarrativeLocked = true` 来暂停 AI 行为（行为树自动切换到 `Block_NarrativeLock`）
6. 叙事场景结束后，S03 设置 `IsNarrativeLocked = false`，AI 恢复执行下一路点

#### 3.7.2 触发点激活配置

- S03 在运行开始时通过 `NarrativeTriggerPointConfig[]` 告知 S02 哪些触发 ID 在本次运行中有效
- 无效 ID 的路点正常通过，不触发叙事（允许同一角色在不同章节中路过相同地点）

---

### 3.8 与 S01 潜行跟踪系统的数据接口

> 此部分是 S01 GDD 编写的接口权威来源。S01 开发者请直接参考此节。

#### 3.8.1 S02 → S01 输出（每帧/事件驱动）

| 数据名 | 类型 | 更新频率 | 说明 |
|--------|------|----------|------|
| `TargetWorldPosition` | FVector | 每帧 | 目标角色胶囊体中心世界坐标 |
| `TargetWorldRotation` | FRotator | 每帧 | 目标角色当前朝向（Yaw 为主要感知方向） |
| `TargetFOVHalfAngle` | float | 状态变化时 | 当前 FOV 半角（度），随 AIState 变化 |
| `TargetVisualRange` | float | 状态变化时 | 当前视觉检测距离（cm） |
| `TargetHearingRadius` | float | 状态变化时 | 当前听觉检测距离（cm） |
| `TargetPersonalSpaceRadius` | float | 常量 | 个人空间强制检测半径（cm） |
| `CurrentAIState` | ETargetAIState | 状态变化时 | 通过 `OnTargetAlertStateChanged` 事件广播 |

**S01 必须实现的事件订阅**：
- `FOnTargetPositionUpdated`: 每帧 tick 中获取目标位置（建议 S01 直接查询 S02 组件而非事件）
- `FOnTargetAlertStateChanged(ETargetAIState)`: 状态变化时调整 DetectionLevel 累积速率

#### 3.8.2 S01 → S02 输入（事件驱动）

| 数据名 | 类型 | 触发时机 | S02 响应 |
|--------|------|----------|----------|
| `OnPlayerDetectionStateChanged(ETrackingState)` | 事件 | S01 TrackingState 变化时 | 仅用于调试可视化，S02 不改变自身逻辑 |
| `OnNoiseMadeAtLocation(FVector, float Loudness)` | UE4 UAISense_Hearing 刺激 | 玩家移动时 | UAIPerceptionComponent 自动接收，触发听觉感知更新 |

**重要架构说明**：
- **S02 的 AlertLevel 完全由自身感知系统驱动**，不直接读取 S01 的 `DetectionLevel` 数值
- S01 的 `DetectionLevel` 是"玩家视角的风险指标"（供 HUD 显示）
- S02 的 `AlertLevel` 是"目标角色的怀疑积累"（供行为树决策）
- 两者相互影响：S02 的 `AIState` 影响 S01 的检测速率计算；S01 通过 UE4 噪音系统间接触发 S02 感知
- **禁止 S02 直接持有 S01 组件引用**（数据边界原则，S02 不可依赖 Core 层的其他同级系统）

#### 3.8.3 S02 的感知参数暴露接口（供 S01 查询）

S01 在计算视线检测时，需要从 S02 查询目标当前 FOV 参数（否则 S01 无法知道目标"看不看得到"玩家）。推荐实现：

```cpp
// 在 UAIController_Target 上提供查询接口
UFUNCTION(BlueprintCallable)
FTargetPerceptionParams GetCurrentPerceptionParams() const;

// 返回结构体
struct FTargetPerceptionParams
{
    float FOVHalfAngleDeg;      // 当前主视野半角
    float PeripheralHalfAngle;  // 周边视觉半角
    float VisualRange;          // 视觉范围（cm）
    float HearingRadius;        // 听觉范围（cm）
    float PersonalSpaceRadius;  // 个人空间半径（cm）
};
```

---

## 4. Formulas（公式）

### 4.1 感知得分计算（PerceptionScore）

感知得分是每帧计算的复合刺激强度，用于驱动 AlertLevel 的变化。

**整体公式**：
```
PerceptionScore = max(V_score, P_score) + A_score
```

- `max(V_score, P_score)`：视觉得分和个人空间得分取最大值（都是"被看到"，不叠加）
- `A_score`：听觉得分独立叠加（可以同时被看到和被听到）

---

#### 公式 4.1.1 — 视觉感知得分 V_score

**变量定义**：

| 变量 | 类型 | 说明 | 范围 |
|------|------|------|------|
| `θ` | float | 玩家方向与目标朝向之间的夹角（度） | [0°, 180°] |
| `d` | float | 玩家与目标的欧氏距离 | [0, ∞) cm |
| `θ_fov` | float | 当前主视野半角（见 3.3.2 表格） | [55°, 90°] |
| `θ_peri` | float | 周边视觉半角（见 3.3.2 表格） | [80°, 90°] |
| `R_vis` | float | 当前视觉范围 | [1800, 2800] cm |
| `M_vis` | float | 玩家移动状态修正（见下表） | [0.05, 1.8] |
| `C_vis` | float | 遮挡修正（见下表） | [0, 1.0] |

**移动状态修正 M_vis**：

| 移动状态 | M_vis |
|----------|-------|
| IDLE | 0.5 |
| CROUCH | 0.3 |
| WALK | 1.0 |
| RUN | 1.8 |

**遮挡修正 C_vis**（由 S01 提供，S01 通过射线检测计算）：

| 遮挡状态 | C_vis |
|----------|-------|
| 完全暴露（NONE） | 1.0 |
| 部分遮挡（PARTIAL） | 0.45 |
| 完全遮挡（FULL） | 0.0 |
| 人群掩护（CROWD） | 0.3 |

**分段计算**：

```
// 距离衰减因子（在视觉范围内线性衰减，但使用平方根使远距离检测更宽容）
DF = max(0, 1.0 - sqrt(d / R_vis))

// 视野区域判断
if θ ≤ θ_fov:
    ZoneFactor = 1.0          // 主视野区域
elif θ ≤ θ_peri:
    ZoneFactor = 0.35         // 周边视觉区域（视觉能力下降 65%）
else:
    ZoneFactor = 0.0          // 后方盲区（无视觉）

// 视觉得分
if d > R_vis OR ZoneFactor = 0:
    V_score = 0
else:
    V_score = DF × M_vis × C_vis × ZoneFactor
```

**示例计算**：  
玩家在目标正后方 45° 偏角、距离 10 m，步行，部分遮挡，目标处于 ROUTINE 状态（θ_fov=55°, R_vis=1800cm）  
→ θ=45° < θ_fov=55° → ZoneFactor=1.0  
→ DF = 1.0 - sqrt(1000/1800) = 1.0 - 0.745 = 0.255  
→ V_score = 0.255 × 1.0 × 0.45 × 1.0 = **0.115**

---

#### 公式 4.1.2 — 个人空间感知得分 P_score

**变量定义**：

| 变量 | 类型 | 说明 | 范围 |
|------|------|------|------|
| `d` | float | 玩家与目标的欧氏距离 | [0, ∞) cm |
| `R_ps` | float | 个人空间半径（PersonalSpaceRadius） | 250 cm（固定） |

**公式**：
```
if d < R_ps:
    P_score = 1.0 - (d / R_ps)    // 越近得分越高，在 0 距离时为 1.0
else:
    P_score = 0
```

> 个人空间检测无视 FOV 角度和遮挡修正，专门处理"玩家贴身跟随"场景。

**示例计算**：  
玩家距目标 1.2 m（在背后），R_ps=2.5 m  
→ P_score = 1.0 - (120/250) = **0.52**

---

#### 公式 4.1.3 — 听觉感知得分 A_score

**变量定义**：

| 变量 | 类型 | 说明 | 范围 |
|------|------|------|------|
| `d` | float | 玩家与目标的欧氏距离 | [0, ∞) cm |
| `R_hear` | float | 当前听觉半径（HearingRadius，随 AIState 变化） | [800, 2000] cm |
| `SI` | float | 玩家当前声音强度（SoundIntensity，见 3.3.3） | [0.0, 1.0] |

**公式**：
```
if d > R_hear OR SI = 0:
    A_score = 0
else:
    HF = 1.0 - (d / R_hear)        // 距离衰减因子（线性）
    A_score = HF × SI
```

**示例计算**：  
玩家在 5 m 外奔跑，目标处于 ROUTINE 状态（R_hear=800cm）  
→ d=500 < R_hear=800，SI=1.0  
→ HF = 1.0 - 500/800 = 0.375  
→ A_score = 0.375 × 1.0 = **0.375**

---

### 4.2 AlertLevel 累积与衰减

**变量定义**：

| 变量 | 类型 | 说明 | 范围 |
|------|------|------|------|
| `AlertLevel` | float | 当前警觉累积值 | [0.0, 1.0] |
| `PS` | float | 当帧感知得分（PerceptionScore） | [0.0, ≥1.0] |
| `S` | float | 当前 AIState 的感知灵敏度修正（AlertSensitivity） | [1.0, 2.0] |
| `R_acc` | float | 基础累积速率（BaseAccumulationRate） | 0.35 /s |
| `R_dec` | float | 基础衰减速率（BaseDecayRate） | 0.08 /s |
| `D_mult` | float | 当前状态的衰减乘数（DecayMultiplier） | [0.2, 1.0] |
| `Δt` | float | 当帧时间步长 | 约 0.0167 s（60fps） |

**AlertSensitivity S（按 AIState）**：

| AIState | S |
|---------|---|
| ROUTINE | 1.0 |
| ALERT | 1.3 |
| SEARCHING | 1.6 |
| SUSPICIOUS | 2.0 |

**DecayMultiplier D_mult（按 AIState，无感知刺激时生效）**：

| AIState | D_mult | 解释 |
|---------|--------|------|
| ROUTINE | 1.0 | 正常衰减 |
| ALERT | 0.5 | 警觉状态下衰减较慢（不容易平静） |
| SEARCHING | 0.25 | 搜索状态衰减很慢 |
| SUSPICIOUS | 0.1 | 极难平复 |

**完整公式**：
```
每帧更新 AlertLevel：

if PS > 0:
    // 有感知刺激：累积
    ΔAlertLevel = min(PS, 1.0) × S × R_acc × Δt
    AlertLevel = clamp(AlertLevel + ΔAlertLevel, 0.0, 1.0)
else:
    // 无感知刺激：衰减
    ΔAlertLevel = R_dec × D_mult × Δt
    AlertLevel = max(AlertLevel - ΔAlertLevel, 0.0)

// DETECTED 触发
if AlertLevel ≥ 1.0:
    Broadcast OnTargetDetectedPlayer()
    AlertLevel = 1.0  // 锁定（等待 S01 处理任务失败流程）
```

---

### 4.3 状态转换判断（含迟滞）

```
// 升级判断（每帧执行，无最短时长限制）
if AlertLevel ≥ 0.90 AND CurrentState ≠ SUSPICIOUS:
    TransitionTo(SUSPICIOUS)
elif AlertLevel ≥ 0.60 AND CurrentState < SEARCHING:
    TransitionTo(SEARCHING)
elif AlertLevel ≥ 0.30 AND CurrentState = ROUTINE:
    TransitionTo(ALERT)

// 降级判断（需满足最短持续时间）
if AlertLevel < 0.85 AND TimeInState(SUSPICIOUS) > 5.0:
    TransitionTo(SEARCHING)
elif AlertLevel < 0.55 AND TimeInState(SEARCHING) > 4.0:
    TransitionTo(ALERT)
elif AlertLevel < 0.25 AND TimeInState(ALERT) > 3.0:
    TransitionTo(ROUTINE)
```

---

### 4.4 自然回头频率计算

目标在 ROUTINE 状态下的随机自然回头触发间隔：

**变量定义**：

| 变量 | 类型 | 说明 |
|------|------|------|
| `T_glance_min` | float | 最短回头间隔（秒）| 
| `T_glance_max` | float | 最长回头间隔（秒）|
| `AlertLevel` | float | 当前警觉值 |

```
// AlertLevel 越高，回头越频繁
T_glance_interval = T_glance_min + (T_glance_max - T_glance_min) × (1.0 - AlertLevel)

// T_glance_min = 6.0 s，T_glance_max = 18.0 s（可调）
// 示例：AlertLevel=0 → 间隔 18s；AlertLevel=0.29 → 间隔 约 12.5s
```

---

## 5. Edge Cases（边界情况）

### EC-01 目标在叙事场景期间被感知刺激触发

**情况**：目标处于 `IsNarrativeLocked=true`（叙事场景中），同时玩家进入了感知范围。

**规则**：叙事锁定期间 `SVC_PerceptionUpdate` 服务**暂停执行**（通过黑板 `IsNarrativeLocked` 条件控制）。AlertLevel 在叙事期间**冻结不变**，叙事结束后恢复正常感知。

**理由**：叙事场景是剧情上关键的预定时刻，不应因玩家位置触发不一致的警觉状态，破坏叙事体验。

---

### EC-02 目标到达路点但 NavMesh 路径不可达

**情况**：下一路点被玩家或临时障碍物阻挡，NavMesh 无法计算路径。

**规则**：
1. 尝试移动到下一路点的 NavMesh 最近可达点（NavMesh::FindNearestPoint，搜索半径 500 cm）
2. 若仍不可达：目标停在当前位置，等待 3.0 秒后重试
3. 连续失败 3 次：跳过该路点，前进到下一个路点，并在开发控制台输出警告日志
4. **不触发**警觉状态变化

---

### EC-03 AlertLevel 在状态阈值边界震荡

**情况**：玩家持续在感知边缘，导致 AlertLevel 在 0.30 附近每帧振荡，引发频繁状态切换。

**规则**：
- 使用迟滞阈值：升级需越过上阈值（0.30），降级需跌破下阈值（0.25），如公式 4.3 所定义
- 加入 `MinStateDuration`（公式 4.3）防止快速回退
- 若 AlertLevel 在同一状态内 1 秒内已触发过升降级，则暂停该方向的判断 1 秒（防振荡冷却）

---

### EC-04 目标在 SEARCHING 状态时无明确刺激位置

**情况**：AlertLevel 主要由听觉积累触发，`LastStimulusLocation` 只有近似位置（听觉位置精度较低）。

**规则**：
- 听觉刺激更新 `LastStimulusLocation` 时，加入 ±150 cm 的随机偏移（模拟方向感不精确）
- 目标搜索时向该偏移后的近似位置移动
- 到达后执行标准搜索扫视流程（见 3.4.3 SEARCHING 描述）

---

### EC-05 玩家快速跑到目标正前方（超越目标）

**情况**：玩家速度比目标快，从后方绕到目标的行进方向正前方。

**规则**：此为正常游戏情况，感知系统无需特殊处理。目标的 FOV 覆盖前方，玩家绕到前方即进入主视野区域（ZoneFactor=1.0），检测得分与从后方被发现相同规则处理。

**设计提示**：关卡设计应避免在目标行进路线正前方设置过多死角，否则玩家可以利用此规律轻易绕前。

---

### EC-06 多个感知刺激同时发生（视觉 + 听觉 + 个人空间同时触发）

**情况**：玩家在个人空间内奔跑且处于目标主视野中（三种感知同时生效）。

**规则**：按公式 4.1 执行：
```
PS = max(V_score, P_score) + A_score
   = max(1.0（个人空间最大）, V_score_high) + A_score_high
```
由于 P_score 可能高于 V_score，取 max 后叠加 A_score，Alert Level 累积极快，基本在 0.5-1 秒内到达 DETECTED。

**设计意图**：贴身奔跑是最愚蠢的行为，应受到最严厉的惩罚。

---

### EC-07 目标路线末端处理（最后路点的 IsLoopEnd=true）

**情况**：目标执行完最后一个路点的行为后需要回到路线起点。

**规则**：`UScheduleComponent` 检测到 `IsLoopEnd=true` 后，将 `CurrentWaypointIndex` 重置为 0，继续从起点导航。NavMesh 计算从当前位置到路点 0 的路径，自然衔接。

---

### EC-08 DETECTED 触发后 AlertLevel 锁定期间的行为

**情况**：AlertLevel 达到 1.0 广播 `OnTargetDetectedPlayer()` 后，S01 处理失败流程需要一定时间（显示 UI、播放动画等），此期间 S02 如何行动？

**规则**：AlertLevel 达到 1.0 后：
1. 目标立即停止移动
2. 播放"认出跟踪者"动画（转向玩家方向，惊讶/愤怒表情）
3. `IsNarrativeLocked = true`（防止行为树切换打断动画）
4. 等待 S01 的 `OnMissionFailed()` 事件，之后由 S05 运行循环管理接管（关卡重置/返回大厅）

---

### EC-09 章节切换时日程数据更新

**情况**：玩家在大厅选择同一角色不同章节，S05 下发新的 `CurrentRunConfig`。

**规则**：S02 在 `OnRunStarted(RunConfig)` 事件中重新加载 `TargetSchedule` DataAsset，重置 `CurrentWaypointIndex = 0`，`AlertLevel = 0.0`，`AIState = ROUTINE`。所有状态从干净初始值开始。

---

## 6. Dependencies（依赖关系）

### 6.1 S02 依赖的系统

| 系统 | 依赖内容 | 依赖方式 | 无此系统时降级行为 |
|------|----------|----------|-------------------|
| **S06 城市环境系统** | NavMesh（路径计算）、InterestPoints（路人停留点）、Spline 路径（路人流向） | 直接组件引用（初始化时绑定） | 无法初始化，S02 不可运行 |
| **S05 运行循环管理** | `CurrentRunConfig`（决定加载哪个 TargetSchedule） | 事件订阅（`OnRunStarted`） | 默认加载测试用 DataAsset，仅用于调试 |
| **S03 分支叙事系统** | `NarrativeTriggerPointConfig[]`（告知哪些触发 ID 本次有效） | 事件订阅（`OnRunStarted` 后 S03 下发） | 所有触发点均激活（退化行为，可接受用于早期测试） |

### 6.2 依赖 S02 的系统

| 系统 | 依赖的 S02 数据 | 依赖方式 |
|------|----------------|----------|
| **S01 潜行跟踪系统** | `TargetWorldPosition`、`TargetWorldRotation`、`FTargetPerceptionParams`（FOV 参数）、`OnTargetAlertStateChanged` 事件 | 直接查询接口 + 事件订阅 |
| **S03 分支叙事系统** | `OnNarrativeTriggerReached(TriggerID)` 事件 | 事件订阅 |
| **S08 UI/HUD 系统** | `TargetIndicatorData`（目标方向和距离，用于屏幕边缘指示器） | 直接查询（S08 轮询） |
| **S09 音频系统** | 目标世界坐标（空间化音效计算） | 直接查询 |

### 6.3 循环依赖处理

S02 和 S01 存在数据双向流动（S02 输出目标位置 → S01 计算检测 → 声音刺激 → S02 感知），但**不构成硬性循环引用**：

- S02 不持有 S01 的 C++ 指针或 UObject 引用
- S01 通过 `UAISystem::MakeNoise()` 影响 S02，通过 UE4 原生感知系统解耦
- S02 通过接口函数暴露感知参数，S01 通过接口查询，不直接访问 S02 内部状态

---

## 7. Tuning Knobs（调节旋钮）

所有可调参数集中在 `UDA_AIParameters`（`assets/data/ai/DA_AIParameters.uasset`）中，支持运行时热更新。

### 7.1 感知参数（Perception Parameters）

| 参数名 | 默认值 | 安全范围 | 影响 |
|--------|--------|----------|------|
| `FOVHalfAngle_Routine` | 55° | [40°, 70°] | ROUTINE 状态视野宽度；增大→玩家侧面更危险 |
| `FOVHalfAngle_Alert` | 70° | [55°, 85°] | ALERT 状态视野宽度 |
| `FOVHalfAngle_Searching` | 80° | [65°, 90°] | SEARCHING 状态视野宽度 |
| `FOVHalfAngle_Suspicious` | 90° | [80°, 100°] | SUSPICIOUS 状态视野宽度 |
| `VisualRange_Routine` | 1800 cm | [1200, 2500] | ROUTINE 检测距离；增大→难度增加 |
| `VisualRange_Alert` | 2200 cm | [1800, 3000] | — |
| `VisualRange_Searching` | 2500 cm | [2000, 3200] | — |
| `VisualRange_Suspicious` | 2800 cm | [2200, 3500] | — |
| `HearingRadius_Routine` | 800 cm | [400, 1200] | ROUTINE 听觉距离；增大→奔跑跟随更危险 |
| `HearingRadius_Alert` | 1200 cm | [800, 1600] | — |
| `HearingRadius_Searching` | 1600 cm | [1200, 2000] | — |
| `HearingRadius_Suspicious` | 2000 cm | [1600, 2500] | — |
| `PersonalSpaceRadius` | 250 cm | [150, 400] | 个人空间半径；增大→必须保持更大距离 |
| `PeripheralZoneFactor` | 0.35 | [0.15, 0.6] | 周边视觉的视觉能力；增大→侧面更危险 |

### 7.2 警觉状态机参数（Alert State Machine Parameters）

| 参数名 | 默认值 | 安全范围 | 影响 |
|--------|--------|----------|------|
| `AlertThreshold_ToAlert` | 0.30 | [0.20, 0.45] | 进入 ALERT 所需累积值；减小→更容易触发警觉 |
| `AlertThreshold_ToSearching` | 0.60 | [0.45, 0.75] | 进入 SEARCHING 所需累积值 |
| `AlertThreshold_ToSuspicious` | 0.90 | [0.75, 0.95] | 进入 SUSPICIOUS 所需累积值 |
| `AlertDecayHysteresis_Alert` | 0.05 | [0.03, 0.10] | 降级时的迟滞量（上阈值-下阈值）；增大→更难平复 |
| `BaseAccumulationRate` | 0.35 /s | [0.20, 0.60] | 基础累积速率；增大→整体难度增加 |
| `BaseDecayRate` | 0.08 /s | [0.05, 0.15] | 基础衰减速率；增大→更快平复 |
| `AlertSensitivity_Routine` | 1.0 | [0.8, 1.2] | ROUTINE 状态感知灵敏度修正 |
| `AlertSensitivity_Alert` | 1.3 | [1.1, 1.6] | ALERT 状态感知灵敏度修正 |
| `AlertSensitivity_Searching` | 1.6 | [1.3, 2.0] | SEARCHING 状态感知灵敏度修正 |
| `AlertSensitivity_Suspicious` | 2.0 | [1.6, 2.5] | SUSPICIOUS 状态感知灵敏度修正 |
| `DecayMultiplier_Alert` | 0.5 | [0.3, 0.8] | ALERT 状态的衰减乘数 |
| `DecayMultiplier_Searching` | 0.25 | [0.1, 0.5] | SEARCHING 状态的衰减乘数 |
| `DecayMultiplier_Suspicious` | 0.1 | [0.05, 0.25] | SUSPICIOUS 状态的衰减乘数 |
| `MinStateDuration_Alert` | 3.0 s | [1.5, 5.0] | ALERT 最短持续时间（防快速降级） |
| `MinStateDuration_Searching` | 4.0 s | [2.0, 8.0] | SEARCHING 最短持续时间 |
| `MinStateDuration_Suspicious` | 5.0 s | [3.0, 10.0] | SUSPICIOUS 最短持续时间 |
| `ConfirmationTime` | 1.8 s | [0.8, 3.0] | SUSPICIOUS 状态持续看到玩家多久触发 DETECTED；减小→更严格 |

### 7.3 行为参数（Behavior Parameters）

| 参数名 | 默认值 | 安全范围 | 影响 |
|--------|--------|----------|------|
| `NaturalGlanceInterval_Min` | 6.0 s | [3.0, 10.0] | 自然回头最短间隔 |
| `NaturalGlanceInterval_Max` | 18.0 s | [12.0, 30.0] | 自然回头最长间隔 |
| `AlertResidenceTime` | 3.5 s | [2.0, 6.0] | ALERT 状态下停留扫视时长 |
| `SearchWaitTime` | 5.0 s | [3.0, 10.0] | SEARCHING 完成扫视后等待时长 |
| `SearchRadius` | 300 cm | [150, 500] | 判断到达刺激点的距离阈值 |
| `WalkSpeed_Normal` | 120 cm/s | [80, 160] | 日常步行速度 |
| `WalkSpeed_Alert` | 180 cm/s | [140, 220] | 警觉步行速度 |
| `WalkSpeed_Suspicious` | 30 cm/s | [20, 60] | SUSPICIOUS 状态的极慢速度 |

### 7.4 路人 NPC 参数（Crowd Parameters）

| 参数名 | 默认值 | 安全范围 | 影响 |
|--------|--------|----------|------|
| `MaxCrowdAgents` | 30 | [10, 50] | 最大同时存在路人 NPC 数（性能 vs 氛围） |
| `CrowdWalkSpeed` | 100 cm/s | [70, 140] | 路人平均步行速度 |
| `StandingAgentRatio` | 0.15 | [0.05, 0.30] | 静止路人占比 |
| `SittingAgentRatio` | 0.15 | [0.05, 0.25] | 坐姿路人占比 |
| `StandingDuration_Min` | 5.0 s | [3.0, 15.0] | 静止路人最短停留时间 |
| `StandingDuration_Max` | 30.0 s | [15.0, 60.0] | 静止路人最长停留时间 |

---

## 8. Acceptance Criteria（验收标准）

以下验收标准是所有 S02 相关故事的 Done 定义。所有 BLOCKING 标准必须通过后才能视为系统实现完成。

---

### AC-01 路点跟随基础功能 [BLOCKING — 自动化集成测试]

**测试场景**：加载测试关卡，目标角色有一个包含 5 个路点的 `UDA_TargetSchedule`（依次包含 PASS_THROUGH、PAUSE(3s)、LOOK_AROUND(2个方向)、INTERACT_WITH_PROP、循环返回起点）。

**验收条件**：
- [ ] 目标按路点顺序移动，不跳过任何路点
- [ ] PAUSE 路点：目标停留时间 ≥ 2.5s 且 ≤ 3.5s（±0.5s 容差）
- [ ] LOOK_AROUND 路点：目标依次转向两个指定方向（±5° 容差），完成后继续行进
- [ ] `IsLoopEnd=true` 路点到达后，目标成功导航回路点 0
- [ ] 完整循环 3 次无 NavMesh 路径失败或卡死现象

**位置**：`tests/integration/character-ai/` — `AC01_ScheduleFollowing_Test`

---

### AC-02 视觉感知检测准确性 [BLOCKING — 自动化单元测试]

**测试场景**：固定目标位置和朝向，在不同位置/角度/距离放置测试 Actor 模拟玩家，验证 `PerceptionScore` 计算结果。

**验收条件**：
- [ ] 玩家在 FOV 主视野内、10 m 距离、步行状态、无遮挡：`V_score` 在 [0.45, 0.65] 范围内
- [ ] 玩家在 FOV 边界（θ = θ_fov）时：`V_score` 与主视野同距离相比降幅 ≤ 5%（边界无突变）
- [ ] 玩家在周边视觉区（θ = θ_peri - 5°）时：`V_score` ≤ 主视野同距离得分的 40%
- [ ] 玩家在 FOV 盲区（θ > θ_peri）时：`V_score = 0.0`（精确）
- [ ] 完全遮挡（`C_vis = 0.0`）时：`V_score = 0.0`（精确）
- [ ] 距离超过 `VisualRange` 时：`V_score = 0.0`（精确）

**位置**：`tests/unit/character-ai/` — `AC02_VisualPerceptionScore_Test`

---

### AC-03 听觉感知检测准确性 [BLOCKING — 自动化单元测试]

**验收条件**：
- [ ] 玩家奔跑（SI=1.0）在 HearingRadius 50% 距离处：`A_score` 在 [0.45, 0.55] 范围内
- [ ] 玩家静止（SI=0.0）时：`A_score = 0.0`（任意距离）
- [ ] 玩家距离超过 `HearingRadius` 时：`A_score = 0.0`（精确）
- [ ] `HearingRadius` 随 AIState 变化：ROUTINE=800cm、ALERT=1200cm、SEARCHING=1600cm、SUSPICIOUS=2000cm

**位置**：`tests/unit/character-ai/` — `AC03_AuditoryPerceptionScore_Test`

---

### AC-04 个人空间感知 [BLOCKING — 自动化单元测试]

**验收条件**：
- [ ] 玩家在目标正后方（FOV 盲区）1.0 m 处：`P_score > 0.5`，`AlertLevel` 在 2 秒内超过 ALERT 阈值
- [ ] 玩家恰好在 `PersonalSpaceRadius` 边界：`P_score ≈ 0`（≤ 0.01）
- [ ] 玩家超过个人空间半径 10cm：`P_score = 0.0`（精确）

**位置**：`tests/unit/character-ai/` — `AC04_PersonalSpaceDetection_Test`

---

### AC-05 状态机完整转换流程 [BLOCKING — 自动化集成测试]

**测试场景**：从 ROUTINE 状态开始，通过控制感知输入驱动目标经历完整的升级和降级流程。

**验收条件**：
- [ ] 持续感知刺激（`PS = 0.8`）下：目标在 [3.0, 6.0] 秒内到达 SUSPICIOUS 状态
- [ ] 所有中间状态（ALERT、SEARCHING）均曾经过，无状态跳跃
- [ ] 移除所有刺激后：目标在满足 MinStateDuration 后开始降级，最终在 [30, 60] 秒内回到 ROUTINE（取决于调参）
- [ ] 每次状态变化都触发 `OnTargetAlertStateChanged` 事件，S01 的状态变化事件监听器收到且仅收到正确次数的回调
- [ ] `AlertLevel` 在任意时刻均在 [0.0, 1.0] 范围内，无越界

**位置**：`tests/integration/character-ai/` — `AC05_AlertStateMachine_FullCycle_Test`

---

### AC-06 DETECTED 事件触发 [BLOCKING — 自动化集成测试]

**验收条件**：
- [ ] AlertLevel 达到 1.0 时，`OnTargetDetectedPlayer()` 被广播恰好一次（不重复触发）
- [ ] S01 订阅此事件后收到通知，S01 的 `OnMissionFailed()` 在 100ms 内被触发
- [ ] DETECTED 后目标停止移动，播放对应动画状态
- [ ] 场景重置后 AlertLevel 和 AIState 正确归零

**位置**：`tests/integration/character-ai/` — `AC06_DetectedEvent_MissionFail_Test`

---

### AC-07 叙事触发点集成 [BLOCKING — 自动化集成测试]

**验收条件**：
- [ ] 目标到达带有 `NarrativeTriggerID` 的路点时，`OnNarrativeTriggerReached(ID)` 被广播
- [ ] 广播后 S03 订阅者在 50ms 内收到事件
- [ ] S03 设置 `IsNarrativeLocked=true` 后，目标停止移动且 `SVC_PerceptionUpdate` 停止更新 AlertLevel
- [ ] S03 设置 `IsNarrativeLocked=false` 后，目标在 1 秒内恢复行进到下一路点
- [ ] `NarrativeTriggerPointConfig` 中标记为无效的 ID：目标到达该路点但不广播事件，直接继续行进

**位置**：`tests/integration/character-ai/` — `AC07_NarrativeTrigger_Integration_Test`

---

### AC-08 路人 NPC 基础行为 [ADVISORY — 手动测试 + 截图]

**验收条件**：
- [ ] `MaxCrowdAgents = 30` 时：关卡中实际存在 20-30 个路人 NPC（允许生成区域限制导致的差值）
- [ ] 路人 NPC 在行进过程中相互避让，无穿模现象（随机观察 10 对 NPC 的互动）
- [ ] 路人 NPC 与目标角色不发生穿模
- [ ] STANDING/SITTING 路人在到达 InterestPoint 后停留，超过 `StandingDuration_Min` 后再移动
- [ ] 截图证据：`production/qa/evidence/AC08_CrowdBehavior_[日期].png`（俯视图显示人群分布）

---

### AC-09 S02→S01 数据接口正确性 [BLOCKING — 自动化集成测试]

**验收条件**：
- [ ] `GetCurrentPerceptionParams()` 在 ROUTINE 状态返回：FOVHalfAngle=55, VisualRange=1800, HearingRadius=800
- [ ] `GetCurrentPerceptionParams()` 在 ALERT 状态返回正确的对应值（见 3.3.2 表格）
- [ ] 目标位置更新的帧延迟 ≤ 1 帧（在 60fps 下 ≤ 16.7ms）
- [ ] 在 S02 组件未初始化时调用接口：返回默认安全值，不 crash（防御性编程验证）

**位置**：`tests/integration/character-ai/` — `AC09_S01Interface_DataAccuracy_Test`

---

### AC-10 性能预算 [ADVISORY — 性能 Profiling]

**验收条件**：
- [ ] S02 全部逻辑（1 个目标角色 + 30 个路人 NPC）在 PC 目标平台（i7 级别）上，游戏线程占用 ≤ 2.0ms/帧
- [ ] `SVC_PerceptionUpdate`（tick=0.05s）单次执行时间 ≤ 0.3ms
- [ ] `UCrowdManager` 密度更新（tick=0.5s）单次执行时间 ≤ 0.5ms
- [ ] Profiling 截图：`production/qa/evidence/AC10_AIPerformance_[日期].png`

---

*文档版本: v1.0*  
*下一步: 运行 `/design-review design/gdd/character-ai-system.md` 验证文档完整性*  
*关联系统 GDD: [S01 潜行跟踪系统](stealth-tracking-system.md) · [S06 城市环境系统](urban-environment-system.md)*
