// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-015 — ObservationProgress 和 IntelBonus
// File:  tests/unit/run-loop/observation_progress_test.cpp
//
// 验收标准:
//   AC-1: 单触发点增加 15.0（ObservationProgressPerTrigger 默认值）
//   AC-2: 同一次运行内同一 TriggerID 不重复计分
//   AC-3: 3 次触发（+45）+ 成功结算奖励（+25）= 70.0
//   AC-4: 进度上限截断至 ObservationProgressThreshold（100.0），不会超出
//   AC-5: ObservationProgress >= 100 时 RequestStartRun 写入 IntelBonusModifier = 0.15
//   AC-6: 情报加成触发后 ObservationProgress 重置为 0.0
//   AC-7: 失败/放弃运行不改变已累积的 ObservationProgress
//
// 测试框架: UE4 Automation Test (IMPLEMENT_SIMPLE_AUTOMATION_TEST)
// 运行命令 (headless):
//   UE4Editor-Cmd.exe [ProjectName]
//     -ExecCmds="Automation RunTests ObserverProtocol.RunLoop.ObservationProgress"
//     -Unattended -NullRHI
//
// 约定:
//   · 所有测试通过白盒调用 URunLoopManagerSubsystem 公开方法，
//     不依赖 UGameInstance 真实上下文，使用 NewObject<> 构造裸对象。
//   · Config 不加载 DataAsset，直接使用 CDO 默认值（ObservationProgressPerTrigger=15,
//     ObservationProgressThreshold=100, IntelBonusModifier=0.15, ObservationSuccessBonus=25）。
//   · VisitedTriggersThisRun 的重置行为通过 RequestStartRun 内部的 ResetRunTriggers() 触发，
//     也可直接调用 OnNarrativeTriggerReached 验证 AC-2 去重逻辑。

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "RunLoopManagerSubsystem.h"
#include "RunLoopConfig.h"
#include "Types/ObserverEnums.h"
#include "Types/ObserverStructs.h"

// =============================================================================
// 测试辅助工具
// =============================================================================

namespace ObservationProgressTestHelpers
{
    /**
     * 构造一个裸 URunLoopManagerSubsystem 对象，并调用 PostInit 以完成初始化。
     * 使用全零 FProgressSaveData（ObservationProgress = 0），模拟全新存档。
     *
     * @param Outer  对象所有者，通常传入 GetTransientPackage()
     * @return       已完成 PostInit 的子系统指针（由 UE GC 管理生命周期）
     */
    static URunLoopManagerSubsystem* MakeSubsystem(UObject* Outer)
    {
        URunLoopManagerSubsystem* Sub = NewObject<URunLoopManagerSubsystem>(Outer);

        // 不调用 Initialize（需要 FSubsystemCollectionBase 上下文），
        // 直接设置裸最小状态：Config 使用 nullptr（代码走 CDO 回退路径）
        Sub->Config = nullptr;

        // 通过 PostInit 完成进度追踪初始化（ObservationProgress = 0）
        FProgressSaveData EmptySave;
        EmptySave.ObservationProgress = 0.0f;
        Sub->PostInit(EmptySave);

        return Sub;
    }

    /**
     * 构造合法的 FRunConfig（供 RequestStartRun 旧 API 直接传入）。
     * 用于触发运行开始流程（含 ResetRunTriggers + ConsumeIntelBonus）。
     */
    static FRunConfig MakeValidRunConfig()
    {
        FRunConfig Cfg;
        Cfg.CharacterID      = FName(TEXT("Alice"));
        Cfg.AreaID           = FName(TEXT("TestArea"));
        Cfg.ChapterIndex     = 0;
        Cfg.RunAttemptNumber = 1;
        return Cfg;
    }

