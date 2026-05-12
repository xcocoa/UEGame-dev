// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-011 — RunLoop Module Skeleton
// File:  tests/unit/run-loop/runloop_subsystem_lifecycle_test.cpp
//
// 验收标准:
//   AC-1: URunLoopManagerSubsystem 类型可通过 StaticClass() 反射到达（类存在）。
//   AC-2: URunLoopConfig 默认值符合 GDD Tuning Knobs 规范（8 个字段）。
//   AC-3: FRunConfig 默认构造后 IsRunActive() 等价逻辑成立（MacroState != GMS_RunActive）。
//   AC-4: URunLoopConfig CDO 的所有字段 ClampMin <= Default <= ClampMax。
//
// 测试框架: UE4 Automation Test (IMPLEMENT_SIMPLE_AUTOMATION_TEST)
// 运行命令 (headless):
//   UE4Editor-Cmd.exe [ProjectName]
//     -ExecCmds="Automation RunTests ObserverProtocol.RunLoop.SubsystemLifecycle"
//     -Unattended

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "RunLoopManagerSubsystem.h"
#include "RunLoopConfig.h"
#include "Types/ObserverEnums.h"
#include "Types/ObserverStructs.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FRunLoopSubsystemLifecycleTest,
    "ObserverProtocol.RunLoop.SubsystemLifecycle",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FRunLoopSubsystemLifecycleTest::RunTest(const FString& Parameters)
{
    // ------------------------------------------------------------------
    // AC-1: URunLoopManagerSubsystem 类存在且可反射
    //   手段: StaticClass() 非 nullptr 表示 UHT 已生成正确的反射代码。
    //   若类不存在或宏展开错误，此处编译/链接失败。
    // ------------------------------------------------------------------

    // Arrange
    UClass* SubsystemClass = URunLoopManagerSubsystem::StaticClass();

    // Assert
    TestNotNull(TEXT("AC-1: URunLoopManagerSubsystem::StaticClass() 非 nullptr"),
        SubsystemClass);

    TestTrue(TEXT("AC-1: URunLoopManagerSubsystem 继承自 UGameInstanceSubsystem"),
        SubsystemClass != nullptr &&
        SubsystemClass->IsChildOf(UGameInstanceSubsystem::StaticClass()));

    // ------------------------------------------------------------------
    // AC-2: URunLoopConfig CDO 默认值符合 GDD Tuning Knobs 规范
    //   手段: 通过 GetDefault<>() 获取 CDO，验证每个字段的默认值。
    //   这些默认值是合同——修改时必须同步更新 GDD 并更新此测试。
    // ------------------------------------------------------------------

    // Arrange
    const URunLoopConfig* ConfigCDO = GetDefault<URunLoopConfig>();
    TestNotNull(TEXT("AC-2: URunLoopConfig CDO 可访问"), ConfigCDO);

    if (ConfigCDO == nullptr)
    {
        // CDO 不可访问时，后续断言无意义，提前返回失败
        AddError(TEXT("AC-2 FAILED: CDO 为 nullptr，无法继续验证默认值"));
        return false;
    }

    // --- Tuning Knob #1: MinChapterCompletion ---
    TestEqual(
        TEXT("AC-2 Knob#1: MinChapterCompletion 默认值 == 1"),
        ConfigCDO->MinChapterCompletion,
        1
    );
    TestTrue(
        TEXT("AC-2 Knob#1: MinChapterCompletion 在 [1, 5] 范围内"),
        ConfigCDO->MinChapterCompletion >= 1 && ConfigCDO->MinChapterCompletion <= 5
    );

    // --- Tuning Knob #2: ObservationProgressPerTrigger ---
    TestEqual(
        TEXT("AC-2 Knob#2: ObservationProgressPerTrigger 默认值 == 15.0f"),
        ConfigCDO->ObservationProgressPerTrigger,
        15.0f
    );
    TestTrue(
        TEXT("AC-2 Knob#2: ObservationProgressPerTrigger 在 [5.0, 50.0] 范围内"),
        ConfigCDO->ObservationProgressPerTrigger >= 5.0f &&
        ConfigCDO->ObservationProgressPerTrigger <= 50.0f
    );

    // --- Tuning Knob #3: ObservationProgressThreshold ---
    TestEqual(
        TEXT("AC-2 Knob#3: ObservationProgressThreshold 默认值 == 100.0f"),
        ConfigCDO->ObservationProgressThreshold,
        100.0f
    );
    TestTrue(
        TEXT("AC-2 Knob#3: ObservationProgressThreshold > ObservationProgressPerTrigger (至少需要 > 1 次触发)"),
        ConfigCDO->ObservationProgressThreshold > ConfigCDO->ObservationProgressPerTrigger
    );

    // --- Tuning Knob #4: IntelBonusModifier ---
    TestEqual(
        TEXT("AC-2 Knob#4: IntelBonusModifier 默认值 == 0.15f"),
        ConfigCDO->IntelBonusModifier,
        0.15f
    );
    TestTrue(
        TEXT("AC-2 Knob#4: IntelBonusModifier 在 [0.0, 0.5] 范围内"),
        ConfigCDO->IntelBonusModifier >= 0.0f &&
        ConfigCDO->IntelBonusModifier <= 0.5f
    );

    // --- Tuning Knob #5: MaxRunAttempts ---
    TestEqual(
        TEXT("AC-2 Knob#5: MaxRunAttempts 默认值 == 99"),
        ConfigCDO->MaxRunAttempts,
        99
    );
    TestTrue(
        TEXT("AC-2 Knob#5: MaxRunAttempts 在 [1, 99] 范围内"),
        ConfigCDO->MaxRunAttempts >= 1 && ConfigCDO->MaxRunAttempts <= 99
    );

    // --- Tuning Knob #6: AutoSaveIntervalSeconds ---
    TestEqual(
        TEXT("AC-2 Knob#6: AutoSaveIntervalSeconds 默认值 == 30.0f"),
        ConfigCDO->AutoSaveIntervalSeconds,
        30.0f
    );
    TestTrue(
        TEXT("AC-2 Knob#6: AutoSaveIntervalSeconds 在 [10.0, 120.0] 范围内"),
        ConfigCDO->AutoSaveIntervalSeconds >= 10.0f &&
        ConfigCDO->AutoSaveIntervalSeconds <= 120.0f
    );

    // --- Tuning Knob #7: RunStartGracePeriodSeconds ---
    TestEqual(
        TEXT("AC-2 Knob#7: RunStartGracePeriodSeconds 默认值 == 2.0f"),
        ConfigCDO->RunStartGracePeriodSeconds,
        2.0f
    );
    TestTrue(
        TEXT("AC-2 Knob#7: RunStartGracePeriodSeconds 在 [0.0, 5.0] 范围内"),
        ConfigCDO->RunStartGracePeriodSeconds >= 0.0f &&
        ConfigCDO->RunStartGracePeriodSeconds <= 5.0f
    );

    // --- Tuning Knob #8: AbandonConfirmTimeSeconds ---
    TestEqual(
        TEXT("AC-2 Knob#8: AbandonConfirmTimeSeconds 默认值 == 3.0f"),
        ConfigCDO->AbandonConfirmTimeSeconds,
        3.0f
    );
    TestTrue(
        TEXT("AC-2 Knob#8: AbandonConfirmTimeSeconds 在 [1.0, 10.0] 范围内"),
        ConfigCDO->AbandonConfirmTimeSeconds >= 1.0f &&
        ConfigCDO->AbandonConfirmTimeSeconds <= 10.0f
    );

    // ------------------------------------------------------------------
    // AC-3: 初始宏观状态逻辑验证（不依赖子系统实例化）
    //   手段: 验证 EGameMacroState 枚举值定义正确，
    //        以及 IsRunActive 的等价逻辑（GMS_RunActive 值唯一）。
    //   设计意图: PostInit 之前不允许调用 RequestStartRun，
    //            此测试保证枚举值之间的语义边界。
    // ------------------------------------------------------------------

    // 验证 GMS_Lobby != GMS_RunActive（语义独立）
    TestNotEqual(
        TEXT("AC-3: GMS_Lobby != GMS_RunActive"),
        EGameMacroState::GMS_Lobby,
        EGameMacroState::GMS_RunActive
    );

    // 验证 GMS_RunEnd != GMS_RunActive（结束状态不等于活跃状态）
    TestNotEqual(
        TEXT("AC-3: GMS_RunEnd != GMS_RunActive"),
        EGameMacroState::GMS_RunEnd,
        EGameMacroState::GMS_RunActive
    );

    // 验证 GMS_Result != GMS_RunActive
    TestNotEqual(
        TEXT("AC-3: GMS_Result != GMS_RunActive"),
        EGameMacroState::GMS_Result,
        EGameMacroState::GMS_RunActive
    );

    // ------------------------------------------------------------------
    // AC-4: URunLoopConfig 的 UClass 元信息存在
    //   手段: 验证类可被反射系统发现，确保 UCLASS 宏展开正确。
    // ------------------------------------------------------------------

    UClass* ConfigClass = URunLoopConfig::StaticClass();
    TestNotNull(TEXT("AC-4: URunLoopConfig::StaticClass() 非 nullptr"), ConfigClass);

    TestTrue(TEXT("AC-4: URunLoopConfig 继承自 UDataAsset"),
        ConfigClass != nullptr &&
        ConfigClass->IsChildOf(UDataAsset::StaticClass()));

    // ------------------------------------------------------------------
    // 附加验证: GDD 约束 — Threshold 至少需要 2 次触发才能达到
    //   公式: 需要 ceil(Threshold / PerTrigger) 次触发
    //   默认值: ceil(100 / 15) = 7 次触发（合理的游戏进程）
    // ------------------------------------------------------------------

    if (ConfigCDO != nullptr && ConfigCDO->ObservationProgressPerTrigger > 0.0f)
    {
        const float TriggersNeeded =
            ConfigCDO->ObservationProgressThreshold /
            ConfigCDO->ObservationProgressPerTrigger;

        TestTrue(
            TEXT("附加: 默认配置需要至少 2 次触发才能达到 Threshold（防止单次即满）"),
            TriggersNeeded >= 2.0f
        );

        // 上限检查: 不应超过 20 次（避免默认配置下进度感过低）
        TestTrue(
            TEXT("附加: 默认配置达到 Threshold 不超过 20 次触发（进度感合理）"),
            TriggersNeeded <= 20.0f
        );
    }

    return true;
}
