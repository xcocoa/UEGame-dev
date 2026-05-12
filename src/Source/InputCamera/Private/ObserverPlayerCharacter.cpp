// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-018 — 5 态移动状态机
//        S-019 — SpringArm 相机系统和 FOV 动态
//        S-020 — Cover 附着 + Dodge 系统
//        S-021 — S01 接口输出 (PlayerPosition + MovementState + UI 输入阻断)
// File:  InputCamera/Private/ObserverPlayerCharacter.cpp
//
// 实现说明:
//   · EvaluateMovementState() 在每帧 Tick 中调用，是状态转换的唯一决策点
//   · SetMovementState() 负责广播委托与调用 ApplyMovementStatePhysics()
//   · ProcessMovementInput() 同时施加移动向量 + 缓存轴值供状态机判断
//   · RequestCoverAttach() / ExitCover() 是 Cover 状态的唯一入口/出口
//   · [S-019] UpdateSpringArmLength / UpdateCameraHeight / UpdateFOV / UpdateLookBehind
//     每帧在 Tick 中依次调用，驱动相机动态
//   · [S-020] Cover 过渡 Lerp 0.3s；Dodge LaunchCharacter 冲量，冷却 1.5s
//
// 转换规则 (GDD §3.2):
//   IDLE  → WALK  : HasDirectionalInput()
//   WALK  → IDLE  : !HasDirectionalInput() && IdleInputTimer >= IdleInputDelay
//   WALK  → RUN   : bSprintHeld && HasDirectionalInput()
//   RUN   → WALK  : !bSprintHeld
//   WALK ↔ CROUCH : OnCrouchToggle()，带 CrouchDebounceDelay 防抖
//   CROUCH+Sprint  : 忽略
//   COVER +Sprint  : 忽略
//   RUN   +Cover   : 忽略 [AC-2]
//   RUN   +Dodge   : 忽略 [AC-11]
//   COVER +Dodge   : ExitCover + 不闪躲 [AC-11]

#include "ObserverPlayerCharacter.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "InputCameraConfig.h"
#include "Kismet/KismetSystemLibrary.h"

DEFINE_LOG_CATEGORY_STATIC(LogObserverCharacter, Log, All);

// 胸部骨骼插槽名称常量定义
const FName AObserverPlayerCharacter::ChestSocketName = TEXT("chest");

// ---------------------------------------------------------------------------
// 构造函数
// ---------------------------------------------------------------------------

AObserverPlayerCharacter::AObserverPlayerCharacter()
{
    PrimaryActorTick.bCanEverTick = true;

    // 初始移动状态
    CurrentMovementState = EMovementState::MS_Idle;

    // 状态机标志位初始化
    bSprintHeld           = false;
    bCrouchToggled        = false;
    // 初始化为 -1 s，确保游戏开始时第一次 Crouch Toggle 不被防抖拦截
    LastCrouchToggleTime  = -1.0f;
    IdleInputTimer        = 0.0f;
    CachedForwardValue    = 0.0f;
    CachedRightValue      = 0.0f;

    // S-019: LookBehind 初始化
    bLookBehindActive     = false;
    LookBehindAlpha       = 0.0f;

    // S-020: Cover 初始化
    bHasCandidateCoverPoint  = false;
    bCoverTransitionActive   = false;
    CoverSnapTarget          = FVector::ZeroVector;
    CoverNormal              = FVector::ForwardVector;
    CoverTransitionAlpha     = 0.0f;
    CoverTransitionStartPos  = FVector::ZeroVector;

    // S-020: Dodge 初始化
    bDodgeActive             = false;
    DodgeCooldownRemaining   = 0.0f;
    DodgeActiveTimer         = 0.0f;

    // Config 引用（由 GameMode / BP 子类在 BeginPlay 前赋值）
    MovementConfig = nullptr;

    // ------------------------------------------------------------------
    // 胶囊体 — 默认尺寸（UInputCameraConfig 运行时可覆盖）
    // ------------------------------------------------------------------
    GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);

    // ------------------------------------------------------------------
    // 角色移动组件基础设置
    //   · bOrientRotationToMovement: 角色朝移动方向旋转
    //   · bUseControllerDesiredRotation: 关闭，防止与 SpringArm 旋转冲突
    // ------------------------------------------------------------------
    bUseControllerRotationPitch = false;
    bUseControllerRotationYaw   = false;
    bUseControllerRotationRoll  = false;

    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        MoveComp->bOrientRotationToMovement = true;
        MoveComp->RotationRate              = FRotator(0.0f, 540.0f, 0.0f);
        MoveComp->JumpZVelocity             = 600.0f;
        MoveComp->AirControl                = 0.2f;
        // 速度将在 BeginPlay 从 MovementConfig 注入；此处保持引擎默认
    }

    // ------------------------------------------------------------------
    // SpringArm（弹簧臂）
    //   S-019: 初始 ArmLength = Stand 基准值 300 cm
    //          SocketOffset Y=40 (右肩偏移), Z=80 (站立高度)
    //          bDoCollisionTest = true（引擎默认即 true，此处显式设置保证语义清晰）
    // ------------------------------------------------------------------
    CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
    CameraBoom->SetupAttachment(RootComponent);
    CameraBoom->TargetArmLength          = 300.0f;   // Stand 基准值；BeginPlay 从 Config 覆盖
    CameraBoom->bUsePawnControlRotation  = true;
    CameraBoom->bEnableCameraLag         = false;
    CameraBoom->bEnableCameraRotationLag = false;
    CameraBoom->SocketOffset             = FVector(0.0f, 40.0f, 80.0f); // Y=右肩, Z=站立高度
    CameraBoom->bDoCollisionTest         = true;

    // ------------------------------------------------------------------
    // FollowCamera（跟随相机）
    // ------------------------------------------------------------------
    FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
    FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
    FollowCamera->bUsePawnControlRotation = false;
    FollowCamera->FieldOfView             = 80.0f;

    UE_LOG(LogObserverCharacter, Log,
        TEXT("AObserverPlayerCharacter: 构造完成 — CameraBoom ArmLength=%.0f, FOV=%.0f"),
        CameraBoom->TargetArmLength, FollowCamera->FieldOfView);
}

