# Sprint 1: Foundation 骨架搭建

## Sprint 信息
- **周期**: D1 ~ D10 (2 周，10 个工作日)
- **目标**: 完成 ObserverCore 共享框架全部 5 个 Story，并搭建 SaveSystem、RunLoop、InputCamera 三大模块骨架，使 Sprint 2 可在此基础上并行推进各系统核心逻辑
- **容量**: 10 工作日 x 6 小时 = 60 小时
- **缓冲**: 0.5 天 (3 小时) 用于意外阻塞或 Code Review

---

## Story Backlog

### Must Have (关键路径 -- 9.5 天)

| # | Story | Epic | Priority | Effort | 计划日 | Status |
|---|-------|------|----------|--------|--------|--------|
| 1 | S-001: 创建 ObserverCore 模块 | E-001 | P0 | XS (0.5d) | D1 AM | Ready |
| 2 | S-002: 定义共享枚举 | E-001 | P0 | S (1d) | D1 PM ~ D2 AM | Ready |
| 3 | S-003: 定义共享结构体 | E-001 | P0 | M (2d) | D2 PM ~ D4 AM | Ready |
| 4 | S-004: 定义共享 Delegate | E-001 | P0 | S (1d) | D4 PM ~ D5 AM | Ready |
| 5 | S-006: SaveSystem 模块骨架 | E-002 | P0 | S (1d) | D5 PM ~ D6 AM | Ready |
| 6 | S-011: RunLoop 模块骨架 | E-003 | P0 | S (1d) | D6 PM ~ D7 AM | Ready |
| 7 | S-017: InputCamera 模块骨架 | E-009 | P0 | S (1d) | D7 PM ~ D8 AM | Ready |
| 8 | S-005: UObserverGameInstance | E-001 | P0 | M (2d) | D8 PM ~ D10 AM | Ready |

**Must Have 合计: 9.5 天 / 10 天容量 (95%)**

### Should Have (拉取项 -- 如 Must Have 提前完成)

| # | Story | Epic | Priority | Effort | 计划日 | Status |
|---|-------|------|----------|--------|--------|--------|
| 9 | S-007: SaveGame + CRC32 校验 | E-002 | P0 | M (2d) | D10 PM~ | Stretch |
| 10 | S-012: 全局状态机 | E-003 | P0 | M (2d) | D10 PM~ | Stretch |

### 延期至 Sprint 2

| Story | Epic | Priority | Effort | 原因 |
|-------|------|----------|--------|------|
| S-007 (若未拉入) | E-002 | P0 | M (2d) | 容量不足 |
| S-008: 存档/读档核心流程 | E-002 | P0 | M (2d) | 依赖 S-007 |
| S-009: CommitSeenNode | E-002 | P1 | S (1d) | 依赖 S-008 |
| S-010: 自动存档/崩溃恢复 | E-002 | P1 | M (2d) | 依赖 S-008 |
| S-012 (若未拉入) | E-003 | P0 | M (2d) | 容量不足 |
| S-013: RunConfig 构建 | E-003 | P0 | M (2d) | 依赖 S-012 |
| S-014: RUN_END 结算 | E-003 | P0 | L (3d) | 依赖 S-012, S-013 |
| S-015: ObservationProgress | E-003 | P1 | M (2d) | 依赖 S-013 |
| S-016: 章节解锁 | E-003 | P1 | M (2d) | 依赖 S-014, S-015 |
| S-018: 移动状态机 | E-009 | P0 | M (2d) | 容量不足 |
| S-019: SpringArm 相机 | E-009 | P0 | M (2d) | 依赖 S-018 |
| S-020: Cover/Dodge | E-009 | P1 | M (2d) | 依赖 S-018 |
| S-021: S01 接口输出 | E-009 | P0 | S (1d) | 依赖 S-018~S-020 |

---

## 关键路径

