# S-002: 定义共享枚举 (ObserverEnums.h)

## Meta
- **Epic**: E-001 ObserverCore 共享框架
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: S
- **Status**: Ready

## GDD Requirements
- TR-S01-002: 5-state machine (ETrackingState: SAFE/CAUTION/DANGER/DETECTED/LOST)
- TR-S02-003: 4-state AlertLevel (ETargetAIState: ROUTINE/ALERT/SEARCHING/SUSPICIOUS)
- TR-S03-008: Chapter status 4 值枚举 (EChapterState: LOCKED/AVAILABLE/COMPLETED/MASTERED)
- TR-S05-001: 宏状态机 (EGameMacroState: LOBBY/RUN_ACTIVE/RUN_END/RESULT)
- TR-S06-004: TimeOfDay 枚举 (ETimeOfDay: DAY/NIGHT)
- TR-S07-001: 5-state movement (EMovementState: IDLE/WALK/RUN/CROUCH/COVER)
- TR-S08-001: Screen state machine (EScreenState: LOBBY/HUD_ACTIVE/DIALOGUE/CHOICE/RESULT)
- TR-S10-001: 评级等级 (ERatingGrade: S/A/B/C/FAIL)

## ADR Guidance
- ADR-004: 所有跨模块共享枚举必须在 ObserverEnums.h 中唯一定义
- ADR-004: 枚举值一旦发布不得修改已有值的顺序或含义；只能在末尾追加
- ADR-004: 所有枚举必须标记 BlueprintType 支持 Blueprint 暴露
- ADR-004: Include 链起点：ObserverEnums.h 不得 include ObserverStructs.h 或 ObserverDelegates.h

## Control Manifest Rules
- G-13: 所有跨模块共享枚举必须放在 ObserverCore 模块的 ObserverEnums.h 中
- G-15: ObserverEnums.h 不得 include 其他两个文件（单向链起点）
- GR-12: 新增跨模块共享类型必须添加到 ObserverCore 对应头文件

## Description
在 `Source/ObserverCore/Public/Types/ObserverEnums.h` 中定义所有跨系统共享的枚举类型。

完整枚举列表（12 个）：
1. `ETrackingState` -- S01 拥有，5 值：TS_SAFE, TS_CAUTION, TS_DANGER, TS_DETECTED, TS_LOST
2. `EMissionFailReason` -- S01 产生，3 值：MFR_DETECTED, MFR_TARGET_LOST, MFR_NOT_AT_SCENE
3. `ETargetAIState` -- S02 拥有，4 值：TAS_ROUTINE, TAS_ALERT, TAS_SEARCHING, TAS_SUSPICIOUS
4. `EChapterState` -- S05 拥有，4 值：CS_LOCKED, CS_AVAILABLE, CS_COMPLETED, CS_MASTERED
5. `ENarrativeNodeType` -- S03 拥有，3 值：NNT_DIALOGUE, NNT_CHOICE, NNT_TRIGGER
6. `EGameMacroState` -- S05 拥有，4 值：GMS_LOBBY, GMS_RUN_ACTIVE, GMS_RUN_END, GMS_RESULT
7. `ERunResult` -- S05 产生，3 值：RR_SUCCESS, RR_FAIL, RR_ABANDONED
8. `ETimeOfDay` -- S05 设定，2 值：TOD_DAY, TOD_NIGHT
9. `ECoverType` -- S06 定义，6 值：CT_FULL_WALL, CT_HALF_WALL, CT_PILLAR, CT_CORNER, CT_VEHICLE, CT_SHADOW_ZONE
10. `EMovementState` -- S07 拥有，5 值：MS_IDLE, MS_WALK, MS_RUN, MS_CROUCH, MS_COVER
11. `EScreenState` -- S08 拥有，5 值：SS_LOBBY, SS_HUD_ACTIVE, SS_DIALOGUE, SS_CHOICE, SS_RESULT
12. `ERatingGrade` -- S10 产生，5 值：RG_S, RG_A, RG_B, RG_C, RG_FAIL

每个枚举必须：
- 使用 `UENUM(BlueprintType)` 标记
- 使用 `enum class : uint8` 强类型
- 每个值使用 `UMETA(DisplayName = "...")` 标记
- 包含 doc 注释说明 Owner 和 Consumer

## Acceptance Criteria
- [ ] AC-1: ObserverEnums.h 包含所有 12 个枚举定义，且每个枚举值数量与 GDD 一致
- [ ] AC-2: 所有枚举均使用 `UENUM(BlueprintType)` 和 `enum class : uint8`
- [ ] AC-3: 每个枚举包含 doc 注释标注 Owner 系统和 Consumer 系统
- [ ] AC-4: 文件仅 include "CoreMinimal.h" 和生成头文件，不引用其他 Observer 头文件
- [ ] AC-5: 文件编译通过，枚举可在 Blueprint 中使用（PIE 验证）

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/observer-core/test_enums_defined.cpp

## Dependencies
- Blocked by: S-001 (模块结构必须先存在)
- Blocks: S-003 (结构体引用枚举), S-004 (委托引用枚举)
