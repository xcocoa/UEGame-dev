# S-004: 定义共享 Delegate (ObserverDelegates.h)

## Meta
- **Epic**: E-001 ObserverCore 共享框架
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: S
- **Status**: Ready

## GDD Requirements
- 架构文档 Section 5.2: 所有跨系统通信使用 Dynamic Multicast Delegates
- TR-S01-002: OnDetectionLevelChanged, OnTrackingStateChanged 事件
- TR-S01-010: OnMissionFailed, OnMissionSuccess 事件
- TR-S02-003: OnTargetAlertStateChanged 事件
- TR-S03-001: OnDialogueStart, OnChoiceRequired 事件
- TR-S05-001: OnRunStarted, OnRunEnded 事件
- TR-S11-001: OnSaveCorrupted 事件

## ADR Guidance
- ADR-002: 所有跨系统通信必须通过 Dynamic Multicast Delegates 进行
- ADR-002: Delegate 命名格式必须为 FOn[System][Event]
- ADR-002: 参数 >= 3 个的 Payload 必须封装为 USTRUCT
- ADR-004: 所有 Delegate 声明在 ObserverDelegates.h
- ADR-004: ObserverDelegates.h 可以 #include ObserverStructs.h

## Control Manifest Rules
- G-05: 所有跨系统通信必须通过 ObserverEventBus（Dynamic Multicast Delegates）
- G-06: Delegate 命名格式必须为 FOn[System][Event]
- G-08: 参数 >= 3 个的 Delegate Payload 必须封装为 USTRUCT
- G-13: 所有共享委托声明必须放在 ObserverDelegates.h
- G-15: Include 链：ObserverEnums.h <- ObserverStructs.h <- ObserverDelegates.h
- GR-01/GR-02: Payload >=3 参数用 USTRUCT，<=2 参数可用原始类型

## Description
在 `Source/ObserverCore/Public/Types/ObserverDelegates.h` 中声明所有跨系统 Delegate 签名。

完整 Delegate 列表（按系统分组，共 25+ 个）：

**S01 Stealth Tracking (6 个)：**
1. `FOnDetectionLevelChanged` -- 1 param: float NewLevel
2. `FOnTrackingStateChanged` -- 2 params: ETrackingState OldState, ETrackingState NewState
3. `FOnMissionFailed` -- 1 param: EMissionFailReason Reason
4. `FOnMissionSuccess` -- 2 params: FName TriggerID, float DetectionLevel
5. `FOnNearDetection` -- 0 params
6. `FOnSuspicionEvent` -- 1 param: FSuspicionEventData EventData

**S02 Character AI (2 个)：**
7. `FOnTargetAlertStateChanged` -- 1 param: ETargetAIState NewState
8. `FOnNarrativeTriggerReached` -- 1 param: FName TriggerID

**S03 Narrative (6 个)：**
9. `FOnDialogueStart` -- 1 param: FName NodeID
10. `FOnChoiceRequired` -- 1 param: FName NodeID
11. `FOnChapterUnlocked` -- 2 params: FName CharacterID, int32 ChapterIndex
12. `FOnChapterCompleted` -- 2 params: FName CharacterID, int32 ChapterIndex
13. `FOnEndingUnlocked` -- 2 params: FName CharacterID, FName EndingID
14. `FOnVoiceLineTrigger` -- 1 param: FName LineID

**S05 Run Loop (3 个)：**
15. `FOnRunStarted` -- 1 param: FRunConfig Config
16. `FOnRunEnded` -- 2 params: ERunResult Result, FRunConfig Config
17. `FOnUnlockTriggered` -- 1 param: FUnlockData Data

**S06 Urban Environment (3 个)：**
18. `FOnTimeOfDaySet` -- 1 param: ETimeOfDay NewTimeOfDay
19. `FOnPlayerExitMissionBoundary` -- 0 params
20. `FOnMissionBoundaryFailed` -- 0 params

**S07 Input & Camera (2 个)：**
21. `FOnMovementStateChanged` -- 2 params: EMovementState OldState, EMovementState NewState
22. `FOnDodgeTriggered` -- 0 params

**S08 UI/HUD (5 个)：**
23. `FOnDialogueFinished` -- 0 params
24. `FOnChoiceSelected` -- 1 param: FName OptionID
25. `FOnUIStateChanged` -- 1 param: bool bIsOpen
26. `FOnResultDismissed` -- 0 params
27. `FOnResultScreenReady` -- 0 params

**S10 Scoring (1 个)：**
28. `FOnRatingCalculated` -- 1 param: FRatingData RatingData

**S11 Save (3 个)：**
29. `FOnSaveCorrupted` -- 0 params
30. `FOnSaveComplete` -- 0 params
31. `FOnLoadComplete` -- 0 params

所有 Delegate 使用 `DECLARE_DYNAMIC_MULTICAST_DELEGATE_*` 系列宏。

## Acceptance Criteria
- [ ] AC-1: ObserverDelegates.h 包含所有 31 个 Delegate 声明
- [ ] AC-2: 命名格式统一为 FOn[Subject][Verb]，无例外
- [ ] AC-3: 文件 #include "ObserverStructs.h"（Payload 引用结构体）
- [ ] AC-4: 参数 >= 3 的 Delegate 使用 USTRUCT 封装（如 FSuspicionEventData）
- [ ] AC-5: 文件编译通过，Delegate 可在任意游戏模块中绑定
- [ ] AC-6: 按系统分组，每组包含注释标注系统名称

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/observer-core/test_delegates_compilable.cpp

## Dependencies
- Blocked by: S-002 (枚举), S-003 (结构体)
- Blocks: S-005 (GameInstance 使用 Delegate), S-006 (SaveSystem 模块绑定 Delegate)