// ---------------------------------------------------------------------------
// BeginPlay
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::BeginPlay()
{
    Super::BeginPlay();

    // 从 MovementConfig DataAsset 读取速度并应用到 CharacterMovement
    if (MovementConfig)
    {
        // 初始状态为 Idle，MaxWalkSpeed 先按 Walk 值设置（引擎需要一个非零值）
        if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
        {
            MoveComp->MaxWalkSpeed         = MovementConfig->WalkSpeed;
            MoveComp->MaxWalkSpeedCrouched = MovementConfig->CrouchSpeed;
        }

        // S-019: 相机弹簧臂参数 — 使用分状态字段（Stand 初始值）
        CameraBoom->TargetArmLength  = MovementConfig->SpringArmLength_Stand;
        CameraBoom->SocketOffset.Y   = MovementConfig->CameraShoulderOffsetY;
        CameraBoom->SocketOffset.Z   = MovementConfig->CameraHeight_Idle;
        FollowCamera->FieldOfView    = MovementConfig->FOV_Normal;

        UE_LOG(LogObserverCharacter, Log,
            TEXT("AObserverPlayerCharacter::BeginPlay — Config 注入完成: "
                 "WalkSpeed=%.0f RunSpeed=%.0f CrouchSpeed=%.0f CoverSpeed=%.0f "
                 "ArmLength_Stand=%.0f ShoulderY=%.0f FOV=%.0f "
                 "DodgeDist=%.0f DodgeDur=%.2f DodgeCooldown=%.1f "
                 "CoverTransitionDuration=%.2f"),
            MovementConfig->WalkSpeed, MovementConfig->RunSpeed,
            MovementConfig->CrouchSpeed, MovementConfig->CoverSpeed,
            MovementConfig->SpringArmLength_Stand,
            MovementConfig->CameraShoulderOffsetY,
            MovementConfig->FOV_Normal,
            MovementConfig->DodgeDistance, MovementConfig->DodgeDuration,
            MovementConfig->DodgeCooldown,
            MovementConfig->CoverTransitionDuration);
    }
    else
    {
        UE_LOG(LogObserverCharacter, Warning,
            TEXT("AObserverPlayerCharacter::BeginPlay — MovementConfig 为 nullptr，"
                 "使用引擎默认速度。请在 GameMode 或 BP 子类中赋值。"));
    }

    UE_LOG(LogObserverCharacter, Log,
        TEXT("AObserverPlayerCharacter::BeginPlay — 初始 MovementState: MS_Idle"));
}

// ---------------------------------------------------------------------------
// Tick — 每帧调用状态机评估 + S-019 相机更新 + S-020 Cover/Dodge 更新
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    // S-020: Cover 候选点每帧扫描（非 Cover 状态才扫描）
    if (CurrentMovementState != EMovementState::MS_Cover)
    {
        UpdateCoverCandidate();
    }

    // S-020: Cover 过渡 Lerp（过渡期间跳过状态机）
    if (bCoverTransitionActive)
    {
        UpdateCoverTransition(DeltaTime);
        // 过渡期间跳过移动状态机评估（输入已锁定）
    }
    else
    {
        // 移动状态机（S-018）
        EvaluateMovementState(DeltaTime);
    }

    // S-020: Dodge 冷却 + 活跃计时更新（每帧，与状态无关）
    UpdateDodge(DeltaTime);

    // S-019: 相机系统更新（依赖 CurrentMovementState，必须在 EvaluateMovementState 之后）
    UpdateSpringArmLength(DeltaTime);
    UpdateCameraHeight(DeltaTime);
    UpdateFOV(DeltaTime);
    UpdateLookBehind(DeltaTime);
}

// ===========================================================================
// 状态机核心
// ===========================================================================

