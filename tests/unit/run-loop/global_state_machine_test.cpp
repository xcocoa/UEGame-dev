// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-012 — RunLoop 全局状态机
// File:  tests/unit/run-loop/global_state_machine_test.cpp
//
// 验收标准:
//   AC-1: PostInit 后初始状态为 GMS_Lobby
//   AC-2: 合法状态转换序列成功执行（Lobby→RunActive→RunEnd→Result→Lobby）
//   AC-3: 非法状态转换被守卫拒绝（返回 false / 不修改状态）
//   AC-4: 合法转换时 Delegate 正确广播（OnRunStarted / OnRunEnded）
//
// 测试框架: UE4 Automation Test (IMPLEMENT_SIMPLE_AUTOMATION_TEST)
// 运行命令 (headless):
//   UE4Editor-Cmd.exe [ProjectName]
//     -ExecCmds="Automation RunTests ObserverProtocol.RunLoop.GlobalStateMachine"
//     -Unattended -NullRHI
//
// 注意:
//   · 这些测试通过 URunLoopManagerSubsystem CDO 构造进行白盒验证。
//   · 由于子系统需要 UGameInstance 上下文，此处使用 UObject::CreateDefaultSubobject
//     的等价方法来构造测试对象，并直接调用 Initialize/PostInit 完成初始化。
//   · Delegate 广播通过 Lambda 绑定计数器验证，不依赖外部系统。

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "RunLoopManagerSubsystem.h"
#include "Types/ObserverEnums.h"
#include "Types/ObserverStructs.h"
#include "Types/ObserverDelegates.h"

// =============================================================================
// 测试辅助工具
// =============================================================================

namespace RunLoopTestHelpers
{
    /**
     * 构造一个用于测试的合法 FRunConfig。
     * CharacterID 和 AreaID 均非 NAME_None，满足 RequestStartRun 守卫条件。
     */
    static FRunConfig MakeValidRunConfig()
    {
        FRunConfig Config;
        Config.CharacterID       = FName(TEXT("TestCharacter"));
        Config.AreaID            = FName(TEXT("TestArea"));
        Config.ChapterIndex      = 0;
        Config.TimeOfDay         = ETimeOfDay::TOD_Day;
        Config.RunAttemptNumber  = 1;
        return Config;
    }

    /**
     * 构造一个用于测试的合法 FProgressSaveData（空存档）。
     */
    static FProgressSaveData MakeEmptySaveData()
    {
        FProgressSaveData SaveData;
        SaveData.SaveVersion     = 1;
        SaveData.TotalRunCount   = 0;
        SaveData.TotalSuccessCount = 0;
        return SaveData;
    }

    /**
     * 创建并初始化一个测试用的 URunLoopManagerSubsystem 实例。
     *
     * 由于子系统在正常流程中由 GameInstance 托管，测试时使用 NewObject<> 直接
     * 实例化并手动调用 PostInit，以达到"大厅就绪"状态（对应 AC-1 起点）。
     *
     * @param Outer  用于 UObject 生命周期的 Outer，通常传入 GetTransientPackage()
     */
    static URunLoopManagerSubsystem* CreateAndInitSubsystem(UObject* Outer)
    {
        URunLoopManagerSubsystem* Subsystem =
            NewObject<URunLoopManagerSubsystem>(Outer);

        if (!Subsystem)
        {
            return nullptr;
        }

        // 跳过 Initialize（依赖 FSubsystemCollectionBase），直接模拟 PostInit
        const FProgressSaveData SaveData = MakeEmptySaveData();
        Subsystem->PostInit(SaveData);

        return Subsystem;
    }
} // namespace RunLoopTestHelpers

// =============================================================================
// AC-1: 初始状态验证
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRunLoopInitialStateTest,
    "ObserverProtocol.RunLoop.GlobalStateMachine.AC1_InitialState",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FRunLoopInitialStateTest::RunTest(const FString& Parameters)
{
    // ------------------------------------------------------------------
    // AC-1: PostInit 完成后状态必须为 GMS_Lobby
    // 设计意图: 子系统在任何运行前都处于大厅等待状态，
    //           禁止 PostInit 完成前调用 RequestStartRun。
    // ------------------------------------------------------------------

    // Arrange
    URunLoopManagerSubsystem* Subsystem =
        RunLoopTestHelpers::CreateAndInitSubsystem(GetTransientPackage());

    TestNotNull(TEXT("AC-1: Subsystem 创建成功"), Subsystem);
    if (!Subsystem) { return false; }

    // Assert
    TestEqual(
        TEXT("AC-1: PostInit 后 GetCurrentMacroState() == GMS_Lobby"),
        Subsystem->GetCurrentMacroState(),
        EGameMacroState::GMS_Lobby
    );

    TestFalse(
        TEXT("AC-1: PostInit 后 IsRunActive() == false"),
        Subsystem->IsRunActive()
    );

    return true;
}

