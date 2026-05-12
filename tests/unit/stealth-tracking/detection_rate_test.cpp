// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-037 — DetectionLevel 核心公式 (7 因子乘法)
// File:  tests/unit/stealth-tracking/detection_rate_test.cpp
//
// 覆盖验收标准:
//   AC-2 — 主公式上升分支：LOS=true 时 7 因子乘法正确执行
//   AC-3 — 主公式衰减分支：LOS=false 时使用 R_recovery 衰减
//   AC-4 — F_move 查表：5 种移动状态对应正确乘数
//   AC-5 — F_alert 查表：4 种 AI 状态对应正确乘数
//
// 数学验证基准（默认 Config 参数）:
//   AC-2 基准场景（最简验证，仅变距离因子）:
//     条件：LOS=true, d=5m(F_dist=1.0), WALK(F_mv=1.0),
//           ROUTINE(F_al=1.0), Occ=0(F_cv=1.0), Density=0(F_cr=1.0), dt=1.0s
//     Δ = 0.30 × 1.0 × 1.0 × 1.0 × 1.0 × 1.0 × 1.0 = 0.30
//     D_new = Clamp(0.0 + 0.30, 0, 1) = 0.30  ✓
//
//   AC-2 复合因子场景（近身+奔跑+警戒）:
//     条件：LOS=true, d=1m(F_dist=3.0), RUN(F_mv=1.8),
//           ALERT(F_al=2.5), Occ=0(F_cv=1.0), Density=0(F_cr=1.0), dt=0.1s
//     Δ = 0.30 × 3.0 × 1.8 × 2.5 × 1.0 × 1.0 × 0.1 = 0.405
//     D_new = Clamp(0.0 + 0.405, 0, 1) = 0.405  ✓
//
//   AC-3 衰减场景:
//     条件：LOS=false, D=0.6, dt=1.0s
//     Δ = -0.15 × 1.0 = -0.15
//     D_new = Clamp(0.6 - 0.15, 0, 1) = 0.45  ✓
//
// 测试框架: UE4 Automation Test (IMPLEMENT_SIMPLE_AUTOMATION_TEST)
// 运行命令 (headless):
//   UE4Editor-Cmd.exe [ProjectName]
//     -ExecCmds="Automation RunTests ObserverProtocol.StealthTracking.DetectionRate"
//     -Unattended -NullRHI

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "StealthSystem/Private/DetectionCalculator.h"
#include "StealthTrackingConfig.h"

// =============================================================================
// 测试辅助工具
// =============================================================================

namespace DetectionRateTestHelpers
{
    static UStealthTrackingConfig* MakeDefaultConfig()
    {
        return NewObject<UStealthTrackingConfig>(GetTransientPackage());
    }

    /**
     * 构造一个"最简纯净"测试输入：
     *   · LOS=true, 最优距离, 步行, 常规巡逻, 无遮蔽, 无人群, 无 Floor
     *   · 只需覆盖想测的字段，其余均为"乘数=1.0"基准
     */
    static FDetectionInput MakeBaseInput(float DeltaTime = 1.0f)
    {
        FDetectionInput Input;
        Input.Distance         = 5.0f;                     // 最优区 → F_dist=1.0
        Input.FOVAngle         = 0.0f;
        Input.bLineOfSight     = true;
        Input.MovementState    = EMovementState::MS_Walk;  // F_mv=1.0
        Input.TargetAIState    = ETargetAIState::TAS_Routine; // F_al=1.0
        Input.EffectiveOcclusion = 0.0f;                   // F_cv=1.0
        Input.CrowdDensity     = 0.0f;                     // F_cr=1.0
        Input.DetectionFloor   = 0.0f;
        Input.DeltaTime        = DeltaTime;
        return Input;
    }

    static constexpr float TOLERANCE = 1e-4f;
}