    /**
     * 对子系统模拟一次成功结算（Step 5c 成功加成路径）。
     * 绕过异步等待，直接调用 BeginSettlement + 两路回调，触发 ContinueSettlement。
     *
     * 使用条件：子系统处于 GMS_RunActive 状态。
     */
    static void SimulateSuccessSettlement(URunLoopManagerSubsystem* Sub)
    {
        // 触发 RUN_ACTIVE → RUN_END，进入结算
        Sub->HandleMissionSuccess(FName(TEXT("Goal")), 0.0f);

        // 注入 S10 评分回调（任意评级，不影响 ObservationProgress 测试）
        FRatingData Rating;
        Rating.Grade = ERatingGrade::RG_A;
        Sub->OnRatingReceived(Rating);

        // 注入 S03 叙事结算回调
        Sub->OnNarrativeSettlementComplete();

        // 此时 Tick 尚未执行，ContinueSettlement 由 Tick 驱动。
        // 在单元测试无 Tick 环境中，直接模拟超时路径已在 Tick 内自动触发——
        // 但我们需要同步结果，因此通过调用 Tick(5.1f) 强制超时推进：
        // （注意：两路回调已设置，超时路径不会覆盖已有值，行为与正常路径等价）
        Sub->Tick(5.1f);
    }

    /**
     * 对子系统模拟一次失败结算（S-015 AC-7：失败不累加 ObservationProgress）。
     */
    static void SimulateFailSettlement(URunLoopManagerSubsystem* Sub)
    {
        Sub->HandleMissionFailed(EMissionFailReason::MFR_Detected);

        FRatingData Rating;
        Rating.Grade = ERatingGrade::RG_Fail;
        Sub->OnRatingReceived(Rating);

        Sub->OnNarrativeSettlementComplete();
        Sub->Tick(5.1f);
    }
}

// =============================================================================
// AC-1: 单触发增加 15.0
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FObservationProgress_AC1_SingleTriggerAdds15,
    "ObserverProtocol.RunLoop.ObservationProgress.AC1_SingleTriggerAdds15",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FObservationProgress_AC1_SingleTriggerAdds15::RunTest(const FString& Parameters)
{
    // Arrange
    URunLoopManagerSubsystem* Sub = ObservationProgressTestHelpers::MakeSubsystem(
        GetTransientPackage());

    // 进入 RUN_ACTIVE 状态（OnNarrativeTriggerReached 需要 IsRunActive() == true）
    Sub->RequestStartRun(ObservationProgressTestHelpers::MakeValidRunConfig());

    // Act
    Sub->OnNarrativeTriggerReached(FName(TEXT("Trigger_A")));

    // Assert
    // CDO 默认 ObservationProgressPerTrigger = 15.0
    TestEqual(TEXT("AC-1: 单触发后 ObservationProgress 应为 15.0"),
        Sub->GetObservationProgress(), 15.0f);

    return true;
}

// =============================================================================
// AC-2: 同一触发点不重复计分
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FObservationProgress_AC2_DuplicateTriggerIgnored,
    "ObserverProtocol.RunLoop.ObservationProgress.AC2_DuplicateTriggerIgnored",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FObservationProgress_AC2_DuplicateTriggerIgnored::RunTest(const FString& Parameters)
{
    // Arrange
    URunLoopManagerSubsystem* Sub = ObservationProgressTestHelpers::MakeSubsystem(
        GetTransientPackage());
    Sub->RequestStartRun(ObservationProgressTestHelpers::MakeValidRunConfig());

    // Act: 同一 TriggerID 触发三次
    Sub->OnNarrativeTriggerReached(FName(TEXT("Trigger_Dup")));
    Sub->OnNarrativeTriggerReached(FName(TEXT("Trigger_Dup")));
    Sub->OnNarrativeTriggerReached(FName(TEXT("Trigger_Dup")));

    // Assert: 仍然只计一次（15.0），第二、三次被去重过滤
    TestEqual(TEXT("AC-2: 重复触发后 ObservationProgress 应仍为 15.0"),
        Sub->GetObservationProgress(), 15.0f);

    return true;
}