// =============================================================================
// AC-2: 合法转换成功
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRunLoopLegalTransitionsTest,
    "ObserverProtocol.RunLoop.GlobalStateMachine.AC2_LegalTransitions",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FRunLoopLegalTransitionsTest::RunTest(const FString& Parameters)
{
    // ------------------------------------------------------------------
    // AC-2: 验证完整合法转换序列
    //   Lobby → RunActive → RunEnd → Result → Lobby
    // ------------------------------------------------------------------

    // Arrange
    URunLoopManagerSubsystem* Subsystem =
        RunLoopTestHelpers::CreateAndInitSubsystem(GetTransientPackage());

    TestNotNull(TEXT("AC-2: Subsystem 创建成功"), Subsystem);
    if (!Subsystem) { return false; }

    const FRunConfig ValidConfig = RunLoopTestHelpers::MakeValidRunConfig();

    // --- Step 1: Lobby → RunActive ---
    {
        // Act
        const bool bStarted = Subsystem->RequestStartRun(ValidConfig);

        // Assert
        TestTrue(
            TEXT("AC-2 Step1: RequestStartRun 返回 true"),
            bStarted
        );
        TestEqual(
            TEXT("AC-2 Step1: 状态变为 GMS_RunActive"),
            Subsystem->GetCurrentMacroState(),
            EGameMacroState::GMS_RunActive
        );
        TestTrue(
            TEXT("AC-2 Step1: IsRunActive() == true"),
            Subsystem->IsRunActive()
        );
        TestEqual(
            TEXT("AC-2 Step1: CurrentRunConfig.CharacterID 正确"),
            Subsystem->GetCurrentRunConfig().CharacterID,
            ValidConfig.CharacterID
        );
    }

    // --- Step 2: RunActive → RunEnd (via HandleMissionSuccess) → Result ---
    {
        // Act
        Subsystem->HandleMissionSuccess(FName(TEXT("TriggerNode_01")), 0.0f);

        // Assert — HandleMissionSuccess 会触发 RunEnd，再自动推进到 Result
        TestEqual(
            TEXT("AC-2 Step2: HandleMissionSuccess 后状态为 GMS_Result"),
            Subsystem->GetCurrentMacroState(),
            EGameMacroState::GMS_Result
        );
        TestFalse(
            TEXT("AC-2 Step2: IsRunActive() == false (已离开 RunActive)"),
            Subsystem->IsRunActive()
        );
    }

    // --- Step 3: Result → Lobby ---
    {
        // Act
        Subsystem->HandleResultDismissed();

        // Assert
        TestEqual(
            TEXT("AC-2 Step3: HandleResultDismissed 后状态为 GMS_Lobby"),
            Subsystem->GetCurrentMacroState(),
            EGameMacroState::GMS_Lobby
        );
        // 验证 RunConfig 已被清除（NAME_None 表示已重置）
        TestEqual(
            TEXT("AC-2 Step3: 返回大厅后 RunConfig.CharacterID 已重置为 NAME_None"),
            Subsystem->GetCurrentRunConfig().CharacterID,
            NAME_None
        );
    }

    // --- Step 4: 验证失败路径 Lobby → RunActive → RunEnd (via HandleMissionFailed) → Result ---
    {
        // Arrange: 重新开始一次运行
        const bool bStarted2 = Subsystem->RequestStartRun(ValidConfig);
        TestTrue(TEXT("AC-2 Step4: 第二次 RequestStartRun 成功"), bStarted2);

        // Act
        Subsystem->HandleMissionFailed(EMissionFailReason::MFR_Detected);

        // Assert
        TestEqual(
            TEXT("AC-2 Step4: HandleMissionFailed 后状态为 GMS_Result"),
            Subsystem->GetCurrentMacroState(),
            EGameMacroState::GMS_Result
        );
    }

    // 清理
    Subsystem->HandleResultDismissed();

    // --- Step 5: 验证放弃路径 Lobby → RunActive → RunEnd (via HandleRunAbandoned) → Result ---
    {
        // Arrange
        const bool bStarted3 = Subsystem->RequestStartRun(ValidConfig);
        TestTrue(TEXT("AC-2 Step5: 第三次 RequestStartRun 成功"), bStarted3);

        // Act
        Subsystem->HandleRunAbandoned();

        // Assert
        TestEqual(
            TEXT("AC-2 Step5: HandleRunAbandoned 后状态为 GMS_Result"),
            Subsystem->GetCurrentMacroState(),
            EGameMacroState::GMS_Result
        );
    }

    return true;
}

