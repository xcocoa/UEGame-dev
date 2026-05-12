# S07 — 输入与相机系统 GDD (Input & Camera System)

*系统 ID*: S07
*层级*: Foundation
*文档版本*: v1.0
*创建时间*: 2026-04-29
*状态*: Draft
*引擎*: Unreal Engine 4.26.2 · C++ + Blueprint · 传统 UE4 Input System
*依据*: `design/gdd/game-concept.md` · `design/gdd/systems-index.md`
*关联文档*: `design/gdd/stealth-tracking-system.md`（S01，消费 PlayerWorldPosition + MovementState）
          `design/gdd/urban-environment-system.md`（S06，提供碰撞体与隐蔽点数据）

---

## 目录

1. [Overview（概述）](#1-overview)
2. [Player Fantasy（玩家幻想）](#2-player-fantasy)
3. [Detailed Rules（详细规则）](#3-detailed-rules)
4. [Formulas（公式）](#4-formulas)
5. [Edge Cases（边缘情况）](#5-edge-cases)
6. [Dependencies（依赖关系）](#6-dependencies)
7. [Tuning Knobs（调节旋钮）](#7-tuning-knobs)
8. [Acceptance Criteria（验收标准）](#8-acceptance-criteria)

---

## 1. Overview

S07 输入与相机系统是《观察者协议》中所有玩家操控的唯一入口。它处理键鼠和手柄（Xbox 样式）的输入映射，驱动玩家角色在五态移动状态机（IDLE → WALK → RUN → CROUCH → COVER）中切换，通过弹簧臂（Spring Arm）控制第三人称跟随相机的位置和视角，并处理紧急闪躲（Dodge）等快速反应操作。该系统是 Foundation 层的核心之一，**每帧向 S01（潜行跟踪系统）输出 `PlayerWorldPosition` 和 `MovementState` 两个关键接口**，S01 依赖这两个数据计算与目标的距离和被发现速率。MVP 范围支持键鼠与基础手柄操作，触屏支持明确推迟至移动端阶段。

---

## 2. Player Fantasy

> **"我是城市的幽灵——每一步都有目的，每一个转角都是决策。"**

### 2.1 操控透明感

玩家不应该感受到"在操控角色"，而应感受到"自己就是那个角色"。按键反馈应当即时、直觉化——蹲下时角色真的悄悄低下身子，贴墙时身体自然压入阴影，奔跑时镜头微微晃动传递紧迫感。操控系统必须足够"透明"，让玩家的注意力聚焦在目标的一举一动上，而不是在思考如何操作。

**设计测试**：新玩家 3 分钟内能否无需教程自然习得蹲伏-贴墙-闪躲的组合操作？如果需要超过 3 分钟查阅操作说明，操作设计不合格。

### 2.2 移动节奏的情绪传达

不同移动状态应传达截然不同的情绪压力：

| 移动状态 | 期望情绪 | 感官线索 |
|----------|----------|----------|
| WALK（跟随中） | 专注的平静，小心翼翼 | 相机平稳，脚步声轻 |
| RUN（追赶中） | 紧迫焦虑，孤注一掷 | FOV 轻微扩张，镜头轻微晃动 |
| CROUCH（潜伏中） | 屏息凝神，高度警觉 | 相机压低，视角略宽 |
| COVER（贴墙中） | 短暂安全，心跳缓降 | 相机贴近墙面，身体语言收缩 |

### 2.3 相机是观察工具

玩家不仅用相机看路，更用相机**侦查目标动向**。相机设计应当支持玩家在不暴露自身的前提下观察更宽的视野范围，"回望"功能应成为老练玩家的重要战术工具。

### 反面设计警示（不应出现）

- ❌ 「按了蹲伏键半秒后才有反应」—— 状态切换延迟 ≤ 1 帧（0.016s @ 60FPS）
- ❌ 「相机被墙角卡住，视野一片黑」—— 弹簧臂碰撞检测必须优先保证相机不穿模
- ❌ 「跑步和走路手感相同，没有重量差异」—— 加速度曲线和 FOV 变化必须传达速度差异
- ❌ 「贴墙时角色滑动方向莫名其妙」—— Cover 状态的横向滑动必须始终沿墙面方向，不偏移

---

## 3. Detailed Rules

### 3.1 输入设备与映射系统

**实现方式**：使用 UE4 传统 Input System（Project Settings → Input 中定义 Axis Mapping 和 Action Mapping）。
MVP 阶段不引入 Enhanced Input 插件（该插件在 UE4.26 中为实验性，稳定性风险高于收益）。
待项目迁移至 UE5 时再规划 Enhanced Input 升级路径。

#### 3.1.1 Axis Mapping（模拟输入——持续值）

| 映射名称 | 键鼠绑定 | 手柄绑定 | 输出范围 | 用途 |
|----------|----------|----------|----------|------|
| `MoveForward` | W → +1.0 / S → -1.0 | 左摇杆上→+1.0 / 下→-1.0 | [-1.0, 1.0] | 前后移动 |
| `MoveRight` | D → +1.0 / A → -1.0 | 左摇杆右→+1.0 / 左→-1.0 | [-1.0, 1.0] | 左右移动 |
| `CameraYaw` | 鼠标 X 轴 | 右摇杆左右 | 无限制（每帧增量） | 相机左右旋转 |
| `CameraPitch` | 鼠标 Y 轴 | 右摇杆上下 | 无限制（每帧增量） | 相机上下旋转 |

**手柄摇杆灵敏度配置**：
- 摇杆最大角速度 `Gamepad_CameraYawRate`：默认 120°/s（水平）
- 摇杆最大仰俯速度 `Gamepad_CameraPitchRate`：默认 60°/s（垂直）
- 死区（Dead Zone）：左摇杆 0.20，右摇杆 0.15（详见第 4.8 节公式）

#### 3.1.2 Action Mapping（数字输入——触发事件）

| 映射名称 | 键鼠绑定 | 手柄绑定 | 触发方式 | 用途 |
|----------|----------|----------|----------|------|
| `Sprint` | Left Shift | L3（左摇杆按下） | 持续按住 | 切换 RUN 状态（松开回 WALK） |
| `Crouch` | C | B 键 | 按下切换（Toggle） | WALK ↔ CROUCH 切换 |
| `CoverAttach` | E | Y 键 | 按下 | 附着/离开隐蔽点 |
| `Dodge` | Space | A 键 | 按下（有冷却） | 紧急闪躲 |
| `LookBehind` | Left Alt | RB（右肩键） | 持续按住 | 临时向后旋转相机 180° |
| `Interact` | F | X 键 | 按下 | 预留：MVP 阶段无实际功能 |

> **注意**：`Sprint` 在 CROUCH 和 COVER 状态下被系统忽略（见 3.2 节状态机约束）。

#### 3.1.3 输入优先级

输入按以下优先级处理，高优先级覆盖低优先级：

```
优先级 1（最高）：UI 模式屏蔽
  当 S08 报告 UI_OPEN 时，所有移动/相机 Axis 输入清零
  Action 输入中仅保留 UI 导航相关（由 S08 处理，S07 不处理）

优先级 2：过渡动画锁定
  贴墙附着过渡动画（0.3s）期间：移动 Axis 输入暂时锁定
  闪躲动画（0.4s）期间：移动 Axis 输入暂时锁定

优先级 3：正常游戏输入
  全部 Axis 和 Action 输入正常处理
```

---

### 3.2 玩家移动状态机

S07 维护一个 `EMovementState` 枚举，共五种状态。这个枚举值**由 S07 独家拥有和修改**，每帧暴露给 S01 读取。

```
IDLE   — 静止站立，无移动输入
WALK   — 正常步行跟随目标
RUN    — 奔跑追赶（有被发现风险）
CROUCH — 蹲伏移动，降低声音和视觉特征
COVER  — 贴墙附着，最大限度隐蔽
```

#### 3.2.1 状态转换图

```
┌────────────────────────────────────────────────────────────────┐
│                       移动状态转换图                              │
│                                                                │
│                     ┌──────────────┐                           │
│                     │     IDLE     │                           │
│                     └──────┬───────┘                           │
│               有方向输入 ↓  ↑ 输入归零 ≥ 0.1s                   │
│                     ┌──────┴───────┐                           │
│         ┌──────────►│     WALK     │◄─────────────┐            │
│         │ 松开 Sprint└──────┬───────┘ 离开隐蔽区域  │            │
│         │                  │  ↑                   │            │
│         │       持续按Sprint │  │ 按 Crouch Toggle  │            │
│         │                  ↓  │                   │            │
│         │           ┌──────┴───────┐              │            │
│         └───────────│     RUN      │              │            │
│                     └─────────────┘              │            │
│                                                  │            │
│         ┌──────────────────────────────────────────────────┐  │
│         │                  CROUCH ↔ WALK                    │  │
│         │    按 Crouch Toggle: WALK→CROUCH / CROUCH→WALK    │  │
│         └──────────────────────────────────────────────────┘  │
│                                                                │
│         ┌──────────────────────────────────────────────────┐  │
│         │              COVER（贴墙附着）                       │  │
│         │ 进入条件: 按 CoverAttach 且距隐蔽点 ≤ CoverSnapDist  │  │
│         │ 离开条件: 按 CoverAttach 再次 / 向远离墙方向移动       │  │
│         │ 可从 WALK 或 CROUCH 进入                             │  │
│         │ 不可从 RUN 直接进入（必须先减速至 WALK）              │  │
│         └──────────────────────────────────────────────────┘  │
│                                                                │
│  DODGE（闪躲）= 非独立状态，为 WALK/CROUCH 的临时过渡动作       │
│  持续 0.4s，结束后回到触发前的状态                               │
└────────────────────────────────────────────────────────────────┘
```

#### 3.2.2 状态转换详细规则

| 当前状态 | 触发条件 | 目标状态 | 备注 |
|----------|----------|----------|------|
| IDLE | 任意方向输入 | WALK | 立即切换 |
| WALK | 输入归零持续 ≥ 0.1s | IDLE | 短暂零输入不切换（防止跳帧抖动） |
| WALK | 持续按住 Sprint + 方向输入 | RUN | 需两者同时满足 |
| RUN | 松开 Sprint | WALK | 立即切换 |
| RUN | 输入归零 | WALK（再 → IDLE） | 先回 WALK，惯性消失后 → IDLE |
| WALK | 按 Crouch Toggle | CROUCH | 立即切换 |
| CROUCH | 按 Crouch Toggle | WALK | 立即切换 |
| WALK / CROUCH | 按 CoverAttach 且在 CoverSnapDist 内 | COVER | 触发附着动画（0.3s） |
| COVER | 按 CoverAttach / 向离墙方向推摇杆 | WALK | 立即切换 |
| RUN | 按 CoverAttach | — | **忽略**：必须先减速至 WALK |
| CROUCH | 按 Sprint | — | **忽略**：蹲伏状态不能疾跑 |
| COVER | 按 Sprint | — | **忽略**：贴墙状态不能疾跑 |
| WALK / CROUCH | 按 Dodge（冷却结束后） | → 闪躲后回原状态 | Dodge 不改变 MovementState |
| COVER | 按 Dodge | WALK | Dodge 键在 COVER 状态下等同于 CoverAttach（离开掩体） |

**重要约束**：
- `RUN → COVER` 路径被阻断，防止玩家冲刺时意外附着到隐蔽点
- `CROUCH` 和 `COVER` 状态下 Sprint 输入被吃掉（不排队，不延迟生效）
- Dodge 不是独立的 `MovementState` 枚举值，但会临时锁定输入并播放动画

---

### 3.3 移动物理参数

玩家角色使用 UE4 内置的 `UCharacterMovementComponent`，通过配置以下参数实现不同状态的手感差异：

| 移动状态 | 目标速度 | 加速度 | 减速度 | 转向速率 |
|----------|----------|--------|--------|----------|
| IDLE | 0 cm/s | — | `Decel_brake` | — |
| WALK | `V_walk` = 220 cm/s | `Acc_walk` = 600 cm/s² | `Decel_walk` = 900 cm/s² | 540°/s |
| RUN | `V_run` = 480 cm/s | `Acc_run` = 800 cm/s² | `Decel_run` = 1200 cm/s² | 360°/s（更难急转弯） |
| CROUCH | `V_crouch` = 140 cm/s | `Acc_crouch` = 400 cm/s² | `Decel_crouch` = 600 cm/s² | 720°/s（蹲伏时更灵活） |
| COVER | `V_cover` = 100 cm/s（仅横向） | `Acc_cover` = 300 cm/s² | `Decel_cover` = 800 cm/s² | N/A（方向由墙面锁定） |

**COVER 状态横向移动约束**：
- 移动方向被锁定为隐蔽点的切线方向（沿墙面滑动）
- 垂直墙面方向的输入被忽略（防止玩家在贴墙时"推入"墙内）
- 横向边界由隐蔽点 `Actor` 的碰撞体决定，到达端点时自动停止

---

### 3.4 隐蔽点附着系统（Cover Attachment）

隐蔽点数据来自 S06（`GetNearestCandidateCoverPoint` 接口），S07 全权负责附着逻辑。

#### 3.4.1 附着流程

```
1. 每帧轮询: S06.GetNearestCandidateCoverPoint(PlayerPos, MaxDistance=75cm)
   → 若返回非空: 在 HUD 显示附着提示图标（S08 负责渲染，S07 传递信号）
   → 若返回空: 不显示提示

2. 玩家按下 CoverAttach:
   a. 若当前状态 == COVER: 离开隐蔽点 → 状态切换至 WALK（见 3.2 节）
   b. 若当前状态 IN {WALK, CROUCH} 且最近隐蔽点非空:
      i.  锁定移动输入
      ii. 播放附着过渡动画（CoverTransitionTime = 0.3s）
          - 角色世界位置向 SnapTarget 线性插值（见 4.6 节公式）
          - SnapTarget = CoverPoint.WorldPosition + CoverPoint.CoverNormal × CapsuleRadius
      iii. 过渡完成: MovementState = COVER
           S01 此期间持续使用进入前一帧的遮蔽状态（防止过渡中被意外检测，见 EC-04）
   c. 若当前状态 == RUN: 忽略输入，不执行任何操作

3. 附着后每帧:
   a. 调用 S06.GetNearestCandidateCoverPoint，确认当前隐蔽点仍为 OCCUPIED 状态
   b. 向 S01 的查询接口暴露 MovementState = COVER（F_move = 0.2）
   c. 横向移动输入沿墙面切线方向驱动角色（见 3.3 节约束）
```

#### 3.4.2 离开隐蔽点的条件（任意一条满足即触发）

1. 玩家再次按下 `CoverAttach` 键
2. 玩家向远离墙面方向推摇杆（`MoveForward < -0.5` 或与 `CoverNormal` 方向一致的输入）
3. 隐蔽点状态变为 INVALID（由 S06 通知）
4. S08 报告 UI 关闭（从对话界面返回游戏后，保留附着状态；见 EC-05）

---

### 3.5 紧急闪躲系统（Emergency Dodge）

闪躲是专为「差点被发现」时刻设计的快速反应操作，让玩家能在 0.4 秒内脱出视线范围。

#### 3.5.1 闪躲规则

| 规则项 | 说明 |
|--------|------|
| **可用状态** | WALK、CROUCH |
| **不可用状态** | RUN（已在逃跑中）、COVER（等同于退出 COVER） |
| **闪躲距离** | 150 cm（`DodgeDistance`） |
| **闪躲时长** | 0.4s（`DodgeDuration`）|
| **恢复时长** | 0.3s（`DodgeRecovery`，角色从闪躲落地动作到可接收输入） |
| **冷却时间** | 1.5s（`DodgeCooldown`），计时从闪躲开始时起算 |
| **连续闪躲** | 不允许（冷却未结束前按键无效，不排队） |
| **闪躲方向** | 有方向输入时：Normalize(InputVector)；无方向输入时：-PlayerForwardVector（原地向后闪） |
| **物理行为** | 使用 `UCharacterMovementComponent::Launch()` 实现，受到墙体碰撞约束 |
| **碰壁处理** | 闪躲被墙体截断时，角色停在墙面处，冷却照常计算 |

#### 3.5.2 闪躲期间对 S01 的影响

闪躲本身不改变 `MovementState`（保持 WALK 或 CROUCH），因此 F_move 不变。
但闪躲的 150 cm 快速位移可能瞬间改变 `PlayerWorldPosition`，使玩家脱出 S01 的 FOV 锥体或进入遮挡区域，从而快速降低被发现度。这是闪躲的**核心战术价值**。

---

### 3.6 第三人称相机系统

相机系统由 `USpringArmComponent`（弹簧臂）+ `UCameraComponent` 组成，挂载于玩家角色的骨骼 Socket。

#### 3.6.1 相机基础参数

| 参数 | 默认值 | 说明 |
|------|--------|------|
| 弹簧臂长度 | 300 cm | 相机到角色的距离（基础值） |
| 肩部偏移 | 右偏 40 cm（`CameraShoulderOffset`） | 第三人称右肩视角偏移 |
| 高度偏移（WALK/RUN） | +80 cm（`CameraHeightStand`） | 相机相对角色根部的垂直偏移 |
| 高度偏移（CROUCH） | +50 cm（`CameraHeightCrouch`） | 蹲伏时相机适度降低 |
| 高度偏移（COVER） | +40 cm（`CameraHeightCover`） | 贴墙时相机贴近墙面视角 |
| Pitch 上限 | +45°（`CameraPitchMax`） | 不能向上仰视超过 45° |
| Pitch 下限 | -30°（`CameraPitchMin`） | 不能向下俯视超过 30° |
| 弹簧臂碰撞 | 启用 | 遇到墙体时自动缩短弹簧臂长度 |
| 最小弹簧臂长度 | 50 cm（`CameraMinArmLength`） | 相机不进入角色模型内部 |

#### 3.6.2 相机旋转模式

**手动旋转**（主模式）：
- 键鼠：鼠标 X/Y 直接控制相机 Yaw/Pitch，无加速度插值（即时响应）
- 手柄：右摇杆控制，速率由 `Gamepad_CameraYawRate` 和 `Gamepad_CameraPitchRate` 决定

**自动回正**（辅助模式）：
- 玩家停止相机输入超过 `T_autoReturn` 秒后，相机 Yaw 缓慢向玩家朝向方向回正
- 回正速率 `CameraAutoReturnSpeed`（默认 90°/s），使用 Lerp 平滑插值
- 若玩家有方向输入但无相机输入，回正正常进行（帮助玩家聚焦前方目标）
- 若玩家同时有相机输入，回正暂停

**回望（Look Behind）**：
- 持续按住 `LookBehind` 键：相机 Yaw 立即补偿 180°（相机朝向玩家背后）
- 使用 Lerp 在 `LookBehindTransitionTime`（默认 0.2s）内完成翻转
- 期间移动输入正常生效（玩家可在回望时继续移动，视角与移动方向脱耦）
- 松开 `LookBehind`：以相同速度回到正常朝向

#### 3.6.3 FOV（视野角）动态变化

```
IDLE / WALK / CROUCH / COVER → FOV_normal = 80°
RUN                          → FOV_run    = 90°

切换时使用 Lerp 平滑插值，速率 = FOV_LerpSpeed（默认 4.0/s）
```

FOV 扩张在 RUN 状态下传达速度感，同时为玩家追赶目标时提供略宽的视野。

---

### 3.7 UI 输入模式屏蔽

S08（UI/HUD 系统）通过以下 Delegate 通知 S07：

```cpp
// S08 广播，S07 订阅
DECLARE_MULTICAST_DELEGATE_OneParam(FOnUIStateChanged, bool /*bIsOpen*/);
```

当 `bIsOpen == true` 时，S07 的输入处理规则：

| 输入类型 | 屏蔽行为 |
|----------|----------|
| MoveForward / MoveRight | 归零（角色静止） |
| CameraYaw / CameraPitch | 归零（相机锁定） |
| Sprint / Crouch / CoverAttach | 忽略 |
| Dodge | 忽略 |
| LookBehind | 忽略 |
| Interact | 忽略（由 S08 自行处理确认操作） |

**UI 关闭时的状态恢复**：
- 玩家角色维持 UI 打开前的 `MovementState`（例如在 COVER 状态下进入对话，对话结束后仍在 COVER）
- 不会因为 UI 期间无输入而自动回 IDLE

---

### 3.8 S01 数据接口（核心输出合同）

这是 S07 最关键的职责之一。S01 每帧需要两个数据：

#### 接口定义（C++ — 实现于 `APlayerCharacterController`）

```cpp
// ─────────────────────────────────────────────────────────────────
// S07 → S01  核心数据接口
// 实现类: APlayerCharacterController（或 APlayerCharacter）
// S01 每帧轮询此接口
// ─────────────────────────────────────────────────────────────────

/** 获取玩家角色当前世界坐标（胸部骨骼位置，用于 S01 视线射线终点） */
UFUNCTION(BlueprintCallable, Category="S07|StealthInterface")
FVector GetPlayerWorldPosition() const;

/**
 * 获取玩家角色当前世界坐标（根部位置，用于 S01 距离计算）
 * 注意: S01 的距离计算使用根部坐标（地面位置），而视线检测使用胸部坐标
 * 两者分开暴露，S01 根据用途选择
 */
UFUNCTION(BlueprintCallable, Category="S07|StealthInterface")
FVector GetPlayerRootPosition() const;

/** 获取玩家当前移动状态（S01 用于查表得到 F_move 因子） */
UFUNCTION(BlueprintCallable, Category="S07|StealthInterface")
EMovementState GetMovementState() const;

// ── 变化事件（Delegate，S01 订阅以避免每帧查询 MovementState） ────

/** MovementState 发生变化时广播（旧状态 → 新状态） */
DECLARE_MULTICAST_DELEGATE_TwoParams(
    FOnMovementStateChanged,
    EMovementState /*OldState*/,
    EMovementState /*NewState*/
);
FOnMovementStateChanged OnMovementStateChanged;
```

#### MovementState → F_move 映射（引用 S01 GDD Section 4.5）

| EMovementState 枚举值 | F_move（S01 查表） | 对被发现度的影响 |
|-----------------------|-------------------|-----------------|
| `MS_IDLE` | 0.7 | 低于步行 —— 静止降低视觉特征 |
| `MS_WALK` | 1.0（基准） | 标准跟随风险 |
| `MS_RUN` | 1.8 | 奔跑大幅增加被发现风险 |
| `MS_CROUCH` | 0.5 | 蹲伏显著降低被发现风险 |
| `MS_COVER` | 0.2 | 贴墙时接近静止的被发现倍率 |

---

## 4. Formulas

### 4.1 移动速度插值

玩家角色速度使用 `UCharacterMovementComponent` 内置的加速/减速机制，等效数学模型如下：

```
CurrentSpeed(t + Δt) = CurrentSpeed(t) + Acc × Δt × Sign(TargetSpeed - CurrentSpeed(t))

当 |CurrentSpeed(t) - TargetSpeed| < Acc × Δt 时: CurrentSpeed = TargetSpeed
```

**变量定义：**

| 变量 | 类型 | 单位 | 默认值 | 说明 |
|------|------|------|--------|------|
| `CurrentSpeed` | float | cm/s | 0 | 当前帧速度标量 |
| `TargetSpeed` | float | cm/s | 按状态查表 | 目标移动速度 |
| `Acc` | float | cm/s² | 按状态查表 | 加速/减速度（方向由符号决定） |
| `Δt` | float | s | DeltaTime | 帧间时间 |

**示例**（WALK → RUN 加速过程，`Acc_run = 800 cm/s²`）：

```
t=0: CurrentSpeed=220, TargetSpeed=480, 差值=260
t=0.1s: CurrentSpeed = 220 + 800 × 0.1 = 300 cm/s
t=0.2s: CurrentSpeed = 300 + 800 × 0.1 = 380 cm/s
t=0.325s: CurrentSpeed = 480 cm/s（到达目标速度）
```

→ **WALK → RUN 加速时间约 0.33 秒**，符合有轻微惯性感但不迟钝的手感目标。

---

### 4.2 弹簧臂长度（相机距离）

弹簧臂长度由基础值和障碍物碰撞收缩两部分组成：

```
TargetArmLength = Base_ArmLength(MovementState) - ObstacleRetraction

CurrentArmLength(t + Δt) =
  若 TargetArmLength < CurrentArmLength:
    max(CurrentArmLength - RetractSpeed × Δt, TargetArmLength)   // 快速收缩（遇障碍）
  若 TargetArmLength > CurrentArmLength:
    min(CurrentArmLength + ExtendSpeed × Δt,  TargetArmLength)   // 慢速伸展（障碍消失）
```

**变量定义：**

| 变量 | 单位 | 默认值 | 说明 |
|------|------|--------|------|
| `Base_ArmLength` (IDLE/WALK/RUN) | cm | 300 | 站立状态基础弹簧臂长度 |
| `Base_ArmLength` (CROUCH) | cm | 260 | 蹲伏时相机略近，视角更聚焦 |
| `Base_ArmLength` (COVER) | cm | 220 | 贴墙时相机更近，贴近掩体感 |
| `ObstacleRetraction` | cm | UE4 内置弹簧臂碰撞自动处理 | 遇到碰撞体时的收缩量 |
| `CameraMinArmLength` | cm | 50 | 最小弹簧臂长度（防止相机穿模） |
| `RetractSpeed` | cm/s | 600 | 遇障碍时的收缩速度（快）|
| `ExtendSpeed` | cm/s | 200 | 障碍消失后的伸展速度（慢）|

**设计意图**：快速收缩、慢速伸展的非对称策略确保相机遇到墙时立即收近（不穿模），而障碍消失后缓慢伸展（避免相机突然弹出的突兀感）。

---

### 4.3 相机高度偏移（按状态平滑切换）

```
TargetHeightOffset = 
  若 MovementState IN {MS_IDLE, MS_WALK, MS_RUN}: H_stand = 80 cm
  若 MovementState == MS_CROUCH:                  H_crouch = 50 cm
  若 MovementState == MS_COVER:                   H_cover  = 40 cm

CurrentHeightOffset(t + Δt) = Lerp(CurrentHeightOffset(t), TargetHeightOffset, CameraHeightLerpSpeed × Δt)
```

**变量定义：**

| 变量 | 单位 | 默认值 | 说明 |
|------|------|--------|------|
| `H_stand` | cm | 80 | 站立/行走状态相机高度偏移 |
| `H_crouch` | cm | 50 | 蹲伏状态相机高度偏移 |
| `H_cover` | cm | 40 | 贴墙状态相机高度偏移 |
| `CameraHeightLerpSpeed` | 1/s | 5.0 | 高度切换插值速率（0.2s 完成 95% 的切换） |

---

### 4.4 FOV 动态变化

```
TargetFOV =
  若 MovementState == MS_RUN:   FOV_run    = 90°
  其他所有状态:                  FOV_normal = 80°

CurrentFOV(t + Δt) = Lerp(CurrentFOV(t), TargetFOV, FOV_LerpSpeed × Δt)
```

**变量定义：**

| 变量 | 单位 | 默认值 | 说明 |
|------|------|--------|------|
| `FOV_normal` | ° | 80 | 标准游戏 FOV |
| `FOV_run` | ° | 90 | 奔跑时 FOV 扩张（视野增宽，传达速度感） |
| `FOV_LerpSpeed` | 1/s | 4.0 | FOV 插值速率（约 0.25s 完成 63% 过渡） |

**示例计算**（RUN → WALK FOV 回落，每帧 Δt = 0.016s）：

```
t=0: FOV=90°, Target=80°, LerpSpeed=4.0
t=0.016: FOV = 90 + (80-90) × 4.0 × 0.016 = 90 - 0.64 = 89.36°
t=0.25s: FOV ≈ 90 × e^(-4×0.25) + 80×(1-e^(-1)) ≈ 83.7°
t=0.50s: FOV ≈ 80.7°（基本回到正常）
```

---

### 4.5 相机自动回正（Auto-Return）

```
若 TimeSinceLastCameraInput > T_autoReturn:
  DeltaYaw = ShortestAngle(CurrentCameraYaw, PlayerForwardYaw)
  CurrentCameraYaw += DeltaYaw × CameraAutoReturnSpeed × Δt × AutoReturnWeight

AutoReturnWeight = Clamp((TimeSinceLastCameraInput - T_autoReturn) / T_autoReturn_FadeIn, 0.0, 1.0)
// 淡入权重：超过 T_autoReturn 之后逐渐增强，防止回正太突兀
```

**变量定义：**

| 变量 | 单位 | 默认值 | 说明 |
|------|------|--------|------|
| `T_autoReturn` | s | 2.0 | 停止相机输入多少秒后开始回正 |
| `T_autoReturn_FadeIn` | s | 1.5 | 回正权重淡入时长（平滑启动回正） |
| `CameraAutoReturnSpeed` | °/s | 90 | 自动回正角速度上限 |

---

### 4.6 隐蔽点附着插值（Cover Snap）

```
SnapTarget = CoverPoint.WorldPosition + CoverPoint.CoverNormal × PlayerCapsuleRadius

// 附着过渡期间（CoverTransitionTime = 0.3s）每帧更新：
LerpAlpha = Clamp(ElapsedTransitionTime / CoverTransitionTime, 0.0, 1.0)
PlayerLocation = Lerp(SnapStartLocation, SnapTarget, LerpAlpha)

// 过渡完成（LerpAlpha = 1.0）: MovementState 设为 COVER
```

**变量定义：**

| 变量 | 单位 | 默认值 | 说明 |
|------|------|--------|------|
| `CoverPoint.WorldPosition` | cm | — | 隐蔽点 Actor 的世界坐标（来自 S06） |
| `CoverPoint.CoverNormal` | 向量 | — | 隐蔽点法线（垂直于遮蔽物表面，指向外） |
| `PlayerCapsuleRadius` | cm | 34 | 玩家胶囊碰撞体半径（与 S06 NavMesh 代理一致） |
| `CoverTransitionTime` | s | 0.3 | 附着过渡动画时长 |
| `SnapStartLocation` | cm | — | 开始附着时玩家所在位置（快照值） |

---

### 4.7 闪躲位移

```
DodgeDirection =
  若 |InputVector| > 0.1: Normalize(InputVector)
  否则:                   -Normalize(PlayerForwardVector)   // 无输入时向后闪

DodgeImpulse = DodgeDirection × DodgeSpeed

DodgeSpeed = DodgeDistance / DodgeDuration = 150 cm / 0.4 s = 375 cm/s

// 通过 UCharacterMovementComponent::Launch(FVector LaunchVelocity, ...) 实现
// 物理引擎处理碰撞截断
```

**变量定义：**

| 变量 | 单位 | 默认值 | 说明 |
|------|------|--------|------|
| `DodgeDistance` | cm | 150 | 闪躲水平位移距离 |
| `DodgeDuration` | s | 0.4 | 闪躲动作持续时长 |
| `DodgeRecovery` | s | 0.3 | 闪躲结束后到接受输入的恢复时长 |
| `DodgeCooldown` | s | 1.5 | 闪躲冷却时间（从闪躲开始计算） |
| `DodgeSpeed` | cm/s | 375 | 计算值（DodgeDistance / DodgeDuration） |

---

### 4.8 手柄摇杆死区处理

```
// 先计算摇杆幅度，再应用死区映射（Radial Dead Zone）
RawMagnitude = sqrt(RawX² + RawY²)

若 RawMagnitude < Deadzone:
  MappedX = 0
  MappedY = 0
否则:
  // 死区外线性重映射到 [0, 1]，保持方向
  Scale = (RawMagnitude - Deadzone) / (1.0 - Deadzone)
  Scale = Clamp(Scale, 0.0, 1.0)
  MappedX = (RawX / RawMagnitude) × Scale
  MappedY = (RawY / RawMagnitude) × Scale
```

**变量定义：**

| 变量 | 默认值 | 说明 |
|------|--------|------|
| `Deadzone_Move`（左摇杆） | 0.20 | 移动摇杆死区（较大，防止不必要的微小移动） |
| `Deadzone_Camera`（右摇杆） | 0.15 | 相机摇杆死区（稍小，更精准）|

**示例计算**（左摇杆 RawX=0.30, RawY=0.10，Deadzone=0.20）：

```
RawMagnitude = sqrt(0.09 + 0.01) = 0.316
RawMagnitude(0.316) > Deadzone(0.20)
Scale = (0.316 - 0.20) / (1.0 - 0.20) = 0.116 / 0.80 = 0.145
MappedX = (0.30 / 0.316) × 0.145 = 0.137
MappedY = (0.10 / 0.316) × 0.145 = 0.046
```

→ 小幅度斜向输入会被映射为较小的值，不会产生意外的对角线移动。

---

## 5. Edge Cases

### EC-01：从 RUN 状态直接按 CoverAttach 键

**场景：** 玩家正在奔跑追赶目标，慌乱中按下 CoverAttach 键。

**处理：**
- CoverAttach 输入在 RUN 状态下**完全忽略**，不执行任何操作，不排队。
- 设计意图：防止玩家在冲刺中意外附着到路边的随机隐蔽点，打断追赶节奏。
- 玩家必须先松开 Sprint 键回到 WALK 状态，才能执行 Cover 附着。
- HUD 提示：若玩家在 RUN 状态下进入隐蔽点检测范围，不显示附着提示图标（避免误导）。

---

### EC-02：附着过渡动画进行中（0.3s）目标角色突然转向

**场景：** 玩家开始执行 Cover Snap 动画，0.1s 后目标角色突然转身。

**处理：**
- 过渡动画期间 S07 **冻结**向 S01 的 `MovementState` 上报值，保持过渡开始前一帧的状态。
- `PlayerWorldPosition` 仍然每帧更新（位置插值正在进行，S01 的距离计算正常）。
- 设计意图：防止玩家在动画过渡中被误判为「已安全进入 COVER」。过渡动画完成后才正式切换 MovementState 为 COVER。
- 与 S01 GDD EC-02 一致：「进入隐蔽点的中间帧」使用进入动作开始前一帧的遮挡状态。

---

### EC-03：相机弹簧臂在极窄空间（如小巷）被双侧墙体夹住

**场景：** 玩家进入宽度约 150cm 的小巷，墙体从两侧同时压缩弹簧臂。

**处理：**
- 弹簧臂长度被压缩至 `CameraMinArmLength`（50cm），相机贴近玩家肩后。
- 若 50cm 弹簧臂仍然穿模：相机强制移至玩家正上方（高度 100cm）鸟瞰俯视。
- 俯视覆盖规则：`if ArmLengthAfterCollision < CameraMinArmLength → SetCameraTopDown()`
- 退出小巷后，以 `ExtendSpeed`（200cm/s）平滑恢复正常弹簧臂长度。
- 不锁定视角旋转（玩家仍可旋转相机查看小巷内情况）。

---

### EC-04：UI 打开时玩家正处于 RUN 状态

**场景：** 叙事触发点激活，S08 打开对话界面，此时玩家正在奔跑。

**处理：**
- S08 广播 `OnUIStateChanged(true)` → S07 立即将 `MoveForward`、`MoveRight` 输入归零。
- 角色以 `Decel_run`（1200 cm/s²）减速至 0（不会瞬间停止，保留自然减速感）。
- MovementState 变化路径：RUN → WALK（松开 Sprint）→ IDLE（速度归零后）。
- 减速完成后 MovementState = IDLE，在对话期间保持 IDLE。
- 对话结束（UI 关闭）：MovementState 仍为 IDLE，等待玩家新输入。

---

### EC-05：对话 UI 打开时玩家正在 COVER 状态

**场景：** 玩家贴墙等待，叙事触发点激活对话界面。

**处理：**
- 所有移动输入被屏蔽，角色**保持 COVER 状态**（不退出隐蔽点）。
- 对话结束后：MovementState 仍为 COVER，角色仍贴在隐蔽点上。
- 设计意图：玩家在对话后仍处于安全状态，不会因 UI 打开而意外暴露。

---

### EC-06：同一位置存在多个候选隐蔽点重叠

**场景：** 路边有一个 `WALL_CORNER` 和一个 `LARGE_OBJECT`，两者的 InteriorRadius 区域重叠，玩家同时在两者范围内。

**处理：**
- S07 调用 `S06.GetNearestCandidateCoverPoint(PlayerPos, 75cm)`，S06 内部已根据 `CoverScore` 排序，返回最优的单个隐蔽点。
- S07 只处理这一个返回结果，不处理多重附着逻辑。
- HUD 提示图标只显示一个（指向最优隐蔽点的方向）。

---

### EC-07：闪躲时飞出任务边界

**场景：** 玩家在边界附近执行闪躲，惯性将其推出 S06 的 `MISSION_BOUNDARY` 触发器范围。

**处理：**
- S06 正常检测边界越界并广播 `OnPlayerExitMissionBoundary`。
- S07 不介入越界判定（这是 S06 和 S05 的职责）。
- 闪躲动画进行中，S07 不强制取消闪躲或传送玩家。
- 效果：玩家越界 → S06 触发 3 秒计时 → 若玩家未在 3 秒内回到边界内 → 任务失败（S05 处理）。
- 玩家可用闪躲后的 0.3s 恢复时间立即跑回边界。

---

### EC-08：闪躲冷却未结束时连续按键

**场景：** 玩家在危机中连续按 Dodge 键，第一次闪躲后立即再按。

**处理：**
- 冷却期间（1.5s）内的 Dodge 输入**不排队**——松开后再按也不会触发。
- HUD 应显示 Dodge 冷却进度条（S08 负责显示，S07 提供 `DodgeCooldownRemaining` 数值）。
- 设计意图：闪躲是紧急工具，不是连续能力。无排队防止玩家「提前按」而在错误时机闪躲。

---

### EC-09：手柄右摇杆在 Look Behind 时的输入优先级

**场景：** 玩家持续按住 RB（Look Behind）的同时还在拨动右摇杆（Camera 输入）。

**处理：**
- LookBehind 优先级高于手动相机旋转——相机目标 Yaw 固定为 `PlayerForwardYaw + 180°`。
- 摇杆输入被忽略，不叠加到回望角度上。
- 设计意图：Look Behind 是快速侦查工具，不应在回望过程中被意外旋转打乱视角。
- 松开 RB 后，相机从回望角度 Lerp 回到正常朝向，此时恢复摇杆相机控制。

---

### EC-10：COVER 横向滑动到隐蔽点边缘

**场景：** 玩家在 COVER 状态下持续向右滑动，到达隐蔽点边缘（如墙角末端）。

**处理：**
- 隐蔽点碰撞体边缘由 S06 定义（WALL_CORNER 等的几何体）。
- 角色到达物理碰撞边界时自然停止（`UCharacterMovementComponent` 碰撞处理）。
- 角色不会"绕过"墙角进入无遮挡区域并保持 COVER 状态。
- 若玩家推杆超出边界：速度归零，`MovementState` 保持 COVER，玩家可选择按 CoverAttach 主动离开。
- 不自动切换回 WALK（防止玩家在紧张时刻意外暴露）。

---

### EC-11：快速连续切换 Crouch（Toggle 抖动）

**场景：** 玩家快速多次按 C 键（Crouch Toggle），每帧切换 WALK ↔ CROUCH。

**处理：**
- Crouch Toggle 添加 `CrouchToggleCooldown`（默认 0.15s）最小间隔，防止在极短时间内来回切换。
- 0.15s 内的第二次按键被忽略（不排队）。
- 设计意图：防止手柄 B 键意外触发或键盘连击导致的状态抖动，对 S01 的 F_move 读数也更稳定。

---

### EC-12：游戏开始时 PlayerWorldPosition 的初始值

**场景：** 关卡 `BeginPlay` 时，S01 在 S07 初始化完成前尝试读取 `PlayerWorldPosition`。

**处理：**
- `GetPlayerWorldPosition()` 在 `BeginPlay` 的第一帧返回 `ACharacter::GetActorLocation()`（即出生点位置），始终有效，不返回零向量。
- `GetMovementState()` 在初始化完成前返回 `MS_IDLE`（默认值）。
- S07 无需特殊初始化顺序保护，因为 `ACharacter` 的位置在 `BeginPlay` 时即已有效。

---

## 6. Dependencies

### 6.1 S07 的上游依赖（S07 从其他系统读取）

| 来源系统 | 数据/接口 | 使用时机 | 缺失时的退化行为 |
|----------|-----------|----------|-----------------|
| **S06 城市环境系统** | `GetNearestCandidateCoverPoint(PlayerPos, 75cm)` | 每帧轮询（玩家移动时） | 隐蔽点附着功能失效；Cover 状态无法进入；系统降级但可运行 |
| **S06 城市环境系统** | 物理碰撞体（世界场景几何体） | UE4 `UCharacterMovementComponent` 自动使用 | 无碰撞则角色穿越墙体（无法正常运行） |
| **S08 UI/HUD 系统** | `FOnUIStateChanged` Delegate（`bIsOpen`） | S08 广播时响应 | UI 打开时输入无法屏蔽，玩家可在对话中移动（功能降级） |

> **注意**：S07 是 Foundation 层，不依赖任何 Core 层及以上系统。
> 对 S06 的依赖为查询接口（只读），S07 不持有 S06 内部状态的引用，无循环依赖风险。

### 6.2 S07 的下游输出（其他系统从 S07 读取）

| 目标系统 | 输出数据/接口 | 调用方式 | 数据重要性 |
|----------|---------------|----------|------------|
| **S01 潜行跟踪系统** | `GetPlayerWorldPosition()` | 每帧轮询 | **关键**：S01 距离计算和视线检测均依赖此值 |
| **S01 潜行跟踪系统** | `GetMovementState()` | 每帧轮询（或订阅 `OnMovementStateChanged`） | **关键**：S01 的 F_move 因子直接查表此枚举 |
| **S01 潜行跟踪系统** | `GetPlayerRootPosition()` | 每帧轮询（距离计算用根部坐标） | 关键 |
| **S08 UI/HUD 系统** | 输入事件（UI 导航方向键/确认键） | S08 订阅 UE4 Input Component 事件 | 中等（UI 导航功能） |
| **S09 音频系统** | `OnMovementStateChanged` Delegate | S09 订阅 | 中等：S09 据此切换脚步音效层 |

### 6.3 S07 数据所有权声明

**S07 独家拥有（有权修改）的数据字段：**

| 数据字段 | 类型 | 说明 |
|----------|------|------|
| `PlayerWorldPosition` | `FVector` | 玩家角色根部/胸部世界坐标（每帧更新） |
| `PlayerVelocity` | `FVector` | 玩家当前移动速度向量（每帧更新） |
| `CameraTransform` | `FTransform` | 当前相机位置和朝向（每帧更新） |
| `InputMapping{}` | 配置结构体 | 当前平台的输入绑定配置（会话开始时初始化） |
| `MovementState` | `EMovementState` | 玩家移动状态枚举（状态机维护） |
| `DodgeCooldownRemaining` | `float` | 闪躲剩余冷却时间，0 = 可用（秒） |

**其他系统对上述字段只有只读权限。**

### 6.4 完整接口合同（C++ 头文件级别定义）

```cpp
// =============================================================
// File: Source/ObserverProtocol/Systems/S07_InputCameraSystem.h
// Class: APlayerCharacterController （或 APlayerCharacter）
// S07 对外暴露的完整接口 —— S01 强依赖此接口
// =============================================================

UENUM(BlueprintType)
enum class EMovementState : uint8
{
    MS_IDLE   UMETA(DisplayName = "Idle"),
    MS_WALK   UMETA(DisplayName = "Walk"),
    MS_RUN    UMETA(DisplayName = "Run"),
    MS_CROUCH UMETA(DisplayName = "Crouch"),
    MS_COVER  UMETA(DisplayName = "Cover")
};

// ── S01 核心查询接口 ─────────────────────────────────────────

/** 玩家角色根部世界坐标（用于 S01 距离计算） */
UFUNCTION(BlueprintCallable, Category="S07|StealthInterface")
FVector GetPlayerRootPosition() const;

/** 玩家角色胸部世界坐标（用于 S01 视线射线终点） */
UFUNCTION(BlueprintCallable, Category="S07|StealthInterface")
FVector GetPlayerChestPosition() const;

/** 玩家当前移动状态（S01 查 F_move 因子） */
UFUNCTION(BlueprintCallable, Category="S07|StealthInterface")
EMovementState GetMovementState() const;

/** MovementState 变化事件（订阅此事件可替代每帧查询 GetMovementState） */
DECLARE_MULTICAST_DELEGATE_TwoParams(
    FOnMovementStateChanged,
    EMovementState /*OldState*/,
    EMovementState /*NewState*/
);
FOnMovementStateChanged OnMovementStateChanged;

// ── S08 UI 状态查询（S07 订阅此事件） ──────────────────────

/** S08 广播：UI 打开/关闭状态变化（S07 用于屏蔽输入） */
// 此 Delegate 定义在 S08 中，S07 订阅
// FOnUIStateChanged OnUIStateChanged;  → 声明于 S08

// ── S09 音频触发 ─────────────────────────────────────────────

/** 闪躲动作触发事件（S09 订阅以播放闪躲音效） */
DECLARE_MULTICAST_DELEGATE(FOnDodgeTriggered);
FOnDodgeTriggered OnDodgeTriggered;

// ── HUD 辅助数据 ─────────────────────────────────────────────

/** 闪躲冷却剩余时间（秒），0 = 可用。S08 用于显示冷却进度条 */
UFUNCTION(BlueprintCallable, Category="S07|HUDData")
float GetDodgeCooldownRemaining() const;

/** 是否有候选隐蔽点（S08 用于显示附着提示 UI） */
UFUNCTION(BlueprintCallable, Category="S07|HUDData")
bool HasCandidateCoverPoint() const;
```

---

## 7. Tuning Knobs

所有可调参数封装在一个 UE4 **DataAsset**（`UInputCameraConfig`）中，挂载于 `APlayerCharacterController` 的 `Config` 属性。绝对禁止在 C++ 或 Blueprint 中硬编码这些数值。

### 7.1 DataAsset 结构定义

```cpp
UCLASS(BlueprintType)
class UInputCameraConfig : public UDataAsset
{
    GENERATED_BODY()
public:

    // ═══════════════════════════════════════════════
    // 移动速度参数
    // ═══════════════════════════════════════════════

    UPROPERTY(EditAnywhere, Category="Movement|Speed",
              meta=(ClampMin=100, ClampMax=400, ToolTip="正常步行速度 (cm/s)"))
    float V_walk = 220.0f;

    UPROPERTY(EditAnywhere, Category="Movement|Speed",
              meta=(ClampMin=300, ClampMax=700, ToolTip="奔跑速度 (cm/s)"))
    float V_run = 480.0f;

    UPROPERTY(EditAnywhere, Category="Movement|Speed",
              meta=(ClampMin=80, ClampMax=250, ToolTip="蹲伏移动速度 (cm/s)"))
    float V_crouch = 140.0f;

    UPROPERTY(EditAnywhere, Category="Movement|Speed",
              meta=(ClampMin=50, ClampMax=200, ToolTip="贴墙横向滑动速度 (cm/s)"))
    float V_cover = 100.0f;

    // ═══════════════════════════════════════════════
    // 移动加速度参数
    // ═══════════════════════════════════════════════

    UPROPERTY(EditAnywhere, Category="Movement|Acceleration",
              meta=(ClampMin=200, ClampMax=2000, ToolTip="步行加速度 (cm/s²)"))
    float Acc_walk = 600.0f;

    UPROPERTY(EditAnywhere, Category="Movement|Acceleration",
              meta=(ClampMin=400, ClampMax=2000, ToolTip="奔跑加速度 (cm/s²)"))
    float Acc_run = 800.0f;

    UPROPERTY(EditAnywhere, Category="Movement|Acceleration",
              meta=(ClampMin=200, ClampMax=1500, ToolTip="蹲伏加速度 (cm/s²)"))
    float Acc_crouch = 400.0f;

    UPROPERTY(EditAnywhere, Category="Movement|Acceleration",
              meta=(ClampMin=300, ClampMax=3000, ToolTip="制动减速度 (cm/s²)"))
    float Decel_brake = 1200.0f;

    // ═══════════════════════════════════════════════
    // 状态切换保护
    // ═══════════════════════════════════════════════

    UPROPERTY(EditAnywhere, Category="Movement|Guards",
              meta=(ClampMin=0.05, ClampMax=0.5, ToolTip="WALK→IDLE 零输入持续时间 (秒)"))
    float IdleInputDelay = 0.1f;

    UPROPERTY(EditAnywhere, Category="Movement|Guards",
              meta=(ClampMin=0.05, ClampMax=0.5, ToolTip="蹲伏 Toggle 最小间隔 (秒)"))
    float CrouchToggleCooldown = 0.15f;

    // ═══════════════════════════════════════════════
    // 隐蔽点附着参数
    // ═══════════════════════════════════════════════

    UPROPERTY(EditAnywhere, Category="Cover",
              meta=(ClampMin=30, ClampMax=150, ToolTip="触发 Cover 附着的检测半径 (cm)，应与 S06 InteriorRadius 一致"))
    float CoverSnapDistance = 75.0f;

    UPROPERTY(EditAnywhere, Category="Cover",
              meta=(ClampMin=0.1, ClampMax=0.8, ToolTip="附着过渡动画时长 (秒)"))
    float CoverTransitionTime = 0.3f;

    // ═══════════════════════════════════════════════
    // 闪躲参数
    // ═══════════════════════════════════════════════

    UPROPERTY(EditAnywhere, Category="Dodge",
              meta=(ClampMin=50, ClampMax=300, ToolTip="闪躲水平位移距离 (cm)"))
    float DodgeDistance = 150.0f;

    UPROPERTY(EditAnywhere, Category="Dodge",
              meta=(ClampMin=0.2, ClampMax=0.8, ToolTip="闪躲动作持续时长 (秒)"))
    float DodgeDuration = 0.4f;

    UPROPERTY(EditAnywhere, Category="Dodge",
              meta=(ClampMin=0.1, ClampMax=0.5, ToolTip="闪躲后恢复时长 (秒)"))
    float DodgeRecovery = 0.3f;

    UPROPERTY(EditAnywhere, Category="Dodge",
              meta=(ClampMin=0.5, ClampMax=5.0, ToolTip="闪躲冷却时间 (秒)"))
    float DodgeCooldown = 1.5f;

    // ═══════════════════════════════════════════════
    // 相机参数
    // ═══════════════════════════════════════════════

    UPROPERTY(EditAnywhere, Category="Camera|SpringArm",
              meta=(ClampMin=150, ClampMax=500, ToolTip="站立时弹簧臂基础长度 (cm)"))
    float ArmLength_Stand = 300.0f;

    UPROPERTY(EditAnywhere, Category="Camera|SpringArm",
              meta=(ClampMin=120, ClampMax=400, ToolTip="蹲伏时弹簧臂基础长度 (cm)"))
    float ArmLength_Crouch = 260.0f;

    UPROPERTY(EditAnywhere, Category="Camera|SpringArm",
              meta=(ClampMin=100, ClampMax=350, ToolTip="贴墙时弹簧臂基础长度 (cm)"))
    float ArmLength_Cover = 220.0f;

    UPROPERTY(EditAnywhere, Category="Camera|SpringArm",
              meta=(ClampMin=20, ClampMax=100, ToolTip="弹簧臂最小长度（防穿模）(cm)"))
    float CameraMinArmLength = 50.0f;

    UPROPERTY(EditAnywhere, Category="Camera|SpringArm",
              meta=(ClampMin=200, ClampMax=2000, ToolTip="相机遇障碍时收缩速度 (cm/s)"))
    float CameraRetractSpeed = 600.0f;

    UPROPERTY(EditAnywhere, Category="Camera|SpringArm",
              meta=(ClampMin=50, ClampMax=600, ToolTip="障碍消失后相机伸展速度 (cm/s)"))
    float CameraExtendSpeed = 200.0f;

    UPROPERTY(EditAnywhere, Category="Camera|Height",
              meta=(ClampMin=40, ClampMax=120, ToolTip="站立时相机高度偏移 (cm)"))
    float CameraHeightStand = 80.0f;

    UPROPERTY(EditAnywhere, Category="Camera|Height",
              meta=(ClampMin=20, ClampMax=80, ToolTip="蹲伏时相机高度偏移 (cm)"))
    float CameraHeightCrouch = 50.0f;

    UPROPERTY(EditAnywhere, Category="Camera|Height",
              meta=(ClampMin=10, ClampMax=70, ToolTip="贴墙时相机高度偏移 (cm)"))
    float CameraHeightCover = 40.0f;

    UPROPERTY(EditAnywhere, Category="Camera|Height",
              meta=(ClampMin=1.0, ClampMax=20.0, ToolTip="相机高度切换插值速率"))
    float CameraHeightLerpSpeed = 5.0f;

    UPROPERTY(EditAnywhere, Category="Camera|Rotation",
              meta=(ClampMin=1, ClampMax=60, ToolTip="相机 Pitch 上限（仰视最大角度）(度)"))
    float CameraPitchMax = 45.0f;

    UPROPERTY(EditAnywhere, Category="Camera|Rotation",
              meta=(ClampMin=1, ClampMax=60, ToolTip="相机 Pitch 下限（俯视最大角度，正数）(度)"))
    float CameraPitchMin = 30.0f;

    UPROPERTY(EditAnywhere, Category="Camera|Rotation",
              meta=(ClampMin=30, ClampMax=300, ToolTip="手柄相机水平旋转最大角速度 (度/s)"))
    float Gamepad_CameraYawRate = 120.0f;

    UPROPERTY(EditAnywhere, Category="Camera|Rotation",
              meta=(ClampMin=20, ClampMax=150, ToolTip="手柄相机垂直旋转最大角速度 (度/s)"))
    float Gamepad_CameraPitchRate = 60.0f;

    // ═══════════════════════════════════════════════
    // 相机自动回正参数
    // ═══════════════════════════════════════════════

    UPROPERTY(EditAnywhere, Category="Camera|AutoReturn",
              meta=(ClampMin=0.5, ClampMax=10.0, ToolTip="停止相机输入多少秒后开始回正 (秒)"))
    float T_autoReturn = 2.0f;

    UPROPERTY(EditAnywhere, Category="Camera|AutoReturn",
              meta=(ClampMin=0.5, ClampMax=5.0, ToolTip="自动回正启动的淡入时长 (秒)"))
    float T_autoReturn_FadeIn = 1.5f;

    UPROPERTY(EditAnywhere, Category="Camera|AutoReturn",
              meta=(ClampMin=30, ClampMax=360, ToolTip="自动回正角速度 (度/s)"))
    float CameraAutoReturnSpeed = 90.0f;

    // ═══════════════════════════════════════════════
    // 回望参数
    // ═══════════════════════════════════════════════

    UPROPERTY(EditAnywhere, Category="Camera|LookBehind",
              meta=(ClampMin=0.05, ClampMax=0.5, ToolTip="回望相机翻转时长 (秒)"))
    float LookBehindTransitionTime = 0.2f;

    // ═══════════════════════════════════════════════
    // FOV 参数
    // ═══════════════════════════════════════════════

    UPROPERTY(EditAnywhere, Category="Camera|FOV",
              meta=(ClampMin=60, ClampMax=100, ToolTip="标准游戏 FOV (度)"))
    float FOV_normal = 80.0f;

    UPROPERTY(EditAnywhere, Category="Camera|FOV",
              meta=(ClampMin=70, ClampMax=120, ToolTip="奔跑时 FOV (度)"))
    float FOV_run = 90.0f;

    UPROPERTY(EditAnywhere, Category="Camera|FOV",
              meta=(ClampMin=1.0, ClampMax=15.0, ToolTip="FOV 切换插值速率"))
    float FOV_LerpSpeed = 4.0f;

    // ═══════════════════════════════════════════════
    // 手柄死区参数
    // ═══════════════════════════════════════════════

    UPROPERTY(EditAnywhere, Category="Input|Gamepad",
              meta=(ClampMin=0.05, ClampMax=0.40, ToolTip="左摇杆（移动）死区"))
    float Deadzone_Move = 0.20f;

    UPROPERTY(EditAnywhere, Category="Input|Gamepad",
              meta=(ClampMin=0.05, ClampMax=0.35, ToolTip="右摇杆（相机）死区"))
    float Deadzone_Camera = 0.15f;

    // ═══════════════════════════════════════════════
    // 肩部偏移（右肩视角）
    // ═══════════════════════════════════════════════

    UPROPERTY(EditAnywhere, Category="Camera|Offset",
              meta=(ClampMin=0, ClampMax=80, ToolTip="第三人称右肩偏移量 (cm)"))
    float CameraShoulderOffset = 40.0f;
};
```

### 7.2 调节效果一览

| 参数组 | 调高会发生什么 | 调低会发生什么 | 推荐调节时机 |
|--------|---------------|---------------|-------------|
| `V_run` / `V_walk` | 玩家移动更快，追踪目标更容易但 F_move 惩罚时间更长 | 移动慢，节奏沉重 | 难度曲线调节 |
| `DodgeCooldown` | 闪躲资源更稀缺，策略性提高 | 闪躲变为无限资源，降低风险 | 难度平衡 |
| `DodgeDistance` | 瞬间脱出 FOV 范围的成功率更高 | 闪躲可能不足以打破 LOS | 难度平衡 |
| `T_autoReturn` | 相机更久不回正，需要玩家更主动控制 | 相机自动对准前方，操控简单但失去侦查自由 | 手感调节 |
| `CoverTransitionTime` | 附着更慢，过渡中被检测的风险窗口更长 | 附着太快，视觉上突兀 | 节奏调节 |
| `CameraAutoReturnSpeed` | 自动回正越快越强制，减少玩家相机自由度 | 回正非常缓慢，几乎感知不到 | 舒适度调节 |
| `Deadzone_Move` | 更大死区，轻微触碰摇杆不会移动（防止漂移） | 死区太小，手柄漂移导致意外移动 | 手柄校准 |

---

## 8. Acceptance Criteria

所有测试在 UE4.26.2 PIE（Play-In-Editor）模式下执行。标注 `[AUTO]` 为自动化测试；`[MANUAL]` 为手动 QA 验证。

---

### AC-01：MovementState 状态机转换正确性 `[AUTO]`

**文件：** `tests/unit/input/movement_state_machine_test.cpp`

| 测试用例 | 前置条件 | 操作 | 期望 MovementState | 容差 |
|----------|----------|------|-------------------|------|
| 初始状态 | 游戏启动 | — | MS_IDLE | — |
| IDLE → WALK | MS_IDLE | 按住 W | MS_WALK | ≤1 帧延迟 |
| WALK → IDLE | MS_WALK | 松开 W（等待 0.15s） | MS_IDLE | 0.05s |
| WALK 短暂松键不 → IDLE | MS_WALK | 松开 W（等待 0.08s）再按 | MS_WALK（保持） | — |
| WALK → RUN | MS_WALK | 按住 W + Shift | MS_RUN | ≤1 帧 |
| RUN → WALK | MS_RUN | 松开 Shift | MS_WALK | ≤1 帧 |
| WALK → CROUCH | MS_WALK | 按 C（Toggle） | MS_CROUCH | ≤1 帧 |
| CROUCH → WALK | MS_CROUCH | 按 C（Toggle） | MS_WALK | ≤1 帧 |
| Sprint 在 CROUCH 中被忽略 | MS_CROUCH | 按住 Shift | MS_CROUCH（不变） | — |
| RUN → COVER 被阻断 | MS_RUN，玩家在隐蔽点 75cm 内 | 按 E | MS_RUN（不变） | — |

---

### AC-02：PlayerWorldPosition 精度与实时性 `[AUTO]`

**文件：** `tests/unit/input/player_position_accuracy_test.cpp`

| 测试用例 | 操作 | 期望结果 | 容差 |
|----------|------|----------|------|
| 静止时位置稳定性 | 角色静止 10 帧 | `GetPlayerRootPosition()` 变化 < 0.1 cm | ±0.1 cm |
| 移动后位置正确 | 角色向 +X 方向移动 220 cm/s，持续 1s | `GetPlayerRootPosition().X` 增加约 220 cm | ±5 cm |
| 胸部位置高于根部 | 任意状态 | `GetPlayerChestPosition().Z > GetPlayerRootPosition().Z` | — |
| 胸部高度（站立） | MS_WALK | `ChestPos.Z - RootPos.Z ≈ 120 cm`（胸口高度） | ±10 cm |
| 胸部高度（蹲伏） | MS_CROUCH | `ChestPos.Z - RootPos.Z ≈ 80 cm` | ±10 cm |

---

### AC-03：隐蔽点附着与离开行为 `[MANUAL]`

**验收者：** 关卡设计师 + 程序员
**测试场景：** PIE 模式，`Map_CoverTest`（包含 WALL_CORNER 和 LOW_WALL 各一个）

| 检查项 | 期望行为 |
|--------|----------|
| 接近隐蔽点时 HUD 提示出现 | 距离 ≤ 75cm 时，HUD 显示附着提示图标 |
| 按 E 后角色附着动画 | 角色平滑移动至隐蔽点（0.3s 内完成） |
| 附着完成后 MovementState | `GetMovementState()` 返回 `MS_COVER` |
| Cover 状态横向滑动 | 按 A/D 键，角色只沿墙面滑动，不穿墙 |
| 按 E 离开隐蔽点 | MovementState 切换回 MS_WALK |
| 离开时 HUD 提示消失 | 离开后若超出 75cm，附着提示不再显示 |

**证据要求：** 截图存档至 `production/qa/evidence/input-camera-ac03-[date].png`

---

### AC-04：闪躲冷却逻辑 `[AUTO]`

**文件：** `tests/unit/input/dodge_cooldown_test.cpp`

| 测试用例 | 操作 | 期望结果 |
|----------|------|----------|
| 初始可闪躲 | 游戏启动 | `GetDodgeCooldownRemaining() == 0.0f` |
| 闪躲后冷却生效 | 按 Space 触发闪躲 | `GetDodgeCooldownRemaining() ≈ 1.5f`（冷却开始） |
| 冷却期间再次闪躲无效 | 冷却中按 Space | `OnDodgeTriggered` 不广播 |
| 冷却结束后可再次闪躲 | 等待 1.5s | `GetDodgeCooldownRemaining() == 0.0f`，按 Space 可触发 |
| RUN 状态不可闪躲 | MS_RUN + 按 Space | `OnDodgeTriggered` 不广播，状态不变 |

---

### AC-05：UI 打开时输入屏蔽 `[AUTO]`

**文件：** `tests/integration/input/ui_input_blocking_test.cpp`

| 测试用例 | 前置条件 | 操作 | 期望结果 |
|----------|----------|------|----------|
| 移动输入屏蔽 | UI_OPEN = true | 持续输入 W | 角色位置不变 |
| 相机输入屏蔽 | UI_OPEN = true | 鼠标移动 200px | CameraYaw 不变 |
| 闪躲屏蔽 | UI_OPEN = true | 按 Space | `OnDodgeTriggered` 不广播 |
| UI 关闭后恢复 | UI_OPEN → false | 按 W | 角色正常移动 |
| COVER 状态在 UI 关闭后保持 | UI_OPEN = true 时 MS_COVER | UI 关闭 | MovementState 仍为 MS_COVER |

---

### AC-06：手柄死区正确处理 `[AUTO]`

**文件：** `tests/unit/input/gamepad_deadzone_test.cpp`

| 测试用例 | 原始摇杆输入 | 期望映射输出 | 容差 |
|----------|-------------|-------------|------|
| 左摇杆死区内 | X=0.15, Y=0.10 | MappedX=0, MappedY=0 | ±0.001 |
| 左摇杆刚超过死区 | X=0.21, Y=0.0 | MappedX > 0（正数小值） | — |
| 左摇杆满偏 | X=1.0, Y=0.0 | MappedX ≈ 1.0 | ±0.01 |
| 右摇杆死区内 | X=0.12, Y=0.08 | MappedX=0, MappedY=0 | ±0.001 |
| 方向保持（不缩短）| X=0.50, Y=0.50 | MappedX ≈ MappedY（对角方向一致） | ±0.02 |

---

### AC-07：MovementState 到 F_move 的接口一致性 `[AUTO]`

**文件：** `tests/integration/input/movement_state_s01_interface_test.cpp`

此测试验证 S07 向 S01 输出的 MovementState 枚举值与 S01 GDD 中 F_move 查表的映射完全一致：

| MovementState | S07 输出枚举值 | S01 查表期望 F_move |
|---------------|---------------|--------------------|
| MS_IDLE | 0 | 0.7 |
| MS_WALK | 1 | 1.0 |
| MS_RUN | 2 | 1.8 |
| MS_CROUCH | 3 | 0.5 |
| MS_COVER | 4 | 0.2 |

**验收条件**：调用 `S01.GetMovementModifier(S07.GetMovementState())` 的返回值与上表匹配，容差 ±0.001。

---

### AC-08：FOV 在 RUN 状态下正确扩张 `[MANUAL]`

**测试场景：** PIE 模式，角色从 WALK → RUN，观察视野变化

| 检查项 | 期望行为 |
|--------|----------|
| WALK 状态 FOV | 控制台命令 `ShowFlag.FOV` 验证 = 80° (±2°) |
| RUN 状态 FOV | FOV = 90° (±2°) |
| 切换过渡 | FOV 变化过程平滑（无瞬间跳变），约 0.25s 完成 50% 过渡 |
| 回到 WALK 后 FOV | 恢复至 80° (±2°)，过渡平滑 |

**证据要求：** 截图存档至 `production/qa/evidence/input-camera-ac08-[date].png`

---

### AC-09：相机弹簧臂碰撞不穿模 `[MANUAL]`

**测试场景：** 玩家角色背靠建筑墙壁站立，相机侧在墙内

| 检查项 | 期望行为 |
|--------|----------|
| 弹簧臂收缩 | 相机自动收近，不穿透墙体 |
| 最小弹簧臂保护 | 相机始终在玩家角色前方（不进入模型内部） |
| 狭窄空间（150cm 小巷） | 相机进入俯视模式，无穿模现象 |
| 障碍消失后恢复 | 弹簧臂缓慢伸展（≥1s 恢复至完整长度），无突然弹出 |

**证据要求：** 截图（包含小巷测试场景）存档至 `production/qa/evidence/input-camera-ac09-[date].png`

---

### AC-10：`OnMovementStateChanged` 事件完整性 `[AUTO]`

**文件：** `tests/unit/input/movement_state_event_test.cpp`

- 每次 MovementState 发生有效转换时，`OnMovementStateChanged` 必须广播一次
- 同一状态内重复调用不广播（无"噪音"事件）
- 事件负载中的 `OldState` ≠ `NewState`（不发送无意义转换）
- 模拟所有合法转换路径（共 10 对），验证广播次数 = 10

---

### AC-11：回望（Look Behind）相机行为 `[MANUAL]`

**测试场景：** PIE 模式，玩家向前方走，按住 Left Alt

| 检查项 | 期望行为 |
|--------|----------|
| 按下 LookBehind | 相机在 ≤0.2s 内翻转 180°，朝向玩家背后 |
| LookBehind 期间移动 | 角色仍可正常向前移动（视角与移动方向脱耦） |
| 松开 LookBehind | 相机以相同速率平滑回到正常朝向 |
| COVER 状态下 LookBehind | 功能正常生效（贴墙时仍可回望） |

---

### AC-12：闪躲位移距离正确 `[AUTO]`

**文件：** `tests/unit/input/dodge_displacement_test.cpp`

| 测试用例 | 前置条件 | 操作 | 期望结果 | 容差 |
|----------|----------|------|----------|------|
| 前向闪躲 | MS_WALK，输入 W | 按 Space | 沿 +X 方向移动约 150 cm | ±20 cm（碰撞允许） |
| 无输入后退闪躲 | MS_WALK，无移动输入 | 按 Space | 向 -PlayerForward 方向移动约 150 cm | ±20 cm |
| 蹲伏状态闪躲 | MS_CROUCH | 按 Space | 正常闪躲，移动约 150 cm | ±20 cm |
| 碰壁截断闪躲 | MS_WALK，正对墙壁 50cm | 按 Space | 角色在墙面处停止，冷却照常计时 | — |

---

*文档版本: v1.0*
*状态: Draft*
*下一步: 运行 `/design-review design/gdd/input-camera-system.md` 进行设计评审*
*关联文档:*
  *- `design/gdd/stealth-tracking-system.md` (S01 — 消费 PlayerWorldPosition、MovementState)*
  *- `design/gdd/urban-environment-system.md` (S06 — 提供碰撞体、GetNearestCandidateCoverPoint 接口)*
  *- `design/gdd/systems-index.md` (S07 条目)*
