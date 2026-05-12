// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-037 — DetectionLevel 核心公式 (7 因子乘法)
// File:  tests/unit/stealth-tracking/delta_clamp_test.cpp
//
// 覆盖验收标准: AC-6 — Δt 帧时间钳位（EC-04 防大帧跳变利用）
//
// 测试矩阵（默认 Config: MaxDetectionDeltaTime=0.10）:
//   AC-6-A: 正常帧 (dt=0.016s < 0.10) → 使用原始 dt，Δ 正常
//   AC-6-B: 大帧 (dt=0.5s > 0.10)    → dt 钳位为 0.10，Δ 被限制
//   AC-6-C: 极端帧 (dt=5.0s)         → dt 钳位为 0.10，结果与 AC-6-B 相同
//   AC-6-D: dt=0                      → Δ=0，DetectionLevel 不变
//   AC-6-E: dt 恰好等于上限 (dt=0.10) → 使用原始值（FMath::Min 边界）
//
// 数学验证基准（默认 Config，最简场景：LOS=true, F_dist=1.0, 其余因子=1.0）:
//   R_base = 0.30, MaxDetectionDeltaTime = 0.10
//   正常帧 dt=0.016: Δ = 0.30 × 1×1×1×1×1 × 0.016 = 0.0048  ✓
//   大帧 dt=0.50:   实际 dt = Min(0.50, 0.10) = 0.10
//                  Δ = 0.30 × 1×1×1×1×1 × 0.10 = 0.030  ✓
//   极端帧 dt=5.0:  实际 dt = Min(5.0, 0.10) = 0.10
//                  Δ = 0.030（与大帧相同）  ✓
//
// 安全意义 [EC-04]:
//   · 防止调试器断点、系统卡顿产生 Δt=1~10s 使 DetectionLevel 骤增
//   · 防止玩家通过暂停/恢复游戏绕过检测积累
//
// 测试框架: UE4 Automation Test (IMPLEMENT_SIMPLE_AUTOMATION_TEST)
// 运行命令 (headless):
//   UE4Editor-Cmd.exe [ProjectName]
//     -ExecCmds="Automation RunTests ObserverProtocol.StealthTracking.DeltaClamp"
//     -Unattended -NullRHI

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "StealthSystem/Private/DetectionCalculator.h"
#include "StealthTrackingConfig.h"

// =============================================================================
// 测试辅助工具
// =============================================================================

namespace DeltaClampTestHelpers
{
    static UStealthTrackingConfig* MakeDefaultConfig()
    {
        return NewObject<UStealthTrackingConfig>(GetTransientPackage());
    }

    /**
     * 构造"基准纯净"测试输入（仅改变 DeltaTime，其余因子全为 1.0）:
     *   LOS=true, d=5m, Walk, Routine, Occ=0, Density=0, Floor=0
     *   所有乘数因子均为 1.0，使得 Δ = R_base × dt（可直接观测 dt 钳位效果）
     */
    static FDetectionInput MakeClampTestInput(float DeltaTime)
    {
        FDetectionInput Input;
        Input.Distance         = 5.0f;                        // 最优区 → F_dist=1.0
        Input.FOVAngle         = 0.0f;
        Input.bLineOfSight     = true;
        Input.MovementState    = EMovementState::MS_Walk;     // F_mv=1.0
        Input.TargetAIState    = ETargetAIState::TAS_Routine; // F_al=1.0
        Input.EffectiveOcclusion = 0.0f;                      // F_cv=1.0
        Input.CrowdDensity     = 0.0f;                        // F_cr=1.0
        Input.DetectionFloor   = 0.0f;
        Input.DeltaTime        = DeltaTime;
        return Input;
    }

    static constexpr float TOLERANCE = 1e-5f;
}