// =============================================================================
// AC-3: 非法转换被守卫拒绝
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRunLoopIllegalTransitionsTest,
    "ObserverProtocol.RunLoop.GlobalStateMachine.AC3_IllegalTransitions",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FRunLoopIllegalTransitionsTest::RunTest(const FString& Parameters)
{
    // ------------------------------------------------------------------
    // AC-3: 所有非法转换必须被拒绝（状态不变，不崩溃）
    //
    // 测试矩阵（从每个状态尝试非法目标）:
    //   GMS_Lobby     → HandleMissionSuccess  (跳过 RunActive): 拒绝
    //   GMS_Lobby     → HandleMissionFailed   (跳过 RunActive): 拒绝
    //   GMS_Lobby     → HandleRunAbandoned    (跳过 RunActive): 拒绝
    //   GMS_Lobby     → HandleResultDismissed (从非 Result 返回): 拒绝
    //   GMS_RunActive → RequestStartRun 再次调用             : 拒绝
    //   GMS_Result    → RequestStartRun (跳过 Lobby)          : 拒绝
    // ------------------------------------------------------------------

    // Arrange
    URunLoopManagerSubsystem* Subsystem =
        RunLoopTestHelpers::CreateAndInitSubsystem(GetTransientPackage());

    TestNotNull(TEXT("AC-3: Subsystem 创建成功"), Subsystem);
    if (!Subsystem) { return false; }

    const FRunConfig ValidConfig = RunLoopTestHelpers::MakeValidRunConfig();

    // --- 非法: GMS_Lobby → HandleMissionSuccess ---
    {
        // Act: 在 Lobby 状态调用 HandleMissionSuccess（不合法）
        Subsystem->HandleMissionSuccess(FName(TEXT("BadTrigger")), 0.0f);

        // Assert: 状态不变，仍为 Lobby
        TestEqual(
            TEXT("AC-3 Case1: Lobby 下调 HandleMissionSuccess — 状态仍为 GMS_Lobby"),
            Subsystem->GetCurrentMacroState(),
            EGameMacroState::GMS_Lobby
        );
    }

    // --- 非法: GMS_Lobby → HandleMissionFailed ---
    {
        Subsystem->HandleMissionFailed(EMissionFailReason::MFR_Detected);

        TestEqual(
            TEXT("AC-3 Case2: Lobby 下调 HandleMissionFailed — 状态仍为 GMS_Lobby"),
            Subsystem->GetCurrentMacroState(),
            EGameMacroState::GMS_Lobby
        );
    }

    // --- 非法: GMS_Lobby → HandleRunAbandoned ---
    {
        Subsystem->HandleRunAbandoned();

        TestEqual(
            TEXT("AC-3 Case3: Lobby 下调 HandleRunAbandoned — 状态仍为 GMS_Lobby"),
            Subsystem->GetCurrentMacroState(),
            EGameMacroState::GMS_Lobby
        );
    }

    // --- 非法: GMS_Lobby → HandleResultDismissed ---
    {
        Subsystem->HandleResultDismissed();

        TestEqual(
            TEXT("AC-3 Case4: Lobby 下调 HandleResultDismissed — 状态仍为 GMS_Lobby"),
            Subsystem->GetCurrentMacroState(),
            EGameMacroState::GMS_Lobby
        );
    }

    // --- 非法: GMS_RunActive → RequestStartRun 重复调用 ---
    {
        // Arrange: 进入 RunActive
        Subsystem->RequestStartRun(ValidConfig);
        TestEqual(TEXT("AC-3 Case5 前置: 状态为 GMS_RunActive"),
            Subsystem->GetCurrentMacroState(), EGameMacroState::GMS_RunActive);

        // Act: 再次调用 RequestStartRun
        FRunConfig Config2 = ValidConfig;
        Config2.CharacterID = FName(TEXT("AnotherCharacter"));
        const bool bResult = Subsystem->RequestStartRun(Config2);

        // Assert: 拒绝，状态不变，RunConfig 不被覆盖
        TestFalse(
            TEXT("AC-3 Case5: RunActive 下重复 RequestStartRun — 返回 false"),
            bResult
        );
        TestEqual(
            TEXT("AC-3 Case5: RunActive 下重复 RequestStartRun — 状态仍为 GMS_RunActive"),
            Subsystem->GetCurrentMacroState(),
            EGameMacroState::GMS_RunActive
        );
        TestEqual(
            TEXT("AC-3 Case5: RunActive 下重复 RequestStartRun — 原 CharacterID 未被覆盖"),
            Subsystem->GetCurrentRunConfig().CharacterID,
            ValidConfig.CharacterID
        );
    }

    // --- 非法: RequestStartRun Config 守卫 — CharacterID 为 NAME_None ---
    {
        // Arrange: 回到 Lobby
        Subsystem->HandleMissionSuccess(NAME_None, 0.0f);
        Subsystem->HandleResultDismissed();
        TestEqual(TEXT("AC-3 Case6 前置: 已回到 GMS_Lobby"),
            Subsystem->GetCurrentMacroState(), EGameMacroState::GMS_Lobby);

        // Act: CharacterID 非法
        FRunConfig InvalidConfig;
        InvalidConfig.CharacterID = NAME_None;
        InvalidConfig.AreaID      = FName(TEXT("ValidArea"));
        const bool bResult = Subsystem->RequestStartRun(InvalidConfig);

        // Assert
        TestFalse(
            TEXT("AC-3 Case6: CharacterID=NAME_None 时 RequestStartRun 返回 false"),
            bResult
        );
        TestEqual(
            TEXT("AC-3 Case6: CharacterID=NAME_None 时状态仍为 GMS_Lobby"),
            Subsystem->GetCurrentMacroState(),
            EGameMacroState::GMS_Lobby
        );
    }

    // --- 非法: RequestStartRun Config 守卫 — AreaID 为 NAME_None ---
    {
        FRunConfig InvalidConfig2;
        InvalidConfig2.CharacterID = FName(TEXT("ValidCharacter"));
        InvalidConfig2.AreaID      = NAME_None;
        const bool bResult = Subsystem->RequestStartRun(InvalidConfig2);

        TestFalse(
            TEXT("AC-3 Case7: AreaID=NAME_None 时 RequestStartRun 返回 false"),
            bResult
        );
        TestEqual(
            TEXT("AC-3 Case7: AreaID=NAME_None 时状态仍为 GMS_Lobby"),
            Subsystem->GetCurrentMacroState(),
            EGameMacroState::GMS_Lobby
        );
    }

    // --- 非法: GMS_Result → RequestStartRun (应先通过 HandleResultDismissed 回到 Lobby) ---
    {
        // Arrange: 推进到 Result
        Subsystem->RequestStartRun(ValidConfig);
        Subsystem->HandleMissionSuccess(NAME_None, 0.0f);
        TestEqual(TEXT("AC-3 Case8 前置: 状态为 GMS_Result"),
            Subsystem->GetCurrentMacroState(), EGameMacroState::GMS_Result);

        // Act: 在 Result 状态直接尝试开始新运行
        const bool bResult = Subsystem->RequestStartRun(ValidConfig);

        // Assert
        TestFalse(
            TEXT("AC-3 Case8: Result 下直接 RequestStartRun — 返回 false"),
            bResult
        );
        TestEqual(
            TEXT("AC-3 Case8: Result 下直接 RequestStartRun — 状态仍为 GMS_Result"),
            Subsystem->GetCurrentMacroState(),
            EGameMacroState::GMS_Result
        );
    }

    return true;
}

