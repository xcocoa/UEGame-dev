// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-018 — 5 态移动状态机
// File:  tests/unit/input/movement_state_machine_test.cpp
//
// 验收标准:
//   AC-1:  初始状态为 MS_Idle
//   AC-5:  Crouch Toggle 切换（Walk→Crouch→Walk）
//   AC-6:  CROUCH + Sprint 无效（保持 Crouch）
//   AC-7:  RUN + CoverAttach 无效（保持 Run）
//   AC-8:  状态变化时 OnMovementStateChanged Delegate 广播
//   AC-10: Crouch Toggle 防抖（0.15 s 内重复调用无效）
//
// 额外覆盖:
//   · Idle → Walk（有输入）
//   · Walk → Run（Sprint + 输入）
//   · Run → Walk（松开 Sprint）
//   · Walk → Idle（输入归零 + IdleInputDelay 超时）
//   · Cover 入口（非 RUN 状态可进入）
//   · RUN 时 RequestCoverAttach 被忽略
//   · ExitCover → Walk / Idle
//
// 测试框架: UE4 Automation Testing (IMPLEMENT_SIMPLE_AUTOMATION_TEST)
// 执行命令: <UE4 Editor> -ExecCmds "Automation RunTests ObserverProtocol.InputCamera.StateMachine"

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"

#include "ObserverPlayerCharacter.h"
#include "InputCameraConfig.h"
#include "Types/ObserverEnums.h"

// ---------------------------------------------------------------------------
// 辅助宏：期望状态断言
// ---------------------------------------------------------------------------
#define ASSERT_STATE(Character, ExpectedState) \
    TestEqual(TEXT("MovementState should be " #ExpectedState), \
        (Character)->GetMovementState(), EMovementState::ExpectedState)

// ---------------------------------------------------------------------------
// 辅助函数：创建世界 + Spawn Character + 注入 Config
// ---------------------------------------------------------------------------
namespace SMTestHelpers
{
    /**
     * 创建测试世界，生成 AObserverPlayerCharacter，
     * 注入一个带有快速防抖参数的 UInputCameraConfig，返回 Character 指针。
     * 调用方负责在测试结束前 DestroyActor(Character)。
     */
    static AObserverPlayerCharacter* SpawnCharacterInTestWorld(
        UWorld*& OutWorld,
        UAutomationTestBase* Test)
    {
        OutWorld = FAutomationEditorCommonUtils::CreateNewMap();
        if (!Test->TestNotNull(TEXT("TestWorld should be valid"), OutWorld))
        {
            return nullptr;
        }

        FActorSpawnParameters SpawnParams;
        SpawnParams.SpawnCollisionHandlingOverride =
            ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

        AObserverPlayerCharacter* Character =
            OutWorld->SpawnActor<AObserverPlayerCharacter>(
                AObserverPlayerCharacter::StaticClass(),
                FVector::ZeroVector,
                FRotator::ZeroRotator,
                SpawnParams);

        if (!Test->TestNotNull(TEXT("Character should be spawnable"), Character))
        {
            return nullptr;
        }

        // 注入 Config：使用快速防抖（0.01 s）和零 IdleDelay，
        // 便于测试中直接调用接口而无需模拟帧推进
        UInputCameraConfig* Config = NewObject<UInputCameraConfig>();
        Config->WalkSpeed           = 220.0f;
        Config->RunSpeed            = 480.0f;
        Config->CrouchSpeed         = 140.0f;
        Config->CoverSpeed          = 100.0f;
        Config->IdleInputDelay      = 0.0f;  // 测试中无需等待
        Config->CrouchDebounceDelay = 0.15f; // AC-10 防抖测试使用此值
        Config->DeadZoneRadius      = 0.1f;
        Character->MovementConfig   = Config;

        return Character;
    }
} // namespace SMTestHelpers

// ===========================================================================
// AC-1: 初始状态为 MS_Idle
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FStateMachine_InitialState_IsIdle,
    "ObserverProtocol.InputCamera.StateMachine.AC1_InitialState_IsIdle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)

bool FStateMachine_InitialState_IsIdle::RunTest(const FString& Parameters)
{
    // Arrange
    UWorld* World = nullptr;
    AObserverPlayerCharacter* Character =
        SMTestHelpers::SpawnCharacterInTestWorld(World, this);
    if (!Character) { return false; }

    // Act — 不做任何操作

    // Assert
    ASSERT_STATE(Character, MS_Idle);
    TestEqual(TEXT("GetMovementState() == CurrentMovementState"),
        Character->GetMovementState(), Character->CurrentMovementState);

    // Cleanup
    World->DestroyActor(Character);
    return true;
}

// ===========================================================================
// Idle → Walk: 有方向输入
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FStateMachine_IdleToWalk_OnInput,
    "ObserverProtocol.InputCamera.StateMachine.IdleToWalk_OnInput",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)

