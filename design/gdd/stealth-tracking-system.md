# S01 — 潜行跟踪系统 GDD (Stealth Tracking System)

*游戏: 观察者协议 (Observer Protocol)*
*系统 ID: S01*
*GDD 版本: v1.0*
*创建时间: 2026-04-29*
*状态: Draft*
*引擎: Unreal Engine 4.26.2 | 语言: C++ + Blueprint*
*所属层级: Core（依赖 S02、S06、S07；被 S05、S08、S09、S10 依赖）*

---

## 目录

1. [Overview（概述）](#1-overview概述)
2. [Player Fantasy（玩家幻想）](#2-player-fantasy玩家幻想)
3. [Detailed Rules（详细规则）](#3-detailed-rules详细规则)
4. [Formulas（公式）](#4-formulas公式)
5. [Edge Cases（边界情况）](#5-edge-cases边界情况)
6. [Dependencies（依赖关系）](#6-dependencies依赖关系)
7. [Tuning Knobs（调整旋钮）](#7-tuning-knobs调整旋钮)
8. [Acceptance Criteria（验收标准）](#8-acceptance-criteria验收标准)

---

## 1. Overview（概述）

潜行跟踪系统（Stealth Tracking System）是《观察者协议》的核心玩法引擎，也是 MVP 阶段验证「在写实 3D 都市中跟踪目标的循环是否足够吸引人」这一核心假设的直接技术载体。

系统每帧实时采样玩家与目标角色的空间关系，融合**距离**、**视野锥（FOV）**、**视线（LOS）**、**隐蔽点**、**人群密度**和**目标警觉状态**六个维度的感知因子，计算出一个 0.0–1.0 的连续浮点值——**被发现度（Detection Level）**。该值驱动一套五状态机（`SAFE → CAUTION → DANGER → LOST / DETECTED`），向下游系统广播状态变化事件，是整个游戏紧张感反馈回路的枢纽。

被发现度达到 1.0 时立即判定任务失败（`DETECTED`）；玩家在与目标保持跟踪状态的前提下到达任务终点时判定任务成功（`OnMissionSuccess`）。

---

## 2. Player Fantasy（玩家幻想）

### 2.1 核心情感目标

> 我是都市中的隐形观察者。我掌握着跟踪的技艺——懂得何时靠近、何时退后、何时消失进人群。目标不知道我的存在，但我对他了如指掌。这场游戏由我掌控。

### 2.2 期望体验时刻

| 游戏时刻 | 期望情绪 | 系统如何支撑 |
|---------|---------|------------|
| 目标突然停步回头，玩家瞬间闪入路边报摊阴影 | 心跳骤停 → 侥幸解脱 | DANGER 边缘；进入 FULL_COVER 后仪表迅速回落 |
| 被发现度仪表在橙色区爬行，玩家离掩体还有两步 | 窒息的焦虑与倒计时压迫 | CAUTION → DANGER 临界；音效层叠加 |
| 全程掌握目标回头频率，精准预判，S 级通关 | 技术精通带来的满足感 | DetectionLevel 始终 < 0.25，无 SuspicionEvent 触发 |
| 目标转入狭窄小巷，跟进太近会暴露，等待又要丢失 | 两难的战略抉择 | LOST 倒计时与距离控制的博弈张力 |
| 在夜晚稀疏的人群中独自跟踪 | 孤独的专注感与危机感 | 夜晚配置使 D_max 缩短，人群遮蔽降低 |

### 2.3 反面设计警示（绝不应出现）

- ❌ **「感觉被随机判定发现了」** — 所有感知因子必须有直观的视觉/音频反馈，玩家始终能感知自己的危险程度
- ❌ **「远处守株待兔，毫无压力」** — 距离超出 `D_lost` 触发 LOST 倒计时，消除远距摸鱼策略
- ❌ **「飞奔追目标和慢走一样安全」** — 奔跑显著提高被发现率，鼓励有策略的移动节奏
- ❌ **「进入掩体=立即免疫」** — 进出隐蔽点有平滑过渡，且视线穿透时 CF 大幅削减，保持物理一致性
- ❌ **「失败感觉是系统故障，不是自己失误」** — HUD 必须实时展示所有影响因子（状态颜色、仪表数值、警报提示）

---

## 3. Detailed Rules（详细规则）

### 3.1 跟踪状态机

系统维护枚举 `ETrackingState`，共五个值。状态每帧根据 `DetectionLevel` 和 `LostTimer` 重新评估：

```
┌────────────────────────────────────────────────────────────────────────┐
│                        状态转换图                                        │
│                                                                         │
│              [任务开始] ──► SAFE                                          │
│                              │                                          │
│            D ≥ θ_caution ◄──┘└──► D < θ_caution                        │
│                  │                        ▲                             │
│                  ▼                        │                             │
│              CAUTION ◄──────── D < θ_caution - θ_hyst ─────────────    │
│                  │                                                      │
│            D ≥ θ_danger                                                 │
│                  │                                                      │
│                  ▼                                                      │
│              DANGER  ◄──────── D < θ_danger - θ_hyst ──────────────    │
│                  │                                                      │
│              D ≥ 1.0                                                    │
│                  │                                                      │
│                  ▼                                                      │
│           DETECTED（终态）──► OnMissionFailed(REASON_DETECTED)           │
│                                                                         │
│  [任意非DETECTED状态]                                                     │
│       距离 > D_lost ──► LOST                                             │
│                           │                                             │
│          ┌────────────────┼────────────────────┐                        │
│          │                │                    │                        │
│   返回范围内          T_elapsed ≥ T_lost_grace  │                        │
│  （D ≤ D_max）              │             目标触发点到达                  │
│     恢复前状态               ▼             且玩家LOST                     │
│                  OnMissionFailed          OnMissionFailed               │
│                  (REASON_TARGET_LOST)    (REASON_NOT_AT_SCENE)          │
└────────────────────────────────────────────────────────────────────────┘
```

**状态定义表：**

| 状态 | DetectionLevel 条件 | 视觉表现 | 设计含义 |
|------|-------------------|---------|---------|
| `SAFE` | D < θ_caution | HUD 仪表绿色 | 目标完全未察觉，安全跟随中 |
| `CAUTION` | θ_caution ≤ D < θ_danger | HUD 仪表黄色，轻微脉冲动画 | 目标偶发扫视，存在察觉风险 |
| `DANGER` | θ_danger ≤ D < 1.0 | HUD 仪表红色，强烈脉冲+抖动 | 目标正在凝视玩家，即将确认 |
| `DETECTED` | D = 1.0 | 全屏红闪，"被发现"字幕 | 目标确认玩家身份，任务失败（不可逆终态） |
| `LOST` | 距离 > D_lost | HUD 仪表蓝色 + 倒计时 | 与目标距离过远，跟踪线索断裂 |

**重要设计约束：**
- `DetectionLevel` 和 `TrackingState` 是**两个独立维度**。`LOST` 由距离触发，不修改 `DetectionLevel` 数值（`DetectionLevel` 在 LOST 期间以 `R_recovery` 速率自然衰减）
- `DETECTED` 是**不可逆终态**——一旦进入，系统停止所有 DetectionLevel 更新，仅等待 S05 的任务失败处理指令

### 3.2 被发现度增减逻辑

`DetectionLevel`（记作 D）是 [0.0, 1.0] 的浮点数，每帧通过以下判断分支更新：

**分支 A：目标正在感知玩家（上升路径）**

条件：`F_fov = 1` **且** `F_los = 1`（在视野锥内且视线畅通）

```
D(t + Δt) = Clamp(D(t) + DetectionDelta_rise × Δt, 0.0, 1.0)
```

**分支 B：目标无法感知玩家（衰减路径）**

条件：`F_fov = 0` **或** `F_los = 0`（不在视野锥外，或视线被遮挡）

```
D(t + Δt) = Clamp(D(t) - R_recovery × Δt, 0.0, 1.0)
```

**关键设计意图：** 衰减速率低于峰值积累速率，制造「危机比安全来得快」的紧张感。但衰减速率不应过低，否则单次露脸便会导致无法恢复的雪球效应。

### 3.3 视野锥判断（FOV Check）

目标持有以头部为顶点的感知锥体，参数由 S02 实时提供：

```
θ_actual = arccos( dot(T_forward, normalize(P_pos - T_eye_pos)) )

F_fov = 1  当: θ_actual ≤ θ_fov/2
              AND Distance(P_pos, T_eye_pos) ≤ D_max
              AND |vertical_angle(P_pos, T_eye_pos)| ≤ θ_fov_vertical/2

F_fov = 0  其他情况
```

**变量说明：**
- `T_forward` — 目标角色归一化前向量（世界空间，每帧来自 S02）
- `P_pos` — 玩家世界坐标（每帧来自 S07）
- `T_eye_pos` — 目标眼部骨骼世界坐标（每帧来自 S02）
- `θ_fov` — 目标水平视锥角（Tuning，默认 90°）
- `θ_fov_vertical` — 目标垂直视锥角（Tuning，默认 60°）

**外围察觉（Peripheral Awareness）：**

目标后方并非绝对安全。当玩家处于 FOV 锥体外但在近身范围（`d < D_proximity`）内奔跑时，每秒执行一次随机外围察觉检测（参见 Section 4.8）。

### 3.4 视线检测（LOS Ray Cast）

为性能考虑，视线检测以 `LOS_CheckInterval`（默认 0.1 秒）为间隔执行，帧间使用缓存值：

```cpp
// UE4 C++ 伪代码
FHitResult HitResult;
FCollisionQueryParams QueryParams;
QueryParams.AddIgnoredActor(TargetActor);          // 忽略目标自身
QueryParams.AddIgnoredActors(CrowdNPC_Array);      // 忽略路人（人群效果由 F_crowd 独立处理）

bool bHit = World->LineTraceSingleByChannel(
    HitResult,
    TargetEyeLocation,         // 射线起点：目标眼部
    PlayerChestLocation,       // 射线终点：玩家胸部
    ECC_Visibility,
    QueryParams
);

bLOSBlocked = bHit;  // 命中任何 Visibility 通道的碰撞体 = 视线遮挡
```

**遮挡类型一览：**

| 碰撞体类型 | 遮挡效果 | 说明 |
|-----------|---------|------|
| 实墙 / 建筑物 | 完全遮挡（`F_los = 0`） | 射线命中，Detection 转入衰减 |
| 矮墙 + 玩家**站立** | 不遮挡（`F_los = 1`） | 腰部以上暴露，`F_cover` 提供部分减益 |
| 矮墙 + 玩家**蹲伏** | 完全遮挡（`F_los = 0`） | 射线被矮墙 Mesh 命中 |
| 车辆 / 大型道具 | 完全遮挡（`F_los = 0`） | 可用作临时掩体 |
| 玻璃 / 透明表面 | **不遮挡**（`F_los = 1`） | 玻璃碰撞通道设为 `ECR_Ignore`，玻璃后仍可见 |
| 路人 NPC | **不遮挡**（射线忽略） | 人群效果由 `F_crowd` 独立计算 |

### 3.5 距离控制区间

系统将玩家与目标的欧氏距离（3D 空间）划分为五个区间，映射不同的感知强度：

```
|←─ 危险近距 ─→|←──── 安全跟随区 ────→|←── 感知衰减区 ──→|感知盲区|←── 丢失区 ──→|
0             D_proximity    D_optimal_max      D_max        D_lost
              （默认 2m）    （默认 8m）       （默认 18m）  （默认 35m）
```

| 区间 | 距离范围 | 感知强度 |
|-----|---------|---------|
| 危险近距 | 0 – D_proximity | `F_distance = K_proximity`（近身倍率惩罚，默认 3.0） |
| 安全跟随区 | D_proximity – D_optimal_max | `F_distance = 1.0`（基准感知强度） |
| 感知衰减区 | D_optimal_max – D_max | `F_distance` 线性从 1.0 衰减至 0.0 |
| 感知盲区 | D_max – D_lost | `F_distance = 0.0`（目标感知不到玩家） |
| 丢失区 | > D_lost | 进入 `LOST` 状态，`LostTimer` 开始计时 |

> **注意：** MVP 阶段使用 3D 欧氏距离。若后续引入多层建筑，可通过配置项 `bUsePlanarDistance` 切换为水平投影距离。

### 3.6 隐蔽点系统（Cover Points）

隐蔽点由 S06 城市环境系统标记在场景中，S01 通过空间查询读取。分为三级：

| 级别 | 类型示例 | `CF` 值 | 激活条件 |
|-----|--------|--------|---------|
| `FULL_COVER` | 墙角、建筑凹槽、大型障碍物后方 | 0.90 | 玩家处于 `COVER` 移动状态，且与隐蔽点朝向夹角 < 45° |
| `PARTIAL_COVER` | 矮墙、停放车辆引擎盖高度 | 0.55 | 玩家处于 `CROUCH` 或 `COVER` 状态 |
| `CROWD_COVER` | 人群密集区域（由 S06 `CrowdDensityMap` 提供） | 动态计算（见公式 4.7） | 玩家在人群密度 > 0 的区域内 |

**FULL_COVER 注记：** FULL_COVER 通常意味着 LOS 同时被遮挡（`F_los = 0`），此时 `F_cover` 在公式中无意义（因整个 `DetectionDelta_rise = 0`）。`F_cover` 主要在 **PARTIAL_COVER + 站立** 场景下生效（视线未被完全阻断但提供部分减益）。

**隐蔽平滑过渡：** 进出隐蔽点时，`CF` 值以 `CoverTransitionTime`（默认 0.3 秒）平滑插值，避免仪表单帧闪变。

**遮蔽率接口说明（C-BLOCK-03）：** S01 不自行独立维护上述 FULL / PARTIAL / CROWD 三级离散分类。实际计算时，S01 直接从 S06 读取连续的 `EffectiveOcclusion` 值（0–1，越高=遮蔽越强），并通过转换公式 `F_cover = 1.0 - S06.EffectiveOcclusion` 得到主公式所需的 `F_cover`。上表中的 CF 参考值仅供设计沟通参考，最终以 S06 提供的连续遮蔽率为准（见 §4.8）。

### 3.7 人群遮蔽（Crowd Cover）

路人 NPC 不阻断 LOS 射线，而是通过降低 `DetectionDelta_rise` 来模拟「目标难以从视觉噪声中识别玩家」的效果：

- 人群密度 `ρ_crowd`（0.0–1.0）由 S06 `CrowdDensityMap` 实时提供的 **原始人群密度值 `LocalDensity`** 赋值，表示玩家当前位置周围路人的密集程度
- **S01 使用自身的 F_crowd 公式（见 §4.9）对 `ρ_crowd` 进行计算**，生成乘法因子 `F_crowd`（[K_crowd_min, 1.0]）
- **S06 的 `CrowdOcclusionBonus`（加法加成）与 S01 的 F_crowd 公式（乘法因子）存在冲突，S01 不使用该值**；S06 需在本系统（S01）外独立消费 `CrowdOcclusionBonus`（C-BLOCK-04）
- `F_crowd` 随密度增大而减小（满密度时最多降低 70% 检测速率，但永远不会归零——满密度人群中仍保留 30% 感知残余）
- 玩家在人群中奔跑时，`F_crowd` 减益效果降低（人群掩护的前提是玩家行为自然融入环境）

### 3.8 目标警觉状态修正

目标的 AI 状态由 S02 实时提供（`TargetAIState`），影响其感知灵敏度：

| S02 AI 状态 | 含义 | 警觉倍率 `F_alert` 默认值 |
|-----------|-----|------------------------|
| `ROUTINE` | 日常行为，未察觉任何异常 | 1.0（基准） |
| `SUSPICIOUS` | 感觉有些不对劲，开始留意 | 1.5 |
| `SEARCHING` | 主动搜索周围环境 | 2.0 |
| `ALERT` | 高度警惕，确信附近有人跟踪 | 2.5 |

**正反馈回路（设计意图）：** S01 广播 `OnSuspicionEvent` → S02 读取后提升 `TargetAIState` → S01 收到更高的 `F_alert` → 被发现速率加快。每次失误都会使后续跟踪更加困难，鼓励玩家追求零失误的高水准表现。

### 3.9 移动状态修正

玩家的 `MovementState`（来自 S07）影响感知强度：

| 移动状态 | 含义 | `F_move` 默认值 |
|---------|-----|---------------|
| `IDLE` | 静止不动 | 0.70 |
| `WALK` | 正常步行 | 1.00（基准） |
| `RUN` | 奔跑 | 1.80 |
| `CROUCH` | 蹲伏移动 | 0.50 |
| `COVER` | 依靠隐蔽点静止 | 0.20 |

奔跑倍率 1.80 使奔跑时的感知速率比步行高出 80%，创造「为了不丢失目标而奔跑」与「奔跑会被发现」之间的博弈张力。

### 3.10 LOST 状态与恢复

**触发：** `TargetDistance > D_lost`（且当前状态非 `DETECTED`）

**LOST 期间行为：**
- `LostTimer` 从 0 开始计时
- `DetectionLevel` 以 `R_recovery` 速率自然衰减（玩家不在感知范围内）
- S08 显示「目标最后已知方向」指示箭头和倒计时 HUD
- S09 切换至失联紧张音效

**退出 LOST（恢复）：** `TargetDistance ≤ D_max` 且 `LostTimer < T_lost_grace`
- `LostTimer` 归零
- `TrackingState` 根据当前 `DetectionLevel` 重新评估（SAFE / CAUTION / DANGER）

**超时失败：** `LostTimer ≥ T_lost_grace` → 广播 `OnMissionFailed(REASON_TARGET_LOST)`

### 3.11 任务结果判定

**任务成功：** S01 监听来自 S02 的 `OnNarrativeTriggerReached(TriggerID)` 事件：

```
IF TrackingState ∈ {SAFE, CAUTION, DANGER}
   AND TargetDistance ≤ D_observation_required
THEN broadcast OnMissionSuccess(TriggerID, DetectionLevel)

ELSE IF TrackingState == LOST
THEN broadcast OnMissionFailed(REASON_NOT_AT_SCENE)
```

（`DETECTED` 状态下系统已停止，不会收到此事件）

**任务失败两条路径：**

| 路径 | 触发条件 | 失败原因枚举 |
|-----|---------|-----------|
| 完全暴露 | `DetectionLevel ≥ 1.0` | `REASON_DETECTED` |
| 跟丢超时 | LOST 状态持续 ≥ `T_lost_grace` | `REASON_TARGET_LOST` |
| 未在场景 | 叙事触发点到达但玩家 LOST | `REASON_NOT_AT_SCENE` |

### 3.12 可疑事件记录

每当 `TrackingState` 发生**上升转换**（SAFE→CAUTION 或 CAUTION→DANGER）时，向 S10 评分系统广播 `OnSuspicionEvent`：

```
FSuspicionEventData {
    Timestamp:        float         // 任务内时间戳（秒）
    EventType:        EEventType    // CAUTION_ENTER / DANGER_ENTER
    DetectionLevel:   float         // 触发时的被发现度值
    Position:         FVector       // 玩家世界坐标
    TargetAIState:    EAIState      // 触发时目标的警觉状态
}
```

`DANGER→CAUTION` 的恢复转换**不产生**新的 SuspicionEvent。

### 3.13 S02 AlertLevel 同步约束（D-BLOCK-01）

S02 的 `AlertLevel` 可独立进行行为判断，但其最高感知状态的触发必须与 S01 的 HUD 可见仪表保持一致，防止玩家「无预警突然失败」（HUD 仍为绿色却触发被发现）：

- **约束规则：** S02 的 `AlertLevel` 达到 `SUSPICIOUS`（≥ 0.7）时，S01 的 `DetectionLevel` 必须 ≥ `D_danger` 阈值（`θ_danger = 0.60`）
- **实现方式：** S02 在本地进入 `SUSPICIOUS` 状态时，向 S01 注入 `DetectionLevel` 下限 = `D_danger`（S01 取 `Max(CurrentDetectionLevel, D_danger)` 作为当帧新值）；此操作视为正常的 Detection 数值写入，受 `Clamp(0.0, 1.0)` 约束
- **OnTargetDetectedPlayer 触发限制：** S02 的 `OnTargetDetectedPlayer` 回调仅在 `S01.DetectionLevel >= D_danger` 时方可触发，否则 S02 须等待 S01 仪表追上后再发送
- **设计保证：** 这确保 HUD 红色仪表与目标 AI 的 SUSPICIOUS 行为同步出现，玩家能从视觉反馈中提前感知到危险，不会出现无前兆的失败判定

---

## 4. Formulas（公式）

### 4.1 变量总表

| 符号 | 完整名称 | 类型 | 值域 | 来源 |
|-----|---------|------|-----|-----|
| D | Detection Level（被发现度） | float | [0.0, 1.0] | S01 自有 |
| ΔD | 每帧被发现度增量 | float | 任意 | 计算值 |
| Δt | DeltaTime（帧时间步长） | float | (0, MaxDetectionDeltaTime] | 引擎（钳制后） |
| d | 玩家与目标的欧氏距离 | float | [0, ∞) | S07→S02→S01 |
| θ_actual | 目标朝向与目标→玩家方向的夹角 | float (度) | [0°, 180°] | S02→S01 |
| R_base | 基础被发现速率 | Tuning float | > 0 | DataAsset |
| R_recovery | 被发现度衰减速率 | Tuning float | > 0 | DataAsset |
| F_distance | 距离感知因子 | float | [0.0, K_proximity] | 公式 4.2 |
| F_fov | 视野锥因子（二值） | int | {0, 1} | 公式 4.3 |
| F_los | 视线因子（二值） | int | {0, 1} | 公式 4.4 |
| F_move | 移动方式因子 | Lookup float | [M_cover, M_run] | 公式 4.5 |
| F_alert | 目标警觉倍率 | Lookup float | [A_routine, A_alert] | 公式 4.6 |
| F_cover | 隐蔽点遮蔽因子 | float | [0.0, 1.0] | 公式 4.7 |
| F_crowd | 人群干扰因子 | float | [K_crowd_min, 1.0] | 公式 4.8 |
| ρ_crowd | 玩家位置人群密度 | float | [0.0, 1.0] | S06→S01 |

### 4.2 主公式 — 每帧被发现度更新

**上升路径**（`F_fov = 1` 且 `F_los = 1`）：

```
DetectionDelta_rise = R_base × F_distance × F_move × F_alert × F_cover × F_crowd

D_new = Clamp( D_old + DetectionDelta_rise × Δt,  0.0,  1.0 )
```

**衰减路径**（`F_fov = 0` 或 `F_los = 0`）：

```
D_new = Clamp( D_old - R_recovery × Δt,  0.0,  1.0 )
```

**帧时间钳制（防卡顿帧暴击）：**

```
Δt_effective = Min(RawDeltaTime, MaxDetectionDeltaTime)
```

所有计算使用 `Δt_effective`。

### 4.3 距离感知因子 F_distance

```
            ┌ K_proximity,                                              d < D_proximity
            │
            │ 1.0,                                    D_proximity ≤ d ≤ D_optimal_max
F_distance = │
            │         d − D_optimal_max
            │ 1.0 − ───────────────────────,    D_optimal_max < d ≤ D_max
            │         D_max − D_optimal_max
            │
            └ 0.0,                                                      d > D_max
```

**参数默认值：**

| 参数 | 默认值 | 单位 | 说明 |
|-----|-------|------|------|
| `D_proximity` | 2.0 | 米 | 危险近距阈值 |
| `D_optimal_max` | 8.0 | 米 | 安全跟随区上界 |
| `D_max` | 18.0 | 米 | 目标最大感知距离 |
| `K_proximity` | 3.0 | 无量纲 | 近身暴露倍率 |

**计算示例（默认配置）：**
- d = 1.0m：`F_distance = 3.0`（近身高危）
- d = 5.0m：`F_distance = 1.0`（黄金跟踪距离）
- d = 13.0m：`F_distance = 1.0 - (13-8)/(18-8) = 0.5`（感知衰减区中点）
- d = 20.0m：`F_distance = 0.0`（感知盲区）

### 4.4 视野锥因子 F_fov

```
θ_actual = arccos( dot(T_forward, normalize(P_pos − T_eye_pos)) )

         ┌ 1,   θ_actual ≤ θ_fov/2
         │      且 d ≤ D_max
F_fov =  │      且 |vertical_angle| ≤ θ_fov_vertical/2
         │
         └ 0,   其他情况
```

| 参数 | 默认值 | 说明 |
|-----|-------|------|
| `θ_fov` | 90.0° | 目标水平视锥角（半角 45°） |
| `θ_fov_vertical` | 60.0° | 目标垂直视锥角（半角 30°） |

### 4.5 视线因子 F_los

```
         ┌ 0,   LineTrace(T_eye_pos → P_chest_pos) 命中 Visibility 通道碰撞体
F_los =  │
         └ 1,   射线路径畅通
```

射线忽略：目标 Actor 本身 + 所有路人 NPC Actor + Trigger Volume。

### 4.6 移动方式因子 F_move

```
MovementState │ F_move
──────────────┼────────────
IDLE          │ M_idle   = 0.70
WALK          │ M_walk   = 1.00   （基准）
RUN           │ M_run    = 1.80
CROUCH        │ M_crouch = 0.50
COVER         │ M_cover  = 0.20
```

所有 `M_*` 值存储于 DataAsset，可配置。

### 4.7 目标警觉倍率 F_alert

```
TargetAIState │ F_alert
──────────────┼────────────────
ROUTINE       │ A_routine    = 1.00   （基准）
SUSPICIOUS    │ A_suspicious = 1.50
SEARCHING     │ A_searching  = 2.00
ALERT         │ A_alert      = 2.50
```

所有 `A_*` 值存储于 DataAsset，可配置。

### 4.8 隐蔽点遮蔽因子 F_cover

`F_cover` 仅在 **`F_los = 1`（视线畅通）** 时有意义，提供额外减益：

```
CoverContext                        │ F_cover
────────────────────────────────────┼────────────────
无隐蔽点（开阔地）                    │ 1.0（无减益）
PARTIAL_COVER + 站立（腰部以上可见）   │ C_partial_stand  = 0.80
PARTIAL_COVER + 蹲伏                 │ 0.0（LOS 已被遮断，F_los = 0，此项无意义）
FULL_COVER（LOS 遮断）               │ 0.0（F_los = 0，此项无意义）
```

**S06 遮蔽率转换公式（C-BLOCK-03）：**

```
F_cover = 1.0 - S06.EffectiveOcclusion
```

- `S06.EffectiveOcclusion` 取值范围 [0.0, 1.0]，由 S06 城市环境系统实时提供（越高=遮蔽越强）
- `F_cover` 取值范围 [0.0, 1.0]（越低=S01 主公式中检测速率降得越低）
- 无遮蔽时：`EffectiveOcclusion = 0.0` → `F_cover = 1.0`（无减益）
- 完全遮蔽时：`EffectiveOcclusion = 1.0` → `F_cover = 0.0`（检测速率归零，此时 `F_los` 通常同为 0，`DetectionDelta_rise = 0`）

**隐蔽点平滑插值（防闪变）：**

```
CF_smooth(t) = Lerp(CF_prev, CF_target, t / CoverTransitionTime)
```

- 进入隐蔽点：`CF_target = CoverType.CF`，在 `CoverTransitionTime` 秒内线性增大
- 离开隐蔽点：`CF_target = 0.0`，在 `CoverTransitionTime` 秒内线性减小

### 4.9 人群干扰因子 F_crowd

```
F_crowd_raw = 1.0 − (ρ_crowd × K_crowd_max)

F_crowd = Clamp(F_crowd_raw, K_crowd_min, 1.0)
```

| 参数 | 默认值 | 说明 |
|-----|-------|------|
| `K_crowd_max` | 0.70 | 满密度人群提供的最大遮蔽效果（降低 70% 检测速率） |
| `K_crowd_min` | 0.30 | 人群因子下限（即使极密集人群，仍保留 30% 感知） |

**奔跑时人群减益降低（玩家不融入人群时效果下降）：**

```
若 MovementState == RUN:
    F_crowd_effective = Lerp(F_crowd, 1.0, CrowdRunPenalty)
    （CrowdRunPenalty 默认 0.5：奔跑时人群遮蔽效果减半）
否则:
    F_crowd_effective = F_crowd
```

**计算示例：**
- ρ_crowd = 0.0（空旷街道）：F_crowd = 1.0 − 0 = **1.0**
- ρ_crowd = 0.5（中等人群，步行）：F_crowd = 1.0 − 0.35 = **0.65**
- ρ_crowd = 1.0（极密集人群，步行）：F_crowd = max(0.30, 0.10) = **0.30**
- ρ_crowd = 1.0（极密集人群，奔跑）：F_crowd_effective = Lerp(0.30, 1.0, 0.5) = **0.65**

### 4.10 状态机转换阈值（含滞后设计）

```
── 上升方向 ──────────────────────────────────────
SAFE     → CAUTION:   D ≥ θ_caution              默认 0.30
CAUTION  → DANGER:    D ≥ θ_danger               默认 0.60
DANGER   → DETECTED:  D ≥ 1.00                   精确值

── 下降方向（含滞后，防抖动）────────────────────────
DANGER   → CAUTION:   D <  θ_danger  − θ_hyst    默认 0.55
CAUTION  → SAFE:      D <  θ_caution − θ_hyst    默认 0.25

LOST 判定：
  进入 LOST:    TargetDistance > D_lost           默认 35m
  退出 LOST:    TargetDistance ≤ D_max            默认 18m
  LOST 超时:    LostTimer ≥ T_lost_grace          默认 30s
```

**滞后设计原因：** θ_hyst（默认 0.05）在阈值附近创造 0.05 宽度的滞后区间，防止 DetectionLevel 在阈值处微幅波动时状态机频繁切换，导致 HUD 和音效抖动。

### 4.11 外围察觉公式（近身随机检测）

当玩家满足以下条件时，每秒执行一次随机察觉检测：
- 不在目标 FOV 内（`F_fov = 0`）
- 距离 < `D_proximity`（极近距离）
- 移动状态 = `RUN`（奔跑产生声音/视觉动静）

```
P_check = P_peripheral_base × (1.0 − d / D_proximity) × F_alert

若 Random(0.0, 1.0) < P_check:
    D_new = Clamp(D_old + R_peripheral_burst, 0.0, 1.0)
    broadcast OnSuspicionEvent(PERIPHERAL_NOTICE)
```

| 参数 | 默认值 | 说明 |
|-----|-------|------|
| `P_peripheral_base` | 0.15 | 基础外围察觉概率（满足条件时每秒） |
| `R_peripheral_burst` | 0.15 | 外围察觉触发时的即时 Detection 增量 |

---

## 5. Edge Cases（边界情况）

### EC-01：目标快速转身（180° 瞬转）

**情景：** 目标执行「回头查看」动画，玩家从背后安全区进入 FOV 正面。

**处理：** FOV 判断基于目标**当前帧**的朝向向量，转身后立即生效。转身动画期间 `T_forward` 随骨骼旋转实时更新。

**设计意图：** 这是系统制造「心跳瞬间」的核心机制，不应被特殊缓冲处理。S08 在 `DetectionLevel > 0.8` 时触发「危险警报」视觉/音频反馈，给玩家即时的应急信号。

---

### EC-02：进入隐蔽点过渡动画期间被发现

**情景：** 玩家按下「贴墙键」，正在播放 0.3 秒过渡动画，目标此时转向玩家。

**处理：** 过渡动画期间，`F_cover` 通过 `CoverTransitionTime` 插值从 0 向目标 CF 平滑增大。因此动画开始瞬间 CF ≈ 0，提供保护极弱；动画结束时才达到完整 CF 值。

**设计意图：** 防止「按下贴墙键即瞬间免疫」的不真实感，玩家必须在目标转向**之前**提前进入掩体。

---

### EC-03：玩家与目标同处密集人群

**情景：** 双方均在人群中，`F_crowd` 生效，但距离也可能很近。

**处理：** `F_crowd` 与 `F_distance` 独立相乘。若玩家在人群中靠近到 `D_proximity` 内，`F_distance = K_proximity = 3.0` 仍全额生效，人群无法抵消近身暴露风险。

**结果：** 即使在极密集人群中（F_crowd = 0.30），近身时 DetectionDelta 仍为 `R_base × 3.0 × 0.30 = 0.27/s`，相比开阔地近身（0.90/s）降低了 70%，但仍然危险。

---

### EC-04：DetectionLevel 恰好在 1.0 边界（Clamp 精度）

**情景：** `D = 0.99`，本帧增量计算后超过 1.0。

**处理：**
```cpp
D = FMath::Clamp(D + Delta * Δt, 0.0f, 1.0f);
if (D >= 1.0f) {
    D = 1.0f;
    SetTrackingState(ETrackingState::DETECTED);
    OnMissionFailed.Broadcast(EMissionFailReason::REASON_DETECTED);
    bDetectionUpdateActive = false;  // 停止后续帧的所有 Detection 计算
}
```

`DETECTED` 为不可逆终态，即使同一帧内 LOS 被遮挡，状态不可恢复。

---

### EC-05：LOST 状态与 CAUTION/DANGER 同时触发

**情景：** 玩家正处于 DANGER，同时跑出了 `D_lost` 范围（玩家逃离目标视线）。

**处理：** `LOST` 状态优先级高于 `CAUTION/DANGER`（但低于 `DETECTED`）。进入 `LOST` 后，`DetectionLevel` 以 `R_recovery` 速率下降。

**恢复时：** 若玩家在 `T_lost_grace` 内返回，`TrackingState` 根据此时的 `DetectionLevel` 重新评估：
```
D < θ_caution − θ_hyst → SAFE
D < θ_danger  − θ_hyst → CAUTION
otherwise              → DANGER
```

---

### EC-06：目标进入建筑物（室内-室外遮挡）

**情景：** 目标进入室内，建筑外墙遮断 LOS，玩家在室外。

**处理：**
- `F_los = 0`，`DetectionDelta` 转为衰减，Detection 开始回落
- `TargetDistance` 仍正常计算（穿透建筑，3D 欧氏距离）
- 若 `TargetDistance > D_lost`，正常进入 `LOST` 状态
- 玩家需自行进入建筑追踪目标——这是刻意设计的关卡张力点

---

### EC-07：夜晚场景的感知参数差异

**情景：** 同一城市区域的白天和夜晚版本，玩家感知难度应有差异。

**处理：** S01 根据 S06 提供的 `TimeOfDay` 枚举（DAY / NIGHT / DUSK_DAWN）加载不同的 `UStealthTrackingConfig` DataAsset 实例：

| 时间 | 关键参数差异 |
|-----|-----------|
| 白天（DAY） | 所有参数使用默认值 |
| 夜晚（NIGHT） | `D_max = 12m`（目标视力下降），`K_crowd_max = 0.40`（人群稀少，遮蔽降低） |
| 黄昏（DUSK_DAWN） | `D_max = 15m`，`K_crowd_max = 0.55`（中间值） |

运行时通过更换 DataAsset 实例切换，不修改主公式逻辑。

---

### EC-08：目标处于 ALERT 状态时玩家融入人群

**情景：** 目标已处于 ALERT（F_alert = 2.5），玩家试图用人群（ρ_crowd = 1.0）来掩盖。

**处理：** F_crowd = 0.30 与 F_alert = 2.5 独立相乘：

```
DetectionDelta = R_base × F_distance × F_move × F_alert × F_cover × F_crowd
               = 0.30 × 1.0 × 1.0 × 2.5 × 1.0 × 0.30
               = 0.225 /s
```

对比 ROUTINE 状态（同等人群）：`0.30 × 1.0 × 1.0 × 1.0 × 1.0 × 0.30 = 0.09 /s`

ALERT 目标在极密集人群中的感知速率是 ROUTINE 状态的 2.5 倍，人群无法完全抵消警觉效果。

**设计意图：** 强烈鼓励玩家在目标进入 ALERT 状态之前就做好隐蔽，而非事后补救。

---

### EC-09：任务开始时玩家意外位于目标 FOV 内

**情景：** 关卡初始化或重试后，玩家坐标意外与目标正面重叠。

**处理：** 任务开始后有 `MissionStartGracePeriod`（默认 2.0 秒）的豁免期：

```cpp
if (TimeSinceMissionStart < MissionStartGracePeriod) {
    bDetectionUpdateActive = false;  // 强制跳过本帧 Detection 计算
    D = 0.0f;
}
```

豁免期结束后立即恢复正常检测。豁免期不向 S09 发送任何紧张度事件（避免音效误触发）。

---

### EC-10：任务触发点到达时，玩家恰好处于 D_observation_required 边界

**情景：** `OnNarrativeTriggerReached` 到达时，`TargetDistance = D_observation_required + 0.01m`（浮点误差边界）。

**处理：** 使用 `TargetDistance ≤ D_observation_required + 0.1m` 的容差判定（以玩家有利方向处理浮点误差），防止玩家在技术上处于正确位置但被误判为失败。

---

### EC-11：叙事锁定期间的检测行为（X-BLOCK-01）

**触发：** S03（叙事事件系统）设置 `IsNarrativeLocked = true`，玩家进入对话或过场动画、无法移动操控期间。

**处理：**
- `DetectionLevel` **冻结**：既不增长也不衰减，保持进入锁定时的数值
- `TrackingState` **保持锁定前的状态**，不执行状态机转换评估
- 叙事锁定解除（`IsNarrativeLocked = false`）后，从冻结值恢复正常计算，下一 Tick 起正常执行上升/衰减路径
- S02 的 `AlertLevel` 同样在锁定期间被冻结（由 S02 自行处理，本系统仅负责 S01 侧的冻结）

**实现方式（伪代码）：**
```cpp
if (S03->IsNarrativeLocked()) {
    // 跳过本帧所有 DetectionLevel 更新与状态机评估
    return;
}
// 正常 Detection Tick 逻辑…
```

**设计原因：** 防止玩家在对话或叙事过场中因 `DetectionLevel` 持续上升而导致对话被自身的检测触发机制强行打断，破坏叙事连贯性。

---

## 6. Dependencies（依赖关系）

### 6.1 S01 依赖的系统（输入数据）

| 依赖系统 | ID | 提供给 S01 的数据 | 接口类型 | 缺失时的降级行为 |
|---------|---|----------------|---------|----------------|
| **角色 AI 行为系统** | S02 | `TargetWorldPosition`、`TargetForwardVector`、`TargetEyePosition`、`TargetAIState`、`TargetFOVHalfAngle` | 每帧轮询（Tick） | 若 S02 未初始化：S01 暂停计算，`D = 0.0`，广播警告日志 |
| **城市环境系统** | S06 | `CoverPoints[]`（位置/类型/CF值）、`CrowdDensityMap.LocalDensity`（ρ_crowd 原始人群密度）、`EffectiveOcclusion`（遮蔽率，用于 F_cover 转换）、`TimeOfDay`、Visibility 碰撞通道 | 场景查询 + LOS 射线 | 无 CoverPoints：`F_cover = 1.0`；无 CrowdDensity：`ρ_crowd = 0.0` |
| **输入与相机系统** | S07 | `PlayerWorldPosition`、`PlayerHeadPosition`、`MovementState` | 每帧轮询（Tick） | 若 S07 未初始化：S01 暂停计算，广播警告日志 |

### 6.2 S01 输出的信号（其他系统订阅）

| 信号 | 数据载荷 | 触发条件 | 接收系统 |
|-----|---------|---------|---------|
| `OnDetectionLevelChanged(float)` | 新 D 值 | 每帧（D 变化量 > 0.005） | S08 UI/HUD |
| `OnTrackingStateChanged(ETrackingState)` | 旧状态 + 新状态 | `TrackingState` 枚举值变化时 | S08 UI/HUD、S09 音频 |
| `OnMissionFailed(EMissionFailReason)` | 失败原因枚举 | `D ≥ 1.0` 或 `LostTimer ≥ T_lost_grace` 或 `REASON_NOT_AT_SCENE` | S05 运行循环管理 |
| `OnMissionSuccess(FName, float)` | 触发点 ID + 当前 D 值 | 目标到达叙事触发点且状态有效 | S05 运行循环管理 |
| `OnNearDetection()` | 无 | D 首次越过 0.80 且仍在上升 | S09 音频系统 |
| `OnSuspicionEvent(FSuspicionEventData)` | 事件数据结构体 | TrackingState 发生上升转换时 | S10 评分系统 |

### 6.3 S01 数据所有权

S01 是以下数据的**唯一写入者**，其他系统只能通过 Getter 函数读取或订阅信号：

| 数据字段 | 类型 | 说明 |
|---------|-----|------|
| `DetectionLevel` | float [0.0, 1.0] | 当前被发现度 |
| `TrackingState` | ETrackingState | 当前状态机状态 |
| `SuspicionEvents[]` | TArray<FSuspicionEventData> | 本次运行可疑事件列表 |
| `CoverPointOccupied` | bool | 玩家是否在有效隐蔽点内 |
| `TargetDistance` | float | 玩家与目标的实时距离 |
| `LineOfSightBlocked` | bool | 视线是否被遮挡 |
| `LostTimer` | float | LOST 状态已持续时长（秒） |

### 6.4 S12 预留接口（MVP 后）

S01 预留 `FAbilityStealthModifiers` 输入结构体（将来由 S12 能力与道具系统注入），可修改：
- `DetectionRateMultiplier` — 被发现速率全局倍率
- `RecoveryRateBonus` — 衰减速率加成
- `CoverFactorBonus` — 额外隐蔽加成

MVP 阶段此结构体返回中性值（所有倍率 = 1.0，所有加成 = 0.0），S12 实现后通过依赖注入接入，无需修改 S01 公式逻辑。

---

## 7. Tuning Knobs（调整旋钮）

> **强制要求：** 所有以下参数必须存储在 `UStealthTrackingConfig` DataAsset 中，通过蓝图或外部 JSON 配置加载。**禁止将任何数值硬编码到 C++ 常量或蓝图节点中。**

### 7.1 DataAsset 结构定义

```cpp
UCLASS(BlueprintType)
class UStealthTrackingConfig : public UDataAsset
{
    GENERATED_BODY()
public:

    // ── 基础速率 ────────────────────────────────────────────────────
    UPROPERTY(EditAnywhere, Category="Detection Rates",
              meta=(ClampMin=0.05, ClampMax=2.0,
                    ToolTip="基础被发现速率（单位/秒）。增大 → 全局更严苛。"))
    float R_base = 0.30f;

    UPROPERTY(EditAnywhere, Category="Detection Rates",
              meta=(ClampMin=0.01, ClampMax=1.0,
                    ToolTip="被发现度衰减速率（单位/秒）。增大 → 脱离视线后恢复更快。"))
    float R_recovery = 0.15f;

    // ── 距离参数 ─────────────────────────────────────────────────────
    UPROPERTY(EditAnywhere, Category="Distance",
              meta=(ClampMin=0.5, ClampMax=5.0, ToolTip="危险近距阈值（米）"))
    float D_proximity = 2.0f;

    UPROPERTY(EditAnywhere, Category="Distance",
              meta=(ClampMin=3.0, ClampMax=20.0, ToolTip="安全跟随区上界（米）"))
    float D_optimal_max = 8.0f;

    UPROPERTY(EditAnywhere, Category="Distance",
              meta=(ClampMin=10.0, ClampMax=40.0, ToolTip="目标最大感知距离（米）"))
    float D_max = 18.0f;

    UPROPERTY(EditAnywhere, Category="Distance",
              meta=(ClampMin=20.0, ClampMax=80.0, ToolTip="跟踪丢失距离（米）"))
    float D_lost = 35.0f;

    UPROPERTY(EditAnywhere, Category="Distance",
              meta=(ClampMin=5.0, ClampMax=30.0, ToolTip="任务成功时玩家须在此距离内（米）"))
    float D_observation_required = 20.0f;

    UPROPERTY(EditAnywhere, Category="Distance",
              meta=(ClampMin=1.0, ClampMax=8.0, ToolTip="近身暴露倍率（d < D_proximity 时的 F_distance 值）"))
    float K_proximity = 3.0f;

    // ── 视野锥参数 ───────────────────────────────────────────────────
    UPROPERTY(EditAnywhere, Category="Field of View",
              meta=(ClampMin=30.0, ClampMax=180.0, ToolTip="目标水平视锥角（全角，度）"))
    float Theta_fov = 90.0f;

    UPROPERTY(EditAnywhere, Category="Field of View",
              meta=(ClampMin=20.0, ClampMax=90.0, ToolTip="目标垂直视锥角（全角，度）"))
    float Theta_fov_vertical = 60.0f;

    // ── 移动方式因子 ─────────────────────────────────────────────────
    UPROPERTY(EditAnywhere, Category="Movement Modifiers")
    float M_idle   = 0.70f;
    UPROPERTY(EditAnywhere, Category="Movement Modifiers")
    float M_walk   = 1.00f;
    UPROPERTY(EditAnywhere, Category="Movement Modifiers")
    float M_run    = 1.80f;
    UPROPERTY(EditAnywhere, Category="Movement Modifiers")
    float M_crouch = 0.50f;
    UPROPERTY(EditAnywhere, Category="Movement Modifiers")
    float M_cover  = 0.20f;

    // ── 目标警觉倍率 ─────────────────────────────────────────────────
    UPROPERTY(EditAnywhere, Category="Alert Modifiers")
    float A_routine    = 1.00f;
    UPROPERTY(EditAnywhere, Category="Alert Modifiers")
    float A_suspicious = 1.50f;
    UPROPERTY(EditAnywhere, Category="Alert Modifiers")
    float A_searching  = 2.00f;
    UPROPERTY(EditAnywhere, Category="Alert Modifiers")
    float A_alert      = 2.50f;

    // ── 隐蔽点系数 ───────────────────────────────────────────────────
    UPROPERTY(EditAnywhere, Category="Cover",
              meta=(ClampMin=0.0, ClampMax=1.0, ToolTip="部分遮蔽 + 站立时的 F_cover 值"))
    float C_partial_stand = 0.80f;

    UPROPERTY(EditAnywhere, Category="Cover",
              meta=(ClampMin=0.05, ClampMax=1.0, ToolTip="进出隐蔽点的平滑过渡时间（秒）"))
    float CoverTransitionTime = 0.30f;

    // ── 人群参数 ─────────────────────────────────────────────────────
    UPROPERTY(EditAnywhere, Category="Crowd",
              meta=(ClampMin=0.0, ClampMax=1.0, ToolTip="满密度人群的最大遮蔽效果（0.7 = 降低 70% 检测速率）"))
    float K_crowd_max = 0.70f;

    UPROPERTY(EditAnywhere, Category="Crowd",
              meta=(ClampMin=0.0, ClampMax=0.5, ToolTip="人群因子下限（保留至少此比例的感知残余）"))
    float K_crowd_min = 0.30f;

    UPROPERTY(EditAnywhere, Category="Crowd",
              meta=(ClampMin=0.0, ClampMax=1.0, ToolTip="奔跑时人群遮蔽减弱程度（0.5 = 遮蔽效果减半）"))
    float CrowdRunPenalty = 0.50f;

    // ── 状态机阈值 ───────────────────────────────────────────────────
    UPROPERTY(EditAnywhere, Category="State Thresholds",
              meta=(ClampMin=0.1, ClampMax=0.5,
                    ToolTip="SAFE→CAUTION 上升阈值"))
    float Theta_caution = 0.30f;

    UPROPERTY(EditAnywhere, Category="State Thresholds",
              meta=(ClampMin=0.4, ClampMax=0.9,
                    ToolTip="CAUTION→DANGER 上升阈值"))
    float Theta_danger = 0.60f;

    UPROPERTY(EditAnywhere, Category="State Thresholds",
              meta=(ClampMin=0.0, ClampMax=0.1,
                    ToolTip="状态下降滞后量，防止阈值附近状态抖动"))
    float Theta_hysteresis = 0.05f;

    // ── LOST 状态 ────────────────────────────────────────────────────
    UPROPERTY(EditAnywhere, Category="Lost State",
              meta=(ClampMin=5.0, ClampMax=120.0,
                    ToolTip="LOST 状态宽限时间（秒）。减小 → 丢失目标后更快失败。"))
    float T_lost_grace = 30.0f;

    // ── 外围察觉 ─────────────────────────────────────────────────────
    UPROPERTY(EditAnywhere, Category="Peripheral Detection",
              meta=(ClampMin=0.0, ClampMax=0.5,
                    ToolTip="基础外围察觉概率（满足条件时每秒触发概率）"))
    float P_peripheral_base = 0.15f;

    UPROPERTY(EditAnywhere, Category="Peripheral Detection",
              meta=(ClampMin=0.0, ClampMax=0.3,
                    ToolTip="外围察觉触发时的即时被发现度增量"))
    float R_peripheral_burst = 0.15f;

    // ── 任务流程参数 ─────────────────────────────────────────────────
    UPROPERTY(EditAnywhere, Category="Mission Flow",
              meta=(ClampMin=0.5, ClampMax=5.0,
                    ToolTip="任务开始后的 Detection 豁免期（秒）"))
    float MissionStartGracePeriod = 2.0f;

    // ── 性能参数 ─────────────────────────────────────────────────────
    UPROPERTY(EditAnywhere, Category="Performance",
              meta=(ClampMin=0.05, ClampMax=0.5,
                    ToolTip="LOS 射线检测间隔（秒）。降低 → 精度更高但性能开销更大。"))
    float LOS_CheckInterval = 0.10f;

    UPROPERTY(EditAnywhere, Category="Performance",
              meta=(ClampMin=0.033, ClampMax=0.5,
                    ToolTip="单帧 DeltaTime 上限（秒）。防止卡顿帧导致 Detection 异常跳升。"))
    float MaxDetectionDeltaTime = 0.10f;
};
```

### 7.2 预设配置资产

| 资产名称 | 适用场景 | 主要参数差异 |
|---------|---------|-----------|
| `DA_Stealth_Day_Tutorial` | 第 1 章教程（日间） | `R_base = 0.15`，`T_lost_grace = 60s`，`D_lost = 50m`（更宽松，降低门槛） |
| `DA_Stealth_Day_Normal` | 主线标准日间章节 | 所有参数使用 7.1 默认值 |
| `DA_Stealth_Night_Normal` | 主线标准夜间章节 | `D_max = 12m`，`K_crowd_max = 0.40`，`R_recovery = 0.18`（夜晚视野短但恢复稍快） |
| `DA_Stealth_Dusk` | 黄昏过渡场景 | `D_max = 15m`，`K_crowd_max = 0.55` |
| `DA_Stealth_Day_Hard` | 高难度叙事章节 | `R_base = 0.45`，`A_alert = 3.0`，`T_lost_grace = 15s` |

### 7.3 参数调整影响速查表

| 想达到的效果 | 调整方向 |
|------------|---------|
| 整体更容易跟踪 | 降低 `R_base`，提高 `R_recovery`，增大 `T_lost_grace` |
| 整体更严苛 | 提高 `R_base`，降低 `T_lost_grace`，提高 `A_*` 系列 |
| 人群更有效（鼓励玩家利用人群） | 提高 `K_crowd_max`，降低 `K_crowd_min` |
| 掩体更强（奖励进入隐蔽点的玩家） | 降低 `C_partial_stand` |
| 夜晚更危险 | 降低 `D_max`，降低 `K_crowd_max` |
| 目标更难绕过 | 增大 `Theta_fov`，降低 `D_optimal_max` |

---

## 8. Acceptance Criteria（验收标准）

所有标注 `[AUTO]` 的标准需对应可自动化运行的单元/集成测试；标注 `[MANUAL]` 的需手动 QA 验证并存档截图。测试文件路径统一在各标准中指定。

---

### AC-01：距离感知因子（F_distance）公式正确性 `[AUTO]`

**测试文件：** `tests/unit/stealth-tracking/distance_factor_test.cpp`

使用默认配置（D_proximity=2m, D_optimal_max=8m, D_max=18m, K_proximity=3.0）：

| 测试用例 | 输入 d | 期望 F_distance | 容差 |
|---------|-------|---------------|------|
| 极近距离 | 0.5m | 3.0 | ±0.001 |
| 近距边界 | 2.0m | 3.0（或边界归一，见设计选择）| ±0.001 |
| 黄金区域中点 | 5.0m | 1.0 | ±0.001 |
| 安全区上界 | 8.0m | 1.0 | ±0.001 |
| 衰减区中点 | 13.0m | 0.5 | ±0.001 |
| 感知边界 | 18.0m | 0.0 | ±0.001 |
| 感知盲区 | 25.0m | 0.0 | ±0.001 |

---

### AC-02：视野锥判断（F_fov）正确性 `[AUTO]`

**测试文件：** `tests/unit/stealth-tracking/fov_check_test.cpp`

使用 `θ_fov = 90°`，`D_max = 18m`：

| 测试用例 | 输入 θ_actual | 输入 d | 期望 F_fov |
|---------|-------------|-------|-----------|
| 正前方 | 0° | 10m | 1 |
| 视锥边界内 | 44° | 10m | 1 |
| 视锥边界外 | 46° | 10m | 0 |
| 正后方 | 180° | 5m | 0 |
| FOV 内但超感知距离 | 20° | 20m | 0 |

---

### AC-03：状态机转换边界与滞后正确性 `[AUTO]`

**测试文件：** `tests/unit/stealth-tracking/state_machine_test.cpp`

使用默认阈值（θ_caution=0.30, θ_danger=0.60, θ_hyst=0.05）：

| 操作序列 | 期望 TrackingState |
|---------|-----------------|
| 初始化 | SAFE，D = 0.0 |
| D 升至 0.30 | CAUTION（触发 OnTrackingStateChanged） |
| D 降至 0.26（滞后区间内） | 仍为 CAUTION（不退回 SAFE） |
| D 降至 0.24 | SAFE |
| D 升至 0.60 | DANGER |
| D 降至 0.56（滞后区间内） | 仍为 DANGER |
| D 降至 0.54 | CAUTION |
| D 升至 1.00 | DETECTED，OnMissionFailed(REASON_DETECTED) 广播 |
| （重置后）Distance 设为 36m | LOST |
| LOST 后 LostTimer 模拟到 31s | OnMissionFailed(REASON_TARGET_LOST) 广播 |

---

### AC-04：DetectionDelta 计算值符合公式期望 `[AUTO]`

**测试文件：** `tests/unit/stealth-tracking/detection_rate_test.cpp`

固定因子，验证 `DetectionDelta_rise` 的计算值（使用默认 `R_base = 0.30`）：

| 场景 | F_distance | F_move | F_alert | F_cover | F_crowd | 期望 ΔD/s | 容差 |
|-----|-----------|-------|-------|-------|-------|---------|------|
| 标准跟踪（步行+日常）| 1.0 | 1.00 | 1.0 | 1.0 | 1.0 | **0.30** | ±0.01 |
| 奔跑+高度警觉+近身 | 3.0 | 1.80 | 2.5 | 1.0 | 1.0 | **4.05** | ±0.01 |
| 极密集人群+步行 | 1.0 | 1.00 | 1.0 | 1.0 | 0.30 | **0.09** | ±0.01 |
| 衰减路径（LOS 遮断）| — | — | — | — | — | **-0.15** | ±0.01 |

---

### AC-05：帧时间钳制防止卡顿帧暴击 `[AUTO]`

**测试文件：** `tests/unit/stealth-tracking/delta_clamp_test.cpp`

- 模拟卡顿帧 `RawDeltaTime = 1.0s`，`DetectionDelta_rise = 4.05/s`，D 初始 = 0.0
- **期望：** 实际 D 增量 = `4.05 × 0.10（钳制后）= 0.405`，而非 4.05
- **验证：** D 不会因单帧卡顿从 0.0 跳跃至 1.0

---

### AC-06：人群因子（F_crowd）公式正确性 `[AUTO]`

**测试文件：** `tests/unit/stealth-tracking/crowd_factor_test.cpp`

使用 `K_crowd_max = 0.70`，`K_crowd_min = 0.30`：

| ρ_crowd | MovementState | 期望 F_crowd_effective | 容差 |
|--------|--------------|----------------------|------|
| 0.0 | WALK | 1.0 | ±0.001 |
| 0.5 | WALK | 0.65 | ±0.001 |
| 1.0 | WALK | 0.30（下限） | ±0.001 |
| 1.0 | RUN（CrowdRunPenalty=0.5） | Lerp(0.30, 1.0, 0.5) = 0.65 | ±0.001 |

---

### AC-07：DetectionLevel 边界 Clamp 正确性 `[AUTO]`

**测试文件：** `tests/unit/stealth-tracking/clamp_test.cpp`

- D = 0.0 时施加衰减：D 保持 0.0（不变为负值）
- D = 0.99，单帧增量 0.50：D = 1.0（Clamp 生效），`DETECTED` 状态触发，`OnMissionFailed` 广播
- D = 1.0 时继续施加增量：D 保持 1.0，系统停止更新

---

### AC-08：LOST 状态计时器与恢复 `[AUTO]`

**测试文件：** `tests/unit/stealth-tracking/lost_timer_test.cpp`

- 将玩家坐标设为距目标 36m（> D_lost=35m）：`TrackingState = LOST`，`LostTimer = 0`
- 模拟经过 28 秒：任务未失败，`OnMissionFailed` 未广播
- 模拟经过 31 秒：`OnMissionFailed(REASON_TARGET_LOST)` 广播
- **恢复测试：** 在第 28 秒时将玩家移回 15m，`LostTimer` 归零，`TrackingState` 恢复为 SAFE

---

### AC-09：OnMissionSuccess 与 OnMissionFailed 正确触发 `[AUTO]`

**测试文件：** `tests/integration/stealth-tracking/mission_result_test.cpp`

| 前置状态 | 触发 OnNarrativeTriggerReached | 玩家距离 | 期望结果 |
|---------|------------------------------|---------|---------|
| SAFE | 触发 | 15m（≤ D_obs） | OnMissionSuccess 广播 |
| DANGER | 触发 | 10m（≤ D_obs） | OnMissionSuccess 广播 |
| LOST | 触发 | 40m | OnMissionFailed(REASON_NOT_AT_SCENE) 广播 |
| DETECTED | 触发 | 10m | 无任何新信号（系统已停止） |

---

### AC-10：SuspicionEvent 记录正确性 `[AUTO]`

**测试文件：** `tests/unit/stealth-tracking/suspicion_event_test.cpp`

- `SAFE → CAUTION` 转换时：`SuspicionEvents[]` 追加 `CAUTION_ENTER` 事件，字段 `Timestamp`/`DetectionLevel`/`Position`/`TargetAIState` 均非零/非空
- `CAUTION → DANGER` 转换时：`SuspicionEvents[]` 追加 `DANGER_ENTER` 事件
- `DANGER → CAUTION`（恢复）：**不产生**新的 SuspicionEvent
- 同一状态内 D 波动：**不产生**新的 SuspicionEvent

---

### AC-11：任务开始豁免期 `[AUTO]`

**测试文件：** `tests/unit/stealth-tracking/grace_period_test.cpp`

- 任务开始，玩家位于目标正面 1.0m（理论上 ΔD 极高）
- 豁免期（2.0s）内：D 强制为 0.0，`OnTrackingStateChanged` 未广播
- 豁免期结束后第一帧：D 按正常规则开始计算（ΔD > 0）

---

### AC-12：配置资产热切换 `[AUTO]`

**测试文件：** `tests/unit/stealth-tracking/config_asset_swap_test.cpp`

- 加载 `DA_Stealth_Day_Tutorial`：验证 `R_base = 0.15f`
- 加载 `DA_Stealth_Day_Normal`：验证 `R_base = 0.30f`
- 运行时切换配置资产：下一帧的 `DetectionDelta` 立即使用新 `R_base` 计算

---

### AC-13：视觉反馈与状态同步 `[MANUAL]`

**执行者：** UI 设计师 + 关卡设计师
**测试场景：** PIE 模式运行 `Map_Tutorial_Test`，跑完完整教程章节

| 检查项 | 期望行为 |
|-------|---------|
| HUD 仪表颜色 | SAFE=绿，CAUTION=黄，DANGER=红，LOST=蓝；颜色切换平滑无闪变 |
| 仪表实时同步 | 仪表显示值与 `DetectionLevel` 实际值误差 < 0.02 |
| CAUTION 入场音效 | 轻微心跳音效在 D = 0.30 时触发（±0.2 秒内） |
| DANGER 入场音效 | 紧张音乐层在 D = 0.60 时叠加（±0.2 秒内） |
| LOST 倒计时显示 | 倒计时从 30s 准确递减，无跳帧 |
| DETECTED 全屏反馈 | DETECTED 后 0.5 秒内全屏红色闪烁 + "被发现"字幕 |
| 隐蔽点进出平滑 | 进入 FULL_COVER 时仪表回落平滑（0.3s 过渡，无单帧突变） |

**证据要求：** 截图存档 `production/qa/evidence/stealth-tracking-ac13-[date].png`

---

### AC-14：全链路集成跟踪循环 `[MANUAL + AUTO]`

**自动化测试文件：** `tests/integration/stealth-tracking/full_tracking_loop_test.cpp`
**手动验证：** 由首席设计师在完整城市场景中实地跑完一次标准任务

**自动化场景：** 使用真实关卡（`Map_DistrictA_Day`）、真实 S02 AI（固定路线）、真实 S06 隐蔽点，玩家 Bot 按最优策略走完 200m 跟踪路线。

**期望：**
- 全程 D 不超过 0.95（最优策略下）
- `OnMissionSuccess()` 在 Bot 到达终点后广播
- `OnSuspicionEvent` 至少触发 1 次（路线含至少一个设计的紧张时刻）
- `OnTrackingStateChanged` 广播次数与关卡设计的预期紧张点数量一致

---

## 附录 A：信号接口声明（C++ 规格）

```cpp
// 枚举定义
UENUM(BlueprintType)
enum class ETrackingState : uint8
{
    SAFE        UMETA(DisplayName = "Safe"),
    CAUTION     UMETA(DisplayName = "Caution"),
    DANGER      UMETA(DisplayName = "Danger"),
    DETECTED    UMETA(DisplayName = "Detected"),
    LOST        UMETA(DisplayName = "Lost")
};

UENUM(BlueprintType)
enum class EMissionFailReason : uint8
{
    REASON_DETECTED       UMETA(DisplayName = "Detected by Target"),
    REASON_TARGET_LOST    UMETA(DisplayName = "Lost Target Timeout"),
    REASON_NOT_AT_SCENE   UMETA(DisplayName = "Not at Scene on Trigger")
};

// 事件数据结构体
USTRUCT(BlueprintType)
struct FSuspicionEventData
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) float          Timestamp;
    UPROPERTY(BlueprintReadOnly) ETrackingState FromState;
    UPROPERTY(BlueprintReadOnly) ETrackingState ToState;
    UPROPERTY(BlueprintReadOnly) float          DetectionAtEvent;
    UPROPERTY(BlueprintReadOnly) FVector        PlayerPositionAtEvent;
    UPROPERTY(BlueprintReadOnly) EAIState       TargetAIStateAtEvent;
};

// 动态多播委托声明
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDetectionLevelChanged, float, NewLevel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTrackingStateChanged,
                                              ETrackingState, OldState,
                                              ETrackingState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMissionFailed, EMissionFailReason, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMissionSuccess, FName, TriggerID, float, DetectionLevel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnNearDetection);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSuspicionEvent, FSuspicionEventData, EventData);
```

---

## 变更日志

| 日期 | 版本 | 作者 | 变更内容 |
|-----|------|------|---------|
| 2026-04-29 | v1.0 | 游戏系统设计师 | 初始版本，基于 game-concept.md v1.0 + systems-index.md v1.0 完整编写 |

---

*文档状态: Draft — 待 `/design-review design/gdd/stealth-tracking-system.md` 验证*
*下一步: 编写 S05 运行循环管理 GDD（依赖本系统的 OnMissionFailed / OnMissionSuccess 接口）*