// =============================================================================
// AC-4: Delegate 广播验证
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRunLoopDelegateBroadcastTest,
    "ObserverProtocol.RunLoop.GlobalStateMachine.AC4_DelegateBroadcast",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FRunLoopDelegateBroadcastTest::RunTest(const FString& Parameters)
{
    // ------------------------------------------------------------------
    // AC-4: 验证关键转换时 Delegate 正确广播
    //
    // 测试项:
    //   4-A: LOBBY → RUN_ACTIVE 时 OnRunStarted 广播一次（携带正确 Config）
    //   4-B: RUN_ACTIVE → RUN_END 时 OnRunEnded 广播一次（携带正确 Result 和 Config）
    //   4-C: 非法转换时不广播任何 Delegate
    // ------------------------------------------------------------------

    // Arrange
    URunLoopManagerSubsystem* Subsystem =
        RunLoopTestHelpers::CreateAndInitSubsystem(GetTransientPackage());

    TestNotNull(TEXT("AC-4: Subsystem 创建成功"), Subsystem);
    if (!Subsystem) { return false; }

    const FRunConfig ValidConfig = RunLoopTestHelpers::MakeValidRunConfig();

    // --- 4-A: OnRunStarted 广播计数与 Payload 验证 ---
    {
        // Arrange: 绑定监听器
        int32 RunStartedCallCount = 0;
        FName ReceivedCharacterID = NAME_None;

        FDelegateHandle StartHandle = Subsystem->OnRunStarted.AddLambda(
            [&](FRunConfig InConfig)
            {
                ++RunStartedCallCount;
                ReceivedCharacterID = InConfig.CharacterID;
            });

        // Act
        const bool bStarted = Subsystem->RequestStartRun(ValidConfig);

        // Assert — 广播次数
        TestTrue(TEXT("AC-4-A: RequestStartRun 返回 true"), bStarted);
        TestEqual(
            TEXT("AC-4-A: OnRunStarted 广播恰好 1 次"),
            RunStartedCallCount,
            1
        );
        // Assert — Payload 正确性
        TestEqual(
            TEXT("AC-4-A: OnRunStarted Payload 中 CharacterID 与 Config 一致"),
            ReceivedCharacterID,
            ValidConfig.CharacterID
        );

        // 清理绑定（防止影响后续测试）
        Subsystem->OnRunStarted.Remove(StartHandle);
    }

    // --- 4-B: OnRunEnded 广播计数与 Payload 验证 ---
    {
        // Arrange: 绑定监听器（此时处于 GMS_RunActive）
        int32 RunEndedCallCount = 0;
        ERunResult ReceivedResult = ERunResult::RR_Abandoned; // 默认值，与期望的 Success 不同
        FName ReceivedCharacterID = NAME_None;

        FDelegateHandle EndHandle = Subsystem->OnRunEnded.AddLambda(
            [&](ERunResult InResult, FRunConfig InConfig)
            {
                ++RunEndedCallCount;
                ReceivedResult       = InResult;
                ReceivedCharacterID  = InConfig.CharacterID;
            });

        // Act: 触发成功结束
        Subsystem->HandleMissionSuccess(FName(TEXT("FinalTrigger")), 0.1f);

        // Assert — 广播次数
        TestEqual(
            TEXT("AC-4-B: OnRunEnded 广播恰好 1 次"),
            RunEndedCallCount,
            1
        );
        // Assert — Result Payload
        TestEqual(
            TEXT("AC-4-B: OnRunEnded Payload Result == RR_Success"),
            ReceivedResult,
            ERunResult::RR_Success
        );
        // Assert — Config Payload
        TestEqual(
            TEXT("AC-4-B: OnRunEnded Payload CharacterID 与原 Config 一致"),
            ReceivedCharacterID,
            ValidConfig.CharacterID
        );

        // 清理绑定
        Subsystem->OnRunEnded.Remove(EndHandle);
    }

    // --- 4-C: 非法转换时不广播 (当前处于 GMS_Result) ---
    {
        // Arrange: 绑定两个计数器
        int32 StartedCount = 0;
        int32 EndedCount   = 0;

        FDelegateHandle StartHandle2 = Subsystem->OnRunStarted.AddLambda(
            [&](FRunConfig) { ++StartedCount; });
        FDelegateHandle EndHandle2 = Subsystem->OnRunEnded.AddLambda(
            [&](ERunResult, FRunConfig) { ++EndedCount; });

        // Act: 在 GMS_Result 状态下尝试非法调用
        Subsystem->RequestStartRun(ValidConfig);     // 非法：从 Result 跳 RunActive
        Subsystem->HandleMissionFailed(EMissionFailReason::MFR_Detected); // 非法：从 Result 跳 RunEnd

        // Assert
        TestEqual(
            TEXT("AC-4-C: 非法转换时 OnRunStarted 广播次数为 0"),
            StartedCount,
            0
        );
        TestEqual(
            TEXT("AC-4-C: 非法转换时 OnRunEnded 广播次数为 0"),
            EndedCount,
            0
        );

        Subsystem->OnRunStarted.Remove(StartHandle2);
        Subsystem->OnRunEnded.Remove(EndHandle2);
    }

    return true;
}
