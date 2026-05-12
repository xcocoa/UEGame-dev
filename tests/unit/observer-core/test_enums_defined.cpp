// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-002 — Define Shared Enums
// File:  tests/unit/observer-core/test_enums_defined.cpp
//
// 验收标准:
//   AC-1: 所有 12 个枚举存在，且值数量与规范一致。
//   AC-4: EChapterState::CS_Mastered >= EChapterState::CS_Completed 为真，
//         确保"已完成"检查的有序性符合 [ADR-004, C-BLOCK-05]。

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Types/ObserverEnums.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FObserverEnumsDefinedTest,
    "ObserverProtocol.ObserverCore.EnumsDefined",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FObserverEnumsDefinedTest::RunTest(const FString& Parameters)
{
    // ------------------------------------------------------------------
    // AC-1: 验证所有枚举的值数量
    //   断言方式: 取最后一个枚举值 + 1 == 期望的值总数
    //   前提: 枚举值从 0 开始连续递增（uint8 默认行为，无显式赋值）
    // ------------------------------------------------------------------

    TestEqual(TEXT("ETrackingState should have 5 values"),
        (int32)ETrackingState::TS_Lost + 1, 5);

    TestEqual(TEXT("EMissionFailReason should have 3 values"),
        (int32)EMissionFailReason::MFR_NotAtScene + 1, 3);

    TestEqual(TEXT("ETargetAIState should have 4 values"),
        (int32)ETargetAIState::TAS_Suspicious + 1, 4);

    TestEqual(TEXT("EChapterState should have 4 values"),
        (int32)EChapterState::CS_Mastered + 1, 4);

    TestEqual(TEXT("ENarrativeNodeType should have 3 values"),
        (int32)ENarrativeNodeType::NNT_Trigger + 1, 3);

    TestEqual(TEXT("EGameMacroState should have 4 values"),
        (int32)EGameMacroState::GMS_Result + 1, 4);

    TestEqual(TEXT("ERunResult should have 3 values"),
        (int32)ERunResult::RR_Abandoned + 1, 3);

    TestEqual(TEXT("ETimeOfDay should have 2 values"),
        (int32)ETimeOfDay::TOD_Night + 1, 2);

    TestEqual(TEXT("ECoverType should have 6 values"),
        (int32)ECoverType::CT_ShadowZone + 1, 6);

    TestEqual(TEXT("EMovementState should have 5 values"),
        (int32)EMovementState::MS_Cover + 1, 5);

    TestEqual(TEXT("EScreenState should have 5 values"),
        (int32)EScreenState::SS_Result + 1, 5);

    TestEqual(TEXT("ERatingGrade should have 5 values"),
        (int32)ERatingGrade::RG_Fail + 1, 5);

    // ------------------------------------------------------------------
    // AC-4: 验证 EChapterState 有序性 [ADR-004, C-BLOCK-05]
    //   CS_Mastered > CS_Completed 必须成立，以保证
    //   ">= CS_Completed" 能同时命中 Completed 和 Mastered。
    // ------------------------------------------------------------------
    TestTrue(TEXT("CS_Mastered >= CS_Completed (ordered completion check)"),
        EChapterState::CS_Mastered >= EChapterState::CS_Completed);

    return true;
}
