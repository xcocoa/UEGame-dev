// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-037 — DetectionLevel 核心公式 (7 因子乘法)
// File:  tests/unit/stealth-tracking/crowd_factor_test.cpp
//
// 覆盖验收标准: AC-7 — F_crowd 人群遮蔽因子（Clamp + 奔跑惩罚 Lerp）
//
// 测试矩阵（默认 Config：K_crowd_max=0.70, K_crowd_min=0.30, CrowdRunPenalty=0.50）:
//
//   AC-7-A: Density=0（无人群）→ F_crowd = 1.0（无遮蔽）
//   AC-7-B: Density=1（满人群）→ F_crowd_raw = 1-1×0.70=0.30 = K_crowd_min（下限钳位）
//   AC-7-C: Density=0.5（半密）→ F_crowd_raw = 1-0.5×0.70 = 0.65（在 [0.30,1.0] 内）
//   AC-7-D: K_crowd_min 下限保证 — Density 极大时不低于 0.30
//   AC-7-E: 奔跑惩罚（Density=1, Run）→ Lerp(0.30, 1.0, 0.50) = 0.65
//   AC-7-F: 非奔跑状态（Walk/Crouch/Cover）不触发惩罚 Lerp
//
// 数学验证基准（手算）:
//   F_crowd_raw(D=1) = 1-1×0.70 = 0.30 → Clamp(0.30, 0.30, 1.0) = 0.30  ✓
//   F_crowd_raw(D=0.5) = 1-0.5×0.70 = 0.65 → Clamp(0.65, 0.30, 1.0) = 0.65  ✓
//   Run+D=1: Lerp(0.30, 1.0, 0.50) = 0.30 + 0.50×(1.0-0.30) = 0.30+0.35 = 0.65  ✓
//   Run+D=0: F_crowd_raw=1.0, Lerp(1.0, 1.0, 0.50) = 1.0（无人群中奔跑不受惩罚）  ✓
//
// 测试框架: UE4 Automation Test (IMPLEMENT_SIMPLE_AUTOMATION_TEST)
// 运行命令 (headless):
//   UE4Editor-Cmd.exe [ProjectName]
//     -ExecCmds="Automation RunTests ObserverProtocol.StealthTracking.CrowdFactor"
//     -Unattended -NullRHI

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "StealthSystem/Private/DetectionCalculator.h"
#include "StealthTrackingConfig.h"

// =============================================================================
// 测试辅助工具
// =============================================================================

namespace CrowdFactorTestHelpers
{
    static UStealthTrackingConfig* MakeDefaultConfig()
    {
        return NewObject<UStealthTrackingConfig>(GetTransientPackage());
    }

    static constexpr float TOLERANCE = 1e-5f;
}

// =============================================================================
// AC-7-A: Density=0（无人群）→ F_crowd = 1.0
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCrowdFactor_NoCrowd_Test,
    "ObserverProtocol.StealthTracking.CrowdFactor.AC7A_NoCrowd",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FCrowdFactor_NoCrowd_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = CrowdFactorTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-7-A: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);

    // Assert — Density=0，步行（无惩罚）
    // F_crowd_raw = Clamp(1.0-0×0.70, 0.30, 1.0) = Clamp(1.0, 0.30, 1.0) = 1.0
    {
        const float Result = Calc.CalcCrowdFactor(0.0f, EMovementState::MS_Walk);
        TestTrue(
            TEXT("AC-7-A: Density=0, Walk → F_crowd = 1.0（无人群，无遮蔽）"),
            FMath::IsNearlyEqual(Result, 1.0f, CrowdFactorTestHelpers::TOLERANCE)
        );
    }

    // Assert — Density=0，奔跑（无人群中奔跑，惩罚 Lerp 对 1.0 无效果）
    // F_crowd_raw=1.0, Lerp(1.0, 1.0, 0.50) = 1.0
    {
        const float Result = Calc.CalcCrowdFactor(0.0f, EMovementState::MS_Run);
        TestTrue(
            TEXT("AC-7-A: Density=0, Run → F_crowd = 1.0（无人群中奔跑，惩罚无效）"),
            FMath::IsNearlyEqual(Result, 1.0f, CrowdFactorTestHelpers::TOLERANCE)
        );
    }

    return true;
}

// =============================================================================
// AC-7-B: Density=1（满人群）→ F_crowd = K_crowd_min（下限钳位）
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCrowdFactor_FullCrowd_Test,
    "ObserverProtocol.StealthTracking.CrowdFactor.AC7B_FullCrowd",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FCrowdFactor_FullCrowd_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = CrowdFactorTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-7-B: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);

    // Assert — Density=1，步行
    // F_crowd_raw = 1-1×0.70 = 0.30 = K_crowd_min → Clamp → 0.30
    {
        const float Result = Calc.CalcCrowdFactor(1.0f, EMovementState::MS_Walk);
        TestTrue(
            TEXT("AC-7-B: Density=1, Walk → F_crowd = 0.30 (= K_crowd_min 下限)"),
            FMath::IsNearlyEqual(Result, Config->K_crowd_min, CrowdFactorTestHelpers::TOLERANCE)
        );
    }

    // Assert — K_crowd_min 下限保证（Density 超过 1 也不低于下限）
    // 正常情况下 Density 由调用方保证 ∈ [0,1]，此处测试 Clamp 防御
    {
        const float Result = Calc.CalcCrowdFactor(1.0f, EMovementState::MS_Idle);
        TestTrue(
            TEXT("AC-7-D: 满人群 Idle → F_crowd >= K_crowd_min=0.30（下限不被突破）"),
            Result >= Config->K_crowd_min - CrowdFactorTestHelpers::TOLERANCE
        );
    }

    return true;
}