bool FStateMachine_IdleToWalk_OnInput::RunTest(const FString& Parameters)
{
    // Arrange
    UWorld* World = nullptr;
    AObserverPlayerCharacter* Character =
        SMTestHelpers::SpawnCharacterInTestWorld(World, this);
    if (!Character) { return false; }

    ASSERT_STATE(Character, MS_Idle);

    // Act — 施加前向输入，触发 Idle→Walk
    Character->ProcessMovementInput(1.0f, 0.0f);
    Character->EvaluateMovementState_ForTest(0.016f); // 模拟一帧

    // Assert
    ASSERT_STATE(Character, MS_Walk);

    World->DestroyActor(Character);
    return true;
}

// ===========================================================================
// Walk → Run: Sprint + 方向输入
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FStateMachine_WalkToRun_SprintWithInput,
    "ObserverProtocol.InputCamera.StateMachine.WalkToRun_SprintWithInput",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)

bool FStateMachine_WalkToRun_SprintWithInput::RunTest(const FString& Parameters)
{
    // Arrange
    UWorld* World = nullptr;
    AObserverPlayerCharacter* Character =
        SMTestHelpers::SpawnCharacterInTestWorld(World, this);
    if (!Character) { return false; }

    // 先进入 Walk
    Character->SetMovementState(EMovementState::MS_Walk);
    Character->ProcessMovementInput(1.0f, 0.0f);

    // Act
    Character->OnSprintPressed();

    // Assert
    ASSERT_STATE(Character, MS_Run);

    World->DestroyActor(Character);
    return true;
}

// ===========================================================================
// Run → Walk: 松开 Sprint
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FStateMachine_RunToWalk_SprintReleased,
    "ObserverProtocol.InputCamera.StateMachine.RunToWalk_SprintReleased",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)

bool FStateMachine_RunToWalk_SprintReleased::RunTest(const FString& Parameters)
{
    // Arrange
    UWorld* World = nullptr;
    AObserverPlayerCharacter* Character =
        SMTestHelpers::SpawnCharacterInTestWorld(World, this);
    if (!Character) { return false; }

    Character->SetMovementState(EMovementState::MS_Run);
    Character->ProcessMovementInput(1.0f, 0.0f);

    // Act
    Character->OnSprintReleased();

    // Assert
    ASSERT_STATE(Character, MS_Walk);

    World->DestroyActor(Character);
    return true;
}

// ===========================================================================
// Walk → Idle: 输入归零后 IdleInputDelay 超时
// （测试中 IdleInputDelay = 0.0f，所以单帧即可切换）
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FStateMachine_WalkToIdle_InputClear,
    "ObserverProtocol.InputCamera.StateMachine.WalkToIdle_InputClear",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)

bool FStateMachine_WalkToIdle_InputClear::RunTest(const FString& Parameters)
{
    // Arrange
    UWorld* World = nullptr;
    AObserverPlayerCharacter* Character =
        SMTestHelpers::SpawnCharacterInTestWorld(World, this);
    if (!Character) { return false; }

    Character->SetMovementState(EMovementState::MS_Walk);
    Character->ProcessMovementInput(0.0f, 0.0f); // 归零输入

    // Act — 推进一帧，IdleInputDelay=0 → 立即切换
    Character->EvaluateMovementState_ForTest(0.016f);

    // Assert
    ASSERT_STATE(Character, MS_Idle);

    World->DestroyActor(Character);
    return true;
}

// ===========================================================================
// AC-5: Crouch Toggle — Walk→Crouch→Walk
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FStateMachine_AC5_CrouchToggle,
    "ObserverProtocol.InputCamera.StateMachine.AC5_CrouchToggle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)