// ---------------------------------------------------------------------------
// EvaluateMovementState — 每帧一次，根据输入与标志位决定下一状态
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::EvaluateMovementState(float DeltaTime)
{
    // [S-021] UI 打开时阻断所有输入评估（AC-6/AC-7: 状态值保持，不归零）
    if (bUIInputBlocked)
    {
        return;
    }

    // Cover 状态由 RequestCoverAttach() / ExitCover() 独占管理，Tick 不干预
    if (CurrentMovementState == EMovementState::MS_Cover)
    {
        return;
    }

    const bool bHasInput = HasDirectionalInput();

    switch (CurrentMovementState)
    {
    // ------------------------------------------------------------------
    // MS_Idle
    // ------------------------------------------------------------------
    case EMovementState::MS_Idle:
        IdleInputTimer = 0.0f; // 在 Idle 时重置计时器，保持干净
        if (bHasInput)
        {
            if (bSprintHeld)
            {
                SetMovementState(EMovementState::MS_Run);
            }
            else
            {
                SetMovementState(EMovementState::MS_Walk);
            }
        }
        break;

    // ------------------------------------------------------------------
    // MS_Walk
    // ------------------------------------------------------------------
    case EMovementState::MS_Walk:
        if (!bHasInput)
        {
            // 输入归零，累积 IdleInputTimer
            IdleInputTimer += DeltaTime;

            // 从 Config 读取延迟阈值；Config 为 nullptr 时回退 0.1 s
            const float IdleDelay = MovementConfig ? MovementConfig->IdleInputDelay : 0.1f;
            if (IdleInputTimer >= IdleDelay)
            {
                IdleInputTimer = 0.0f;
                SetMovementState(EMovementState::MS_Idle);
            }
        }
        else
        {
            // 有输入，重置计时器
            IdleInputTimer = 0.0f;

            if (bSprintHeld)
            {
                SetMovementState(EMovementState::MS_Run);
            }
            // 否则继续 Walk，不做状态切换
        }
        break;

    // ------------------------------------------------------------------
    // MS_Run
    // ------------------------------------------------------------------
    case EMovementState::MS_Run:
        if (!bSprintHeld)
        {
            // Sprint 松开 → Walk 或 Idle（由下一帧的 Walk 逻辑接管）
            SetMovementState(EMovementState::MS_Walk);
        }
        else if (!bHasInput)
        {
            // 仍按着 Sprint 但方向输入归零 → 回到 Walk，下一帧再由 Walk→Idle 逻辑处理
            SetMovementState(EMovementState::MS_Walk);
        }
        break;

    // ------------------------------------------------------------------
    // MS_Crouch
    // ------------------------------------------------------------------
    case EMovementState::MS_Crouch:
        // Sprint + Crouch → 忽略，保持 Crouch（GDD §3.2）
        // 无其他 Tick 驱动的转换；Crouch 的进出由 OnCrouchToggle() 控制
        IdleInputTimer = 0.0f; // Crouch 状态不需要 IdleTimer
        break;

    default:
        break;
    }
}

// ---------------------------------------------------------------------------
// ApplyMovementStatePhysics — 根据当前状态更新 MaxWalkSpeed
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::ApplyMovementStatePhysics()
{
    UCharacterMovementComponent* MoveComp = GetCharacterMovement();
    if (!MoveComp)
    {
        return;
    }

    // 速度表：优先从 Config 读取，Config 为 nullptr 时使用 GDD §3.2 规定的基准值
    float TargetSpeed = 0.0f;

    switch (CurrentMovementState)
    {
    case EMovementState::MS_Idle:
        TargetSpeed = 0.0f;
        break;

    case EMovementState::MS_Walk:
        TargetSpeed = MovementConfig ? MovementConfig->WalkSpeed   : 220.0f;
        break;

    case EMovementState::MS_Run:
        TargetSpeed = MovementConfig ? MovementConfig->RunSpeed    : 480.0f;
        break;

    case EMovementState::MS_Crouch:
        TargetSpeed = MovementConfig ? MovementConfig->CrouchSpeed : 140.0f;
        break;

    case EMovementState::MS_Cover:
        TargetSpeed = MovementConfig ? MovementConfig->CoverSpeed  : 100.0f;
        break;

    default:
        TargetSpeed = 0.0f;
        break;
    }

    // MS_Idle 时不直接将 MaxWalkSpeed 归零（会禁止引擎内部的制动逻辑）；
    // 引擎会通过 BrakingDecelerationWalking 自然减速到停止。
    // 仅在非 Idle 状态时更新速度上限。
    if (CurrentMovementState != EMovementState::MS_Idle)
    {
        MoveComp->MaxWalkSpeed = TargetSpeed;
    }

    // Crouch 状态同步更新 MaxWalkSpeedCrouched（引擎蹲伏时读取此值）
    if (CurrentMovementState == EMovementState::MS_Crouch && MovementConfig)
    {
        MoveComp->MaxWalkSpeedCrouched = MovementConfig->CrouchSpeed;
    }

    UE_LOG(LogObserverCharacter, Verbose,
        TEXT("ApplyMovementStatePhysics — State=%d TargetSpeed=%.0f"),
        (int32)CurrentMovementState, TargetSpeed);
}

// ---------------------------------------------------------------------------
// HasDirectionalInput
// ---------------------------------------------------------------------------

