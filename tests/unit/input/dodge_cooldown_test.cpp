// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-020 — Cover 附着 + Dodge 系统
// File:  tests/unit/input/dodge_cooldown_test.cpp
//
// 覆盖验收标准:
//   AC-7  : 冷却期间不可闪躲
//   AC-8  : 冷却结束后可再次闪躲
//   AC-10 : Delegate 广播验证
//   AC-11 : RUN 状态不可闪躲
//
// 依赖:
//   · AObserverPlayerCharacter（测试辅助接口 ForTest 系列）
//   · UInputCameraConfig
//
// 测试框架: UE4 Automation Test (FAutomationTest)
// 命名规范: [system]_[feature]_test — 文件级；test_[scenario]_[expected] — 函数级
// 运行命令: godot --headless --script（UE 请用 -ExecCmds="Automation RunAll"）
//
// 隔离原则:
//   · 每个 TEST_CASE 独立构造 AObserverPlayerCharacter stub
//   · 不依赖 World / GameMode，通过 ForTest 接口直接驱动状态
//   · DodgeCooldownRemaining 通过 SetDodgeCooldown_ForTest 注入
//   · OnDodgeTriggered 广播通过引用计数验证，不依赖音频/物理子系统

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "ObserverPlayerCharacter.h"
#include "InputCameraConfig.h"

// ---------------------------------------------------------------------------
// 辅助：轻量级测试桩（无 World，仅测试纯逻辑路径）
// ---------------------------------------------------------------------------

namespace DodgeCooldownTestHelper
{
    /**
     * 构建一个不依赖 UWorld 的最小配置对象（堆分配，测试内手动 delete）。
     * 注意: 仅供测试，生产代码中必须通过 DataAsset 管理生命周期。
     */
    static UInputCameraConfig* MakeTestConfig()
    {
        UInputCameraConfig* Config = NewObject<UInputCameraConfig>();
        Config->DodgeDistance = 150.0f;
        Config->DodgeDuration = 0.4f;
        Config->DodgeCooldown = 1.5f;
        Config->WalkSpeed     = 300.0f;
        Config->RunSpeed      = 600.0f;
        Config->CrouchSpeed   = 150.0f;
        Config->CoverSpeed    = 100.0f;
        Config->DeadZoneRadius = 0.15f;
        Config->IdleInputDelay = 0.1f;
        Config->CrouchDebounceDelay = 0.15f;
        Config->CoverSearchRadius   = 200.0f;
        Config->CoverTransitionDuration = 0.3f;
        return Config;
    }
} // namespace DodgeCooldownTestHelper

// ===========================================================================
// AC-7: 冷却期间不可闪躲
// ===========================================================================