```
               E-001 共享类型链 (串行，不可压缩)
               ==========================================
D1             S-001 (XS)
               |
D1~D2          S-002 (S) ──────────────────────────────────────┐
               |                                                |
D2~D4          S-003 (M)                                       |
               |                                                |
D4~D5          S-004 (S) ─────────────────────┬────────────────┤
               |                               |                |
               |    ┌──────────────────────────┤    ┌──────────┘
               |    |                          |    |
               |    v                          v    v
               |    S-006 (S) [D5~D6]    S-011 (S) [D6~D7]
               |    E-002 骨架           E-003 骨架
               |    |                          |
               |    v                          v
               |    S-007 (M) [Sprint 2]  S-012 (M) [Sprint 2]
               |    |                          |
               |    v                          v
               |    S-008 (M) [Sprint 2]  S-013 (M) [Sprint 2]
               |
               |    S-017 (S) [D7~D8]
               |    E-009 骨架
               |    |
               |    v
               |    S-018 (M) [Sprint 2]
               |
               v
D8~D10         S-005 (M) ← 最后完成，可校验三大模块骨架的 PostInit 集成
               E-001 收官
```

### 排序策略说明

**S-005 为什么排在最后？**

关键依赖发现：S-006、S-011、S-017 的编译依赖仅限于 S-001~S-004（共享类型），
**不依赖 S-005**（UObserverGameInstance）。反过来，S-005 的 `PostInitSystems()`
需要调用 S-006/S-011 的 `PostInit()` 方法。

因此将 S-005 安排在三大骨架之后有两个优势：
1. **解锁下游更快**: 三个模块骨架在 D8 之前全部就绪，Sprint 2 可以立即并行推进
2. **实现质量更高**: 编写 PostInitSystems() 时，SaveSystem/RunLoop 骨架已存在，
   可以写出真正的类型安全调用（而非纯 TODO 占位）

---

## 每日计划

### Day 1 (6h)
**上午 (3h)**
- [ ] **S-001**: 创建 ObserverCore 模块和 Build.cs
  - 创建目录结构: `Source/ObserverCore/Public/Types/`, `Public/Interfaces/`, `Private/`
  - 编写 `ObserverCore.Build.cs` (依赖: Core, CoreUObject, Engine)
  - 编写 `ObserverCoreModule.h/cpp` (IModuleInterface boilerplate)
  - 验证: 模块独立编译通过

**下午 (3h)**
- [ ] **S-002** (开始): 定义共享枚举 ObserverEnums.h
  - 完成前 6 个枚举: ETrackingState, EMissionFailReason, ETargetAIState, EChapterState, ENarrativeNodeType, EGameMacroState
  - 每个枚举: UENUM(BlueprintType) + enum class : uint8 + UMETA + Doc 注释

### Day 2 (6h)
**上午 (3h)**
- [ ] **S-002** (完成): 定义共享枚举 ObserverEnums.h
  - 完成剩余 6 个枚举: ERunResult, ETimeOfDay, ECoverType, EMovementState, EScreenState, ERatingGrade
  - 验证: 编译通过，Blueprint 可见

**下午 (3h)**
- [ ] **S-003** (开始): 定义共享结构体 ObserverStructs.h
  - 完成 S01/S02 相关结构体: FSuspicionEventData, FTargetPerceptionParams, FTargetIndicatorData
  - 每个结构体: USTRUCT(BlueprintType) + OBSERVERCORE_API + UPROPERTY + 默认值

### Day 3 (6h)
- [ ] **S-003** (继续): 定义共享结构体
  - S05 相关: FRunConfig, FLobbyMenuData, FUnlockData
  - S06 相关: FCoverPointData, FWaypointData
  - S10 相关: FRatingData

### Day 4 (6h)
**上午 (3h)**
- [ ] **S-003** (完成): 定义共享结构体
  - S11 相关: FProgressSaveData, FNarrativeSaveData
  - 验证: 编译通过，所有 11 个结构体 Blueprint 可见，字段默认值正确

**下午 (3h)**
- [ ] **S-004** (开始): 定义共享 Delegate ObserverDelegates.h
  - S01 组 (6 个): FOnDetectionLevelChanged ~ FOnSuspicionEvent
  - S02 组 (2 个): FOnTargetAlertStateChanged, FOnNarrativeTriggerReached
  - S03 组 (6 个): FOnDialogueStart ~ FOnVoiceLineTrigger