bool AObserverPlayerCharacter::HasDirectionalInput() const
{
    // 死区判断：绝对值大于 DeadZoneRadius 才算有效输入
    const float DeadZone = (MovementConfig ? MovementConfig->DeadZoneRadius : 0.15f);
    return (FMath::Abs(CachedForwardValue) > DeadZone)
        || (FMath::Abs(CachedRightValue)   > DeadZone);
}

// ===========================================================================
// 状态机驱动接口（由 AObserverPlayerController 调用）
// ===========================================================================

// ---------------------------------------------------------------------------
// ProcessMovementInput
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::ProcessMovementInput(float ForwardValue, float RightValue)
{
    // [S-021] UI 打开时阻断所有移动输入（AC-6）
    if (bUIInputBlocked)
    {
        return;
    }

    // 缓存原始轴值（EvaluateMovementState 使用）
    CachedForwardValue = ForwardValue;
    CachedRightValue   = RightValue;

    // Cover 过渡中锁定输入 — 不施加移动向量
    if (bCoverTransitionActive)
    {
        return;
    }

    // Cover 状态：横向移动只沿 CoverNormal 切线方向 [AC-5]
    if (CurrentMovementState == EMovementState::MS_Cover)
    {
        if (Controller && HasDirectionalInput())
        {
            // 切线方向 = CoverNormal 叉乘世界 Up（即墙面水平切线）
            const FVector Tangent = FVector::CrossProduct(CoverNormal, FVector::UpVector).GetSafeNormal();
            // 只取右向轴输入驱动横移
            AddMovementInput(Tangent, RightValue);
        }
        return;
    }

    // 向角色施加移动向量（Controller 旋转方向空间）
    if (Controller)
    {
        const FRotator YawRotation(0.0f, Controller->GetControlRotation().Yaw, 0.0f);

        if (FMath::Abs(ForwardValue) > KINDA_SMALL_NUMBER)
        {
            const FVector ForwardDir = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
            AddMovementInput(ForwardDir, ForwardValue);
        }

        if (FMath::Abs(RightValue) > KINDA_SMALL_NUMBER)
        {
            const FVector RightDir = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
            AddMovementInput(RightDir, RightValue);
        }
    }
}

// ---------------------------------------------------------------------------
// OnSprintPressed
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::OnSprintPressed()
{
    // Cover 和 Crouch 状态下忽略 Sprint（GDD §3.2）
    if (CurrentMovementState == EMovementState::MS_Cover ||
        CurrentMovementState == EMovementState::MS_Crouch)
    {
        UE_LOG(LogObserverCharacter, Verbose,
            TEXT("OnSprintPressed — 当前状态 %d 忽略 Sprint"),
            (int32)CurrentMovementState);
        return;
    }

    bSprintHeld = true;

    // 立即尝试切换到 Run（若有输入）；无输入时等 EvaluateMovementState 在 Walk 阶段处理
    if (HasDirectionalInput() && CurrentMovementState != EMovementState::MS_Run)
    {
        SetMovementState(EMovementState::MS_Run);
    }

    UE_LOG(LogObserverCharacter, Log, TEXT("OnSprintPressed — bSprintHeld=true"));
}

// ---------------------------------------------------------------------------
// OnSprintReleased
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::OnSprintReleased()
{
    bSprintHeld = false;

    // RUN → WALK（EvaluateMovementState 下帧会接管 Walk→Idle 判断）
    if (CurrentMovementState == EMovementState::MS_Run)
    {
        SetMovementState(EMovementState::MS_Walk);
    }

    UE_LOG(LogObserverCharacter, Log, TEXT("OnSprintReleased — bSprintHeld=false"));
}

// ---------------------------------------------------------------------------
// OnCrouchToggle
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::OnCrouchToggle()
{
    // RUN 状态下不允许切换蹲伏（GDD §3.2：仅 WALK ↔ CROUCH）
    if (CurrentMovementState == EMovementState::MS_Run ||
        CurrentMovementState == EMovementState::MS_Cover)
    {
        UE_LOG(LogObserverCharacter, Verbose,
            TEXT("OnCrouchToggle — 当前状态 %d 忽略 Crouch Toggle"),
            (int32)CurrentMovementState);
        return;
    }

    // 防抖检查：距上次 Toggle 不足 CrouchDebounceDelay 时忽略
    const float Now         = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
    const float DebounceTime = MovementConfig ? MovementConfig->CrouchDebounceDelay : 0.15f;

    if ((Now - LastCrouchToggleTime) < DebounceTime)
    {
        UE_LOG(LogObserverCharacter, Verbose,
            TEXT("OnCrouchToggle — 防抖中 (%.3f / %.3f s)，忽略"),
            (Now - LastCrouchToggleTime), DebounceTime);
        return;
    }

    LastCrouchToggleTime = Now;

    if (CurrentMovementState == EMovementState::MS_Crouch)
    {
        // 退出蹲伏 → Walk 或 Idle
        bCrouchToggled = false;
        UnCrouch();
        SetMovementState(HasDirectionalInput() ? EMovementState::MS_Walk
                                               : EMovementState::MS_Idle);
        UE_LOG(LogObserverCharacter, Log, TEXT("OnCrouchToggle — Crouch → Walk/Idle"));
    }
    else
    {
        // 进入蹲伏（IDLE 或 WALK）
        bCrouchToggled = true;
        Crouch();
        SetMovementState(EMovementState::MS_Crouch);
        UE_LOG(LogObserverCharacter, Log, TEXT("OnCrouchToggle — %d → Crouch"),
            (int32)CurrentMovementState);
    }
}