bool FStateMachine_AC5_CrouchToggle::RunTest(const FString& Parameters)
{
    // Arrange
    UWorld* World = nullptr;
    AObserverPlayerCharacter* Character =
        SMTestHelpers::SpawnCharacterInTestWorld(World, this);
    if (!Character) { return false; }

    // 调整防抖为 0，方便测试中连续调用
    Character->MovementConfig->CrouchDebounceDelay = 0.0f;

    Character->SetMovementState(EMovementState::MS_Walk);
    ASSERT_STATE(Character, MS_Walk);

    // Act 1 — Walk → Crouch
    Character->OnCrouchToggle();
    ASSERT_STATE(Character, MS_Crouch);

    // Act 2 — Crouch → Walk（无方向输入时回 Idle；设置有输入）
    Character->ProcessMovementInput(1.0f, 0.0f);
    Character->OnCrouchToggle();
    ASSERT_STATE(Character, MS_Walk);

    World->DestroyActor(Character);
    return true;
}

// ===========================================================================
// AC-5 补充: Idle → Crouch → Idle（无输入时退出 Crouch 回 Idle）
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FStateMachine_CrouchToggle_IdleToIdle,
    "ObserverProtocol.InputCamera.StateMachine.CrouchToggle_IdleToIdle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)

bool FStateMachine_CrouchToggle_IdleToIdle::RunTest(const FString& Parameters)
{
    // Arrange
    UWorld* World = nullptr;
    AObserverPlayerCharacter* Character =
        SMTestHelpers::SpawnCharacterInTestWorld(World, this);
    if (!Character) { return false; }

    Character->MovementConfig->CrouchDebounceDelay = 0.0f;
    Character->SetMovementState(EMovementState::MS_Idle);
    Character->ProcessMovementInput(0.0f, 0.0f); // 无输入

    // Act
    Character->OnCrouchToggle();
    ASSERT_STATE(Character, MS_Crouch);

    Character->OnCrouchToggle();
    ASSERT_STATE(Character, MS_Idle); // 无输入 → 退出 Crouch 回 Idle

    World->DestroyActor(Character);
    return true;
}

// ===========================================================================
// AC-6: CROUCH + Sprint 无效（保持 Crouch）
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FStateMachine_AC6_CrouchSprintIgnored,
    "ObserverProtocol.InputCamera.StateMachine.AC6_CrouchSprintIgnored",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)

bool FStateMachine_AC6_CrouchSprintIgnored::RunTest(const FString& Parameters)
{
    // Arrange
    UWorld* World = nullptr;
    AObserverPlayerCharacter* Character =
        SMTestHelpers::SpawnCharacterInTestWorld(World, this);
    if (!Character) { return false; }

    Character->SetMovementState(EMovementState::MS_Crouch);
    Character->ProcessMovementInput(1.0f, 0.0f); // 有方向输入

    // Act — 在 Crouch 状态按下 Sprint
    Character->OnSprintPressed();

    // Assert — 状态不变
    ASSERT_STATE(Character, MS_Crouch);

    // 推进一帧，状态机也不应改变
    Character->EvaluateMovementState_ForTest(0.016f);
    ASSERT_STATE(Character, MS_Crouch);

    World->DestroyActor(Character);
    return true;
}

// ===========================================================================
// AC-6 补充: COVER + Sprint 无效（保持 Cover）
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FStateMachine_CoverSprintIgnored,
    "ObserverProtocol.InputCamera.StateMachine.CoverSprintIgnored",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)

bool FStateMachine_CoverSprintIgnored::RunTest(const FString& Parameters)
{
    // Arrange
    UWorld* World = nullptr;
    AObserverPlayerCharacter* Character =
        SMTestHelpers::SpawnCharacterInTestWorld(World, this);
    if (!Character) { return false; }

    Character->SetMovementState(EMovementState::MS_Cover);
    Character->ProcessMovementInput(1.0f, 0.0f);

    // Act
    Character->OnSprintPressed();

    // Assert
    ASSERT_STATE(Character, MS_Cover);

    World->DestroyActor(Character);
    return true;
}

// ===========================================================================
// AC-7: RUN + CoverAttach 无效（保持 Run）
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FStateMachine_AC7_RunCoverAttachIgnored,
    "ObserverProtocol.InputCamera.StateMachine.AC7_RunCoverAttachIgnored",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)