// =============================================================================
// AC-2: 上升分支 — 基础场景（所有乘数=1.0）
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDetectionRate_RiseBasic_Test,
    "ObserverProtocol.StealthTracking.DetectionRate.AC2_RiseBasic",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDetectionRate_RiseBasic_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = DetectionRateTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-2: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);
    FDetectionInput Input = DetectionRateTestHelpers::MakeBaseInput(1.0f);

    // Act
    const FDetectionOutput Out = Calc.Calculate(0.0f, Input);

    // Assert — 基础场景：Δ = R_base(0.30) × 1×1×1×1×1 × dt(1.0) = 0.30
    // 手算：D_new = Clamp(0.0 + 0.30, 0, 1) = 0.30
    TestTrue(
        TEXT("AC-2: 基础上升场景 D_new ≈ 0.30 (R_base × dt)"),
        FMath::IsNearlyEqual(Out.NewDetectionLevel, 0.30f, DetectionRateTestHelpers::TOLERANCE)
    );
    TestTrue(
        TEXT("AC-2: Delta ≈ +0.30"),
        FMath::IsNearlyEqual(Out.DetectionDelta, 0.30f, DetectionRateTestHelpers::TOLERANCE)
    );
    // 验证各因子输出
    TestTrue(TEXT("AC-2: F_distance ≈ 1.0"), FMath::IsNearlyEqual(Out.F_distance, 1.0f, DetectionRateTestHelpers::TOLERANCE));
    TestTrue(TEXT("AC-2: F_move ≈ 1.0"),     FMath::IsNearlyEqual(Out.F_move,     1.0f, DetectionRateTestHelpers::TOLERANCE));
    TestTrue(TEXT("AC-2: F_alert ≈ 1.0"),    FMath::IsNearlyEqual(Out.F_alert,    1.0f, DetectionRateTestHelpers::TOLERANCE));
    TestTrue(TEXT("AC-2: F_cover ≈ 1.0"),    FMath::IsNearlyEqual(Out.F_cover,    1.0f, DetectionRateTestHelpers::TOLERANCE));
    TestTrue(TEXT("AC-2: F_crowd ≈ 1.0"),    FMath::IsNearlyEqual(Out.F_crowd,    1.0f, DetectionRateTestHelpers::TOLERANCE));

    return true;
}

// =============================================================================
// AC-2: 上升分支 — 复合因子场景（近身 + 奔跑 + 最高警觉）
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDetectionRate_RiseComplex_Test,
    "ObserverProtocol.StealthTracking.DetectionRate.AC2_RiseComplex",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDetectionRate_RiseComplex_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = DetectionRateTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-2 复合: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);
    FDetectionInput Input = DetectionRateTestHelpers::MakeBaseInput(0.1f);
    Input.Distance      = 1.0f;                       // d < D_proximity=2m → F_dist=3.0
    Input.MovementState = EMovementState::MS_Run;     // F_mv=1.8
    Input.TargetAIState = ETargetAIState::TAS_Alert;  // F_al=2.5

    // 手算:
    // Δ = R_base(0.30) × F_dist(3.0) × F_mv(1.8) × F_al(2.5) × F_cv(1.0) × F_cr(1.0) × dt(0.1)
    // Δ = 0.30 × 3.0 × 1.8 × 2.5 × 0.1 = 0.30 × 1.35 = 0.405
    const float ExpectedDelta = 0.30f * 3.0f * 1.8f * 2.5f * 1.0f * 1.0f * 0.1f; // 0.405

    // Act
    const FDetectionOutput Out = Calc.Calculate(0.0f, Input);

    // Assert
    TestTrue(
        TEXT("AC-2 复合: Delta ≈ 0.405 (近身+奔跑+最高警觉)"),
        FMath::IsNearlyEqual(Out.DetectionDelta, ExpectedDelta, DetectionRateTestHelpers::TOLERANCE)
    );
    TestTrue(
        TEXT("AC-2 复合: D_new ≈ 0.405"),
        FMath::IsNearlyEqual(Out.NewDetectionLevel, ExpectedDelta, DetectionRateTestHelpers::TOLERANCE)
    );
    TestTrue(TEXT("AC-2 复合: F_distance ≈ 3.0"), FMath::IsNearlyEqual(Out.F_distance, 3.0f, DetectionRateTestHelpers::TOLERANCE));
    TestTrue(TEXT("AC-2 复合: F_move ≈ 1.8"),     FMath::IsNearlyEqual(Out.F_move,     1.8f, DetectionRateTestHelpers::TOLERANCE));
    TestTrue(TEXT("AC-2 复合: F_alert ≈ 2.5"),    FMath::IsNearlyEqual(Out.F_alert,    2.5f, DetectionRateTestHelpers::TOLERANCE));

    return true;
}