// ===========================================================================
// S-020: Cover 系统实现
// ===========================================================================

// ---------------------------------------------------------------------------
// RequestCoverAttach [AC-1~AC-5]
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::RequestCoverAttach()
{
    // [AC-2] RUN 状态下忽略
    if (CurrentMovementState == EMovementState::MS_Run)
    {
        UE_LOG(LogObserverCharacter, Log,
            TEXT("RequestCoverAttach — RUN 状态忽略 [AC-2]"));
        return;
    }

    // [AC-3] 已在 Cover → ExitCover
    if (CurrentMovementState == EMovementState::MS_Cover)
    {
        ExitCover();
        return;
    }

    // Cover 过渡中忽略重复请求
    if (bCoverTransitionActive)
    {
        return;
    }

    // [AC-1] WALK 或 CROUCH + 存在候选点 → 开始过渡
    if (bHasCandidateCoverPoint)
    {
        BeginCoverTransition(CoverSnapTarget, CoverNormal);
        UE_LOG(LogObserverCharacter, Log,
            TEXT("RequestCoverAttach — 开始 Cover 过渡，目标=(%.0f,%.0f,%.0f) Normal=(%.2f,%.2f,%.2f)"),
            CoverSnapTarget.X, CoverSnapTarget.Y, CoverSnapTarget.Z,
            CoverNormal.X, CoverNormal.Y, CoverNormal.Z);
    }
    else
    {
        UE_LOG(LogObserverCharacter, Log,
            TEXT("RequestCoverAttach — 无候选掩体，忽略请求"));
    }
}

// ---------------------------------------------------------------------------
// ExitCover
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::ExitCover()
{
    if (CurrentMovementState != EMovementState::MS_Cover)
    {
        return;
    }

    SetMovementState(HasDirectionalInput() ? EMovementState::MS_Walk
                                           : EMovementState::MS_Idle);

    UE_LOG(LogObserverCharacter, Log, TEXT("ExitCover — 退出 Cover 状态"));
}

// ---------------------------------------------------------------------------
// UpdateCoverCandidate — Tick 中每帧轮询掩体候选点
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::UpdateCoverCandidate()
{
    const float SearchRadius = MovementConfig ? MovementConfig->CoverSearchRadius : 200.0f;
    const FVector Origin     = GetActorLocation();

    // 使用 SphereOverlapActors 扫描周围带 "CoverPoint" Tag 的 Actor
    TArray<AActor*> OverlappedActors;
    TArray<TEnumAsByte<EObjectTypeQuery>> ObjectTypes;
    ObjectTypes.Add(UEngineTypes::ConvertToObjectType(ECC_WorldStatic));
    ObjectTypes.Add(UEngineTypes::ConvertToObjectType(ECC_WorldDynamic));

    TArray<AActor*> ActorsToIgnore;
    ActorsToIgnore.Add(this);

    UKismetSystemLibrary::SphereOverlapActors(
        GetWorld(),
        Origin,
        SearchRadius,
        ObjectTypes,
        nullptr,        // Filter class — nullptr 接受所有
        ActorsToIgnore,
        OverlappedActors
    );

    // 在结果中找最近的带 "CoverPoint" Tag 的 Actor
    AActor* BestActor  = nullptr;
    float   BestDistSq = FLT_MAX;

    for (AActor* Actor : OverlappedActors)
    {
        if (Actor && Actor->ActorHasTag(TEXT("CoverPoint")))
        {
            const float DistSq = FVector::DistSquared(Origin, Actor->GetActorLocation());
            if (DistSq < BestDistSq)
            {
                BestDistSq = DistSq;
                BestActor  = Actor;
            }
        }
    }

    if (BestActor)
    {
        bHasCandidateCoverPoint = true;

        // 吸附目标 = Actor 的世界位置（保持角色 Z）
        CoverSnapTarget = FVector(
            BestActor->GetActorLocation().X,
            BestActor->GetActorLocation().Y,
            Origin.Z
        );

        // 墙面法线 = Cover 点的前向向量（Actor 朝外）
        CoverNormal = BestActor->GetActorForwardVector();
    }
    else
    {
        bHasCandidateCoverPoint = false;
    }
}