### Day 5 (6h)
**上午 (3h)**
- [ ] **S-004** (完成): 定义共享 Delegate
  - S05 组 (3 个), S06 组 (3 个), S07 组 (2 个), S08 组 (5 个), S10 组 (1 个), S11 组 (3 个)
  - 验证: 31 个 Delegate 全部编译通过，可跨模块绑定

**下午 (3h)**
- [ ] **S-006** (开始): 创建 SaveSystem 模块骨架
  - `SaveSystem.Build.cs` (依赖: Core, CoreUObject, Engine, ObserverCore)
  - `SaveSystemSubsystem.h` 类声明 (UGameInstanceSubsystem)
  - 所有公开接口签名 (SaveToSlot, LoadFromSlot, PostInit 等 -- 空实现)

> **里程碑**: E-001 共享类型全部完成 (S-001~S-004)，三大系统骨架全部解锁

### Day 6 (6h)
**上午 (3h)**
- [ ] **S-006** (完成): SaveSystem 模块骨架
  - `ObserverSaveGame.h` 类声明骨架 (USaveGame)
  - `SaveMigrator.h/cpp` 骨架
  - FOnSaveCorrupted Delegate 成员
  - 验证: 模块编译通过，Subsystem 可通过 GetSubsystem<T>() 发现

**下午 (3h)**
- [ ] **S-011** (开始): RunLoop 模块骨架
  - `RunLoop.Build.cs` 模块定义
  - `URunLoopManagerSubsystem` 类声明
  - PostInit(const FProgressSaveData&) 签名

### Day 7 (6h)
**上午 (3h)**
- [ ] **S-011** (完成): RunLoop 模块骨架
  - `URunLoopConfig` DataAsset (8 个 Tuning Knobs)
  - DataAsset 三级回退加载逻辑
  - 验证: 模块编译通过，Subsystem 可发现，DataAsset 可编辑

**下午 (3h)**
- [ ] **S-017** (开始): InputCamera 模块骨架
  - `InputCamera.Build.cs` 模块定义
  - `AObserverPlayerCharacter` 类声明 (ACharacter + SpringArm + Camera)
  - `AObserverPlayerController` 类声明

### Day 8 (6h)
**上午 (3h)**
- [ ] **S-017** (完成): InputCamera 模块骨架
  - `UInputCameraConfig` DataAsset (~30 个参数)
  - Axis Mappings: MoveForward, MoveRight, CameraYaw, CameraPitch
  - Action Mappings: Sprint, Crouch, CoverAttach, Dodge, LookBehind, Interact
  - 输入绑定回调 (空实现骨架)
  - 验证: PIE 中角色可生成，输入可接收 (日志输出)

> **里程碑**: 全部 4 个模块骨架就绪 (ObserverCore + SaveSystem + RunLoop + InputCamera)

**下午 (3h)**
- [ ] **S-005** (开始): 实现 UObserverGameInstance
  - 类声明: 继承 UGameInstance，Override Init()
  - GetObserverSubsystem<T>() 辅助模板函数
  - GetUrbanLevelManager() 辅助函数

### Day 9 (6h)
- [ ] **S-005** (继续): UObserverGameInstance
  - PostInitSystems() 6 步框架 (此时 S-006/S-011 骨架已存在，可写出类型安全调用)
  - ValidateSubsystemsCreated() 检查
  - ISaveDataProvider 接口定义 (`Public/Interfaces/ISaveDataProvider.h`)
  - 每步计时日志

### Day 10 (6h)
**上午 (3h)**
- [ ] **S-005** (完成): UObserverGameInstance
  - Project Settings 配置 GameInstance Class
  - PIE 启动验证: PostInitSystems 日志输出可见
  - 运行全部单元测试确认通过
  - Sprint 1 集成验证: 四个模块同时加载无冲突

> **里程碑**: E-001 全部完成。Sprint 1 必须交付项 (Must Have) 全部完成。

**下午 (3h) -- 缓冲/拉取**
- [ ] 处理 Sprint 期间积累的 TODO 和 Code Review 反馈
- [ ] 如有余力: 开始 **S-007** (SaveGame 数据结构 + CRC32) 或 **S-012** (全局状态机) 的 spike/设计

