// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-037 — DetectionLevel 核心公式 (7 因子乘法)
// File:  tests/unit/stealth-tracking/grace_period_test.cpp
//
// 覆盖验收标准: AC-8 — DetectionFloor 下限保证（ADR-006 双检测同步）
//
// 背景（ADR-006）:
//   S02（TargetAISystem）在 NPC 进入 Searching/Suspicious 状态时，
//   通过 SetDetectionFloor() 注入 DetectionLevel 的最低保证值，
//   确保 DetectionLevel 不会低于 AI 状态所隐含的最低威胁水平。
//
//   状态映射：
//     TAS_Searching  → DetectionFloor = Theta_caution (0.30)
//     TAS_Suspicious → DetectionFloor = Theta_danger  (0.60)
//     TAS_Routine / TAS_Alert → DetectionFloor = 0.0
//
// 测试矩阵:
//   AC-8-A: D_raw > Floor → D_new = D_raw（Floor 无效，不拖拽）
//   AC-8-B: D_raw < Floor → D_new = Floor（Floor 生效，维持下限）
//   AC-8-C: D_raw == Floor → D_new = Floor（精确边界，不变化）
//   AC-8-D: Floor=0.0（默认无注入）→ 行为与无 Floor 相同
//   AC-8-E: Floor 阻止衰减到 0 — 视线中断时检测衰减但不低于 Floor
//   AC-8-F: Floor=1.0 极端情况 → D_new 强制为 1.0
//
// 数学验证基准:
//   AC-8-E: D=0.35, LOS=false, dt=1.0s, Floor=0.30
//           Δ = -R_recovery(0.15) × 1.0 = -0.15
//           D_raw = Clamp(0.35-0.15, 0, 1) = 0.20
//           D_new = Max(0.20, 0.30) = 0.30  ✓（Floor 阻止了衰减到 0.20）
//
// 注意：此测试不模拟 S02 注入流程，仅直接在 FDetectionInput.DetectionFloor 中
//       传入下限值，验证 FDetectionCalculator::Calculate() 的 Floor 应用逻辑。
//
// 测试框架: UE4 Automation Test (IMPLEMENT_SIMPLE_AUTOMATION_TEST)
// 运行命令 (headless):
//   UE4Editor-Cmd.exe [ProjectName]
//     -ExecCmds="Automation RunTests ObserverProtocol.StealthTracking.GracePeriod"
//     -Unattended -NullRHI

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "StealthSystem/Private/DetectionCalculator.h"
#include "StealthTrackingConfig.h"

// =============================================================================
// 测试辅助工具
// =============================================================================

namespace GracePeriodTestHelpers
{
    static UStealthTrackingConfig* MakeDefaultConfig()
    {
        return NewObject<UStealthTrackingConfig>(GetTransientPackage());
    }

    /** 构造衰减场景基准输入（LOS=false，用于测试 Floor 阻止衰减） */
    static FDetectionInput MakeDecayInput(float DeltaTime, float DetectionFloor)
    {
        FDetectionInput Input;
        Input.Distance         = 5.0f;
        Input.FOVAngle         = 0.0f;
        Input.bLineOfSight     = false;                       // 视线中断 → 衰减分支
        Input.MovementState    = EMovementState::MS_Walk;
        Input.TargetAIState    = ETargetAIState::TAS_Routine;
        Input.EffectiveOcclusion = 0.0f;
        Input.CrowdDensity     = 0.0f;
        Input.DetectionFloor   = DetectionFloor;
        Input.DeltaTime        = DeltaTime;
        return Input;
    }

    /** 构造上升场景基准输入（LOS=true，F_dist=1.0，所有乘数=1.0） */
    static FDetectionInput MakeRiseInput(float DeltaTime, float DetectionFloor)
    {
        FDetectionInput Input;
        Input.Distance         = 5.0f;
        Input.FOVAngle         = 0.0f;
        Input.bLineOfSight     = true;
        Input.MovementState    = EMovementState::MS_Walk;
        Input.TargetAIState    = ETargetAIState::TAS_Routine;
        Input.EffectiveOcclusion = 0.0f;
        Input.CrowdDensity     = 0.0f;
        Input.DetectionFloor   = DetectionFloor;
        Input.DeltaTime        = DeltaTime;
        return Input;
    }

