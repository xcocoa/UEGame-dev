// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-037 — DetectionLevel 核心公式 (7 因子乘法)
// File:  tests/unit/stealth-tracking/distance_factor_test.cpp
//
// 覆盖验收标准: AC-1 — F_distance 4 区间分段线性函数
//
// 测试矩阵（使用默认 Config：D_proximity=2, D_optimal_max=8, D_max=18, K_proximity=3）:
//   AC-1-A: d ≤ D_proximity(2m)      → 返回 K_proximity(3.0)
//   AC-1-B: d = D_proximity 边界      → 精确等于 K_proximity(3.0)
//   AC-1-C: 最优区内(2m < d ≤ 8m)    → 返回 1.0
//   AC-1-D: d = D_optimal_max 边界   → 精确等于 1.0
//   AC-1-E: 衰减区中点(13m)          → Lerp(1→0, (13-8)/(18-8)) = 0.5
//   AC-1-F: d = D_max(18m) 边界      → 精确等于 0.0（Lerp 终点）
//   AC-1-G: d > D_max(20m)           → 返回 0.0
//   AC-1-H: d = 0（零距离，最近）     → 返回 K_proximity(3.0)
//
// 测试框架: UE4 Automation Test (IMPLEMENT_SIMPLE_AUTOMATION_TEST)
// 运行命令 (headless):
//   UE4Editor-Cmd.exe [ProjectName]
//     -ExecCmds="Automation RunTests ObserverProtocol.StealthTracking.DistanceFactor"
//     -Unattended -NullRHI
//
// 数学验证基准（手算）:
//   Lerp(1.0, 0.0, t) = 1 - t
//   t@13m = (13-8)/(18-8) = 5/10 = 0.5  → F_distance = 0.5  ✓
//   t@10m = (10-8)/(18-8) = 2/10 = 0.2  → F_distance = 0.8  ✓
//   t@18m = (18-8)/(18-8) = 10/10 = 1.0 → F_distance = 0.0  ✓

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "StealthSystem/Private/DetectionCalculator.h"
#include "StealthTrackingConfig.h"

// =============================================================================
// 测试辅助工具
// =============================================================================

namespace DistanceFactorTestHelpers
{
    /**
     * 创建使用默认参数的 UStealthTrackingConfig 实例（不需要 DataAsset 文件）。
     * 默认值与 GDD §7.1 一致：
     *   D_proximity    = 2.0m
     *   D_optimal_max  = 8.0m
     *   D_max          = 18.0m
     *   K_proximity    = 3.0
     */
    static UStealthTrackingConfig* MakeDefaultConfig()
    {
        return NewObject<UStealthTrackingConfig>(GetTransientPackage());
    }

    /** 浮点精度容差（UE 单精度浮点计算误差范围）*/
    static constexpr float TOLERANCE = 1e-5f;
}

// =============================================================================
// AC-1-A: 近身区 d ≤ D_proximity → K_proximity
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDistanceFactor_ProximityZone_Test,
    "ObserverProtocol.StealthTracking.DistanceFactor.AC1A_ProximityZone",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDistanceFactor_ProximityZone_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = DistanceFactorTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-1-A: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);

    // Assert — 明显处于近身区内 (1.0m < D_proximity=2.0m)
    {
        const float Result = Calc.CalcDistanceFactor(1.0f);
        TestEqual(
            TEXT("AC-1-A: d=1.0m (< D_proximity=2m) → F_distance = K_proximity=3.0"),
            Result, Config->K_proximity
        );
    }

    // Assert — 零距离（极端情况，仍在近身区）
    {
        const float Result = Calc.CalcDistanceFactor(0.0f);
        TestEqual(
            TEXT("AC-1-H: d=0m → F_distance = K_proximity=3.0"),
            Result, Config->K_proximity
        );
    }

    return true;
}

// =============================================================================
// AC-1-B: 近身区边界 d == D_proximity → K_proximity（边界包含）
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDistanceFactor_ProximityBoundary_Test,
    "ObserverProtocol.StealthTracking.DistanceFactor.AC1B_ProximityBoundary",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDistanceFactor_ProximityBoundary_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = DistanceFactorTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-1-B: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);

    // Assert — 精确等于 D_proximity=2.0m（区间 1 的右端点，条件为 <=）
    const float Result = Calc.CalcDistanceFactor(Config->D_proximity);
    TestEqual(
        TEXT("AC-1-B: d == D_proximity=2.0m → F_distance = K_proximity=3.0 (边界包含)"),
        Result, Config->K_proximity
    );

    return true;
}