// =============================================================================
// AC-3: 衰减分支 — LOS=false 时使用 R_recovery 线性衰减
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDetectionRate_Decay_Test,
    "ObserverProtocol.StealthTracking.DetectionRate.AC3_Decay",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDetectionRate_Decay_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = DetectionRateTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-3: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);
    FDetectionInput Input = DetectionRateTestHelpers::MakeBaseInput(1.0f);
    Input.bLineOfSight = false;  // 关键：视线中断，走衰减分支

    // Act — 起始 D = 0.6
    const FDetectionOutput Out = Calc.Calculate(0.6f, Input);

    // 手算: Δ = -R_recovery(0.15) × dt(1.0) = -0.15
    // D_new = Clamp(0.6 - 0.15, 0, 1) = 0.45
    TestTrue(
        TEXT("AC-3: LOS=false, Delta ≈ -0.15 (衰减)"),
        FMath::IsNearlyEqual(Out.DetectionDelta, -0.15f, DetectionRateTestHelpers::TOLERANCE)
    );
    TestTrue(
        TEXT("AC-3: D_new ≈ 0.45 (0.60 - 0.15)"),
        FMath::IsNearlyEqual(Out.NewDetectionLevel, 0.45f, DetectionRateTestHelpers::TOLERANCE)
    );

    return true;
}

// =============================================================================
// AC-3: 衰减分支 — F_distance=0（超出 D_max）时也走衰减
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDetectionRate_DecayBeyondMax_Test,
    "ObserverProtocol.StealthTracking.DetectionRate.AC3_DecayBeyondMax",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDetectionRate_DecayBeyondMax_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = DetectionRateTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-3 BeyondMax: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);
    FDetectionInput Input = DetectionRateTestHelpers::MakeBaseInput(1.0f);
    Input.bLineOfSight = true;          // LOS=true...
    Input.Distance     = 100.0f;        // ...但距离超出 D_max=18m → F_dist=0 → 走衰减

    // Act — 起始 D = 0.5
    const FDetectionOutput Out = Calc.Calculate(0.5f, Input);

    // F_dist=0 → 满足 !(bLineOfSight && F_dist > 0) → 衰减分支
    // Δ = -R_recovery(0.15) × dt(1.0) = -0.15
    // D_new = Clamp(0.5 - 0.15, 0, 1) = 0.35
    TestTrue(
        TEXT("AC-3 BeyondMax: LOS=true 但 d>D_max → 仍衰减，Delta ≈ -0.15"),
        FMath::IsNearlyEqual(Out.DetectionDelta, -0.15f, DetectionRateTestHelpers::TOLERANCE)
    );
    TestTrue(
        TEXT("AC-3 BeyondMax: D_new ≈ 0.35"),
        FMath::IsNearlyEqual(Out.NewDetectionLevel, 0.35f, DetectionRateTestHelpers::TOLERANCE)
    );

    return true;
}