    static constexpr float TOLERANCE = 1e-5f;
}

// =============================================================================
// AC-8-A: D_raw > Floor → Floor 无效，输出 D_raw
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGracePeriod_FloorBelowRaw_Test,
    "ObserverProtocol.StealthTracking.GracePeriod.AC8A_FloorBelowRaw",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FGracePeriod_FloorBelowRaw_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = GracePeriodTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-8-A: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);

    // 场景: D=0.5, 上升分支 dt=1s → D_raw=0.5+0.30=0.80, Floor=0.30
    // D_raw(0.80) > Floor(0.30) → Floor 不生效
    const FDetectionInput Input = GracePeriodTestHelpers::MakeRiseInput(1.0f, 0.30f);
    const FDetectionOutput Out = Calc.Calculate(0.5f, Input);

    // Δ = 0.30 × 1.0 × 1.0 = 0.30, D_raw = 0.80, Max(0.80, 0.30) = 0.80
    TestTrue(
        TEXT("AC-8-A: D_raw(0.80) > Floor(0.30) → D_new = 0.80（Floor 无效）"),
        FMath::IsNearlyEqual(Out.NewDetectionLevel, 0.80f, GracePeriodTestHelpers::TOLERANCE)
    );

    return true;
}

// =============================================================================
// AC-8-B: D_raw < Floor → Floor 生效，输出 Floor
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGracePeriod_FloorAboveRaw_Test,
    "ObserverProtocol.StealthTracking.GracePeriod.AC8B_FloorAboveRaw",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FGracePeriod_FloorAboveRaw_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = GracePeriodTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-8-B: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);

    // 场景: D=0.0, 上升分支 dt=0.01s → D_raw ≈ 0.003, Floor=0.30
    // D_raw(~0.003) < Floor(0.30) → Floor 生效 → D_new = 0.30
    const FDetectionInput Input = GracePeriodTestHelpers::MakeRiseInput(0.01f, 0.30f);
    const FDetectionOutput Out = Calc.Calculate(0.0f, Input);

    // Δ = 0.30 × 0.01 = 0.003, D_raw=0.003, Max(0.003, 0.30) = 0.30
    TestTrue(
        TEXT("AC-8-B: D_raw(~0.003) < Floor(0.30) → D_new = 0.30（Floor 强制托底）"),
        FMath::IsNearlyEqual(Out.NewDetectionLevel, 0.30f, GracePeriodTestHelpers::TOLERANCE)
    );

    return true;
}

// =============================================================================
// AC-8-C: D_raw == Floor → 精确边界，输出 Floor（Max 的中性点）
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGracePeriod_FloorEqualsRaw_Test,
    "ObserverProtocol.StealthTracking.GracePeriod.AC8C_FloorEqualsRaw",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FGracePeriod_FloorEqualsRaw_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = GracePeriodTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-8-C: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);

    // 场景: D=0.30, LOS=false, dt=0 → D_raw = Clamp(0.30+0, 0, 1) = 0.30, Floor=0.30
    // Max(0.30, 0.30) = 0.30
    const FDetectionInput Input = GracePeriodTestHelpers::MakeDecayInput(0.0f, 0.30f);
    const FDetectionOutput Out = Calc.Calculate(0.30f, Input);

    TestTrue(
        TEXT("AC-8-C: D_raw == Floor == 0.30 → D_new = 0.30（精确边界）"),
        FMath::IsNearlyEqual(Out.NewDetectionLevel, 0.30f, GracePeriodTestHelpers::TOLERANCE)
    );

    return true;
}