---

## 风险登记

| # | 风险 | 概率 | 影响 | 缓解措施 |
|---|------|------|------|----------|
| R-1 | **S-003 结构体工作量超预期**: 11 个结构体 + 大量字段，编写 doc 注释和默认值可能超过 2 天 | 中 | 高 — 阻塞整条链 | 优先完成被下游引用最多的结构体 (FRunConfig, FProgressSaveData, FNarrativeSaveData)；低优先级结构体字段可用 TODO 占位 |
| R-2 | **UE 4.26.2 模块注册问题**: 多模块项目首次编译可能遇到构建系统配置问题 | 中 | 中 — 影响 D5~D8 三个骨架 | S-001 完成后立即验证多模块编译流程；提前准备 .uproject 模块注册 |
| R-3 | **Delegate 签名变更**: S-004 的 31 个 Delegate 如果在实现阶段发现参数不合理，回头修改成本高 | 低 | 中 | 严格按 GDD 和 ADR-002 的参数规范；参数 >= 3 个的已用 USTRUCT 封装 |
| R-4 | **Sprint 容量过载**: 用户期望的关键路径总计 17.5 天，Must Have 削减至 9.5 天仍无缓冲 | 高 | 高 — S-007/S-012/S-018 延期 | 接受延期为 Sprint 2；保持 0.5 天缓冲不透支；XS/S 任务如实际更快可拉取 Should Have |
| R-5 | **PostInitSystems 集成风险**: S-005 需要调用尚未实现 PostInit 的子系统 | 低 | 低 | PostInit 调用包裹在 nullptr 检查中；骨架已在 D8 前就绪 |
| R-6 | **DataAsset 三级回退逻辑重复**: S-011 和 S-017 都需要实现三级回退加载 | 低 | 低 | 在 ObserverCore 中提供通用辅助模板 `LoadDataAssetWithFallback<T>()` |

---

## 容量超载说明

### 原始需求 vs 实际容量

| 关键路径 | 所含 Story | 工作量 | Sprint 1 纳入 |
|----------|-----------|--------|---------------|
| E-001 核心框架 | S-001 ~ S-005 | 6.5d | 全部纳入 (Must Have) |
| E-002 存档骨架 | S-006 ~ S-008 | 5d | 仅 S-006 (1d) |
| E-003 RunLoop 骨架 | S-011 ~ S-012 | 3d | 仅 S-011 (1d) |
| E-009 输入骨架 | S-017 ~ S-018 | 3d | 仅 S-017 (1d) |
| **合计** | **12 Stories** | **17.5d** | **8 Stories = 9.5d** |

**超载率: 175%** (17.5d 需求 / 10d 容量)

**削减策略**: 每条关键路径保留骨架 Story (S 级)，推迟核心逻辑 Story (M 级) 至 Sprint 2。
这确保 Sprint 1 结束时四个模块的**编译框架**全部就绪，Sprint 2 可以在
S-007/S-012/S-018 三条线上并行推进 (三条线互不依赖)。

---

## 依赖关系矩阵 (Sprint 1 内部)

```
Story    | 依赖 (Sprint 1 内)           | 被依赖 (Sprint 1 内)
---------|------------------------------|---------------------
S-001    | 无                           | S-002, S-003, S-004, S-006, S-011, S-017
S-002    | S-001                        | S-003, S-004
S-003    | S-001, S-002                 | S-004, S-006
S-004    | S-002, S-003                 | S-005, S-006
S-005    | S-001~S-004 + S-006, S-011*  | 无 (Sprint 1 终端)
S-006    | S-001, S-003, S-004          | S-005*
S-011    | S-001~S-004                  | S-005*
S-017    | S-001, S-002                 | 无

* S-005 对 S-006/S-011 的依赖是"集成校验"级别：
  PostInitSystems() 可以先写 TODO 占位，但有骨架存在时写得更好。
```

---

## Sprint 2 前瞻 (影响 Sprint 1 决策)

Sprint 2 三条并行推进线 (互不依赖):

