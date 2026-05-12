# S-029: AIBehavior 模块骨架 + ATargetCharacter

## Meta
- **Epic**: E-005 角色 AI 行为系统
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: S
- **Status**: Ready

## GDD Requirements
- GDD S02 Section 3.1: 系统架构概述 — ATargetCharacter 组件挂载结构
- GDD S02 Section 3.1: 数据分层原则（配置 DataAsset / 运行时组件内存 / Blackboard）
- TR-ID: 无直接（模块基础设施）

## ADR Guidance
- ADR-002: OnTargetAlertStateChanged, OnNarrativeTriggerReached Delegate 声明
- ADR-003: UDA_AIParameters, UDA_TargetSchedule DataAsset 结构定义
- ADR-004: ETargetAIState, FTargetPerceptionParams, FTargetIndicatorData 定义在 ObserverCore
- ADR-005: S02 在 OnRunStarted 中等待 S06 OnEnvironmentReady 后初始化

## Control Manifest Rules
- AIBehavior 模块 Build.cs 依赖 ObserverCore + AIModule + NavigationSystem + GameplayTasks
- S02 不得直接引用 StealthSystem 模块头文件

## Description
创建 AIBehavior 模块的基础架构：
1. `Source/AIBehavior/AIBehavior.Build.cs` — 模块构建配置
2. ATargetCharacter (ACharacter 子类) 骨架：
   - UAIController_Target (AAIController 子类) 组件挂载声明
   - UScheduleComponent 占位声明
   - UAlertStateMachineComponent 占位声明
3. UAIController_Target 骨架：UBehaviorTreeComponent + UBlackboardComponent + UAIPerceptionComponent 占位
4. UDA_AIParameters DataAsset 类定义（所有 GDD 7.1~7.3 参数字段）
5. UDA_TargetSchedule DataAsset 类定义（FScheduleWaypoint 数组结构）
6. OnTargetAlertStateChanged, OnNarrativeTriggerReached Delegate 声明
7. GetTargetWorldPosition() / GetTargetWorldRotation() / GetTargetEyePosition() 接口声明
8. GetCurrentPerceptionParams() 接口声明（返回 FTargetPerceptionParams）
9. OnRunStarted 事件绑定骨架（等待 OnEnvironmentReady）

## Acceptance Criteria
- [ ] AC-1: AIBehavior.Build.cs 编译通过，依赖 ObserverCore + AIModule + NavigationSystem + GameplayTasks
- [ ] AC-2: ATargetCharacter 类编译通过，UAIController_Target 作为默认 AIController
- [ ] AC-3: UDA_AIParameters 包含 GDD Section 7 所有感知/状态机/行为参数字段
- [ ] AC-4: UDA_TargetSchedule 包含 CharacterID, ChapterIndex, Waypoints 数组
- [ ] AC-5: GetCurrentPerceptionParams() 返回 FTargetPerceptionParams 结构体（暂用硬编码 ROUTINE 默认值）
- [ ] AC-6: GetTargetWorldPosition/Rotation/EyePosition 返回 Actor 当前 Transform 数据
- [ ] AC-7: 模块可独立编译通过

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/character-ai/test_module_compilation.cpp

## Dependencies
- Blocked by: E-001 ObserverCore（共享类型 ETargetAIState, FTargetPerceptionParams）
- Blocks: S-030, S-031, S-032, S-033, S-034, S-035
- Cross-Epic: 等待 E-004 S-028 的 OnEnvironmentReady 信号后才完成初始化
