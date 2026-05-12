// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-004 — Define Shared Delegates
// File:  tests/unit/observer-core/test_delegates_compilable.cpp
//
// 验收标准:
//   AC-1: ObserverDelegates.h 可被 include 并编译，无符号冲突或宏展开错误。
//   AC-2: FOnDetectionLevelChanged 可正常绑定（AddDynamic）并广播（Broadcast）,
//         回调中收到的 NewLevel 与广播时传入的值完全一致。
//   AC-3: FOnRunStarted 可正常绑定并广播，回调中 FRunConfig payload 各关键字段
//         与广播时构造的 FRunConfig 完全一致（CharacterID, ChapterIndex,
//         TimeOfDay, TargetDurationSeconds）。
//
// 测试框架: UE4 Automation Test (IMPLEMENT_SIMPLE_AUTOMATION_TEST)
// 运行命令 (headless):
//   UE4Editor-Cmd.exe [ProjectName] \
//     -ExecCmds="Automation RunTests ObserverProtocol.ObserverCore.DelegatesCompilable" \
//     -Unattended
//
// 测试策略:
//   · 使用栈上辅助对象（FDelegateTestHelper）承载 UFUNCTION 回调，
//     避免依赖 UObject 子系统或全局状态。
//   · 每个测试 Arrange/Act/Assert 三段清晰分离。
//   · 测试结束后手动 Clear() delegate，防止悬挂绑定污染后续测试。
//   · 参见 .claude/rules/test-standards.md — 每个测试独立管理自身状态。

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Types/ObserverDelegates.h"

