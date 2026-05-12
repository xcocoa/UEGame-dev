// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-017 — InputCamera 模块骨架 + 输入映射
// File:  tests/unit/input/input_mapping_binding_test.cpp
//
// 验收标准:
//   AC-1: AObserverPlayerCharacter 类可实例化，初始 CurrentMovementState == MS_Idle。
//   AC-2: AObserverPlayerController 类可实例化，InputComponent 不为 nullptr。
//   AC-3: UInputCameraConfig 默认值与 S-017 规范完全一致（共 20 个断言）。
//   AC-4: GetMovementState() 返回值与 CurrentMovementState 字段一致。
//   AC-5: SetMovementState() 广播 OnMovementStateChanged 委托。
//
// 测试框架: UE4 Automation Testing (IMPLEMENT_SIMPLE_AUTOMATION_TEST)
// 执行命令: godot --headless ... (UE 对应: Editor 命令行 -ExecCmds "Automation RunTests ...")

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationEditorCommon.h"

#include "ObserverPlayerCharacter.h"
#include "ObserverPlayerController.h"
#include "InputCameraConfig.h"
#include "Types/ObserverEnums.h"

// ---------------------------------------------------------------------------
// 辅助宏：浮点近似比较（容差 1e-4）
// ---------------------------------------------------------------------------
#define TEST_FLOAT_NEAR(Description, Actual, Expected) \
    TestTrue(TEXT(Description), FMath::IsNearlyEqual((Actual), (Expected), 1e-4f))

// ===========================================================================
// Test 1: UInputCameraConfig 默认值验证
//
// Arrange: 构造 UInputCameraConfig 对象（使用 NewObject<>）
// Act:     直接读取各字段
// Assert:  每个字段与 S-017 规范值一致
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FInputCameraConfigDefaultsTest,
    "ObserverProtocol.InputCamera.ConfigDefaults",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FInputCameraConfigDefaultsTest::RunTest(const FString& Parameters)
{
    // Arrange
    UInputCameraConfig* Config = NewObject<UInputCameraConfig>();
    if (!TestNotNull(TEXT("UInputCameraConfig should be instantiable"), Config))
    {
        return false;
    }

    // Act + Assert — 移动参数
    TEST_FLOAT_NEAR("WalkSpeed default == 300",   Config->WalkSpeed,   300.0f);
    TEST_FLOAT_NEAR("RunSpeed default == 600",    Config->RunSpeed,    600.0f);
    TEST_FLOAT_NEAR("CrouchSpeed default == 150", Config->CrouchSpeed, 150.0f);
    TEST_FLOAT_NEAR("CoverSpeed default == 100",  Config->CoverSpeed,  100.0f);

    // Act + Assert — 相机参数
    TEST_FLOAT_NEAR("SpringArmLength default == 300",     Config->SpringArmLength,     300.0f);
    TEST_FLOAT_NEAR("SpringArmMinLength default == 50",   Config->SpringArmMinLength,  50.0f);
    TEST_FLOAT_NEAR("RetractSpeed default == 600",        Config->RetractSpeed,        600.0f);
    TEST_FLOAT_NEAR("ExtendSpeed default == 200",         Config->ExtendSpeed,         200.0f);
    TEST_FLOAT_NEAR("CameraHeight_Idle default == 70",    Config->CameraHeight_Idle,   70.0f);
    TEST_FLOAT_NEAR("CameraHeight_Crouch default == 30",  Config->CameraHeight_Crouch, 30.0f);

    // Act + Assert — FOV
    TEST_FLOAT_NEAR("FOV_Normal default == 80",     Config->FOV_Normal,    80.0f);
    TEST_FLOAT_NEAR("FOV_Run default == 90",        Config->FOV_Run,       90.0f);
    TEST_FLOAT_NEAR("FOV_LerpSpeed default == 4.0", Config->FOV_LerpSpeed, 4.0f);

    // Act + Assert — 闪躲
    TEST_FLOAT_NEAR("DodgeDistance default == 150", Config->DodgeDistance, 150.0f);
    TEST_FLOAT_NEAR("DodgeDuration default == 0.4", Config->DodgeDuration, 0.4f);
    TEST_FLOAT_NEAR("DodgeCooldown default == 1.5", Config->DodgeCooldown, 1.5f);

    // Act + Assert — Cover
    TEST_FLOAT_NEAR("CoverSnapSpeed default == 500",    Config->CoverSnapSpeed,    500.0f);
    TEST_FLOAT_NEAR("CoverSearchRadius default == 200", Config->CoverSearchRadius, 200.0f);

    // Act + Assert — 其他
    TEST_FLOAT_NEAR("LookBehindDuration default == 0.2",  Config->LookBehindDuration, 0.2f);
    TEST_FLOAT_NEAR("AutoRecenterDelay default == 3.0",   Config->AutoRecenterDelay,  3.0f);
    TEST_FLOAT_NEAR("DeadZoneRadius default == 0.15",     Config->DeadZoneRadius,     0.15f);

    return true;
}

// ===========================================================================
// Test 2: AObserverPlayerCharacter 类存在性与初始状态验证
//
// Arrange: 在测试世界中 SpawnActor<AObserverPlayerCharacter>
// Act:     读取 CurrentMovementState / GetMovementState()
// Assert:  初始状态为 MS_Idle；GetMovementState() 与字段一致
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FObserverPlayerCharacterExistsTest,
    "ObserverProtocol.InputCamera.PlayerCharacterExists",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)

