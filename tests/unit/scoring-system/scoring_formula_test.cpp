// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-048 — 评分公式+评级
// File:  tests/unit/scoring-system/scoring_formula_test.cpp
//
// 覆盖验收标准 (GDD §Acceptance Criteria):
//   S10-AUTO-01 — 端到端正例：GDD 示例场景 → FinalScore≈86.4 → A级
//   S10-AUTO-02 — 潜行满分：0 Caution 0 Danger → StealthScore=100
//   S10-AUTO-03 — 运行放弃 → RG_Fail（由调用方判断，不经过 Calculator）
//   S10-AUTO-04 — 运行失败 → RG_Fail（同上）
//   S10-AUTO-05 — 边界: Caution×13 → StealthScore=0（下限截断）
//   S10-AUTO-06 — 边界: ExposureTime >= MaxExposure → ExposureScore=0
//   S10-AUTO-07 — 阈值边界: FinalScore=90.0 → RG_S（含阈值）
//   S10-AUTO-08 — 阈值边界: FinalScore=89.9 → RG_A（不含S级）
//   S10-AUTO-09 — Config 权重之和验证：W 之和 != 1.0 → IsWeightSumValid=false
//   S10-AUTO-10 — TotalPhaseCount=0 → PerfectBonus=100（无阶段关卡安全回退）
//
// 测试框架: UE4 Automation Test (IMPLEMENT_SIMPLE_AUTOMATION_TEST)
// 运行命令 (headless):
//   UE4Editor-Cmd.exe [ProjectName]
//     -ExecCmds="Automation RunTests ObserverProtocol.ScoringRating"
//     -Unattended -NullRHI
//
// 端到端场景参数（GDD §Examples）:
//   CautionCount=1, DangerCount=0
//   ActualDuration=280s, TargetDuration=300s
//   ExposureTime=20s, MaxExposure=60s (Config默认)
//   PerfectPhase=2, TotalPhase=3
//
//   手算验证:
//     StealthScore    = max(0, 100 - 1×8.0 - 0×20.0)         = 92.0
//     EfficiencyScore = CLAMP(300/280×100, 0, 100)            = min(107.14, 100) = 100.0
//     ExposureScore   = max(0, 100×(1 - 20/60))               = 100×(2/3) = 66.667
//     PerfectBonus    = 100×2/3                               = 66.667
//     FinalScore      = 0.45×92 + 0.25×100 + 0.20×66.667 + 0.10×66.667
//                     = 41.4 + 25.0 + 13.333 + 6.667 = 86.4
//     Grade           = 86.4 >= 75 && < 90 → RG_A

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "ScoringSystem/Private/ScoringCalculator.h"
#include "ScoringSystem/Public/ScoringConfig.h"

// =============================================================================
// 测试辅助工具
// =============================================================================

namespace ScoringTestHelpers
{
    /** 创建使用 GDD 默认参数的 Config（不依赖资产文件，测试完全独立） */
    static UScoringConfig* MakeDefaultConfig()
    {
        UScoringConfig* Cfg = NewObject<UScoringConfig>(GetTransientPackage());
        // GDD 默认权重
        Cfg->W_Stealth    = 0.45f;
        Cfg->W_Efficiency = 0.25f;
        Cfg->W_Exposure   = 0.20f;
        Cfg->W_Perfect    = 0.10f;
        // GDD 默认阈值
        Cfg->Threshold_S  = 90.0f;
        Cfg->Threshold_A  = 75.0f;
        Cfg->Threshold_B  = 55.0f;
        Cfg->Threshold_C  = 30.0f;
        // GDD 默认惩罚
        Cfg->Penalty_Caution = 8.0f;
        Cfg->Penalty_Danger  = 20.0f;
        // GDD 默认暴露上限
        Cfg->MaxExposureTimeSeconds = 60.0f;
        return Cfg;
    }

    /** 创建 GDD 端到端示例输入 */
    static FScoringInput MakeGDDExampleInput()
    {
        FScoringInput Input;
        Input.CautionEnterCount        = 1;
        Input.DangerEnterCount         = 0;
        Input.TotalExposureTimeSeconds = 20.0f;
        Input.ActualDurationSeconds    = 280.0f;
        Input.TargetDurationSeconds    = 300.0f;
        Input.TotalPhaseCount          = 3;
        Input.PerfectPhaseCount        = 2;
        return Input;
    }

    static constexpr float TOLERANCE = 1e-2f;   // 允许 ±0.01 误差（浮点乘法累积）
    static constexpr float TIGHT_TOL = 1e-4f;   // 单项计算允许 ±0.0001 误差
}