/**
 * test_dodge_during_cooldown_ignored
 *
 * 场景: 角色处于 WALK 状态，DodgeCooldownRemaining = 0.5f（冷却中）。
 *       调用 RequestDodge()。
 * 期望: OnDodgeTriggered 不广播（广播次数 == 0）。
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDodgeCooldownTest_AC7_IgnoredDuringCooldown,
    "Observer.S020.Dodge.AC7_IgnoredDuringCooldown",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDodgeCooldownTest_AC7_IgnoredDuringCooldown::RunTest(const FString& Parameters)
{
    // Arrange
    AObserverPlayerCharacter* Char = NewObject<AObserverPlayerCharacter>();
    Char->MovementConfig = DodgeCooldownTestHelper::MakeTestConfig();
    Char->SetMovementState(EMovementState::MS_Walk);

    int32 BroadcastCount = 0;
    Char->OnDodgeTriggered.AddLambda([&BroadcastCount]()
    {
        ++BroadcastCount;
    });

    // 注入冷却中状态
    Char->SetDodgeCooldown_ForTest(0.5f);

    // Act
    Char->RequestDodge();

    // Assert
    TestEqual(
        TEXT("AC-7: 冷却期间 RequestDodge 不应广播 OnDodgeTriggered"),
        BroadcastCount, 0);

    TestTrue(
        TEXT("AC-7: 冷却期间 RequestDodge 后冷却值应保持不变"),
        Char->GetDodgeCooldownRemaining() > 0.0f);

    return true;
}

// ===========================================================================
// AC-8: 冷却结束后可再次闪躲
// ===========================================================================

/**
 * test_dodge_after_cooldown_allowed
 *
 * 场景: 角色处于 WALK 状态，先执行一次 RequestDodge（启动冷却），
 *       模拟 DeltaTime 推进冷却至归零，再次调用 RequestDodge()。
 * 期望: 第二次 RequestDodge 时 OnDodgeTriggered 广播（广播次数 == 2）。
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDodgeCooldownTest_AC8_AllowedAfterCooldown,
    "Observer.S020.Dodge.AC8_AllowedAfterCooldown",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDodgeCooldownTest_AC8_AllowedAfterCooldown::RunTest(const FString& Parameters)
{
    // Arrange
    AObserverPlayerCharacter* Char = NewObject<AObserverPlayerCharacter>();
    Char->MovementConfig = DodgeCooldownTestHelper::MakeTestConfig();
    Char->SetMovementState(EMovementState::MS_Walk);

    int32 BroadcastCount = 0;
    Char->OnDodgeTriggered.AddLambda([&BroadcastCount]()
    {
        ++BroadcastCount;
    });

    // 第一次闪躲 — 应启动冷却
    Char->RequestDodge();
    TestEqual(TEXT("AC-8: 第一次闪躲应广播"), BroadcastCount, 1);
    TestTrue(TEXT("AC-8: 第一次闪躲后冷却应 > 0"),
        Char->GetDodgeCooldownRemaining() > 0.0f);

    // 模拟冷却时间走完（注入 DeltaTime = Cooldown + 0.1 s）
    const float CooldownFull = Char->MovementConfig->DodgeCooldown;
    Char->UpdateDodge_ForTest(CooldownFull + 0.1f);

    TestEqual(TEXT("AC-8: 冷却推进后冷却剩余应为 0"),
        Char->GetDodgeCooldownRemaining(), 0.0f);

    // 第二次闪躲 — 应成功
    Char->RequestDodge();
    TestEqual(TEXT("AC-8: 冷却结束后第二次闪躲应再次广播"), BroadcastCount, 2);

    return true;
}

// ===========================================================================
// AC-10: Delegate 广播验证
// ===========================================================================

/**
 * test_dodge_broadcasts_delegate
 *
 * 场景: 角色处于 WALK 状态，冷却为 0，执行 RequestDodge()。
 * 期望: OnDodgeTriggered 恰好广播一次。
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDodgeCooldownTest_AC10_DelegateBroadcast,
    "Observer.S020.Dodge.AC10_DelegateBroadcast",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDodgeCooldownTest_AC10_DelegateBroadcast::RunTest(const FString& Parameters)
{
    // Arrange
    AObserverPlayerCharacter* Char = NewObject<AObserverPlayerCharacter>();
    Char->MovementConfig = DodgeCooldownTestHelper::MakeTestConfig();
    Char->SetMovementState(EMovementState::MS_Walk);

    int32 BroadcastCount = 0;
    Char->OnDodgeTriggered.AddLambda([&BroadcastCount]()
    {
        ++BroadcastCount;
    });

    // 确保冷却归零
    Char->SetDodgeCooldown_ForTest(0.0f);

    // Act
    Char->RequestDodge();

    // Assert
    TestEqual(
        TEXT("AC-10: RequestDodge 应恰好广播 OnDodgeTriggered 一次"),
        BroadcastCount, 1);

    return true;
}

// ===========================================================================
// AC-11: RUN 状态不可闪躲
// ===========================================================================

/**
 * test_dodge_in_run_state_ignored
 *
 * 场景: 角色处于 RUN 状态，冷却为 0，执行 RequestDodge()。
 * 期望: OnDodgeTriggered 不广播；冷却保持 0（未启动）。
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDodgeCooldownTest_AC11_IgnoredInRunState,
    "Observer.S020.Dodge.AC11_IgnoredInRunState",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDodgeCooldownTest_AC11_IgnoredInRunState::RunTest(const FString& Parameters)
{
    // Arrange
    AObserverPlayerCharacter* Char = NewObject<AObserverPlayerCharacter>();
    Char->MovementConfig = DodgeCooldownTestHelper::MakeTestConfig();
    Char->SetMovementState(EMovementState::MS_Run);

    int32 BroadcastCount = 0;
    Char->OnDodgeTriggered.AddLambda([&BroadcastCount]()
    {
        ++BroadcastCount;
    });

    Char->SetDodgeCooldown_ForTest(0.0f);

    // Act
    Char->RequestDodge();

    // Assert
    TestEqual(
        TEXT("AC-11: RUN 状态 RequestDodge 不应广播 OnDodgeTriggered"),
        BroadcastCount, 0);

    TestEqual(
        TEXT("AC-11: RUN 状态 RequestDodge 不应启动冷却"),
        Char->GetDodgeCooldownRemaining(), 0.0f);

    return true;
}

// ===========================================================================
// 补充: COVER 状态下 RequestDodge 调用 ExitCover 但不闪躲 [AC-11]
// ===========================================================================

/**
 * test_dodge_in_cover_state_exits_cover_no_dodge
 *
 * 场景: 角色处于 COVER 状态，冷却为 0，执行 RequestDodge()。
 * 期望:
 *   · OnDodgeTriggered 不广播
 *   · 角色状态退出 COVER（变为 WALK 或 IDLE）
 *   · 冷却保持 0
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FDodgeCooldownTest_AC11_CoverExitNoDodge,
    "Observer.S020.Dodge.AC11_CoverExitNoDodge",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDodgeCooldownTest_AC11_CoverExitNoDodge::RunTest(const FString& Parameters)
{
    // Arrange
    AObserverPlayerCharacter* Char = NewObject<AObserverPlayerCharacter>();
    Char->MovementConfig = DodgeCooldownTestHelper::MakeTestConfig();
    Char->SetMovementState(EMovementState::MS_Cover);

    int32 BroadcastCount = 0;
    Char->OnDodgeTriggered.AddLambda([&BroadcastCount]()
    {
        ++BroadcastCount;
    });

    Char->SetDodgeCooldown_ForTest(0.0f);

    // Act
    Char->RequestDodge();

    // Assert
    TestEqual(
        TEXT("AC-11: COVER 状态 RequestDodge 不应广播 OnDodgeTriggered"),
        BroadcastCount, 0);

    TestNotEqual(
        TEXT("AC-11: COVER 状态 RequestDodge 后应退出 COVER"),
        Char->GetMovementState(), EMovementState::MS_Cover);

    TestEqual(
        TEXT("AC-11: COVER 状态 RequestDodge 不应启动冷却"),
        Char->GetDodgeCooldownRemaining(), 0.0f);

    return true;
}