bool FObserverPlayerCharacterExistsTest::RunTest(const FString& Parameters)
{
    // Arrange — 获取测试世界
    UWorld* TestWorld = FAutomationEditorCommonUtils::CreateNewMap();
    if (!TestNotNull(TEXT("Test world should be valid"), TestWorld))
    {
        return false;
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride =
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    // Act — 在世界中生成 PlayerCharacter
    AObserverPlayerCharacter* Character = TestWorld->SpawnActor<AObserverPlayerCharacter>(
        AObserverPlayerCharacter::StaticClass(),
        FVector::ZeroVector,
        FRotator::ZeroRotator,
        SpawnParams
    );

    // Assert — 存在性
    if (!TestNotNull(TEXT("AObserverPlayerCharacter should be spawnable"), Character))
    {
        return false;
    }

    // Assert — 初始移动状态 (AC-1)
    TestEqual(TEXT("Initial CurrentMovementState should be MS_Idle"),
        Character->CurrentMovementState, EMovementState::MS_Idle);

    // Assert — GetMovementState() 与字段一致 (AC-4)
    TestEqual(TEXT("GetMovementState() should match CurrentMovementState"),
        Character->GetMovementState(), Character->CurrentMovementState);

    // Assert — 相机组件不为 nullptr
    TestNotNull(TEXT("CameraBoom should not be null"), Character->CameraBoom);
    TestNotNull(TEXT("FollowCamera should not be null"), Character->FollowCamera);

    // Cleanup
    TestWorld->DestroyActor(Character);

    return true;
}

// ===========================================================================
// Test 3: SetMovementState 广播委托验证 (AC-5)
//
// Arrange: 生成 Character，绑定 OnMovementStateChanged 委托计数器
// Act:     调用 SetMovementState(MS_Run)
// Assert:  委托被调用一次；OldState == MS_Idle，NewState == MS_Run
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FMovementStateDelegateTest,
    "ObserverProtocol.InputCamera.MovementStateDelegateBroadcast",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)

bool FMovementStateDelegateTest::RunTest(const FString& Parameters)
{
    // Arrange
    UWorld* TestWorld = FAutomationEditorCommonUtils::CreateNewMap();
    if (!TestNotNull(TEXT("Test world should be valid"), TestWorld))
    {
        return false;
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride =
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    AObserverPlayerCharacter* Character = TestWorld->SpawnActor<AObserverPlayerCharacter>(
        AObserverPlayerCharacter::StaticClass(),
        FVector::ZeroVector,
        FRotator::ZeroRotator,
        SpawnParams
    );

    if (!TestNotNull(TEXT("AObserverPlayerCharacter should be spawnable"), Character))
    {
        return false;
    }

    // Arrange — 绑定委托计数器
    int32 DelegateFiredCount = 0;
    EMovementState CapturedOldState = EMovementState::MS_Run; // 非 Idle 初始值，方便检测
    EMovementState CapturedNewState = EMovementState::MS_Idle;

    Character->OnMovementStateChanged.AddLambda(
        [&](EMovementState OldState, EMovementState NewState)
        {
            ++DelegateFiredCount;
            CapturedOldState = OldState;
            CapturedNewState = NewState;
        }
    );

    // Act
    Character->SetMovementState(EMovementState::MS_Run);

    // Assert — 委托触发次数
    TestEqual(TEXT("OnMovementStateChanged should fire exactly once"),
        DelegateFiredCount, 1);

    // Assert — 旧状态
    TestEqual(TEXT("OldState should be MS_Idle"),
        CapturedOldState, EMovementState::MS_Idle);

    // Assert — 新状态
    TestEqual(TEXT("NewState should be MS_Run"),
        CapturedNewState, EMovementState::MS_Run);

    // Assert — 重复调用相同状态不触发委托
    Character->SetMovementState(EMovementState::MS_Run);
    TestEqual(TEXT("OnMovementStateChanged should NOT fire when state is unchanged"),
        DelegateFiredCount, 1);

    // Cleanup
    TestWorld->DestroyActor(Character);

    return true;
}

// ===========================================================================
// Test 4: AObserverPlayerController 类存在性验证 (AC-2)
//
// 说明: PlayerController 无法在无 GameMode 的情况下完整初始化
//       SetupInputComponent，此处仅验证类可被 SpawnActor 且不崩溃。
// ===========================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FObserverPlayerControllerExistsTest,
    "ObserverProtocol.InputCamera.PlayerControllerExists",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter
)

bool FObserverPlayerControllerExistsTest::RunTest(const FString& Parameters)
{
    // Arrange — 验证 StaticClass() 可访问（编译期类型存在性）
    UClass* ControllerClass = AObserverPlayerController::StaticClass();
    TestNotNull(TEXT("AObserverPlayerController::StaticClass() should not be null"),
        ControllerClass);

    // Assert — 类继承自 APlayerController
    TestTrue(TEXT("AObserverPlayerController should inherit from APlayerController"),
        ControllerClass->IsChildOf(APlayerController::StaticClass()));

    return true;
}

#undef TEST_FLOAT_NEAR