| 推进线 | Story | 总工作量 | 前置 (Sprint 1) |
|--------|-------|---------|-----------------|
| 存档系统深度 | S-007 -> S-008 -> S-009 -> S-010 | 7d | S-006 |
| RunLoop 核心 | S-012 -> S-013 -> S-014 | 7d | S-011 |
| 输入系统核心 | S-018 -> S-019 -> S-020 -> S-021 | 7d | S-017 |

这验证了 Sprint 1 的骨架优先策略: 三个 1 天的骨架 Story 解锁了 Sprint 2 中
21 天的并行工作量。

---

## Definition of Done

Sprint 1 结束时:

### 编译与构建
- [ ] ObserverCore 模块独立编译通过，无 Warning
- [ ] SaveSystem 模块编译通过，正确依赖 ObserverCore
- [ ] RunLoop 模块编译通过，正确依赖 ObserverCore
- [ ] InputCamera 模块编译通过，正确依赖 ObserverCore
- [ ] 四个模块同时加载无冲突，PIE 可正常启动

### 共享类型完整性
- [ ] ObserverEnums.h: 12 个枚举全部定义，Blueprint 可见
- [ ] ObserverStructs.h: 11 个结构体全部定义，字段默认值正确
- [ ] ObserverDelegates.h: 31 个 Delegate 全部声明，可跨模块绑定
- [ ] Include 链正确: Enums <- Structs <- Delegates (无循环依赖)

### 框架就绪
- [ ] UObserverGameInstance: PostInitSystems() 6 步框架可执行 (含计时日志)
- [ ] GetObserverSubsystem<T>() 辅助模板可用
- [ ] ISaveDataProvider 接口定义完整
- [ ] USaveSystemSubsystem 可通过 GetSubsystem<T>() 发现
- [ ] URunLoopManagerSubsystem 可通过 GetSubsystem<T>() 发现
- [ ] AObserverPlayerCharacter 可作为默认 Pawn 生成
- [ ] 输入映射 (6 Axis + 6 Action) 在 PIE 中可接收

### DataAsset 配置
- [ ] URunLoopConfig: 8 个 Tuning Knobs，带 Category/Clamp/ToolTip
- [ ] UInputCameraConfig: ~30 个参数，带 Category/Clamp/ToolTip
- [ ] 两个 DataAsset 均实现三级回退加载

### 代码质量
- [ ] 所有公开 API 包含 doc 注释
- [ ] 无模块间循环依赖 (ObserverCore 不依赖任何游戏模块)
- [ ] 所有 Story 的单元测试编写完成并通过
- [ ] 遵守 ADR-001 ~ ADR-005 的约束

### 文档
- [ ] 每个已完成 Story 的 AC 全部勾选
- [ ] Sprint 1 回顾记录 (velocity, 经验教训)

---

## 验收测试清单

| 测试 | 类型 | 对应 Story | 预期结果 |
|------|------|-----------|---------|
| ObserverCore 模块编译 | Unit | S-001 | 编译通过，无链接错误 |
| 12 个枚举 Blueprint 可见 | Unit | S-002 | PIE 中 Blueprint 节点可访问 |
| 11 个结构体字段完整 | Unit | S-003 | 默认值与 GDD 一致 |
| 31 个 Delegate 可绑定 | Unit | S-004 | 跨模块绑定编译通过 |
| PostInitSystems 日志 | Integration | S-005 | PIE 启动后输出 6 步日志 |
| SaveSystem Subsystem 发现 | Unit | S-006 | GetSubsystem 非 nullptr |
| RunLoop Subsystem 发现 | Unit | S-011 | GetSubsystem 非 nullptr |
| 输入映射接收 | Unit | S-017 | 按键后回调触发 (日志) |

---

> **Scope check:** Sprint 1 包含的 Story 均来自原始 Epic 范围 (E-001/E-002/E-003/E-009)，
> 未添加计划外 Story。如果 Sprint 期间产生新需求，运行 `/scope-check sprint-1` 检测范围蔓延。

> **QA Plan:** 本 Sprint 尚未创建 QA 计划。建议在开始实现前运行 `/qa-plan sprint`
> 生成每个 Story 的测试用例规范，确保开发者按 QA 标准实现。
