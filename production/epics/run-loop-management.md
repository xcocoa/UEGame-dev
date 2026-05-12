# Epic: 运行循环管理 (Run Loop Management)

## Epic ID
E-003

## Module
RunLoop (S05)

## GDD Source
- `design/gdd/run-loop-management.md`

## Governing ADRs
- **ADR-001**: GameInstanceSubsystem Pattern -- S05 实现为 `URunLoopManagerSubsystem`
- **ADR-002**: Event Bus -- OnRunStarted/OnRunEnded/OnUnlockTriggered Delegate 定义
- **ADR-003**: DataAsset Configuration -- BP_RunLoopManagerConfig (URunLoopConfig) DataAsset
- **ADR-004**: ObserverCore Shared Types -- FRunConfig, FLobbyMenuData, FUnlockData, EGameMacroState, ERunResult, EChapterState
- **ADR-005**: Initialization Order -- S05 是 PostInit Step 2（依赖 S11 存档数据）

## Scope

### 包含
- `URunLoopManagerSubsystem` 实现
- 宏观状态机: LOBBY -> RUN_ACTIVE -> RUN_END -> RESULT -> LOBBY
- FRunConfig 构建逻辑（CharacterID, ChapterIndex, TimeOfDay, TargetDurationSeconds, PhaseDefinitions, AreaID, IntelBonusModifier, RunAttemptNumber）
- GlobalProgress 管理（CompletionCounts, BestRatings, ObservationProgress, RunStats）
- UnlockRegistry 管理（检查解锁条件、触发 OnUnlockTriggered）
- ChapterAvailability 管理（LOCKED/AVAILABLE/COMPLETED/MASTERED）
- ObservationProgress 累积（0-100，达到 100 时产生 IntelBonusModifier）
- RUN_END 10 步结算流程（等待 S03 settlement、等待 S10 rating、更新进度、触发解锁）
- LobbyMenuData 构建（可用角色/章节/最佳评级）
- PostInit() 实现（RestoreProgressData）
- EnterLobbyState() 入口
- OnRunStarted / OnRunEnded Delegate 广播
- GetProgressDataForSave() / RestoreProgressData() -- S11 接口
- URunLoopConfig DataAsset 定义（MinChapterCompletion, IntelBonusModifier 等参数）
- DT_ChapterDefinitions / DT_UnlockDefinitions DataTable

### 不包含
- S06 关卡加载逻辑（属于 E-004）
- S02 AI 初始化逻辑（属于 E-005）
- S03 叙事结算细节（属于 E-007）
- S10 评分计算逻辑（属于 E-008）
- RESULT 界面 UI（属于 E-010）
- 多角色/多区域的完整内容（MVP 仅 1 角色 1 区域）

## Dependencies
- **E-001** (ObserverCore): 共享类型和 Delegate
- **E-002** (Save System): PostInit 依赖 S11 提供存档数据

## MVP Required
是 -- 运行循环是整个游戏循环的骨架，所有其他系统的协调核心

## Estimated Effort
**L** (Large)
- 约 7-10 天
- 宏观状态机实现（含所有转换和守卫条件）
- RUN_END 10 步结算流程（复杂异步协调）
- GlobalProgress + UnlockRegistry + ChapterAvailability 管理
- 与 S03/S10/S11 的接口集成
- DataAsset 配置和 DataTable

## Untraced Requirements
- OQ-05 (Open Question): RUN_END Step 3 -> Step 7 的 S03 settlement 是同步还是异步 -- ADR-010（Priority 2）尚未创建
- OQ-04: 跨章节难度缩放文档缺失 -- S05 需要读取难度参数但无设计规范
- 运行中断恢复：玩家在 RUN_ACTIVE 期间强退后的恢复流程（S11 崩溃恢复已覆盖部分，但 S05 的状态机恢复细节不够明确）