// =============================================================================
// AC-6-A: 正常帧（dt < MaxDetectionDeltaTime）— 使用原始 dt
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDeltaClamp_NormalFrame_Test,
    "ObserverProtocol.StealthTracking.DeltaClamp.AC6A_NormalFrame",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDeltaClamp_NormalFrame_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = DeltaClampTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-6-A: Config 创建成功"), Config);
    if (!Config) { return false; }

    // MaxDetectionDeltaTime 默认值 = 0.10s
    FDetectionCalculator Calc(Config);
    const FDetectionInput Input = DeltaClampTestHelpers::MakeClampTestInput(0.016f); // ~60fps

    // Act
    const FDetectionOutput Out = Calc.Calculate(0.0f, Input);

    // 手算: Δ = R_base(0.30) × 1×1×1×1×1 × dt(0.016) = 0.0048
    const float ExpectedDelta = Config->R_base * 0.016f;

    // Assert
    TestTrue(
        TEXT("AC-6-A: 正常帧 dt=0.016s → Delta = R_base×dt = 0.0048（未被钳位）"),
        FMath::IsNearlyEqual(Out.DetectionDelta, ExpectedDelta, DeltaClampTestHelpers::TOLERANCE)
    );

    return true;
}

// =============================================================================
// AC-6-B: 大帧（dt > MaxDetectionDeltaTime）— dt 钳位为 MaxDetectionDeltaTime
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDeltaClamp_LargeFrame_Test,
    "ObserverProtocol.StealthTracking.DeltaClamp.AC6B_LargeFrame",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDeltaClamp_LargeFrame_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = DeltaClampTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-6-B: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);
    const FDetectionInput Input_500ms = DeltaClampTestHelpers::MakeClampTestInput(0.5f);

    // Act — 0.5s 大帧
    const FDetectionOutput Out_500ms = Calc.Calculate(0.0f, Input_500ms);

    // 手算: 实际 dt = Min(0.5, 0.10) = 0.10
    // Δ = R_base(0.30) × 0.10 = 0.030
    const float ExpectedDelta = Config->R_base * Config->MaxDetectionDeltaTime;

    // Assert — 大帧使用钳位后的 dt
    TestTrue(
        TEXT("AC-6-B: 大帧 dt=0.5s → Delta = R_base × MaxDeltaTime = 0.030（钳位生效）"),
        FMath::IsNearlyEqual(Out_500ms.DetectionDelta, ExpectedDelta, DeltaClampTestHelpers::TOLERANCE)
    );

    // Assert — 关键：大帧结果必须等于正常极限帧（dt=MaxDetectionDeltaTime）结果
    const FDetectionInput Input_100ms = DeltaClampTestHelpers::MakeClampTestInput(Config->MaxDetectionDeltaTime);
    const FDetectionOutput Out_100ms  = Calc.Calculate(0.0f, Input_100ms);

    TestTrue(
        TEXT("AC-6-B: 钳位后 Delta(dt=0.5s) == Delta(dt=MaxDetectionDeltaTime=0.10s)"),
        FMath::IsNearlyEqual(Out_500ms.DetectionDelta, Out_100ms.DetectionDelta, DeltaClampTestHelpers::TOLERANCE)
    );

    return true;
}