// =============================================================================
// AC-4: F_move 查表 — 5 种移动状态乘数验证
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDetectionRate_MoveFactor_Test,
    "ObserverProtocol.StealthTracking.DetectionRate.AC4_MoveFactor",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDetectionRate_MoveFactor_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = DetectionRateTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-4: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);

    // 测试辅助：用 Calculate 读取 F_move 输出（其余因子均为 1.0 的基准环境）
    auto GetMoveFactor = [&](EMovementState State) -> float
    {
        FDetectionInput Input = DetectionRateTestHelpers::MakeBaseInput(1.0f);
        Input.MovementState = State;
        return Calc.Calculate(0.0f, Input).F_move;
    };

    // Assert — 逐状态验证（与 Config 默认值对照）
    TestTrue(TEXT("AC-4: MS_Idle   → F_move = 0.70"),
        FMath::IsNearlyEqual(GetMoveFactor(EMovementState::MS_Idle),   0.70f, DetectionRateTestHelpers::TOLERANCE));

    TestTrue(TEXT("AC-4: MS_Walk   → F_move = 1.00"),
        FMath::IsNearlyEqual(GetMoveFactor(EMovementState::MS_Walk),   1.00f, DetectionRateTestHelpers::TOLERANCE));

    TestTrue(TEXT("AC-4: MS_Run    → F_move = 1.80"),
        FMath::IsNearlyEqual(GetMoveFactor(EMovementState::MS_Run),    1.80f, DetectionRateTestHelpers::TOLERANCE));

    TestTrue(TEXT("AC-4: MS_Crouch → F_move = 0.50"),
        FMath::IsNearlyEqual(GetMoveFactor(EMovementState::MS_Crouch), 0.50f, DetectionRateTestHelpers::TOLERANCE));

    TestTrue(TEXT("AC-4: MS_Cover  → F_move = 0.20"),
        FMath::IsNearlyEqual(GetMoveFactor(EMovementState::MS_Cover),  0.20f, DetectionRateTestHelpers::TOLERANCE));

    // 额外验证：CalcMoveFactor 直接调用
    TestTrue(TEXT("AC-4 直接: CalcMoveFactor(MS_Run)=1.80"),
        FMath::IsNearlyEqual(Calc.CalcMoveFactor(EMovementState::MS_Run), 1.80f, DetectionRateTestHelpers::TOLERANCE));

    return true;
}

// =============================================================================
// AC-5: F_alert 查表 — 4 种 AI 警觉状态乘数验证
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDetectionRate_AlertFactor_Test,
    "ObserverProtocol.StealthTracking.DetectionRate.AC5_AlertFactor",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDetectionRate_AlertFactor_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = DetectionRateTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-5: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);

    // 直接调用 CalcAlertFactor 验证（不需要完整 Calculate）
    TestTrue(TEXT("AC-5: TAS_Routine    → F_alert = 1.00"),
        FMath::IsNearlyEqual(Calc.CalcAlertFactor(ETargetAIState::TAS_Routine),    1.00f, DetectionRateTestHelpers::TOLERANCE));

    TestTrue(TEXT("AC-5: TAS_Suspicious → F_alert = 1.50"),
        FMath::IsNearlyEqual(Calc.CalcAlertFactor(ETargetAIState::TAS_Suspicious), 1.50f, DetectionRateTestHelpers::TOLERANCE));

    TestTrue(TEXT("AC-5: TAS_Searching  → F_alert = 2.00"),
        FMath::IsNearlyEqual(Calc.CalcAlertFactor(ETargetAIState::TAS_Searching),  2.00f, DetectionRateTestHelpers::TOLERANCE));

    TestTrue(TEXT("AC-5: TAS_Alert      → F_alert = 2.50"),
        FMath::IsNearlyEqual(Calc.CalcAlertFactor(ETargetAIState::TAS_Alert),      2.50f, DetectionRateTestHelpers::TOLERANCE));

    // 额外验证：威胁等级单调递增（设计约束）
    TestTrue(
        TEXT("AC-5 设计约束: F_alert(ROUTINE) < F_alert(SUSPICIOUS) < F_alert(SEARCHING) < F_alert(ALERT)"),
        Config->A_routine < Config->A_suspicious &&
        Config->A_suspicious < Config->A_searching &&
        Config->A_searching < Config->A_alert
    );

    return true;
}
