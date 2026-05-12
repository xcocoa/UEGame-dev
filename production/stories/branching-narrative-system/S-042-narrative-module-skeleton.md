# S-042: NarrativeSystem 模块骨架 + UNarrativeSubsystem

## Meta
- **Epic**: E-007 分支叙事系统
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- GDD S03 Section 3.2.1: 运行时 C++ 结构体全部定义（ENarrativeNodeType, ENarrativeTriggerType, EChapterStatus, FDialogueLine, FChoiceOption, FNarrativeNode, FNarrativeFlag, FCharacterStoryState, FPlayerChoiceRecord, FNarrativeTriggerConfig）
- GDD S03 Section 3.7.1: 运行开始初始化流程（InitializeForRun）
- GDD S03 Section 6.4: 接口合约（GetActiveTriggerConfigs, HandleNarrativeTriggerReached, InitializeForRun, FinalizeRun）
- TR-S03-001: 三种节点类型
- TR-S03-002: 两层标志存储
- TR-S03-007: MaxNodeChainDepth=50
- Architecture Section 4 S03: UGameInstanceSubsystem (UNarrativeManager)

## ADR Guidance
- ADR-001: 实现为 UGameInstanceSubsystem（UNarrativeManager），通过 GetGameInstance()->GetSubsystem<T>() 发现
- ADR-002: 声明所有 S03 对外 Delegate（OnDialogueStart, OnChoiceRequired, OnChapterUnlocked, OnChapterCompleted, OnEndingUnlocked, OnVoiceLineTrigger, OnNarrativeLockAcquired, OnNarrativeLockReleased）
- ADR-004: 共享类型注册到 ObserverCore（ENarrativeNodeType, EChapterStatus, FNarrativeSaveData 等）
- ADR-005: PostInit Step 3（依赖 S05 ChapterState 已恢复），接收 FNarrativeSaveData
- ADR-007: bIsNarrativeLocked 成员 + IsNarrativeLocked() 公开查询 + SetNarrativeLocked() 内部方法

## Control Manifest Rules
- Fe-01: S03 是 bIsNarrativeLocked 的唯一所有者
- Fe-02: EnterNarrativeNode() 时广播 OnNarrativeLockAcquired，ExitNarrativeNode() 时广播 OnNarrativeLockReleased
- Fe-03: 禁止直接调用 S01/S02 的暂停/恢复函数
- Fe-04: PostInit 接收 FNarrativeSaveData
- G-05: 跨系统通信必须通过 ObserverEventBus (Dynamic Multicast Delegates)
- G-13: 跨模块共享类型放在 ObserverCore
- G-14: ObserverCore 只依赖 Core/CoreUObject/Engine
- G-16: 游戏模块禁止相互直接 #include
- N-11/N-12: 禁止 S03 直接调用 S01/S02 暂停接口

## Description
创建 NarrativeSystem 模块骨架，建立分支叙事系统的基础框架：

1. **ObserverCore 共享类型注册**:
   - ObserverEnums.h: 添加 ENarrativeNodeType, ENarrativeTriggerType, EChapterStatus
   - ObserverStructs.h: 添加 FDialogueLine, FChoiceOption, FNarrativeNode, FNarrativeFlag, FCharacterStoryState, FPlayerChoiceRecord, FNarrativeTriggerConfig, FNarrativeSaveData
   - ObserverDelegates.h: 添加 FOnDialogueStart, FOnChoiceRequired, FOnChapterUnlocked, FOnChapterCompleted, FOnEndingUnlocked, FOnVoiceLineTrigger, FOnNarrativeLockChanged

2. **NarrativeSystem.Build.cs**:
   - 模块依赖: ObserverCore + UE4 Engine modules
   - 禁止依赖其他游戏模块

3. **NarrativeManager.h / NarrativeManager.cpp (UGameInstanceSubsystem)**:
   - Initialize() / Deinitialize() 生命周期
   - PostInit(const FNarrativeSaveData& SaveData) 恢复持久状态
   - bIsNarrativeLocked 私有成员 + IsNarrativeLocked() const 公开查询
   - SetNarrativeLocked(bool) 内部方法 + Delegate 广播
   - ForceUnlockNarrative() 安全兜底方法
   - InitializeForRun(const FRunConfig&) 空壳
   - FinalizeRun(const FRunResult&) 空壳
   - GetActiveTriggerConfigs() 空壳返回空数组
   - HandleNarrativeTriggerReached(TriggerID) 空壳
   - GetNarrativeStateForSave() / RestoreNarrativeState() 空壳
   - GetNarrativeDiscoveryProgress(CharacterID) 空壳返回 0.0
   - 所有 Delegate UPROPERTY 声明

4. **NarrativeTypes.h**: 模块内部使用的辅助类型（非共享）

5. **目录结构**:
   ```
   Source/NarrativeSystem/
   ├── NarrativeSystem.Build.cs
   ├── Public/
   │   ├── NarrativeManager.h
   │   └── NarrativeTypes.h
   └── Private/
       ├── NarrativeManager.cpp
       ├── NarrativeJsonLoader.h/.cpp  (空壳)
       └── NarrativeFlagEvaluator.h/.cpp (空壳)
   ```

## Acceptance Criteria
- [ ] AC-1: NarrativeSystem 模块编译通过，无错误无警告
- [ ] AC-2: UNarrativeManager 可通过 GetGameInstance()->GetSubsystem<UNarrativeManager>() 获取到有效实例
- [ ] AC-3: IsNarrativeLocked() 初始返回 false
- [ ] AC-4: SetNarrativeLocked(true) 后 IsNarrativeLocked() 返回 true，且 OnNarrativeLockAcquired 被广播
- [ ] AC-5: SetNarrativeLocked(false) 后 IsNarrativeLocked() 返回 false，且 OnNarrativeLockReleased 被广播
- [ ] AC-6: ForceUnlockNarrative() 在锁定状态下调用后状态变为 false
- [ ] AC-7: PostInit 接收 FNarrativeSaveData 不崩溃
- [ ] AC-8: ObserverCore 中新增共享类型可被其他模块正确引用
- [ ] AC-9: NarrativeSystem.Build.cs 不依赖 StealthSystem/AIBehavior/RunLoop 等其他游戏模块

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/narrative/narrative_subsystem_lifecycle_test.cpp, tests/unit/narrative/narrative_lock_test.cpp

## Dependencies
- Blocked by: E-001 ObserverCore 模块（已完成 Sprint 1）
- Blocks: S-043（JSON 加载器需要 NarrativeManager 框架）, S-044（节点执行需要所有结构体）, S-045（Flag 系统需要 NarrativeManager 管理）, S-046（章节结算需要 NarrativeManager）
- Cross-Epic: E-002 S11 SaveSystem（CommitSeenNode 接口）, E-003 S05 RunLoop（PostInit 顺序依赖）