// =============================================================================
// AC-6-C: 极端帧（dt >> MaxDetectionDeltaTime）— 效果与大帧相同
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDeltaClamp_ExtremeFrame_Test,
    "ObserverProtocol.StealthTracking.DeltaClamp.AC6C_ExtremeFrame",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDeltaClamp_ExtremeFrame_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = DeltaClampTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-6-C: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);

    // Act — 5s 极端帧（例如调试器暂停恢复）
    const FDetectionOutput Out_5s    = Calc.Calculate(0.0f, DeltaClampTestHelpers::MakeClampTestInput(5.0f));
    const FDetectionOutput Out_100ms = Calc.Calculate(0.0f, DeltaClampTestHelpers::MakeClampTestInput(Config->MaxDetectionDeltaTime));

    // Assert — 极端帧结果与钳位上限相同（不会超出）
    TestTrue(
        TEXT("AC-6-C: 极端帧 dt=5s → Delta == MaxDetectionDeltaTime 情形相同"),
        FMath::IsNearlyEqual(Out_5s.DetectionDelta, Out_100ms.DetectionDelta, DeltaClampTestHelpers::TOLERANCE)
    );

    // Assert — 安全上界：DetectionLevel 增量不超过 R_base × MaxDetectionDeltaTime
    const float MaxPossibleDelta = Config->R_base * Config->MaxDetectionDeltaTime;
    TestTrue(
        TEXT("AC-6-C: 任何帧下 Delta <= R_base × MaxDetectionDeltaTime（安全上界）"),
        Out_5s.DetectionDelta <= MaxPossibleDelta + DeltaClampTestHelpers::TOLERANCE
    );

    return true;
}

// =============================================================================
// AC-6-D: dt=0 — DetectionLevel 不变（零时帧，Δ=0）
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDeltaClamp_ZeroDeltaTime_Test,
    "ObserverProtocol.StealthTracking.DeltaClamp.AC6D_ZeroDeltaTime",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDeltaClamp_ZeroDeltaTime_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = DeltaClampTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-6-D: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);

    // Act — dt=0 的零时帧
    const FDetectionOutput OutRise  = Calc.Calculate(0.5f, DeltaClampTestHelpers::MakeClampTestInput(0.0f));

    // Assert — 上升分支：Δ = R_base × 0 = 0 → DetectionLevel 不变
    TestTrue(
        TEXT("AC-6-D: dt=0, LOS=true → Delta = 0，DetectionLevel 不变"),
        FMath::IsNearlyEqual(OutRise.DetectionDelta, 0.0f, DeltaClampTestHelpers::TOLERANCE)
    );
    TestTrue(
        TEXT("AC-6-D: dt=0 → NewDetectionLevel = CurrentDetectionLevel = 0.5"),
        FMath::IsNearlyEqual(OutRise.NewDetectionLevel, 0.5f, DeltaClampTestHelpers::TOLERANCE)
    );

    // Assert — 衰减分支：Δ = -R_recovery × 0 = 0 → DetectionLevel 不变
    FDetectionInput DecayInput = DeltaClampTestHelpers::MakeClampTestInput(0.0f);
    DecayInput.bLineOfSight = false;
    const FDetectionOutput OutDecay = Calc.Calculate(0.5f, DecayInput);

    TestTrue(
        TEXT("AC-6-D: dt=0, LOS=false → Delta = 0，DetectionLevel 不变"),
        FMath::IsNearlyEqual(OutDecay.DetectionDelta, 0.0f, DeltaClampTestHelpers::TOLERANCE)
    );

    return true;
}

// =============================================================================
// AC-6-E: dt == MaxDetectionDeltaTime — 边界值（Min 取 dt 本身）
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDeltaClamp_ExactBoundary_Test,
    "ObserverProtocol.StealthTracking.DeltaClamp.AC6E_ExactBoundary",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDeltaClamp_ExactBoundary_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = DeltaClampTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-6-E: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);

    // dt 恰好等于上限：Min(0.10, 0.10) = 0.10
    const FDetectionOutput Out = Calc.Calculate(
        0.0f,
        DeltaClampTestHelpers::MakeClampTestInput(Config->MaxDetectionDeltaTime)
    );

    // Δ = R_base × MaxDetectionDeltaTime = 0.30 × 0.10 = 0.030
    const float ExpectedDelta = Config->R_base * Config->MaxDetectionDeltaTime;

    TestTrue(
        TEXT("AC-6-E: dt == MaxDetectionDeltaTime → Delta = R_base × MaxDeltaTime（精确计算）"),
        FMath::IsNearlyEqual(Out.DetectionDelta, ExpectedDelta, DeltaClampTestHelpers::TOLERANCE)
    );

    return true;
}