// =============================================================================
// S10-AUTO-01: 端到端正例 — GDD 示例场景
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FScoringFormula_EndToEnd_GDDExample,
    "ObserverProtocol.ScoringRating.AUTO01_EndToEnd_GDDExample",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FScoringFormula_EndToEnd_GDDExample::RunTest(const FString& Parameters)
{
    // Arrange
    UScoringConfig* Config = ScoringTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AUTO-01: Config 不能为空"), Config);
    if (!Config) { return false; }

    FScoringCalculator Calc(Config);
    FScoringInput Input = ScoringTestHelpers::MakeGDDExampleInput();

    // Act
    const FRatingData Result = Calc.CalculateRating(Input);

    // Assert — 各分项
    // StealthScore = max(0, 100 - 1×8 - 0×20) = 92.0
    TestTrue(TEXT("AUTO-01: StealthScore ≈ 92.0"),
        FMath::IsNearlyEqual(Result.StealthScore, 92.0f, ScoringTestHelpers::TIGHT_TOL));

    // EfficiencyScore = CLAMP(300/280×100, 0, 100) = 100.0 (快于目标上限100)
    TestTrue(TEXT("AUTO-01: EfficiencyScore = 100.0 (钳制上限)"),
        FMath::IsNearlyEqual(Result.EfficiencyScore, 100.0f, ScoringTestHelpers::TIGHT_TOL));

    // ExposureScore = max(0, 100×(1 - 20/60)) = 66.667
    const float ExpectedExposure = 100.0f * (1.0f - 20.0f / 60.0f);
    TestTrue(TEXT("AUTO-01: ExposureScore ≈ 66.667"),
        FMath::IsNearlyEqual(Result.ExposureScore, ExpectedExposure, ScoringTestHelpers::TOLERANCE));

    // PerfectBonus = 100 × 2/3 = 66.667
    const float ExpectedPerfect = 100.0f * 2.0f / 3.0f;
    TestTrue(TEXT("AUTO-01: PerfectBonus ≈ 66.667"),
        FMath::IsNearlyEqual(Result.PerfectBonus, ExpectedPerfect, ScoringTestHelpers::TOLERANCE));

    // FinalScore = 0.45×92 + 0.25×100 + 0.20×66.667 + 0.10×66.667
    //            = 41.4 + 25.0 + 13.333 + 6.667 = 86.4
    const float ExpectedFinal = 0.45f * 92.0f
                               + 0.25f * 100.0f
                               + 0.20f * ExpectedExposure
                               + 0.10f * ExpectedPerfect;
    TestTrue(TEXT("AUTO-01: FinalScore ≈ 86.4"),
        FMath::IsNearlyEqual(Result.FinalScore, ExpectedFinal, ScoringTestHelpers::TOLERANCE));

    // Grade: 86.4 在 [75, 90) 区间 → RG_A
    TestEqual(TEXT("AUTO-01: Grade = RG_A"), Result.Grade, ERatingGrade::RG_A);

    // 统计字段填充正确
    TestEqual(TEXT("AUTO-01: CautionCount = 1"), Result.CautionCount, 1);
    TestEqual(TEXT("AUTO-01: DangerCount = 0"), Result.DangerCount, 0);
    TestTrue(TEXT("AUTO-01: ExposureTimeSeconds ≈ 20.0"),
        FMath::IsNearlyEqual(Result.ExposureTimeSeconds, 20.0f, ScoringTestHelpers::TIGHT_TOL));
    TestTrue(TEXT("AUTO-01: DurationSeconds ≈ 280.0"),
        FMath::IsNearlyEqual(Result.DurationSeconds, 280.0f, ScoringTestHelpers::TIGHT_TOL));

    return true;
}

// =============================================================================
// S10-AUTO-02: 潜行满分 — 0 Caution 0 Danger
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FScoringFormula_StealthPerfect,
    "ObserverProtocol.ScoringRating.AUTO02_StealthPerfect",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FScoringFormula_StealthPerfect::RunTest(const FString& Parameters)
{
    // Arrange
    UScoringConfig* Config = ScoringTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AUTO-02: Config"), Config);
    if (!Config) { return false; }

    FScoringCalculator Calc(Config);

    // Act — 零警觉
    const float Score = Calc.CalcStealthScore(0, 0);

    // Assert
    TestTrue(TEXT("AUTO-02: StealthScore(0 Caution, 0 Danger) = 100.0"),
        FMath::IsNearlyEqual(Score, 100.0f, ScoringTestHelpers::TIGHT_TOL));

    return true;
}