// ---------------------------------------------------------------------------
// BeginCoverTransition
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::BeginCoverTransition(FVector Target, FVector Normal)
{
    bCoverTransitionActive  = true;
    CoverSnapTarget         = Target;
    CoverNormal             = Normal;
    CoverTransitionAlpha    = 0.0f;
    CoverTransitionStartPos = GetActorLocation();

    // 禁用 CharacterMovement 以防干扰 Lerp（Lerp 期间手动设置位置）
    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        MoveComp->DisableMovement();
    }

    UE_LOG(LogObserverCharacter, Log,
        TEXT("BeginCoverTransition — Start=(%.0f,%.0f,%.0f) Target=(%.0f,%.0f,%.0f)"),
        CoverTransitionStartPos.X, CoverTransitionStartPos.Y, CoverTransitionStartPos.Z,
        CoverSnapTarget.X, CoverSnapTarget.Y, CoverSnapTarget.Z);
}

// ---------------------------------------------------------------------------
// UpdateCoverTransition — 每帧推进 Cover Lerp
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::UpdateCoverTransition(float DeltaTime)
{
    if (!bCoverTransitionActive)
    {
        return;
    }

    const float Duration = (MovementConfig && MovementConfig->CoverTransitionDuration > KINDA_SMALL_NUMBER)
        ? MovementConfig->CoverTransitionDuration
        : 0.3f;

    CoverTransitionAlpha += DeltaTime / Duration;

    if (CoverTransitionAlpha >= 1.0f)
    {
        CoverTransitionAlpha = 1.0f;
        CompleteCoverTransition();
    }
    else
    {
        // 平滑 Lerp 当前位置到目标
        const FVector NewPos = FMath::Lerp(CoverTransitionStartPos, CoverSnapTarget, CoverTransitionAlpha);
        SetActorLocation(NewPos, /*bSweep=*/true);
    }
}

// ---------------------------------------------------------------------------
// CompleteCoverTransition
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::CompleteCoverTransition()
{
    // 精确落位
    SetActorLocation(CoverSnapTarget, /*bSweep=*/false);

    bCoverTransitionActive = false;
    CoverTransitionAlpha   = 0.0f;

    // 恢复 CharacterMovement（Cover 状态下切线方向移动）
    if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
    {
        MoveComp->SetMovementMode(MOVE_Walking);
    }

    SetMovementState(EMovementState::MS_Cover);

    UE_LOG(LogObserverCharacter, Log,
        TEXT("CompleteCoverTransition — 角色已附着掩体，进入 MS_Cover"));
}

// ===========================================================================
// S-020: Dodge 系统实现
// ===========================================================================

// ---------------------------------------------------------------------------
// RequestDodge [AC-6~AC-11]
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::RequestDodge()
{
    // [AC-11] RUN 状态 → 忽略
    if (CurrentMovementState == EMovementState::MS_Run)
    {
        UE_LOG(LogObserverCharacter, Log,
            TEXT("RequestDodge — RUN 状态忽略 [AC-11]"));
        return;
    }

    // [AC-11] COVER 状态 → ExitCover，不执行闪躲
    if (CurrentMovementState == EMovementState::MS_Cover)
    {
        ExitCover();
        UE_LOG(LogObserverCharacter, Log,
            TEXT("RequestDodge — COVER 状态：ExitCover，不执行闪躲 [AC-11]"));
        return;
    }

    // [AC-7] 冷却中 → 忽略
    if (DodgeCooldownRemaining > 0.0f)
    {
        UE_LOG(LogObserverCharacter, Log,
            TEXT("RequestDodge — 冷却中 (%.2f s 剩余)，忽略 [AC-7]"),
            DodgeCooldownRemaining);
        return;
    }

    // [AC-6] WALK / CROUCH → 执行闪躲
    // [AC-9] 方向：有输入 → Normalize(Input)，无输入 → -Forward
    FVector DodgeDirection;
    if (HasDirectionalInput() && Controller)
    {
        const FRotator YawRot(0.0f, Controller->GetControlRotation().Yaw, 0.0f);
        const FVector FwdDir   = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
        const FVector RightDir = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
        DodgeDirection = (FwdDir * CachedForwardValue + RightDir * CachedRightValue).GetSafeNormal();
    }
    else
    {
        // 无输入 → 向角色背后闪躲
        DodgeDirection = -GetActorForwardVector();
    }

    ExecuteDodge(DodgeDirection);
}

// ---------------------------------------------------------------------------
// ExecuteDodge
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::ExecuteDodge(FVector Direction)
{
    // DodgeSpeed = DodgeDistance / DodgeDuration（单位: cm/s）
    const float Distance  = MovementConfig ? MovementConfig->DodgeDistance : 150.0f;
    const float Duration  = MovementConfig ? MovementConfig->DodgeDuration : 0.4f;
    const float Cooldown  = MovementConfig ? MovementConfig->DodgeCooldown : 1.5f;

    const float DodgeSpeed = (Duration > KINDA_SMALL_NUMBER) ? (Distance / Duration) : 375.0f;

    // LaunchCharacter 施加冲量 [AC-6]
    LaunchCharacter(Direction * DodgeSpeed, /*bXYOverride=*/true, /*bZOverride=*/false);

    bDodgeActive           = true;
    DodgeActiveTimer       = Duration;
    DodgeCooldownRemaining = Cooldown;

    // [AC-10] 广播 OnDodgeTriggered
    OnDodgeTriggered.Broadcast();

    UE_LOG(LogObserverCharacter, Log,
        TEXT("ExecuteDodge — Dir=(%.2f,%.2f,%.2f) Speed=%.0f Cooldown=%.1f"),
        Direction.X, Direction.Y, Direction.Z, DodgeSpeed, Cooldown);
}

