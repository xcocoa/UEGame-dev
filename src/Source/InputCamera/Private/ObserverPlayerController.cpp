// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-018 — 5 态移动状态机（填充 S-017 骨架回调）
//        S-020 — Cover 附着 + Dodge 系统（填充 Dodge / LookBehind 回调）
//        S-021 — S01 接口输出（BeginPlay 绑定 S08 UI 状态委托）
// File:  InputCamera/Private/ObserverPlayerController.cpp
//
// 变更摘要:
//   · HandleMoveForward / HandleMoveRight → Character->ProcessMovementInput()
//   · HandleSprintPressed / Released     → Character->OnSprintPressed/Released()
//   · HandleCrouchPressed                → Character->OnCrouchToggle()
//   · HandleCoverAttachPressed           → Character->RequestCoverAttach()
//   · HandleCoverAttachReleased          → Character->ExitCover()
//   · HandleCameraYaw / Pitch            → AddYawInput / AddPitchInput（含灵敏度）
//   · 其他回调（Dodge/LookBehind/Interact）保留骨架，待后续 Story 实现

#include "ObserverPlayerController.h"
#include "ObserverPlayerCharacter.h"
#include "InputCameraConfig.h"
#include "Components/InputComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogObserverController, Log, All);

// ---------------------------------------------------------------------------
// 构造函数
// ---------------------------------------------------------------------------

AObserverPlayerController::AObserverPlayerController()
{
    // 默认配置：关闭鼠标光标（游戏视角模式）
    bShowMouseCursor   = false;
    bEnableClickEvents = false;
    bEnableTouchEvents = true;  // 移动端需要触摸输入

    UE_LOG(LogObserverController, Log,
        TEXT("AObserverPlayerController: 构造完成"));
}

// ---------------------------------------------------------------------------
// BeginPlay
// ---------------------------------------------------------------------------

void AObserverPlayerController::BeginPlay()
{
    Super::BeginPlay();

    // [S-021] 将 OnUIStateChanged 委托绑定到 S08 UI 子系统
    // S08 的 UObserverUISubsystem 在 GameInstance 中注册；若子系统尚未实现（S-008 未完成），
    // 此处安全降级：仅记录警告，不崩溃。
    // 绑定方式: UISubsystem->OnScreenStateChanged.AddUObject(this, &AObserverPlayerController::HandleScreenStateChanged)
    // HandleScreenStateChanged 将调用 GetObserverCharacter()->OnUIStateChanged(bIsOpen)
    //
    // TODO [S-008]: 取消注释以下代码块，并包含 ObserverUISubsystem.h
    //
    // if (UGameInstance* GI = GetGameInstance())
    // {
    //     if (UObserverUISubsystem* UISub = GI->GetSubsystem<UObserverUISubsystem>())
    //     {
    //         UISub->OnScreenStateChanged.AddUObject(
    //             this, &AObserverPlayerController::HandleScreenStateChanged);
    //         UE_LOG(LogObserverController, Log,
    //             TEXT("BeginPlay — OnScreenStateChanged 委托已绑定至 UISubsystem"));
    //     }
    //     else
    //     {
    //         UE_LOG(LogObserverController, Warning,
    //             TEXT("BeginPlay — UObserverUISubsystem 不可用，UI 输入阻断绑定跳过 (S-008 未实现)"));
    //     }
    // }

    UE_LOG(LogObserverController, Log,
        TEXT("AObserverPlayerController::BeginPlay — 输入控制器就绪"));
}

// ---------------------------------------------------------------------------
// PlayerTick
// ---------------------------------------------------------------------------

void AObserverPlayerController::PlayerTick(float DeltaTime)
{
    Super::PlayerTick(DeltaTime);
    // 视角旋转由 DefaultVirtualJoysticks（右摇杆）通过 Gamepad_RightX/Y 轴映射处理
}

// ---------------------------------------------------------------------------
// SetupInputComponent
// 绑定所有 Axis 和 Action 输入
// 对应 DefaultInput.ini 中的 AxisMappings 和 ActionMappings
// ---------------------------------------------------------------------------

void AObserverPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    check(InputComponent);

    // ------------------------------------------------------------------
    // Axis Bindings — 每帧持续触发
    // ------------------------------------------------------------------

    InputComponent->BindAxis(TEXT("MoveForward"),
        this, &AObserverPlayerController::HandleMoveForward);

    InputComponent->BindAxis(TEXT("MoveRight"),
        this, &AObserverPlayerController::HandleMoveRight);

    InputComponent->BindAxis(TEXT("CameraYaw"),
        this, &AObserverPlayerController::HandleCameraYaw);

    InputComponent->BindAxis(TEXT("CameraPitch"),
        this, &AObserverPlayerController::HandleCameraPitch);

    UE_LOG(LogObserverController, Log,
        TEXT("SetupInputComponent — Axis 绑定完成: MoveForward / MoveRight / CameraYaw / CameraPitch"));

    // ------------------------------------------------------------------
    // Action Bindings — Pressed / Released
    // ------------------------------------------------------------------

    InputComponent->BindAction(TEXT("Sprint"), IE_Pressed,
        this, &AObserverPlayerController::HandleSprintPressed);
    InputComponent->BindAction(TEXT("Sprint"), IE_Released,
        this, &AObserverPlayerController::HandleSprintReleased);

    // Crouch Toggle：仅 Pressed，切换逻辑在 Character 侧处理
    InputComponent->BindAction(TEXT("Crouch"), IE_Pressed,
        this, &AObserverPlayerController::HandleCrouchPressed);

    // CoverAttach：Pressed 进入，Released 退出
    InputComponent->BindAction(TEXT("CoverAttach"), IE_Pressed,
        this, &AObserverPlayerController::HandleCoverAttachPressed);
    InputComponent->BindAction(TEXT("CoverAttach"), IE_Released,
        this, &AObserverPlayerController::HandleCoverAttachReleased);

    InputComponent->BindAction(TEXT("Dodge"), IE_Pressed,
        this, &AObserverPlayerController::HandleDodgePressed);

    InputComponent->BindAction(TEXT("LookBehind"), IE_Pressed,
        this, &AObserverPlayerController::HandleLookBehindPressed);
    InputComponent->BindAction(TEXT("LookBehind"), IE_Released,
        this, &AObserverPlayerController::HandleLookBehindReleased);

    InputComponent->BindAction(TEXT("Interact"), IE_Pressed,
        this, &AObserverPlayerController::HandleInteractPressed);

    UE_LOG(LogObserverController, Log,
        TEXT("SetupInputComponent — Action 绑定完成: Sprint / Crouch / CoverAttach / Dodge / LookBehind / Interact"));
}

// ---------------------------------------------------------------------------
// 辅助函数
// ---------------------------------------------------------------------------

AObserverPlayerCharacter* AObserverPlayerController::GetObserverCharacter() const
{
    return Cast<AObserverPlayerCharacter>(GetPawn());
}

// ---------------------------------------------------------------------------
// Axis 回调实现
// ---------------------------------------------------------------------------

void AObserverPlayerController::HandleMoveForward(float Value)
{
    AObserverPlayerCharacter* Character = GetObserverCharacter();
    if (!Character)
    {
        return;
    }

    // 获取当前帧右向缓存值（需通过 Character 读取；此处以本地变量暂存 Forward）
    // ProcessMovementInput 要求同时传入 Forward + Right；
    // 由于 UE Axis 回调逐轴触发，此处采用"最后写入"策略：
    //   HandleMoveForward 先写，HandleMoveRight 后写并触发最终传入。
    // 为避免漏帧，两个方向都完整调用 ProcessMovementInput。
    // 实际向量叠加由 AddMovementInput 内部累加处理，不会重复施加。
    Character->ProcessMovementInput(Value, Character->CachedRightValue);

    UE_LOG(LogObserverController, VeryVerbose,
        TEXT("HandleMoveForward: Value=%.3f"), Value);
}

