# S-012: 全局状态机 (LOBBY -> RUN_ACTIVE -> RUN_END -> RESULT)

## Meta
- **Epic**: E-003 Run Loop Management
- **Type**: Logic
- **Priority**: P0
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- TR-S05-001: 宏观状态机 LOBBY -> RUN_ACTIVE -> RUN_END -> RESULT -> LOBBY
- TR-S05-007: 实现为 UGameInstanceSubsystem（状态跨关卡持久）

## ADR Guidance
- ADR-001: 状态持久跨关卡（UGameInstanceSubsystem 保证）
- ADR-002: 状态变化通过 Multicast Delegate 广播（OnRunStarted, OnRunEnded）
- ADR-005: 状态机在 S11 PostInit 后 S03 PostInit 前进入 LOBBY

## Control Manifest Rules
- G-05: 跨系统通信通过 ObserverEventBus (Dynamic Multicast Delegates)
- G-06: Delegate 命名格式 FOn[System][Event]
- S05-03: 运行状态变更必须广播 OnRunStateChanged / OnRunCompleted 事件
- C-08: S05 必须在 S11 PostInit 之后、S03 PostInit 之前完成初始化

## Description
在 URunLoopManagerSubsystem 中实现宏观状态机：
1. EGameMacroState 枚举的全部四种状态（LOBBY / RUN_ACTIVE / RUN_END / RESULT）
2. 状态转换函数：每个转换包含守卫条件验证
   - `LOBBY -> RUN_ACTIVE`: 验证 RunStartCommand 合法性（角色已解锁、章节 Available）
   - `RUN_ACTIVE -> RUN_END`: 接收 S01 的 OnMissionSuccess/OnMissionFailed 或 S08 的 OnRunAbandoned
   - `RUN_END -> RESULT`: 内部结算完成后自动触发
   - `RESULT -> LOBBY`: 接收 S08 的 OnResultDismissed
3. GetCurrentMacroState() 查询接口
4. 非法转换尝试的防御：输出 Warning 日志并 return false
5. 事件订阅：在 PostInit 阶段订阅 S01 和 S08 的相关 Delegate

此 Story 不实现各状态内部的业务逻辑（RunConfig 构建、结算序列等），仅实现状态转换骨架。

## Acceptance Criteria
- [ ] AC-1: GetCurrentMacroState() 在游戏启动后返回 LOBBY（PostInit 完成后验证）
- [ ] AC-2: 调用合法的状态转换函数后，GetCurrentMacroState() 返回正确的新状态
- [ ] AC-3: 所有非法转换（如 LOBBY -> RESULT）被拒绝，输出 Warning 级别日志，状态不变
- [ ] AC-4: 每次状态变化时对应 Delegate 广播一次（OnRunStarted 在 LOBBY->RUN_ACTIVE 时广播）
- [ ] AC-5: 订阅 S01 的 OnMissionSuccess/OnMissionFailed 后，收到事件触发 RUN_ACTIVE -> RUN_END 转换
- [ ] AC-6: 状态机在关卡切换后仍保持正确状态（如 RUN_ACTIVE 状态在 Level 重载后不丢失）

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/run-loop/global_state_machine_test.cpp

## Dependencies
- Blocked by: S-011 (RunLoop 模块骨架)
- Blocks: S-013, S-014