// ---------------------------------------------------------------------------
// UpdateDodge — 每帧递减计时器 [AC-8]
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::UpdateDodge(float DeltaTime)
{
    // 冷却倒计时 [AC-8]
    if (DodgeCooldownRemaining > 0.0f)
    {
        DodgeCooldownRemaining = FMath::Max(0.0f, DodgeCooldownRemaining - DeltaTime);
    }

    // 活跃期倒计时
    if (bDodgeActive)
    {
        DodgeActiveTimer -= DeltaTime;
        if (DodgeActiveTimer <= 0.0f)
        {
            DodgeActiveTimer = 0.0f;
            bDodgeActive     = false;

            UE_LOG(LogObserverCharacter, Log,
                TEXT("UpdateDodge — 闪躲位移结束，bDodgeActive=false"));
        }
    }
}

// ===========================================================================
// S-019: LookBehind 驱动接口
// ===========================================================================

// ---------------------------------------------------------------------------
// OnLookBehindPressed
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::OnLookBehindPressed()
{
    bLookBehindActive = true;
    UE_LOG(LogObserverCharacter, Log, TEXT("OnLookBehindPressed — LookBehind 激活"));
}

// ---------------------------------------------------------------------------
// OnLookBehindReleased
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::OnLookBehindReleased()
{
    bLookBehindActive = false;
    UE_LOG(LogObserverCharacter, Log, TEXT("OnLookBehindReleased — LookBehind 取消"));
}

// ===========================================================================
// SetMovementState / GetMovementState
// ===========================================================================

// ---------------------------------------------------------------------------
// GetMovementState
// ---------------------------------------------------------------------------

EMovementState AObserverPlayerCharacter::GetMovementState() const
{
    return CurrentMovementState;
}

// ---------------------------------------------------------------------------
// SetMovementState
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::SetMovementState(EMovementState NewState)
{
    if (CurrentMovementState == NewState)
    {
        return; // 状态未变，跳过广播
    }

    const EMovementState OldState = CurrentMovementState;
    CurrentMovementState = NewState;

    // 应用速度等物理参数
    ApplyMovementStatePhysics();

    UE_LOG(LogObserverCharacter, Log,
        TEXT("AObserverPlayerCharacter::SetMovementState — %d → %d"),
        (int32)OldState, (int32)NewState);

    // 广播委托，通知 S01 (StealthTracking) / S09 (Audio)
    OnMovementStateChanged.Broadcast(OldState, NewState);
}

// ===========================================================================
// 位置查询
// ===========================================================================

// ---------------------------------------------------------------------------
// GetPlayerRootPosition
// ---------------------------------------------------------------------------

FVector AObserverPlayerCharacter::GetPlayerRootPosition() const
{
    return GetActorLocation();
}

// ---------------------------------------------------------------------------
// OnUIStateChanged [S-021 AC-6 / AC-7]
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::OnUIStateChanged(bool bIsOpen)
{
    bUIInputBlocked = bIsOpen;

    if (bIsOpen)
    {
        // AC-6: UI 打开时立即停止当前位移（不改变 CurrentMovementState，AC-7 保持 COVER）
        if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
        {
            MoveComp->StopMovementImmediately();
        }

        UE_LOG(LogObserverCharacter, Log,
            TEXT("OnUIStateChanged — UI 已打开，输入阻断激活，停止位移 (CurrentState=%d 保持不变)"),
            (int32)CurrentMovementState);
    }
    else
    {
        UE_LOG(LogObserverCharacter, Log,
            TEXT("OnUIStateChanged — UI 已关闭，输入阻断解除 (CurrentState=%d)"),
            (int32)CurrentMovementState);
    }
}

// ---------------------------------------------------------------------------
// GetPlayerChestPosition
// ---------------------------------------------------------------------------

FVector AObserverPlayerCharacter::GetPlayerChestPosition() const
{
    if (GetMesh() && GetMesh()->DoesSocketExist(ChestSocketName))
    {
        return GetMesh()->GetSocketLocation(ChestSocketName);
    }

    // 回退：根据移动状态估算胸部高度
    //   · 站立系 (Idle / Walk / Run)  → ChestHeightFallback_Stand  (120 cm)
    //   · 蹲伏系 (Crouch / Cover)     → ChestHeightFallback_Crouch  (80 cm)
    const bool bIsCrouching = (CurrentMovementState == EMovementState::MS_Crouch
                             || CurrentMovementState == EMovementState::MS_Cover);
    const float HeightOffset = bIsCrouching ? ChestHeightFallback_Crouch
                                            : ChestHeightFallback_Stand;

    UE_LOG(LogObserverCharacter, Warning,
        TEXT("AObserverPlayerCharacter::GetPlayerChestPosition — 骨骼插槽 '%s' 不存在，"
             "使用状态感知回退高度 %.0f (State=%d)"),
        *ChestSocketName.ToString(), HeightOffset, (int32)CurrentMovementState);

    return GetActorLocation() + FVector(0.0f, 0.0f, HeightOffset);
}