// =============================================================================
// AC-3: 3 触发 (3×15=45) + 成功加成 (25) = 70
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FObservationProgress_AC3_ThreeTriggersAndSuccessBonus,
    "ObserverProtocol.RunLoop.ObservationProgress.AC3_ThreeTriggersAndSuccessBonus",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FObservationProgress_AC3_ThreeTriggersAndSuccessBonus::RunTest(const FString& Parameters)
{
    // Arrange
    URunLoopManagerSubsystem* Sub = ObservationProgressTestHelpers::MakeSubsystem(
        GetTransientPackage());
    Sub->RequestStartRun(ObservationProgressTestHelpers::MakeValidRunConfig());

    // Act: 3 个不同触发点（3 × 15 = 45）
    Sub->OnNarrativeTriggerReached(FName(TEXT("Trigger_1")));
    Sub->OnNarrativeTriggerReached(FName(TEXT("Trigger_2")));
    Sub->OnNarrativeTriggerReached(FName(TEXT("Trigger_3")));

    // Assert 中间值
    TestEqual(TEXT("AC-3 前置: 3 触发后进度应为 45.0"),
        Sub->GetObservationProgress(), 45.0f);

    // Act: 成功结算（+25 ObservationSuccessBonus）
    ObservationProgressTestHelpers::SimulateSuccessSettlement(Sub);

    // Assert: 45 + 25 = 70
    TestEqual(TEXT("AC-3: 3 触发 + 成功加成后进度应为 70.0"),
        Sub->GetObservationProgress(), 70.0f);

    return true;
}

// =============================================================================
// AC-4: 进度上限截断至 100.0
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FObservationProgress_AC4_ClampAtThreshold,
    "ObserverProtocol.RunLoop.ObservationProgress.AC4_ClampAtThreshold",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FObservationProgress_AC4_ClampAtThreshold::RunTest(const FString& Parameters)
{
    // Arrange: 先将进度推到 90（6 次不同触发点，6×15=90）
    URunLoopManagerSubsystem* Sub = ObservationProgressTestHelpers::MakeSubsystem(
        GetTransientPackage());
    Sub->RequestStartRun(ObservationProgressTestHelpers::MakeValidRunConfig());

    for (int32 i = 0; i < 6; ++i)
    {
        Sub->OnNarrativeTriggerReached(FName(*FString::Printf(TEXT("Trigger_%d"), i)));
    }
    TestEqual(TEXT("AC-4 前置: 6 触发后进度应为 90.0"),
        Sub->GetObservationProgress(), 90.0f);

    // Act: 再触发一次（+15），理论值 105 → 应截断至 100
    Sub->OnNarrativeTriggerReached(FName(TEXT("Trigger_6")));

    // Assert: 不超过 100.0（阈值上限）
    TestEqual(TEXT("AC-4: 进度超出阈值时应截断至 100.0"),
        Sub->GetObservationProgress(), 100.0f);

    return true;
}

// =============================================================================
// AC-5: ObservationProgress >= 100 时 IntelBonusModifier = 0.15
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FObservationProgress_AC5_IntelBonusAppliedWhenFull,
    "ObserverProtocol.RunLoop.ObservationProgress.AC5_IntelBonusAppliedWhenFull",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FObservationProgress_AC5_IntelBonusAppliedWhenFull::RunTest(const FString& Parameters)
{
    // Arrange: 将进度填满至 100（7 次触发，7×15=105 → 截断 100）
    URunLoopManagerSubsystem* Sub = ObservationProgressTestHelpers::MakeSubsystem(
        GetTransientPackage());
    Sub->RequestStartRun(ObservationProgressTestHelpers::MakeValidRunConfig());

    for (int32 i = 0; i < 7; ++i)
    {
        Sub->OnNarrativeTriggerReached(FName(*FString::Printf(TEXT("T%d"), i)));
    }
    TestEqual(TEXT("AC-5 前置: 进度应已满至 100.0"),
        Sub->GetObservationProgress(), 100.0f);

    // 结束运行回到 Lobby，再开始下一次运行
    Sub->HandleMissionFailed(EMissionFailReason::MFR_Detected);
    Sub->OnRatingReceived(FRatingData{});
    Sub->OnNarrativeSettlementComplete();
    Sub->Tick(5.1f);    // 推进 RUN_END → Result
    Sub->HandleResultDismissed(); // Result → Lobby

    // Act: 以满进度状态开始新运行，ConsumeIntelBonus 应写入 IntelBonusModifier
    Sub->RequestStartRun(ObservationProgressTestHelpers::MakeValidRunConfig());

    // Assert: 当前 RunConfig 的 IntelBonusModifier 应等于 CDO 默认值 0.15
    TestEqual(TEXT("AC-5: IntelBonusModifier 应为 0.15"),
        Sub->GetCurrentRunConfig().IntelBonusModifier, 0.15f);

    return true;
}