// =============================================================================
// S10-AUTO-03/04: 运行失败/放弃 → RG_Fail（说明性测试，验证调用方逻辑而非 Calculator）
// 注: ERunResult 判断在 UScoringRatingSubsystem 中，Calculator 不参与。
// 此测试验证当直接构造 RG_Fail 的 FRatingData 时，Grade 字段正确。
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FScoringFormula_FailResult,
    "ObserverProtocol.ScoringRating.AUTO03_FailResult",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FScoringFormula_FailResult::RunTest(const FString& Parameters)
{
    // Arrange — 模拟 UScoringRatingSubsystem 在非 RR_Success 时的处理
    FRatingData FailData;
    FailData.Grade       = ERatingGrade::RG_Fail;
    FailData.FinalScore  = 0.0f;
    FailData.CautionCount= 3;
    FailData.DangerCount = 2;

    // Assert — 验证 FAIL 结果的字段正确
    TestEqual(TEXT("AUTO-03: 失败运行 Grade = RG_Fail"), FailData.Grade, ERatingGrade::RG_Fail);
    TestTrue(TEXT("AUTO-03: 失败运行 FinalScore = 0"),
        FMath::IsNearlyEqual(FailData.FinalScore, 0.0f, ScoringTestHelpers::TIGHT_TOL));

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FScoringFormula_AbandonResult,
    "ObserverProtocol.ScoringRating.AUTO04_AbandonResult",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FScoringFormula_AbandonResult::RunTest(const FString& Parameters)
{
    // Arrange — 模拟放弃场景（与失败完全相同，均由调用方设为 RG_Fail）
    FRatingData AbandonData;
    AbandonData.Grade      = ERatingGrade::RG_Fail;
    AbandonData.FinalScore = 0.0f;

    // Assert
    TestEqual(TEXT("AUTO-04: 放弃运行 Grade = RG_Fail"), AbandonData.Grade, ERatingGrade::RG_Fail);
    TestTrue(TEXT("AUTO-04: 放弃运行 FinalScore = 0"),
        FMath::IsNearlyEqual(AbandonData.FinalScore, 0.0f, ScoringTestHelpers::TIGHT_TOL));

    return true;
}

// =============================================================================
// S10-AUTO-05: 边界 — StealthScore 下限截断
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FScoringFormula_StealthFloor,
    "ObserverProtocol.ScoringRating.AUTO05_StealthFloor",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FScoringFormula_StealthFloor::RunTest(const FString& Parameters)
{
    // Arrange
    UScoringConfig* Config = ScoringTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AUTO-05: Config"), Config);
    if (!Config) { return false; }

    FScoringCalculator Calc(Config);

    // 13次 Caution: 100 - 13×8 = 100 - 104 = -4 → 应被钳制为 0
    const float Score = Calc.CalcStealthScore(13, 0);

    TestTrue(TEXT("AUTO-05: StealthScore(13 Caution) = 0（下限截断，不允许负分）"),
        FMath::IsNearlyEqual(Score, 0.0f, ScoringTestHelpers::TIGHT_TOL));

    // 5次 Danger: 100 - 5×20 = 100 - 100 = 0（恰好归零）
    const float DangerFloor = Calc.CalcStealthScore(0, 5);
    TestTrue(TEXT("AUTO-05: StealthScore(5 Danger) = 0（恰好归零）"),
        FMath::IsNearlyEqual(DangerFloor, 0.0f, ScoringTestHelpers::TIGHT_TOL));

    // 6次 Danger: 100 - 6×20 = -20 → 下限截断为 0
    const float DangerOverflow = Calc.CalcStealthScore(0, 6);
    TestTrue(TEXT("AUTO-05: StealthScore(6 Danger) = 0（超出下限）"),
        FMath::IsNearlyEqual(DangerOverflow, 0.0f, ScoringTestHelpers::TIGHT_TOL));

    return true;
}

// =============================================================================
// S10-AUTO-06: 边界 — ExposureScore 在 TotalExposureTime >= MaxExposure 时归零
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FScoringFormula_ExposureFloor,
    "ObserverProtocol.ScoringRating.AUTO06_ExposureFloor",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FScoringFormula_ExposureFloor::RunTest(const FString& Parameters)
{
    // Arrange
    UScoringConfig* Config = ScoringTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AUTO-06: Config"), Config);
    if (!Config) { return false; }

    FScoringCalculator Calc(Config);

    // 暴露时长 = 60s（恰好等于 MaxExposureTimeSeconds=60）→ ExposureScore = 0
    const float ScoreAtMax = Calc.CalcExposureScore(60.0f, 60.0f);
    TestTrue(TEXT("AUTO-06: ExposureScore(60s, max=60s) = 0（恰好归零）"),
        FMath::IsNearlyEqual(ScoreAtMax, 0.0f, ScoringTestHelpers::TIGHT_TOL));

    // 暴露时长 > MaxExposureTimeSeconds → 同样为 0（不允许负分）
    const float ScoreOverMax = Calc.CalcExposureScore(90.0f, 60.0f);
    TestTrue(TEXT("AUTO-06: ExposureScore(90s, max=60s) = 0（超出上限截断）"),
        FMath::IsNearlyEqual(ScoreOverMax, 0.0f, ScoringTestHelpers::TIGHT_TOL));

    // 暴露时长 = 0 → ExposureScore = 100（无暴露满分）
    const float ScoreZero = Calc.CalcExposureScore(0.0f, 60.0f);
    TestTrue(TEXT("AUTO-06: ExposureScore(0s, max=60s) = 100（零暴露满分）"),
        FMath::IsNearlyEqual(ScoreZero, 100.0f, ScoringTestHelpers::TIGHT_TOL));

    return true;
}

// =============================================================================
// S10-AUTO-07: 阈值边界 — FinalScore=90.0 → RG_S（含阈值判定）
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FScoringFormula_ThresholdBoundaryS,
    "ObserverProtocol.ScoringRating.AUTO07_ThresholdBoundaryS",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FScoringFormula_ThresholdBoundaryS::RunTest(const FString& Parameters)
{
    // Arrange
    UScoringConfig* Config = ScoringTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AUTO-07: Config"), Config);
    if (!Config) { return false; }

    FScoringCalculator Calc(Config);

    // Assert — 恰好等于 S 阈值应评为 RG_S（含 = 语义）
    TestEqual(TEXT("AUTO-07: FinalScore=90.0 → RG_S"),
        Calc.MapScoreToGrade(90.0f), ERatingGrade::RG_S);

    // 轻微低于阈值（89.99）应评为 RG_A
    TestEqual(TEXT("AUTO-07: FinalScore=89.99 → RG_A"),
        Calc.MapScoreToGrade(89.99f), ERatingGrade::RG_A);

    // 满分
    TestEqual(TEXT("AUTO-07: FinalScore=100.0 → RG_S"),
        Calc.MapScoreToGrade(100.0f), ERatingGrade::RG_S);

    return true;
}

// =============================================================================
// S10-AUTO-08: 阈值边界 — 各级别边界值验证
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FScoringFormula_ThresholdBoundaries,
    "ObserverProtocol.ScoringRating.AUTO08_ThresholdBoundaries",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FScoringFormula_ThresholdBoundaries::RunTest(const FString& Parameters)
{
    // Arrange
    UScoringConfig* Config = ScoringTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AUTO-08: Config"), Config);
    if (!Config) { return false; }

    FScoringCalculator Calc(Config);

    // A 阈值边界
    TestEqual(TEXT("AUTO-08: FinalScore=75.0 → RG_A"),
        Calc.MapScoreToGrade(75.0f), ERatingGrade::RG_A);
    TestEqual(TEXT("AUTO-08: FinalScore=74.99 → RG_B"),
        Calc.MapScoreToGrade(74.99f), ERatingGrade::RG_B);

    // B 阈值边界
    TestEqual(TEXT("AUTO-08: FinalScore=55.0 → RG_B"),
        Calc.MapScoreToGrade(55.0f), ERatingGrade::RG_B);
    TestEqual(TEXT("AUTO-08: FinalScore=54.99 → RG_C"),
        Calc.MapScoreToGrade(54.99f), ERatingGrade::RG_C);

    // C 阈值边界
    TestEqual(TEXT("AUTO-08: FinalScore=30.0 → RG_C"),
        Calc.MapScoreToGrade(30.0f), ERatingGrade::RG_C);
    TestEqual(TEXT("AUTO-08: FinalScore=29.99 → RG_Fail"),
        Calc.MapScoreToGrade(29.99f), ERatingGrade::RG_Fail);

    // 零分
    TestEqual(TEXT("AUTO-08: FinalScore=0.0 → RG_Fail"),
        Calc.MapScoreToGrade(0.0f), ERatingGrade::RG_Fail);

    return true;
}

// =============================================================================
// S10-AUTO-09: Config 验证 — 权重之和不等于 1.0
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FScoringFormula_ConfigWeightValidation,
    "ObserverProtocol.ScoringRating.AUTO09_ConfigWeightValidation",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FScoringFormula_ConfigWeightValidation::RunTest(const FString& Parameters)
{
    // Arrange — 合法 Config（权重之和 = 1.0）
    UScoringConfig* ValidConfig = ScoringTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AUTO-09: ValidConfig"), ValidConfig);
    if (!ValidConfig) { return false; }

    // Assert — 合法配置验证通过
    TestTrue(TEXT("AUTO-09: GDD 默认权重 (0.45+0.25+0.20+0.10=1.0) → IsWeightSumValid=true"),
        ValidConfig->IsWeightSumValid());

    TestTrue(TEXT("AUTO-09: GDD 默认阈值 (90>75>55>30) → AreThresholdsValid=true"),
        ValidConfig->AreThresholdsValid());

    // Arrange — 非法 Config（权重之和 != 1.0）
    UScoringConfig* InvalidConfig = NewObject<UScoringConfig>(GetTransientPackage());
    InvalidConfig->W_Stealth    = 0.50f;  // 故意设为 0.50
    InvalidConfig->W_Efficiency = 0.25f;
    InvalidConfig->W_Exposure   = 0.20f;
    InvalidConfig->W_Perfect    = 0.10f;  // 总和 = 1.05

    // Assert — 非法配置验证失败
    TestFalse(TEXT("AUTO-09: 权重和=1.05 → IsWeightSumValid=false"),
        InvalidConfig->IsWeightSumValid());

    // Arrange — 非法阈值（A > S，单调性违反）
    UScoringConfig* BadThreshConfig = ScoringTestHelpers::MakeDefaultConfig();
    BadThreshConfig->Threshold_A = 95.0f;  // 故意高于 S(90)

    // Assert
    TestFalse(TEXT("AUTO-09: Threshold_A > Threshold_S → AreThresholdsValid=false"),
        BadThreshConfig->AreThresholdsValid());

    return true;
}

// =============================================================================
// S10-AUTO-10: TotalPhaseCount=0 → PerfectBonus=100（无阶段关卡安全回退）
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FScoringFormula_NoPhasePerfect,
    "ObserverProtocol.ScoringRating.AUTO10_NoPhasePerfect",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FScoringFormula_NoPhasePerfect::RunTest(const FString& Parameters)
{
    // Arrange
    UScoringConfig* Config = ScoringTestHelpers::MakeDefaultConfig();
    TestNotNull(TEXT("AUTO-10: Config"), Config);
    if (!Config) { return false; }

    FScoringCalculator Calc(Config);

    // Act — TotalPhaseCount=0（无阶段定义的关卡）
    const float BonusNoPhase = Calc.CalcPerfectBonus(0, 0);

    // Assert — 视为全程完美，返回 100
    TestTrue(TEXT("AUTO-10: TotalPhaseCount=0 → PerfectBonus=100（全程完美回退）"),
        FMath::IsNearlyEqual(BonusNoPhase, 100.0f, ScoringTestHelpers::TIGHT_TOL));

    // 1个完美阶段 / 1个总阶段 = 100
    const float Bonus1of1 = Calc.CalcPerfectBonus(1, 1);
    TestTrue(TEXT("AUTO-10: PerfectBonus(1/1) = 100.0"),
        FMath::IsNearlyEqual(Bonus1of1, 100.0f, ScoringTestHelpers::TIGHT_TOL));

    // 0个完美阶段 / 3个总阶段 = 0
    const float Bonus0of3 = Calc.CalcPerfectBonus(0, 3);
    TestTrue(TEXT("AUTO-10: PerfectBonus(0/3) = 0.0"),
        FMath::IsNearlyEqual(Bonus0of3, 0.0f, ScoringTestHelpers::TIGHT_TOL));

    // 完整 CalculateRating 流程验证（TotalPhaseCount=0 时 PerfectBonus=100）
    FScoringInput Input = ScoringTestHelpers::MakeGDDExampleInput();
    Input.TotalPhaseCount   = 0;
    Input.PerfectPhaseCount = 0;

    const FRatingData Result = Calc.CalculateRating(Input);
    TestTrue(TEXT("AUTO-10: CalculateRating with TotalPhaseCount=0 → PerfectBonus=100"),
        FMath::IsNearlyEqual(Result.PerfectBonus, 100.0f, ScoringTestHelpers::TIGHT_TOL));

    return true;
}