// ===========================================================================
// S-019: 相机更新函数
// ===========================================================================

// ---------------------------------------------------------------------------
// GetTargetArmLength
// ---------------------------------------------------------------------------

float AObserverPlayerCharacter::GetTargetArmLength() const
{
    if (!MovementConfig)
    {
        return 300.0f; // 硬编码基准值（Stand）
    }

    switch (CurrentMovementState)
    {
    case EMovementState::MS_Crouch:
        return MovementConfig->SpringArmLength_Crouch;
    case EMovementState::MS_Cover:
        return MovementConfig->SpringArmLength_Cover;
    default:
        return MovementConfig->SpringArmLength_Stand;
    }
}

// ---------------------------------------------------------------------------
// GetTargetCameraHeight
// ---------------------------------------------------------------------------

float AObserverPlayerCharacter::GetTargetCameraHeight() const
{
    if (!MovementConfig)
    {
        return 80.0f; // 硬编码基准值（Stand/Idle）
    }

    switch (CurrentMovementState)
    {
    case EMovementState::MS_Crouch:
        return MovementConfig->CameraHeight_Crouch;
    case EMovementState::MS_Cover:
        return MovementConfig->CameraHeight_Cover;
    default:
        return MovementConfig->CameraHeight_Idle;
    }
}

// ---------------------------------------------------------------------------
// UpdateSpringArmLength — 非对称速率收缩/伸展
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::UpdateSpringArmLength(float DeltaTime)
{
    if (!CameraBoom)
    {
        return;
    }

    const float TargetLength  = GetTargetArmLength();
    const float CurrentLength = CameraBoom->TargetArmLength;

    // 非对称速率：收缩快（遇障碍/状态缩短），伸展慢（障碍消失/状态拉远）
    const float RetractSpd = MovementConfig ? MovementConfig->RetractSpeed : 600.0f;
    const float ExtendSpd  = MovementConfig ? MovementConfig->ExtendSpeed  : 200.0f;
    const float MinLength  = MovementConfig ? MovementConfig->CameraMinArmLength : 50.0f;

    const float Speed = (TargetLength < CurrentLength) ? RetractSpd : ExtendSpd;

    const float NewLength = FMath::FInterpConstantTo(CurrentLength, TargetLength, DeltaTime, Speed);
    CameraBoom->TargetArmLength = FMath::Max(NewLength, MinLength);
}

// ---------------------------------------------------------------------------
// UpdateCameraHeight — SocketOffset.Z 平滑插值
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::UpdateCameraHeight(float DeltaTime)
{
    if (!CameraBoom)
    {
        return;
    }

    const float TargetHeight  = GetTargetCameraHeight();
    const float LerpSpeed     = MovementConfig ? MovementConfig->CameraHeightLerpSpeed : 6.0f;

    CameraBoom->SocketOffset.Z = FMath::FInterpTo(
        CameraBoom->SocketOffset.Z, TargetHeight, DeltaTime, LerpSpeed);
}

// ---------------------------------------------------------------------------
// UpdateFOV — Run 时 FOV 扩展，其余收回
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::UpdateFOV(float DeltaTime)
{
    if (!FollowCamera)
    {
        return;
    }

    const float TargetFOV  = (CurrentMovementState == EMovementState::MS_Run)
        ? (MovementConfig ? MovementConfig->FOV_Run    : 90.0f)
        : (MovementConfig ? MovementConfig->FOV_Normal : 80.0f);

    const float LerpSpeed = MovementConfig ? MovementConfig->FOV_LerpSpeed : 4.0f;

    FollowCamera->FieldOfView = FMath::FInterpTo(
        FollowCamera->FieldOfView, TargetFOV, DeltaTime, LerpSpeed);
}

// ---------------------------------------------------------------------------
// UpdateLookBehind — Alpha 插值 → AddControllerYawInput 偏置
// ---------------------------------------------------------------------------

void AObserverPlayerCharacter::UpdateLookBehind(float DeltaTime)
{
    if (!Controller)
    {
        return;
    }

    const float Duration = (MovementConfig && MovementConfig->LookBehindDuration > KINDA_SMALL_NUMBER)
        ? MovementConfig->LookBehindDuration
        : 0.2f;

    const float PrevAlpha  = LookBehindAlpha;
    const float TargetAlpha = bLookBehindActive ? 1.0f : 0.0f;

    // FInterpConstantTo 匀速插值（1.0/Duration 即每秒走完 [0,1]）
    LookBehindAlpha = FMath::FInterpConstantTo(
        LookBehindAlpha, TargetAlpha, DeltaTime, 1.0f / Duration);

    // Alpha 变化量 × 180° 追加到 Controller Yaw
    const float DeltaAlpha = LookBehindAlpha - PrevAlpha;
    if (FMath::Abs(DeltaAlpha) > KINDA_SMALL_NUMBER)
    {
        AddControllerYawInput(DeltaAlpha * 180.0f);
    }
}