// =============================================================================
// AC-6: 情报加成触发后 ObservationProgress 重置为 0
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FObservationProgress_AC6_ProgressResetAfterBonus,
    "ObserverProtocol.RunLoop.ObservationProgress.AC6_ProgressResetAfterBonus",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FObservationProgress_AC6_ProgressResetAfterBonus::RunTest(const FString& Parameters)
{
    // Arrange: 将进度推满
    URunLoopManagerSubsystem* Sub = ObservationProgressTestHelpers::MakeSubsystem(
        GetTransientPackage());
    Sub->RequestStartRun(ObservationProgressTestHelpers::MakeValidRunConfig());

    for (int32 i = 0; i < 7; ++i)
    {
        Sub->OnNarrativeTriggerReached(FName(*FString::Printf(TEXT("T%d"), i)));
    }

    // 返回 Lobby
    Sub->HandleMissionFailed(EMissionFailReason::MFR_Detected);
    Sub->OnRatingReceived(FRatingData{});
    Sub->OnNarrativeSettlementComplete();
    Sub->Tick(5.1f);
    Sub->HandleResultDismissed();

    // Act: 开始新运行（ConsumeIntelBonus 消耗进度）
    Sub->RequestStartRun(ObservationProgressTestHelpers::MakeValidRunConfig());

    // Assert: 进度应已重置为 0.0
    TestEqual(TEXT("AC-6: 情报加成消耗后 ObservationProgress 应重置为 0.0"),
        Sub->GetObservationProgress(), 0.0f);

    return true;
}

// =============================================================================
// AC-7: 失败运行不影响已累积进度
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FObservationProgress_AC7_FailRunPreservesProgress,
    "ObserverProtocol.RunLoop.ObservationProgress.AC7_FailRunPreservesProgress",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FObservationProgress_AC7_FailRunPreservesProgress::RunTest(const FString& Parameters)
{
    // Arrange: 触发 2 个点（2×15=30），然后失败结算
    URunLoopManagerSubsystem* Sub = ObservationProgressTestHelpers::MakeSubsystem(
        GetTransientPackage());
    Sub->RequestStartRun(ObservationProgressTestHelpers::MakeValidRunConfig());

    Sub->OnNarrativeTriggerReached(FName(TEXT("Trigger_X")));
    Sub->OnNarrativeTriggerReached(FName(TEXT("Trigger_Y")));

    TestEqual(TEXT("AC-7 前置: 2 触发后进度应为 30.0"),
        Sub->GetObservationProgress(), 30.0f);

    // Act: 失败结算（ContinueSettlement Step 5 走 else 分支，不调用 ApplySuccessBonus）
    ObservationProgressTestHelpers::SimulateFailSettlement(Sub);

    // Assert: 进度保持为 30.0（失败不奖励也不扣减）
    TestEqual(TEXT("AC-7: 失败结算后 ObservationProgress 应仍为 30.0"),
        Sub->GetObservationProgress(), 30.0f);

    return true;
}

// =============================================================================
// 附加: IsIntelBonusReady() 在满额与未满额时的返回值
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FObservationProgress_IsIntelBonusReady_Boundary,
    "ObserverProtocol.RunLoop.ObservationProgress.IsIntelBonusReady_Boundary",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FObservationProgress_IsIntelBonusReady_Boundary::RunTest(const FString& Parameters)
{
    // Arrange: 进度为 0，未就绪
    URunLoopManagerSubsystem* Sub = ObservationProgressTestHelpers::MakeSubsystem(
        GetTransientPackage());
    Sub->RequestStartRun(ObservationProgressTestHelpers::MakeValidRunConfig());

    TestFalse(TEXT("进度 0 时 IsIntelBonusReady 应为 false"),
        Sub->IsIntelBonusReady());

    // 累积到 99（6×15=90，再+9 需要用触发点，但触发点固定 +15，所以取 90）
    for (int32 i = 0; i < 6; ++i)
    {
        Sub->OnNarrativeTriggerReached(FName(*FString::Printf(TEXT("R%d"), i)));
    }
    TestFalse(TEXT("进度 90 时（未满 100）IsIntelBonusReady 应为 false"),
        Sub->IsIntelBonusReady());

    // 再加一触发点（+15 → 截断至 100）
    Sub->OnNarrativeTriggerReached(FName(TEXT("R6")));
    TestTrue(TEXT("进度满 100 时 IsIntelBonusReady 应为 true"),
        Sub->IsIntelBonusReady());

    return true;
}