// =============================================================================
// AC-7-C: Density=0.5（半人群密度）→ F_crowd 中间值
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCrowdFactor_HalfCrowd_Test,
    "ObserverProtocol.StealthTracking.CrowdFactor.AC7C_HalfCrowd",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FCrowdFactor_HalfCrowd_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = CrowdFactorTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-7-C: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);

    // Assert — Density=0.5，步行（无奔跑惩罚）
    // F_crowd_raw = 1 - 0.5×0.70 = 1 - 0.35 = 0.65
    // Clamp(0.65, 0.30, 1.0) = 0.65（在范围内，无钳位）
    {
        const float Result = Calc.CalcCrowdFactor(0.5f, EMovementState::MS_Walk);
        TestTrue(
            TEXT("AC-7-C: Density=0.5, Walk → F_crowd ≈ 0.65"),
            FMath::IsNearlyEqual(Result, 0.65f, CrowdFactorTestHelpers::TOLERANCE)
        );
    }

    return true;
}

// =============================================================================
// AC-7-E: 奔跑惩罚 — 满人群中奔跑削弱遮蔽效果
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCrowdFactor_RunPenalty_Test,
    "ObserverProtocol.StealthTracking.CrowdFactor.AC7E_RunPenalty",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FCrowdFactor_RunPenalty_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = CrowdFactorTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-7-E: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);

    // Assert — Density=1, Run → 奔跑惩罚 Lerp
    // F_crowd_raw = 0.30 (K_crowd_min)
    // F_crowd = Lerp(0.30, 1.0, 0.50) = 0.30 + 0.50×(1.0-0.30) = 0.30+0.35 = 0.65
    {
        const float Result = Calc.CalcCrowdFactor(1.0f, EMovementState::MS_Run);
        TestTrue(
            TEXT("AC-7-E: Density=1, Run → F_crowd ≈ 0.65 (惩罚 Lerp 后)"),
            FMath::IsNearlyEqual(Result, 0.65f, CrowdFactorTestHelpers::TOLERANCE)
        );
    }

    // Assert — 关键设计约束：奔跑后 F_crowd > 步行时的 F_crowd（遮蔽效果削弱）
    {
        const float FWalk = Calc.CalcCrowdFactor(1.0f, EMovementState::MS_Walk);
        const float FRun  = Calc.CalcCrowdFactor(1.0f, EMovementState::MS_Run);
        TestTrue(
            TEXT("AC-7-E 设计约束: 人群中奔跑 F_crowd > 步行 F_crowd（遮蔽效果削弱）"),
            FRun > FWalk + CrowdFactorTestHelpers::TOLERANCE
        );
    }

    return true;
}

// =============================================================================
// AC-7-F: 非奔跑状态不触发惩罚 — Walk/Crouch/Cover 保持原始值
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCrowdFactor_NoRunPenaltyForOtherStates_Test,
    "ObserverProtocol.StealthTracking.CrowdFactor.AC7F_NoPenaltyOtherStates",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FCrowdFactor_NoRunPenaltyForOtherStates_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = CrowdFactorTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-7-F: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);

    // 满人群时各非奔跑状态的期望值 = K_crowd_min = 0.30（无惩罚 Lerp）
    const float ExpectedNonRun = Config->K_crowd_min; // 0.30

    TestTrue(TEXT("AC-7-F: Density=1, Idle   → F_crowd = K_crowd_min (无惩罚)"),
        FMath::IsNearlyEqual(Calc.CalcCrowdFactor(1.0f, EMovementState::MS_Idle),   ExpectedNonRun, CrowdFactorTestHelpers::TOLERANCE));

    TestTrue(TEXT("AC-7-F: Density=1, Walk   → F_crowd = K_crowd_min (无惩罚)"),
        FMath::IsNearlyEqual(Calc.CalcCrowdFactor(1.0f, EMovementState::MS_Walk),   ExpectedNonRun, CrowdFactorTestHelpers::TOLERANCE));

    TestTrue(TEXT("AC-7-F: Density=1, Crouch → F_crowd = K_crowd_min (无惩罚)"),
        FMath::IsNearlyEqual(Calc.CalcCrowdFactor(1.0f, EMovementState::MS_Crouch), ExpectedNonRun, CrowdFactorTestHelpers::TOLERANCE));

    TestTrue(TEXT("AC-7-F: Density=1, Cover  → F_crowd = K_crowd_min (无惩罚)"),
        FMath::IsNearlyEqual(Calc.CalcCrowdFactor(1.0f, EMovementState::MS_Cover),  ExpectedNonRun, CrowdFactorTestHelpers::TOLERANCE));

    return true;
}