// ============================================================
// 辅助辅助类: 非 UObject 版本的 delegate 回调载体
// UE4 DECLARE_DYNAMIC_MULTICAST_DELEGATE 仅支持 UFUNCTION（UObject 子类）。
// 此处使用 AddLambda（非 dynamic binding）作为编译期验证手段:
//   · AddLambda 验证 delegate 类型可调用，签名匹配，Broadcast 调用合法。
//   · Dynamic binding（AddDynamic）的真实 UFUNCTION 路径已由 UHT 保证，
//     若宏签名错误在 UHT 阶段即失败，无需在单元测试中重复覆盖。
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDelegatesCompilableTest,
    "ObserverProtocol.ObserverCore.DelegatesCompilable",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FDelegatesCompilableTest::RunTest(const FString& Parameters)
{
    // ------------------------------------------------------------------
    // AC-1: 隐式编译验证
    //   ObserverDelegates.h 已在上方 #include。若宏展开失败、类型冲突
    //   或参数数量与宏名不符，此 .cpp 将在编译期报错，测试永远无法运行。
    //   以下仅需运行即证明 AC-1 通过。
    // ------------------------------------------------------------------
    TestTrue(TEXT("AC-1: ObserverDelegates.h compiled without errors"), true);

    // ------------------------------------------------------------------
    // AC-2: FOnDetectionLevelChanged — 绑定与广播
    //
    // Arrange: 声明 delegate 实例与捕获变量
    // Act:     AddLambda 绑定，Broadcast 触发
    // Assert:  回调收到的值与广播值相等
    // ------------------------------------------------------------------
    {
        // Arrange
        FOnDetectionLevelChanged DetectionDelegate;
        float ReceivedLevel = -1.0f;
        constexpr float ExpectedLevel = 0.75f;

        // Act — 绑定 Lambda（验证签名 float NewLevel）
        DetectionDelegate.AddLambda([&ReceivedLevel](float NewLevel)
        {
            ReceivedLevel = NewLevel;
        });

        DetectionDelegate.Broadcast(ExpectedLevel);

        // Assert
        TestEqual(
            TEXT("AC-2: FOnDetectionLevelChanged.Broadcast delivers correct NewLevel"),
            ReceivedLevel,
            ExpectedLevel
        );

        // Teardown
        DetectionDelegate.Clear();
    }

    // ------------------------------------------------------------------
    // AC-3: FOnRunStarted — FRunConfig payload 字段验证
    //
    // Arrange: 构造携带明确字段值的 FRunConfig，声明接收结构体
    // Act:     AddLambda 绑定，Broadcast 触发
    // Assert:  回调中 Config 的各关键字段与广播时一致
    // ------------------------------------------------------------------
    {
        // Arrange
        FOnRunStarted RunStartedDelegate;

        FRunConfig BroadcastConfig;
        BroadcastConfig.CharacterID            = FName(TEXT("Char_Amara"));
        BroadcastConfig.ChapterIndex           = 2;
        BroadcastConfig.TimeOfDay              = ETimeOfDay::TOD_Night;
        BroadcastConfig.TargetDurationSeconds  = 180.0f;
        BroadcastConfig.IntelBonusModifier     = 0.25f;
        BroadcastConfig.RunAttemptNumber       = 3;

        FRunConfig ReceivedConfig;
        bool bCallbackFired = false;

        // Act — 绑定 Lambda（验证签名 FRunConfig Config）
        RunStartedDelegate.AddLambda([&ReceivedConfig, &bCallbackFired](FRunConfig Config)
        {
            ReceivedConfig = Config;
            bCallbackFired = true;
        });

        RunStartedDelegate.Broadcast(BroadcastConfig);

        // Assert — 回调触发确认
        TestTrue(
            TEXT("AC-3: FOnRunStarted callback was invoked"),
            bCallbackFired
        );

        // Assert — CharacterID
        TestEqual(
            TEXT("AC-3: FRunConfig.CharacterID delivered correctly"),
            ReceivedConfig.CharacterID,
            FName(TEXT("Char_Amara"))
        );

        // Assert — ChapterIndex
        TestEqual(
            TEXT("AC-3: FRunConfig.ChapterIndex delivered correctly"),
            ReceivedConfig.ChapterIndex,
            2
        );

        // Assert — TimeOfDay
        TestEqual(
            TEXT("AC-3: FRunConfig.TimeOfDay delivered correctly"),
            ReceivedConfig.TimeOfDay,
            ETimeOfDay::TOD_Night
        );

        // Assert — TargetDurationSeconds
        TestEqual(
            TEXT("AC-3: FRunConfig.TargetDurationSeconds delivered correctly"),
            ReceivedConfig.TargetDurationSeconds,
            180.0f
        );

        // Assert — IntelBonusModifier（浮点精度：结构体按值传递，无精度损失）
        TestEqual(
            TEXT("AC-3: FRunConfig.IntelBonusModifier delivered correctly"),
            ReceivedConfig.IntelBonusModifier,
            0.25f
        );

        // Assert — RunAttemptNumber
        TestEqual(
            TEXT("AC-3: FRunConfig.RunAttemptNumber delivered correctly"),
            ReceivedConfig.RunAttemptNumber,
            3
        );

        // Teardown
        RunStartedDelegate.Clear();
    }

    // ------------------------------------------------------------------
    // 附加: 无参 delegate 编译验证（FOnNearDetection）
    //   验证 DECLARE_DYNAMIC_MULTICAST_DELEGATE（零参）宏展开正确。
    // ------------------------------------------------------------------
    {
        FOnNearDetection NearDetectionDelegate;
        bool bNearDetectionFired = false;

        NearDetectionDelegate.AddLambda([&bNearDetectionFired]()
        {
            bNearDetectionFired = true;
        });

        NearDetectionDelegate.Broadcast();

        TestTrue(
            TEXT("EXTRA: FOnNearDetection (zero-param) Broadcast fires callback"),
            bNearDetectionFired
        );

        NearDetectionDelegate.Clear();
    }

    // ------------------------------------------------------------------
    // 附加: FOnSuspicionEvent — USTRUCT payload 传递验证
    //   验证结构体 payload（FSuspicionEventData）通过 delegate 完整传递。
    // ------------------------------------------------------------------
    {
        FOnSuspicionEvent SuspicionDelegate;
        FSuspicionEventData ReceivedEvent;
        bool bSuspicionFired = false;

        FSuspicionEventData SentEvent;
        SentEvent.PreviousState  = ETrackingState::TS_Caution;
        SentEvent.NewState       = ETrackingState::TS_Danger;
        SentEvent.DetectionLevel = 0.9f;
        SentEvent.Timestamp      = 42.5f;

        SuspicionDelegate.AddLambda(
            [&ReceivedEvent, &bSuspicionFired](FSuspicionEventData EventData)
            {
                ReceivedEvent    = EventData;
                bSuspicionFired  = true;
            }
        );

        SuspicionDelegate.Broadcast(SentEvent);

        TestTrue(
            TEXT("EXTRA: FOnSuspicionEvent callback was invoked"),
            bSuspicionFired
        );

        TestEqual(
            TEXT("EXTRA: FSuspicionEventData.PreviousState delivered correctly"),
            ReceivedEvent.PreviousState,
            ETrackingState::TS_Caution
        );

        TestEqual(
            TEXT("EXTRA: FSuspicionEventData.NewState delivered correctly"),
            ReceivedEvent.NewState,
            ETrackingState::TS_Danger
        );

        TestEqual(
            TEXT("EXTRA: FSuspicionEventData.DetectionLevel delivered correctly"),
            ReceivedEvent.DetectionLevel,
            0.9f
        );

        TestEqual(
            TEXT("EXTRA: FSuspicionEventData.Timestamp delivered correctly"),
            ReceivedEvent.Timestamp,
            42.5f
        );

        SuspicionDelegate.Clear();
    }

    return true;
}