void AObserverPlayerController::HandleMoveRight(float Value)
{
    AObserverPlayerCharacter* Character = GetObserverCharacter();
    if (!Character)
    {
        return;
    }

    Character->ProcessMovementInput(Character->CachedForwardValue, Value);

    UE_LOG(LogObserverController, VeryVerbose,
        TEXT("HandleMoveRight: Value=%.3f"), Value);
}

void AObserverPlayerController::HandleCameraYaw(float Value)
{
    if (FMath::Abs(Value) < KINDA_SMALL_NUMBER)
    {
        return;
    }

    // 摇杆/触摸虚拟摇杆灵敏度（值范围 [-1,1]，乘以系数得到合理的旋转速度）
    const float GamepadSensitivity = 2.5f;
    AddYawInput(Value * GamepadSensitivity);
}

void AObserverPlayerController::HandleCameraPitch(float Value)
{
    if (FMath::Abs(Value) < KINDA_SMALL_NUMBER)
    {
        return;
    }

    const float GamepadSensitivity = 2.5f;
    AddPitchInput(Value * GamepadSensitivity);
}

// ---------------------------------------------------------------------------
// Action 回调实现
// ---------------------------------------------------------------------------

void AObserverPlayerController::HandleSprintPressed()
{
    AObserverPlayerCharacter* Character = GetObserverCharacter();
    if (Character)
    {
        Character->OnSprintPressed();
    }

    UE_LOG(LogObserverController, Log,
        TEXT("HandleSprintPressed — 冲刺键按下"));
}

void AObserverPlayerController::HandleSprintReleased()
{
    AObserverPlayerCharacter* Character = GetObserverCharacter();
    if (Character)
    {
        Character->OnSprintReleased();
    }

    UE_LOG(LogObserverController, Log,
        TEXT("HandleSprintReleased — 冲刺键松开"));
}

void AObserverPlayerController::HandleCrouchPressed()
{
    AObserverPlayerCharacter* Character = GetObserverCharacter();
    if (Character)
    {
        Character->OnCrouchToggle();
    }

    UE_LOG(LogObserverController, Log,
        TEXT("HandleCrouchPressed — 蹲伏 Toggle"));
}

void AObserverPlayerController::HandleCoverAttachPressed()
{
    AObserverPlayerCharacter* Character = GetObserverCharacter();
    if (Character)
    {
        Character->RequestCoverAttach();
    }

    UE_LOG(LogObserverController, Log,
        TEXT("HandleCoverAttachPressed — 贴墙键按下"));
}

void AObserverPlayerController::HandleCoverAttachReleased()
{
    AObserverPlayerCharacter* Character = GetObserverCharacter();
    if (Character)
    {
        Character->ExitCover();
    }

    UE_LOG(LogObserverController, Log,
        TEXT("HandleCoverAttachReleased — 贴墙键松开"));
}

void AObserverPlayerController::HandleDodgePressed()
{
    AObserverPlayerCharacter* Character = GetObserverCharacter();
    if (Character)
    {
        Character->RequestDodge();
    }

    UE_LOG(LogObserverController, Log,
        TEXT("HandleDodgePressed — 闪躲键按下"));
}

void AObserverPlayerController::HandleLookBehindPressed()
{
    AObserverPlayerCharacter* Character = GetObserverCharacter();
    if (Character)
    {
        Character->OnLookBehindPressed();
    }

    UE_LOG(LogObserverController, Log,
        TEXT("HandleLookBehindPressed — 回头看键按下"));
}

void AObserverPlayerController::HandleLookBehindReleased()
{
    AObserverPlayerCharacter* Character = GetObserverCharacter();
    if (Character)
    {
        Character->OnLookBehindReleased();
    }

    UE_LOG(LogObserverController, Log,
        TEXT("HandleLookBehindReleased — 回头看键松开"));
}

void AObserverPlayerController::HandleInteractPressed()
{
    // TODO [S-019]: 向角色前方发射射线（LineTraceSingleByChannel），
    //   检测实现 IInteractable 接口的 Actor 并调用 Execute_Interact()
    UE_LOG(LogObserverController, Log,
        TEXT("HandleInteractPressed — 交互键按下（待 S-019 实现）"));
}