// =============================================================================
// AC-8-D: Floor=0.0（默认无注入）→ 行为与无 Floor 相同
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGracePeriod_ZeroFloor_Test,
    "ObserverProtocol.StealthTracking.GracePeriod.AC8D_ZeroFloor",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FGracePeriod_ZeroFloor_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = GracePeriodTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-8-D: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);

    // 场景: D=0.05, LOS=false, dt=1s, Floor=0.0
    // Δ = -0.15, D_raw = Clamp(0.05-0.15, 0, 1) = 0.0, Max(0.0, 0.0) = 0.0
    const FDetectionInput Input = GracePeriodTestHelpers::MakeDecayInput(1.0f, 0.0f);
    const FDetectionOutput Out = Calc.Calculate(0.05f, Input);

    // D 可以衰减到 0（Floor=0 不阻止）
    TestTrue(
        TEXT("AC-8-D: Floor=0, 衰减后 D_new = 0（可完全衰减到零）"),
        FMath::IsNearlyEqual(Out.NewDetectionLevel, 0.0f, GracePeriodTestHelpers::TOLERANCE)
    );

    return true;
}

// =============================================================================
// AC-8-E: Floor 阻止衰减（核心 ADR-006 行为验证）
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGracePeriod_FloorPreventsDecay_Test,
    "ObserverProtocol.StealthTracking.GracePeriod.AC8E_FloorPreventsDecay",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FGracePeriod_FloorPreventsDecay_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = GracePeriodTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-8-E: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);

    // 场景: D=0.35, LOS=false, dt=1.0s, Floor=Theta_caution=0.30（Searching 状态注入）
    // 手算:
    //   Δ = -R_recovery(0.15) × 1.0 = -0.15
    //   D_raw = Clamp(0.35-0.15, 0, 1) = 0.20
    //   D_new = Max(0.20, 0.30) = 0.30  ← Floor 阻止了衰减到 0.20
    const FDetectionInput Input = GracePeriodTestHelpers::MakeDecayInput(1.0f, Config->Theta_caution);
    const FDetectionOutput Out = Calc.Calculate(0.35f, Input);

    // Assert — 核心 ADR-006 验证
    TestTrue(
        TEXT("AC-8-E: D=0.35, 衰减后 D_raw=0.20, Floor=0.30 → D_new=0.30（Floor 阻止衰减）"),
        FMath::IsNearlyEqual(Out.NewDetectionLevel, Config->Theta_caution, GracePeriodTestHelpers::TOLERANCE)
    );

    // Assert — D_new 不低于 Floor（设计不变量）
    TestTrue(
        TEXT("AC-8-E 不变量: D_new >= DetectionFloor 恒成立"),
        Out.NewDetectionLevel >= Input.DetectionFloor - GracePeriodTestHelpers::TOLERANCE
    );

    // 对比：Floor=0 时会衰减到 0.20（验证 Floor 确实有效）
    FDetectionInput InputNoFloor = GracePeriodTestHelpers::MakeDecayInput(1.0f, 0.0f);
    const FDetectionOutput OutNoFloor = Calc.Calculate(0.35f, InputNoFloor);

    TestTrue(
        TEXT("AC-8-E 对比: Floor=0 时 D_new=0.20（确认 Floor 对结果有影响）"),
        FMath::IsNearlyEqual(OutNoFloor.NewDetectionLevel, 0.20f, GracePeriodTestHelpers::TOLERANCE)
    );

    return true;
}

// =============================================================================
// AC-8-F: Floor=1.0 极端情况 → D_new 强制为 1.0
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FGracePeriod_MaxFloor_Test,
    "ObserverProtocol.StealthTracking.GracePeriod.AC8F_MaxFloor",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FGracePeriod_MaxFloor_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = GracePeriodTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-8-F: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);

    // 场景: Floor=1.0 → 无论任何计算结果，D_new 都被强制为 1.0
    const FDetectionInput Input = GracePeriodTestHelpers::MakeDecayInput(1.0f, 1.0f);
    const FDetectionOutput Out = Calc.Calculate(0.5f, Input);

    TestTrue(
        TEXT("AC-8-F: Floor=1.0 → D_new = 1.0（强制最大值）"),
        FMath::IsNearlyEqual(Out.NewDetectionLevel, 1.0f, GracePeriodTestHelpers::TOLERANCE)
    );

    return true;
}
