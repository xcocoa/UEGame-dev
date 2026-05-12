# S-003: 定义共享结构体 (ObserverStructs.h)

## Meta
- **Epic**: E-001 ObserverCore 共享框架
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- TR-S01-002: FSuspicionEventData 包含 PreviousState、NewState、DetectionLevel、Timestamp
- TR-S02-007: FTargetPerceptionParams 包含 FOVHalfAngle、PeripheralHalfAngle、VisualRange、HearingRadius、PersonalSpaceRadius
- TR-S05-002: FRunConfig 包含 CharacterID、ChapterIndex、TimeOfDay、TargetDurationSeconds、PhaseDefinitions、AreaID、IntelBonusModifier、RunAttemptNumber
- TR-S10-001: FRatingData 包含 Grade、FinalScore、各分项分数和计数
- TR-S11-001: FProgressSaveData 和 FNarrativeSaveData 定义存档序列化结构

## ADR Guidance
- ADR-004: 所有共享结构体在 ObserverStructs.h 中唯一定义
- ADR-004: ObserverStructs.h 可以 #include ObserverEnums.h（结构体内使用枚举）
- ADR-004: 所有 USTRUCT 必须标记 OBSERVERCORE_API 导出宏
- ADR-004: 结构体字段可以追加，不可删除或重新排序（序列化兼容性）
- ADR-005: PostInit 函数参数使用 ObserverCore 结构体（FProgressSaveData, FNarrativeSaveData）

## Control Manifest Rules
- G-13: 所有跨模块共享结构体必须放在 ObserverCore 模块的 ObserverStructs.h 中
- G-15: Include 顺序：ObserverEnums.h <- ObserverStructs.h（结构体可引用枚举）
- GR-12: 新增跨模块共享类型必须添加到 ObserverCore 对应头文件
- GR-15: 数值字段必须包含 ClampMin/ClampMax/ToolTip meta

## Description
在 `Source/ObserverCore/Public/Types/ObserverStructs.h` 中定义所有跨系统共享的结构体。

完整结构体列表（11 个）：

**S01 相关：**
1. `FSuspicionEventData` -- 警觉事件数据（PreviousState, NewState, DetectionLevel, Timestamp）

**S02 相关：**
2. `FTargetPerceptionParams` -- AI 感知参数（FOVHalfAngle=45, PeripheralHalfAngle=80, VisualRange=1800, HearingRadius=800, PersonalSpaceRadius=250）
3. `FTargetIndicatorData` -- HUD 目标指示器数据（bTargetVisible, ScreenPosition, Distance, bIsOffScreen）

**S05 相关：**
4. `FRunConfig` -- 运行配置（CharacterID, ChapterIndex, TimeOfDay, TargetDurationSeconds=300, PhaseDefinitions, AreaID, IntelBonusModifier=0, RunAttemptNumber=1）
5. `FLobbyMenuData` -- 大厅菜单数据（AvailableCharacters, ChapterStates, BestRatings）
6. `FUnlockData` -- 解锁数据（UnlockID, UnlockType, ContentID）

**S06 相关：**
7. `FCoverPointData` -- 掩体点数据（Location, CoverType, CoverDirection, ArcHalfAngle=90, EffectiveOcclusion=1, bOccupied）
8. `FWaypointData` -- 路径点数据（Location, WaypointID, BehaviorID, StayDuration=0, NarrativeTriggerID）

**S10 相关：**
9. `FRatingData` -- 评分结果（Grade, FinalScore, StealthScore, EfficiencyScore, ExposureScore, PerfectBonus, CautionCount, DangerCount, ExposureTimeSeconds, DurationSeconds）

**S11 相关：**
10. `FProgressSaveData` -- 进度存档（CompletionCounts, BestRatings, ObservationProgress, ChapterStates）
11. `FNarrativeSaveData` -- 叙事存档（PersistentFlags, SeenNodeIDs, CharacterRelationships）

每个结构体必须：
- 使用 `USTRUCT(BlueprintType)` + `GENERATED_BODY()`
- 标记 `OBSERVERCORE_API`
- 所有字段使用 `UPROPERTY(BlueprintReadOnly)` 或 `UPROPERTY()`
- 提供合理的默认值
- 包含 doc 注释说明 Owner 和 Consumer

## Acceptance Criteria
- [ ] AC-1: ObserverStructs.h 包含所有 11 个结构体定义，字段与 ADR-004 规格完全一致
- [ ] AC-2: 所有结构体标记 OBSERVERCORE_API 并使用 USTRUCT(BlueprintType)
- [ ] AC-3: 文件 #include "ObserverEnums.h"，且不引用 ObserverDelegates.h
- [ ] AC-4: 每个结构体包含 doc 注释标注 Owner 和 Consumer
- [ ] AC-5: 所有数值字段提供合理默认值（与 GDD 定义一致）
- [ ] AC-6: 文件编译通过，结构体可在 Blueprint 中创建和读取

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/observer-core/test_structs_defined.cpp

## Dependencies
- Blocked by: S-001 (模块结构), S-002 (枚举定义，结构体引用枚举)
- Blocks: S-004 (委托参数引用结构体), S-005 (GameInstance 使用结构体)