bool FStateMachine_AC7_RunCoverAttachIgnored::RunTest(const FString& Parameters)
{
    // Arrange
    UWorld* World = nullptr;
    AObserverPlayerCharacter* Character =
        SMTestHelpers::SpawnCharacterInTestWorld(World, this);
    if (!Character) { return false; }

    Character->SetMovementState(EMovementState::MS_Run);

    // Act
    Character->RequestCoverAttach();

    // Assert — 仍为 Run
    ASSERT_STATE(Character, MS_Run);

    World->DestroyActor(Character);
    return true;
}

// ===========================================================================
// Cover 正常进入：非 RUN 状态可以 RequestCoverAttach
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FStateMachine_CoverAttach_WalkToCover,
    "ObserverProtocol.InputCamera.StateMachine.CoverAttach_WalkToCover",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)

bool FStateMachine_CoverAttach_WalkToCover::RunTest(const FString& Parameters)
{
    // Arrange
    UWorld* World = nullptr;
    AObserverPlayerCharacter* Character =
        SMTestHelpers::SpawnCharacterInTestWorld(World, this);
    if (!Character) { return false; }

    Character->SetMovementState(EMovementState::MS_Walk);

    // Act
    Character->RequestCoverAttach();

    // Assert
    ASSERT_STATE(Character, MS_Cover);

    World->DestroyActor(Character);
    return true;
}

// ===========================================================================
// ExitCover → Walk（有输入）/ Idle（无输入）
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FStateMachine_ExitCover_ToWalk,
    "ObserverProtocol.InputCamera.StateMachine.ExitCover_ToWalk",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)

bool FStateMachine_ExitCover_ToWalk::RunTest(const FString& Parameters)
{
    // Arrange
    UWorld* World = nullptr;
    AObserverPlayerCharacter* Character =
        SMTestHelpers::SpawnCharacterInTestWorld(World, this);
    if (!Character) { return false; }

    Character->SetMovementState(EMovementState::MS_Cover);
    Character->ProcessMovementInput(1.0f, 0.0f); // 有输入

    // Act
    Character->ExitCover();

    // Assert — 有输入 → Walk
    ASSERT_STATE(Character, MS_Walk);

    // 再次测试无输入时退出 Cover → Idle
    Character->SetMovementState(EMovementState::MS_Cover);
    Character->ProcessMovementInput(0.0f, 0.0f); // 无输入
    Character->ExitCover();
    ASSERT_STATE(Character, MS_Idle);

    World->DestroyActor(Character);
    return true;
}

// ===========================================================================
// AC-8: Delegate 广播验证
//   状态变化时 OnMovementStateChanged 精确广播一次，参数正确
//   重复设置相同状态不触发广播
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FStateMachine_AC8_DelegateBroadcast,
    "ObserverProtocol.InputCamera.StateMachine.AC8_DelegateBroadcast",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)

bool FStateMachine_AC8_DelegateBroadcast::RunTest(const FString& Parameters)
{
    // Arrange
    UWorld* World = nullptr;
    AObserverPlayerCharacter* Character =
        SMTestHelpers::SpawnCharacterInTestWorld(World, this);
    if (!Character) { return false; }

    int32 FireCount = 0;
    EMovementState LastOld = EMovementState::MS_Run; // 非 Idle，便于检测
    EMovementState LastNew = EMovementState::MS_Idle;

    Character->OnMovementStateChanged.AddLambda(
        [&](EMovementState Old, EMovementState New)
        {
            ++FireCount;
            LastOld = Old;
            LastNew = New;
        });

    // Act 1 — Idle → Walk
    Character->SetMovementState(EMovementState::MS_Walk);

    TestEqual(TEXT("Delegate fires once on state change"), FireCount, 1);
    TestEqual(TEXT("OldState == MS_Idle"), LastOld, EMovementState::MS_Idle);
    TestEqual(TEXT("NewState == MS_Walk"), LastNew, EMovementState::MS_Walk);

    // Act 2 — 重复设置相同状态，不应再触发
    Character->SetMovementState(EMovementState::MS_Walk);
    TestEqual(TEXT("Delegate does NOT fire on same state"), FireCount, 1);

    // Act 3 — Walk → Run
    Character->SetMovementState(EMovementState::MS_Run);
    TestEqual(TEXT("Delegate fires on Walk→Run"), FireCount, 2);
    TestEqual(TEXT("OldState == MS_Walk"), LastOld, EMovementState::MS_Walk);
    TestEqual(TEXT("NewState == MS_Run"),  LastNew, EMovementState::MS_Run);

    // Act 4 — Run → Crouch（测试跨态广播）
    Character->SetMovementState(EMovementState::MS_Crouch);
    TestEqual(TEXT("Delegate fires on Run→Crouch"), FireCount, 3);

    // Act 5 — Crouch → Cover
    Character->SetMovementState(EMovementState::MS_Cover);
    TestEqual(TEXT("Delegate fires on Crouch→Cover"), FireCount, 4);

    // Act 6 — Cover → Idle
    Character->SetMovementState(EMovementState::MS_Idle);
    TestEqual(TEXT("Delegate fires on Cover→Idle"), FireCount, 5);

    World->DestroyActor(Character);
    return true;
}

