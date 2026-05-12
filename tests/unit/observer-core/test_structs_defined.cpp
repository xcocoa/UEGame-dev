// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-003 — Define Shared Structs
// File:  tests/unit/observer-core/test_structs_defined.cpp
//
// 验收标准:
//   AC-1: 所有 11 个结构体可默认构造，无编译错误。
//   AC-2: FRunConfig 默认值符合规范：
//           ChapterIndex == 0, TimeOfDay == TOD_Day,
//           TargetDurationSeconds == 300.0f, RunAttemptNumber == 1,
//           IntelBonusModifier == 0.0f, ObservationProgressSnapshot == 0.0f.
//   AC-3: FRatingData 默认 Grade == ERatingGrade::RG_Fail（防止未初始化误判）。
//   AC-4: FProgressSaveData.SaveVersion == 1（最低存档版本基线）。
//
// 测试框架: UE4 Automation Test (IMPLEMENT_SIMPLE_AUTOMATION_TEST)
// 运行命令 (headless):
//   UE4Editor-Cmd.exe [ProjectName] -ExecCmds="Automation RunTests ObserverProtocol.ObserverCore.StructsDefined" -Unattended

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Types/ObserverStructs.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FObserverStructsDefinedTest,
    "ObserverProtocol.ObserverCore.StructsDefined",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FObserverStructsDefinedTest::RunTest(const FString& Parameters)
{
    // ------------------------------------------------------------------
    // AC-1: 验证所有 11 个结构体可默认构造
    //   手段: 声明默认实例，依赖编译期保证构造函数可达。
    //   若 GENERATED_BODY() 或 USTRUCT 宏展开异常，此处将编译失败。
    // ------------------------------------------------------------------

    // S01
    const FSuspicionEventData SuspicionEvent{};
    TestTrue(TEXT("FSuspicionEventData: default constructible"), true);

    // S02 — 感知参数
    const FTargetPerceptionParams PerceptionParams{};
    TestTrue(TEXT("FTargetPerceptionParams: default constructible"), true);

    // S02 — 指示器数据
    const FTargetIndicatorData IndicatorData{};
    TestTrue(TEXT("FTargetIndicatorData: default constructible"), true);

    // S05 — 阶段定义
    const FPhaseDefinition PhaseDefinition{};
    TestTrue(TEXT("FPhaseDefinition: default constructible"), true);

    // S05 — 运行配置
    const FRunConfig RunConfig{};
    TestTrue(TEXT("FRunConfig: default constructible"), true);

    // S05 — 大厅菜单数据
    const FLobbyMenuData LobbyMenuData{};
    TestTrue(TEXT("FLobbyMenuData: default constructible"), true);

    // S05 — 解锁通知
    const FUnlockData UnlockData{};
    TestTrue(TEXT("FUnlockData: default constructible"), true);

    // S06 — 掩体点数据
    const FCoverPointData CoverPointData{};
    TestTrue(TEXT("FCoverPointData: default constructible"), true);

    // S06 — 路径点数据
    const FWaypointData WaypointData{};
    TestTrue(TEXT("FWaypointData: default constructible"), true);

    // S10 — 评分结果
    const FRatingData RatingData{};
    TestTrue(TEXT("FRatingData: default constructible"), true);

    // S11 — 进度存档
    const FProgressSaveData ProgressSaveData{};
    TestTrue(TEXT("FProgressSaveData: default constructible"), true);

    // S11 — 叙事存档
    const FNarrativeSaveData NarrativeSaveData{};
    TestTrue(TEXT("FNarrativeSaveData: default constructible"), true);

    // ------------------------------------------------------------------
    // AC-2: 验证 FRunConfig 默认值
    //   规范来源: S-003 任务规格 / [C-BLOCK-02 resolved]
    // ------------------------------------------------------------------

    TestEqual(TEXT("FRunConfig.ChapterIndex default == 0"),
        RunConfig.ChapterIndex, 0);

    TestEqual(TEXT("FRunConfig.TimeOfDay default == TOD_Day"),
        RunConfig.TimeOfDay, ETimeOfDay::TOD_Day);

    TestEqual(TEXT("FRunConfig.TargetDurationSeconds default == 300.0f"),
        RunConfig.TargetDurationSeconds, 300.0f);

    TestEqual(TEXT("FRunConfig.RunAttemptNumber default == 1"),
        RunConfig.RunAttemptNumber, 1);

    TestEqual(TEXT("FRunConfig.IntelBonusModifier default == 0.0f"),
        RunConfig.IntelBonusModifier, 0.0f);

    TestEqual(TEXT("FRunConfig.ObservationProgressSnapshot default == 0.0f"),
        RunConfig.ObservationProgressSnapshot, 0.0f);

    // 附加: PhaseDefinitions 默认为空数组（运行开始前未配置任何阶段）
    TestEqual(TEXT("FRunConfig.PhaseDefinitions default is empty"),
        RunConfig.PhaseDefinitions.Num(), 0);

    // ------------------------------------------------------------------
    // AC-3: 验证 FRatingData.Grade 默认 == RG_Fail
    //   设计意图: 防止结算逻辑未运行时将 RG_S（值 0）误报为最高评级。
    //   RG_Fail 是最保守的默认值，确保未初始化的数据不触发解锁条件。
    // ------------------------------------------------------------------

    TestEqual(TEXT("FRatingData.Grade default == RG_Fail"),
        RatingData.Grade, ERatingGrade::RG_Fail);

    // 附加: 分项得分默认均为 0
    TestEqual(TEXT("FRatingData.FinalScore default == 0.0f"),
        RatingData.FinalScore, 0.0f);

    TestEqual(TEXT("FRatingData.CautionCount default == 0"),
        RatingData.CautionCount, 0);

    TestEqual(TEXT("FRatingData.DangerCount default == 0"),
        RatingData.DangerCount, 0);

    // ------------------------------------------------------------------
    // AC-4: 验证 FProgressSaveData.SaveVersion == 1
    //   规范来源: S-003 存档版本基线约定。
    //   S11 在反序列化时检测此值以决定是否执行版本迁移；
    //   基线版本为 1，0 或负值视为损坏存档。
    // ------------------------------------------------------------------

    TestEqual(TEXT("FProgressSaveData.SaveVersion default == 1"),
        ProgressSaveData.SaveVersion, 1);

    // 附加: 初始计数器默认为 0
    TestEqual(TEXT("FProgressSaveData.TotalRunCount default == 0"),
        ProgressSaveData.TotalRunCount, 0);

    TestEqual(TEXT("FProgressSaveData.TotalSuccessCount default == 0"),
        ProgressSaveData.TotalSuccessCount, 0);

    TestEqual(TEXT("FProgressSaveData.ObservationProgress default == 0.0f"),
        ProgressSaveData.ObservationProgress, 0.0f);

    // ------------------------------------------------------------------
    // 附加验证: FSuspicionEventData 边界默认值
    // ------------------------------------------------------------------

    TestEqual(TEXT("FSuspicionEventData.PreviousState default == TS_Safe"),
        SuspicionEvent.PreviousState, ETrackingState::TS_Safe);

    TestEqual(TEXT("FSuspicionEventData.NewState default == TS_Safe"),
        SuspicionEvent.NewState, ETrackingState::TS_Safe);

    TestEqual(TEXT("FSuspicionEventData.DetectionLevel default == 0.0f"),
        SuspicionEvent.DetectionLevel, 0.0f);

    // ------------------------------------------------------------------
    // 附加验证: FCoverPointData 遮蔽率默认值
    //   默认 EffectiveOcclusion == 1.0f 意味着 F_cover = 0.0（满遮蔽）
    //   这是掩体的安全默认，确保未配置的掩体提供完整遮蔽。
    // ------------------------------------------------------------------

    TestEqual(TEXT("FCoverPointData.EffectiveOcclusion default == 1.0f"),
        CoverPointData.EffectiveOcclusion, 1.0f);

    TestEqual(TEXT("FCoverPointData.CoverType default == CT_FullWall"),
        CoverPointData.CoverType, ECoverType::CT_FullWall);

    TestFalse(TEXT("FCoverPointData.bOccupied default == false"),
        CoverPointData.bOccupied);

    return true;
}
