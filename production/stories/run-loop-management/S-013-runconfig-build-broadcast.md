# S-013: FRunConfig 构建和 OnRunStarted 广播

## Meta
- **Epic**: E-003 Run Loop Management
- **Type**: Logic
- **Priority**: P0
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- TR-S05-002: FRunConfig 包含 CharacterID, ChapterIndex, TimeOfDay, TargetDurationSeconds, PhaseDefinitions, AreaID, IntelBonusModifier

## ADR Guidance
- ADR-002: OnRunStarted(FRunConfig) 为 Dynamic Multicast Delegate，S02/S03/S06 订阅
- ADR-003: 章节配置数据（TimeOfDay, TargetDuration, PhaseDefinitions, AreaID）来自 DT_ChapterDefinitions DataTable
- ADR-004: FRunConfig 结构体定义在 ObserverCore/Types/ObserverStructs.h

## Control Manifest Rules
- G-05: OnRunStarted 通过事件总线广播
- G-06: Delegate 命名 FOnRunStarted
- G-08: FRunConfig 参数 >=3 个，封装为 USTRUCT
- G-09: 章节定义数据来自 DataAsset/DataTable
- G-18: 所有游戏数值数据驱动
- N-15: 禁止硬编码游戏数值常量

## Description
实现 LOBBY -> RUN_ACTIVE 转换时的核心逻辑：
1. 接收 RunStartCommand(CharacterID, ChapterIdx) 来自 S08
2. 有效性验证：
   - CharacterID 存在于已解锁角色列表
   - ChapterIndex 在有效范围内且 ChapterState >= Available
   - 当前宏观状态为 LOBBY
3. 从 DT_ChapterDefinitions DataTable 查表填充 FRunConfig 字段：
   - TimeOfDay, TargetDurationSeconds, PhaseDefinitions, AreaID
4. 计算 IntelBonusModifier（ObservationProgress >= 100.0 时为 0.15，否则为 0.0）
5. 计算 RunAttemptNumber（TotalRunsAttempted + 1）
6. 填充 ObservationProgressSnapshot（当前值快照）
7. 广播 OnRunStarted(FRunConfig) 事件
8. 验证失败时广播 OnRunStartFailed(ERunStartError) 并保持 LOBBY 状态

## Acceptance Criteria
- [ ] AC-1: 合法的 RunStartCommand 生成完整 FRunConfig，所有字段非默认值（验证日志输出全部字段）
- [ ] AC-2: 无效的 CharacterID 触发 OnRunStartFailed(InvalidCharacter)，状态保持 LOBBY
- [ ] AC-3: 无效的 ChapterIndex（越界或 Locked）触发 OnRunStartFailed(InvalidChapter)
- [ ] AC-4: ObservationProgress >= 100.0 时，FRunConfig.IntelBonusModifier = 0.15
- [ ] AC-5: ObservationProgress < 100.0 时，FRunConfig.IntelBonusModifier = 0.0
- [ ] AC-6: OnRunStarted 被广播后，所有订阅者（Mock）收到包含正确 RunConfig 的事件
- [ ] AC-7: DT_ChapterDefinitions 缺失时使用安全默认值并输出 Error 日志

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/run-loop/runconfig_build_test.cpp

## Dependencies
- Blocked by: S-012 (全局状态机)
- Blocks: S-014, S-015