// ===========================================================================
// AC-10: Crouch Toggle 防抖（0.15 s 内重复调用无效）
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FStateMachine_AC10_CrouchDebounce,
    "ObserverProtocol.InputCamera.StateMachine.AC10_CrouchDebounce",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)

bool FStateMachine_AC10_CrouchDebounce::RunTest(const FString& Parameters)
{
    // Arrange
    UWorld* World = nullptr;
    AObserverPlayerCharacter* Character =
        SMTestHelpers::SpawnCharacterInTestWorld(World, this);
    if (!Character) { return false; }

    // 使用默认防抖时间 0.15 s
    // 注意: GetWorld()->GetTimeSeconds() 在自动化测试中为 0，
    // 因此第一次 Toggle 时 LastCrouchToggleTime = 0，Now = 0，
    // (0 - 0) = 0 < 0.15 → 理论上第一次也会被防抖！
    // 解决方案：将 LastCrouchToggleTime 初始化为 -DebounceDelay 以确保首次 Toggle 有效。
    // 测试此场景：在同一帧连续调用两次 OnCrouchToggle，第二次应被防抖拦截。

    Character->SetMovementState(EMovementState::MS_Walk);

    // Act 1 — 第一次 Toggle（应成功）
    Character->OnCrouchToggle();
    ASSERT_STATE(Character, MS_Crouch);

    // Act 2 — 立即再次 Toggle（防抖时间未过，应被忽略）
    Character->OnCrouchToggle();
    // 状态不变，仍为 Crouch
    ASSERT_STATE(Character, MS_Crouch);

    World->DestroyActor(Character);
    return true;
}

// ===========================================================================
// AC-10 补充: 防抖时间过后 Toggle 可以再次生效
// （通过直接操控 LastCrouchToggleTime 来模拟时间流逝）
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FStateMachine_AC10_CrouchDebounce_AfterDelay,
    "ObserverProtocol.InputCamera.StateMachine.AC10_CrouchDebounce_AfterDelay",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)

bool FStateMachine_AC10_CrouchDebounce_AfterDelay::RunTest(const FString& Parameters)
{
    // Arrange
    UWorld* World = nullptr;
    AObserverPlayerCharacter* Character =
        SMTestHelpers::SpawnCharacterInTestWorld(World, this);
    if (!Character) { return false; }

    Character->MovementConfig->CrouchDebounceDelay = 0.15f;
    Character->SetMovementState(EMovementState::MS_Walk);

    // Act 1 — 第一次 Toggle 成功
    Character->OnCrouchToggle();
    ASSERT_STATE(Character, MS_Crouch);

    // 模拟 0.2 s 流逝：将 LastCrouchToggleTime 设为足够早的时间
    // 通过 ForTest setter 暴露内部时间字段
    Character->SetLastCrouchToggleTime_ForTest(
        (World ? World->GetTimeSeconds() : 0.0f) - 0.2f);

    // Act 2 — 防抖时间已过，Toggle 应成功
    Character->ProcessMovementInput(1.0f, 0.0f); // 有输入 → 退出 Crouch 回 Walk
    Character->OnCrouchToggle();
    ASSERT_STATE(Character, MS_Walk);

    World->DestroyActor(Character);
    return true;
}

#undef ASSERT_STATE