// =============================================================================
// AC-1-C: 最优检测区 D_proximity < d ≤ D_optimal_max → 1.0
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDistanceFactor_OptimalZone_Test,
    "ObserverProtocol.StealthTracking.DistanceFactor.AC1C_OptimalZone",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDistanceFactor_OptimalZone_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = DistanceFactorTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-1-C: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);

    // Assert — 最优区中点 5.0m (D_proximity=2 < 5 ≤ D_optimal_max=8)
    {
        const float Result = Calc.CalcDistanceFactor(5.0f);
        TestEqual(
            TEXT("AC-1-C: d=5.0m (最优区中点) → F_distance = 1.0"),
            Result, 1.0f
        );
    }

    // Assert — 最优区左端点（刚好超过 D_proximity）
    {
        // 2.001m > D_proximity=2.0m，进入区间 2
        const float Result = Calc.CalcDistanceFactor(2.001f);
        TestEqual(
            TEXT("AC-1-C: d=2.001m (刚超近身区) → F_distance = 1.0"),
            Result, 1.0f
        );
    }

    // Assert — d == D_optimal_max=8.0m（区间 2 右端点，条件为 <=）
    {
        const float Result = Calc.CalcDistanceFactor(Config->D_optimal_max);
        TestEqual(
            TEXT("AC-1-D: d == D_optimal_max=8.0m → F_distance = 1.0 (边界包含)"),
            Result, 1.0f
        );
    }

    return true;
}

// =============================================================================
// AC-1-E: 衰减区 Lerp 计算验证（手算基准）
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDistanceFactor_DecayZoneLerp_Test,
    "ObserverProtocol.StealthTracking.DistanceFactor.AC1E_DecayZoneLerp",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDistanceFactor_DecayZoneLerp_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = DistanceFactorTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-1-E: Config 创建成功"), Config);
    if (!Config) { return false; }

    // Config 默认值确认：D_optimal_max=8, D_max=18 → 衰减区长度=10m
    FDetectionCalculator Calc(Config);

    // Assert — 衰减区中点 13m
    // 手算: t = (13-8)/(18-8) = 5/10 = 0.5 → Lerp(1.0, 0.0, 0.5) = 0.5
    {
        const float Result = Calc.CalcDistanceFactor(13.0f);
        TestTrue(
            TEXT("AC-1-E: d=13m (衰减区中点) → F_distance ≈ 0.5"),
            FMath::IsNearlyEqual(Result, 0.5f, DistanceFactorTestHelpers::TOLERANCE)
        );
    }

    // Assert — 衰减区 1/4 处 10.5m
    // 手算: t = (10.5-8)/(18-8) = 2.5/10 = 0.25 → Lerp(1.0, 0.0, 0.25) = 0.75
    {
        const float Result = Calc.CalcDistanceFactor(10.5f);
        TestTrue(
            TEXT("AC-1-E: d=10.5m (衰减区 1/4) → F_distance ≈ 0.75"),
            FMath::IsNearlyEqual(Result, 0.75f, DistanceFactorTestHelpers::TOLERANCE)
        );
    }

    // Assert — d = D_max=18m（衰减区右端点，Lerp t=1.0）
    // 手算: t = (18-8)/(18-8) = 1.0 → Lerp(1.0, 0.0, 1.0) = 0.0
    {
        const float Result = Calc.CalcDistanceFactor(Config->D_max);
        TestTrue(
            TEXT("AC-1-F: d == D_max=18m → F_distance ≈ 0.0 (Lerp 终点)"),
            FMath::IsNearlyEqual(Result, 0.0f, DistanceFactorTestHelpers::TOLERANCE)
        );
    }

    return true;
}

// =============================================================================
// AC-1-G: 超出最大视距 d > D_max → 0.0
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDistanceFactor_BeyondMax_Test,
    "ObserverProtocol.StealthTracking.DistanceFactor.AC1G_BeyondMax",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDistanceFactor_BeyondMax_Test::RunTest(const FString& Parameters)
{
    // Arrange
    UStealthTrackingConfig* Config = DistanceFactorTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AC-1-G: Config 创建成功"), Config);
    if (!Config) { return false; }

    FDetectionCalculator Calc(Config);

    // Assert — 刚超过 D_max
    {
        const float Result = Calc.CalcDistanceFactor(Config->D_max + 0.001f);
        TestEqual(
            TEXT("AC-1-G: d = D_max+0.001m → F_distance = 0.0"),
            Result, 0.0f
        );
    }

    // Assert — 极远距离
    {
        const float Result = Calc.CalcDistanceFactor(1000.0f);
        TestEqual(
            TEXT("AC-1-G: d=1000m (极远) → F_distance = 0.0"),
            Result, 0.0f
        );
    }

    return true;
}
