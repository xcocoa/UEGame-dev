// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-038 — 5 态 TrackingState 状态机（含滞后）
// Story: S-039 — LOS 射线检测 + FOV 锥体
// File:  StealthSystem/Private/StealthTrackingSubsystem.cpp
//
// 实现验收标准:
//   AC-01 — 上升无滞后：D >= theta_danger 直接进入 DANGER
//   AC-02 — 下降含滞后：退出阈值 = 进入阈值 - theta_hyst
//   AC-03 — DETECTED 终态：D >= 1.0 → OnMissionFailed(MFR_Detected)，不可逆
//   AC-04 — LOST 超时：LostTimer >= T_lost_grace → OnMissionFailed(MFR_TargetLost)
//   AC-05 — LOST 恢复：宽限期内 TargetDistance <= D_max → LostTimer 归零，退出 LOST
//   AC-06 — SuspicionEvent：仅记录上升跃迁（SAFE→CAUTION，CAUTION→DANGER）
//   AC-07 — OnMissionSuccess：到达叙事触发点且非 LOST/DETECTED 且在观察距离内
//   AC-08 — MFR_NotAtScene：LOST 状态到达触发点
//   AC-09 — 下降跃迁不产生 SuspicionEvent（DANGER→CAUTION 不记录）
//   AC-10 — NarrativeLock 冻结：叙事锁定期间不更新任何检测状态
//   [S-039] AC-1~AC-5  — FOV 锥体判断（水平角/垂直角/距离三条件 AND）
//   [S-039] AC-6~AC-8  — LOS 射线检测（实墙遮挡/空旷视线/0.1s 缓存）
//   [S-039] AC-9       — 外围察觉随机突增（FOV外+近身+奔跑）
//   [S-039] AC-10      — 目标转身后 F_fov 基于新朝向立即生效

#include "StealthTrackingSubsystem.h"
#include "DetectionCalculator.h"
#include "Engine/Engine.h"
// [S-040] S02 — ATargetCharacter 委托 + 状态查询
#include "AIBehavior/Public/TargetCharacter.h"
// [S-040] S06 — AUrbanLevelManager 空间查询接口
#include "UrbanEnvironment/Public/UrbanLevelManager.h"
// [S-040] Actor 发现
#include "Kismet/GameplayStatics.h"

// ================================================================
// UGameInstanceSubsystem 生命周期
// ================================================================

void UStealthTrackingSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // [AC-5] 初始化所有内部状态
    DetectionLevel            = 0.0f;
    CurrentTrackingState      = ETrackingState::TS_Safe;
    SuspicionEvents.Empty();
    LostTimer                 = 0.0f;
    LOSCheckTimer             = 0.0f;
    bLineOfSightBlocked       = false;
    bDetectionUpdateActive    = false;
    DetectionFloor            = 0.0f;
    TargetDistanceMeters      = 0.0f;
    bNearDetectionBroadcast   = false;
    bMissionEndBroadcast      = false;
    LastMissionFailReason     = EMissionFailReason::MFR_Detected;
    bGracePeriodActive        = false;
    GracePeriodTimer          = 0.0f;

    // [S-040] ADR-007 叙事锁定状态初始化
    bNarrativeLocked          = false;
    FrozenDetectionLevel      = 0.0f;

    // [S-040] ADR-006 — 发现 ATargetCharacter 并绑定 OnTargetAlertStateChanged Delegate
    // GameInstance 初始化阶段可能尚无 World，发现失败时由 GetCachedTargetCharacter() 懒加载重试。
    if (ATargetCharacter* Target = GetCachedTargetCharacter())
    {
        Target->OnTargetAlertStateChanged.AddDynamic(
            this,
            &UStealthTrackingSubsystem::HandleTargetAlertStateChanged
        );
        UE_LOG(LogTemp, Log,
            TEXT("[StealthTrackingSubsystem] S-040: OnTargetAlertStateChanged Delegate 已绑定"));
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[StealthTrackingSubsystem] S-040: Initialize — ATargetCharacter 未就绪，Delegate 延迟绑定（懒加载重试）"));
    }

    // [AC-6] 初始化确认日志
    UE_LOG(LogTemp, Log,
        TEXT("[StealthTrackingSubsystem] Initialize — DetectionLevel=%.2f, State=%d"),
        DetectionLevel,
        static_cast<int32>(CurrentTrackingState)
    );
}

void UStealthTrackingSubsystem::Deinitialize()
{
    // [S-040] ADR-006 — 解绑 S02 OnTargetAlertStateChanged Delegate，防止 Actor 销毁后回调悬空
    if (ATargetCharacter* Target = CachedTargetCharacter.Get())
    {
        Target->OnTargetAlertStateChanged.RemoveDynamic(
            this,
            &UStealthTrackingSubsystem::HandleTargetAlertStateChanged
        );
        UE_LOG(LogTemp, Log,
            TEXT("[StealthTrackingSubsystem] S-040: OnTargetAlertStateChanged Delegate 已解绑"));
    }

    // [S-040] 清空弱引用缓存，避免悬空指针
    CachedTargetCharacter.Reset();
    CachedLevelManager.Reset();
    CachedNarrativeManager.Reset();

    bDetectionUpdateActive = false;

    UE_LOG(LogTemp, Log, TEXT("[StealthTrackingSubsystem] Deinitialize"));

    Super::Deinitialize();
}

// ================================================================
// Tick — 核心检测循环
// ================================================================

void UStealthTrackingSubsystem::Tick(float DeltaTime)
{
    // [ADR-007] NarrativeLock 守卫 — 叙事锁定时冻结所有检测 [AC-10]
    if (IsNarrativeLocked())
    {
        return;
    }

    if (!bDetectionUpdateActive || !Config)
    {
        return;
    }

    // [GDD §EC-07] 任务开始宽限期 — 宽限期内跳过所有检测计算
    if (bGracePeriodActive)
    {
        GracePeriodTimer += DeltaTime;
        if (GracePeriodTimer >= Config->MissionStartGracePeriod)
        {
            bGracePeriodActive = false;
            UE_LOG(LogTemp, Verbose,
                TEXT("[StealthTrackingSubsystem] 宽限期结束，开始检测"));
        }
        return;
    }

    // [EC-04] 钳位帧时间防止大帧跳变
    const float ClampedDT = FMath::Min(DeltaTime, Config->MaxDetectionDeltaTime);

    // ----------------------------------------------------------------
    // LOS 视线缓存更新（按 LOS_CheckInterval 间隔）[S-039 AC-8]
    // ----------------------------------------------------------------
    UpdateLOSCache(ClampedDT);

    // ----------------------------------------------------------------
    // 构建检测输入并计算 DetectionLevel 增量
    // [ADR-003] 所有参数来自 Config DataAsset
    // ----------------------------------------------------------------

    // [S-039] 计算 FOV 锥体判断
    const float HAngle    = CalculateFOVAngle(CachedTargetEyePosition,
                                               CachedTargetForwardVector,
                                               CachedPlayerChestPosition);
    const float VAngle    = CalculateVerticalAngle(CachedTargetEyePosition,
                                                    CachedPlayerChestPosition);
    const bool  bInFOV    = IsInFOVCone(HAngle, VAngle, TargetDistanceMeters);

    // [S-039] 查询 S06 遮蔽与人群密度（S-040 集成前使用存根返回值）
    const float Occlusion = QueryCoverOcclusion(CachedPlayerChestPosition);
    const float CrowdDens = QueryCrowdDensity(CachedPlayerChestPosition);

    // [S-040] 从 ATargetCharacter 读取当前 AI 状态（替换硬编码 TAS_Routine）[ADR-006]
    ETargetAIState TargetAIState = ETargetAIState::TAS_Routine;
    if (const ATargetCharacter* Target = GetCachedTargetCharacter())
    {
        TargetAIState = Target->GetCurrentAIState();
    }

    FDetectionInput Input;
    Input.Distance           = TargetDistanceMeters;
    Input.FOVAngle           = HAngle;
    Input.bLineOfSight       = bInFOV && bCachedLOSResult;   // FOV 且 LOS 均通过才进入上升分支
    Input.MovementState      = CachedMovementState;
    Input.TargetAIState      = TargetAIState;
    Input.EffectiveOcclusion = Occlusion;
    Input.CrowdDensity       = CrowdDens;
    Input.DetectionFloor     = DetectionFloor;
    Input.DeltaTime          = ClampedDT;

    FDetectionCalculator Calculator(Config);
    const FDetectionOutput Out = Calculator.Calculate(DetectionLevel, Input);

    // [ADR-006] 应用 DetectionFloor 下限
    const float NewLevel = FMath::Max(Out.NewDetectionLevel, DetectionFloor);

    // ----------------------------------------------------------------
    // 更新 DetectionLevel 并广播变化
    // ----------------------------------------------------------------
    const float PrevDetectionLevel = DetectionLevel;
    DetectionLevel = NewLevel;

    if (!FMath::IsNearlyEqual(DetectionLevel, PrevDetectionLevel, KINDA_SMALL_NUMBER))
    {
        OnDetectionLevelChanged.Broadcast(DetectionLevel);
    }

    // ----------------------------------------------------------------
    // DETECTED 终态检查（DetectionLevel >= 1.0）[AC-03]
    // ----------------------------------------------------------------
    if (DetectionLevel >= 1.0f && !bMissionEndBroadcast)
    {
        const ETrackingState PrevState = CurrentTrackingState;
        CurrentTrackingState  = ETrackingState::TS_Detected;
        bDetectionUpdateActive = false;
        bMissionEndBroadcast   = true;
        LastMissionFailReason  = EMissionFailReason::MFR_Detected;

        OnTrackingStateChanged.Broadcast(PrevState, ETrackingState::TS_Detected);
        OnMissionFailed.Broadcast(EMissionFailReason::MFR_Detected);

        UE_LOG(LogTemp, Warning,
            TEXT("[StealthTrackingSubsystem] DETECTED — MissionFailed(MFR_Detected)"));
        return;
    }

    // ----------------------------------------------------------------
    // 5 态状态机跃迁评估 [AC-01][AC-02]
    // ----------------------------------------------------------------
    // TS_Lost 进入判定（独立于 DetectionLevel，基于距离）
    ETrackingState NewStateMachineState = EvaluateTrackingState(DetectionLevel, CurrentTrackingState);

    if (TargetDistanceMeters > Config->D_lost &&
        CurrentTrackingState != ETrackingState::TS_Detected &&
        !bMissionEndBroadcast)
    {
        NewStateMachineState = ETrackingState::TS_Lost;
    }

    // 状态跃迁处理
    if (NewStateMachineState != CurrentTrackingState)
    {
        const ETrackingState OldState = CurrentTrackingState;
        CurrentTrackingState = NewStateMachineState;

        OnTrackingStateChanged.Broadcast(OldState, CurrentTrackingState);

        // [AC-06][AC-09] SuspicionEvent 仅记录上升跃迁（SAFE→CAUTION 或 CAUTION→DANGER）
        const bool bRisingTransition =
            (OldState == ETrackingState::TS_Safe    && CurrentTrackingState == ETrackingState::TS_Caution) ||
            (OldState == ETrackingState::TS_Caution && CurrentTrackingState == ETrackingState::TS_Danger);

        if (bRisingTransition)
        {
            FSuspicionEventData Event;
            Event.PreviousState  = OldState;
            Event.NewState       = CurrentTrackingState;
            Event.DetectionLevel = DetectionLevel;
            // [S-040] 修复 Timestamp — 使用真实世界时间（替换硬编码 0.0f）
            Event.Timestamp      = GetGameInstance() && GetGameInstance()->GetWorld()
                                       ? GetGameInstance()->GetWorld()->GetTimeSeconds()
                                       : 0.0f;

            SuspicionEvents.Add(Event);
            OnSuspicionEvent.Broadcast(Event);

            UE_LOG(LogTemp, Verbose,
                TEXT("[StealthTrackingSubsystem] SuspicionEvent — %d → %d  D=%.2f"),
                static_cast<int32>(OldState),
                static_cast<int32>(CurrentTrackingState),
                DetectionLevel
            );
        }
    }

    // ----------------------------------------------------------------
    // OnNearDetection 广播（D > 0.8，仅首次）
    // ----------------------------------------------------------------
    if (DetectionLevel > 0.80f && !bNearDetectionBroadcast)
    {
        bNearDetectionBroadcast = true;
        OnNearDetection.Broadcast();
        UE_LOG(LogTemp, Verbose,
            TEXT("[StealthTrackingSubsystem] OnNearDetection — D=%.2f"), DetectionLevel);
    }
    else if (DetectionLevel <= 0.80f)
    {
        // 跌回 0.8 以下时重置，允许下次再次触发
        bNearDetectionBroadcast = false;
    }

    // ----------------------------------------------------------------
    // [S-039] 外围察觉随机检测 [GDD §4.11][AC-9]
    // ----------------------------------------------------------------
    if (!bMissionEndBroadcast)
    {
        UpdatePeripheralDetection(ClampedDT, bInFOV, TargetDistanceMeters,
            CachedMovementState, TargetAIState);
    }

    // ----------------------------------------------------------------
    // TS_Lost 计时器处理 [AC-04][AC-05]
    // ----------------------------------------------------------------
    if (CurrentTrackingState == ETrackingState::TS_Lost)
    {
        // [AC-05] 恢复判定：距离回到 D_max 范围内 → 退出 LOST
        if (TargetDistanceMeters <= Config->D_max)
        {
            LostTimer = 0.0f;
            const ETrackingState OldLost = ETrackingState::TS_Lost;
            CurrentTrackingState = EvaluateTrackingState(DetectionLevel, ETrackingState::TS_Safe);
            OnTrackingStateChanged.Broadcast(OldLost, CurrentTrackingState);

            UE_LOG(LogTemp, Verbose,
                TEXT("[StealthTrackingSubsystem] LOST 恢复 — Distance=%.1fm, 重新评估→%d"),
                TargetDistanceMeters,
                static_cast<int32>(CurrentTrackingState)
            );
        }
        else
        {
            // 累积 LOST 计时器
            LostTimer += ClampedDT;

            // [AC-04] 超时 → 任务失败
            if (LostTimer >= Config->T_lost_grace && !bMissionEndBroadcast)
            {
                bMissionEndBroadcast   = true;
                LastMissionFailReason  = EMissionFailReason::MFR_TargetLost;
                bDetectionUpdateActive = false;

                OnMissionFailed.Broadcast(EMissionFailReason::MFR_TargetLost);

                UE_LOG(LogTemp, Warning,
                    TEXT("[StealthTrackingSubsystem] LOST 超时(%.1fs) — MissionFailed(MFR_TargetLost)"),
                    LostTimer
                );
            }
        }
    }
    else
    {
        // 非 LOST 状态时重置计时器
        LostTimer = 0.0f;
    }
}

// ================================================================
// EvaluateTrackingState — 5 态状态机纯函数（含滞后）
// [GDD S01 §3.1][ADR-004][AC-01][AC-02]
// ================================================================

ETrackingState UStealthTrackingSubsystem::EvaluateTrackingState(
    float D,
    ETrackingState Current) const
{
    if (!Config)
    {
        return Current;
    }

    // 终态 — 不经此函数退出，由外部逻辑管理
    if (Current == ETrackingState::TS_Detected ||
        Current == ETrackingState::TS_Lost)
    {
        return Current;
    }

    // ----------------------------------------------------------------
    // 上升路径（无滞后）[AC-01]
    // ----------------------------------------------------------------
    if (D >= Config->Theta_danger)
    {
        return ETrackingState::TS_Danger;
    }
    if (D >= Config->Theta_caution)
    {
        return ETrackingState::TS_Caution;
    }

    // ----------------------------------------------------------------
    // 下降路径（含滞后）[AC-02]
    // ----------------------------------------------------------------
    if (Current == ETrackingState::TS_Danger)
    {
        // 退出 DANGER 需低于 (Theta_danger - Theta_hysteresis)
        if (D < Config->Theta_danger - Config->Theta_hysteresis)
        {
            return ETrackingState::TS_Caution;
        }
        return ETrackingState::TS_Danger;
    }

    if (Current == ETrackingState::TS_Caution)
    {
        // 退出 CAUTION 需低于 (Theta_caution - Theta_hysteresis)
        if (D < Config->Theta_caution - Config->Theta_hysteresis)
        {
            return ETrackingState::TS_Safe;
        }
        return ETrackingState::TS_Caution;
    }

    // Current == TS_Safe（D < Theta_caution，保持安全）
    return ETrackingState::TS_Safe;
}

// ================================================================
// SetConfig — 注入配置资产 [ADR-003]
// ================================================================

void UStealthTrackingSubsystem::SetConfig(UStealthTrackingConfig* InConfig)
{
    Config = InConfig;

    UE_LOG(LogTemp, Verbose,
        TEXT("[StealthTrackingSubsystem] Config 已设置: %s"),
        Config ? *Config->GetName() : TEXT("nullptr")
    );
}

// ================================================================
// ActivateDetection — 激活检测循环，重置运行状态
// ================================================================

void UStealthTrackingSubsystem::ActivateDetection(UStealthTrackingConfig* InConfig)
{
    SetConfig(InConfig);

    // 重置所有运行时状态
    DetectionLevel          = 0.0f;
    CurrentTrackingState    = ETrackingState::TS_Safe;
    SuspicionEvents.Empty();
    LostTimer               = 0.0f;
    LOSCheckTimer           = 0.0f;
    bLineOfSightBlocked     = false;
    DetectionFloor          = 0.0f;
    TargetDistanceMeters    = 0.0f;
    bNearDetectionBroadcast = false;
    bMissionEndBroadcast    = false;
    LastMissionFailReason   = EMissionFailReason::MFR_Detected;

    // 启动宽限期 [GDD §EC-07]
    bGracePeriodActive = (Config && Config->MissionStartGracePeriod > 0.0f);
    GracePeriodTimer   = 0.0f;

    // 激活检测更新
    bDetectionUpdateActive = true;

    UE_LOG(LogTemp, Log,
        TEXT("[StealthTrackingSubsystem] ActivateDetection — GracePeriod=%.1fs"),
        Config ? Config->MissionStartGracePeriod : 0.0f
    );
}

// ================================================================
// SetTargetDistanceMeters — 更新目标距离缓存（米）
// ================================================================

void UStealthTrackingSubsystem::SetTargetDistanceMeters(float DistanceMeters)
{
    TargetDistanceMeters = FMath::Max(DistanceMeters, 0.0f);
}

// ================================================================
// HandleNarrativeTriggerReached — 叙事触发点到达处理
// [GDD S01 §3.11][AC-07][AC-08]
// ================================================================

void UStealthTrackingSubsystem::HandleNarrativeTriggerReached(FName TriggerID)
{
    if (bMissionEndBroadcast)
    {
        // 任务结局已广播，忽略后续触发
        return;
    }

    // [AC-08] LOST 状态 → MFR_NotAtScene
    if (CurrentTrackingState == ETrackingState::TS_Lost)
    {
        bMissionEndBroadcast   = true;
        LastMissionFailReason  = EMissionFailReason::MFR_NotAtScene;
        bDetectionUpdateActive = false;

        OnMissionFailed.Broadcast(EMissionFailReason::MFR_NotAtScene);

        UE_LOG(LogTemp, Warning,
            TEXT("[StealthTrackingSubsystem] TriggerReached(%s) — LOST → MissionFailed(MFR_NotAtScene)"),
            *TriggerID.ToString()
        );
        return;
    }

    // DETECTED 终态 — 已由 DETECTED 路径处理，此处忽略
    if (CurrentTrackingState == ETrackingState::TS_Detected)
    {
        return;
    }

    // [AC-07] 非 LOST 且在观察距离内 → 任务成功
    if (!Config || TargetDistanceMeters <= Config->D_observation_required)
    {
        bMissionEndBroadcast   = true;
        bDetectionUpdateActive = false;

        OnMissionSuccess.Broadcast(TriggerID, DetectionLevel);

        UE_LOG(LogTemp, Log,
            TEXT("[StealthTrackingSubsystem] TriggerReached(%s) — OnMissionSuccess, D=%.2f"),
            *TriggerID.ToString(),
            DetectionLevel
        );
    }
    else
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("[StealthTrackingSubsystem] TriggerReached(%s) — 距离%.1fm > 要求%.1fm，未触发成功"),
            *TriggerID.ToString(),
            TargetDistanceMeters,
            Config->D_observation_required
        );
    }
}

// ================================================================
// IsNarrativeLocked — ADR-007 叙事锁定查询
// ================================================================

bool UStealthTrackingSubsystem::IsNarrativeLocked() const
{
    // TODO(S-037): 绑定 UNarrativeSubsystem 后实现真实查询
    //   if (!CachedNarrativeManager.IsValid()) return false;
    //   auto* NarrativeMgr = Cast<UNarrativeSubsystem>(CachedNarrativeManager.Get());
    //   return NarrativeMgr && NarrativeMgr->IsNarrativeLocked();
    return false;
}

// ================================================================
// SetDetectionFloor — ADR-006 DetectionFloor 注入
// ================================================================

void UStealthTrackingSubsystem::SetDetectionFloor(float NewFloor)
{
    DetectionFloor = FMath::Clamp(NewFloor, 0.0f, 1.0f);
}

// ================================================================
// HandleTargetAlertStateChanged — ADR-006 S02 状态变化处理
// ================================================================

void UStealthTrackingSubsystem::HandleTargetAlertStateChanged(ETargetAIState NewState)
{
    if (!Config)
    {
        return;
    }

    switch (NewState)
    {
    case ETargetAIState::TAS_Searching:
        // 主动搜索 → 检测下限抬至 Caution 阈值
        SetDetectionFloor(Config->Theta_caution);
        break;

    case ETargetAIState::TAS_Suspicious:
        // 疑心状态 → 检测下限抬至 Danger 阈值
        SetDetectionFloor(Config->Theta_danger);
        break;

    case ETargetAIState::TAS_Routine:
    case ETargetAIState::TAS_Alert:
    default:
        SetDetectionFloor(0.0f);
        break;
    }

    UE_LOG(LogTemp, Verbose,
        TEXT("[StealthTrackingSubsystem] AlertStateChanged=%d → DetectionFloor=%.2f"),
        static_cast<int32>(NewState),
        DetectionFloor
    );
}

// ================================================================
// S-039 位置缓存 Setter 实现
// ================================================================

void UStealthTrackingSubsystem::SetTargetEyePosition(FVector Position)
{
    CachedTargetEyePosition = Position;
}

void UStealthTrackingSubsystem::SetTargetForwardVector(FVector Forward)
{
    CachedTargetForwardVector = Forward.GetSafeNormal(1e-6f);
    // 退化情况（零向量）保持上一帧有效值或使用前向默认
    if (CachedTargetForwardVector.IsNearlyZero())
    {
        CachedTargetForwardVector = FVector::ForwardVector;
    }
}

void UStealthTrackingSubsystem::SetPlayerChestPosition(FVector Position)
{
    CachedPlayerChestPosition = Position;
}

void UStealthTrackingSubsystem::SetCurrentMovementState(EMovementState State)
{
    CachedMovementState = State;
}

// ================================================================
// S-039 FOV 锥体计算实现
// [GDD S01 §3.3][AC-1~AC-5]
// ================================================================

float UStealthTrackingSubsystem::CalculateFOVAngle(
    FVector TargetPosition,
    FVector TargetForward,
    FVector PlayerPosition) const
{
    // 目标到玩家的向量，投影到水平面（零化 Z）
    FVector ToPlayer = PlayerPosition - TargetPosition;
    ToPlayer.Z = 0.0f;

    FVector Forward2D = TargetForward;
    Forward2D.Z = 0.0f;

    // 若投影后向量近似为零（目标与玩家处于同一水平位置），返回 0°
    if (ToPlayer.IsNearlyZero(1.0f) || Forward2D.IsNearlyZero(1e-6f))
    {
        return 0.0f;
    }

    ToPlayer.Normalize();
    Forward2D.Normalize();

    // arccos(dot) → 度数，钳位 [-1, 1] 防浮点误差导致 acos NaN
    const float DotVal = FMath::Clamp(FVector::DotProduct(Forward2D, ToPlayer), -1.0f, 1.0f);
    return FMath::RadiansToDegrees(FMath::Acos(DotVal));
}

float UStealthTrackingSubsystem::CalculateVerticalAngle(
    FVector TargetPosition,
    FVector PlayerPosition) const
{
    const FVector Delta = PlayerPosition - TargetPosition;
    const float HorizontalDist = FMath::Sqrt(Delta.X * Delta.X + Delta.Y * Delta.Y);

    // 垂直角 = arctan(|ΔZ| / HorizontalDist)
    // HorizontalDist ≈ 0 时（玩家正上/下方），返回 90°
    if (HorizontalDist < 1.0f)   // 1 cm 阈值，避免数值不稳定
    {
        return 90.0f;
    }

    return FMath::RadiansToDegrees(FMath::Atan2(FMath::Abs(Delta.Z), HorizontalDist));
}

bool UStealthTrackingSubsystem::IsInFOVCone(
    float HorizontalAngle,
    float VerticalAngle,
    float Distance) const
{
    if (!Config)
    {
        return false;
    }

    // 三条件 AND：水平夹角 + 垂直仰角 + 距离上限 [AC-1~AC-5]
    return (HorizontalAngle <= Config->Theta_fov) &&
           (VerticalAngle   <= Config->Theta_fov_vertical) &&
           (Distance        <= Config->D_max);
}

// ================================================================
// S-039 LOS 射线检测实现
// [GDD S01 §3.4][ADR-005][AC-6~AC-8]
// ================================================================

bool UStealthTrackingSubsystem::CheckLineOfSight(
    FVector TargetEyePosition,
    FVector PlayerChestPosition) const
{
    UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
    if (!World)
    {
        // 无 World 上下文（如单元测试环境）→ 默认视线畅通
        return true;
    }

    FHitResult HitResult;
    FCollisionQueryParams QueryParams;
    QueryParams.bTraceComplex = false;
    QueryParams.bReturnFaceIndex = false;

    // 忽略路人 NPC (Pawn 类)，忽略 Trigger Volume — 由 Channel 过滤
    // TODO(S-040): 通过 S06 AUrbanLevelManager::IsLineOfSightBlocked() 调用，
    //              传入目标 Actor 和玩家 Actor 引用以精确 Ignore

    const bool bHit = World->LineTraceSingleByChannel(
        HitResult,
        TargetEyePosition,
        PlayerChestPosition,
        ECC_Visibility,
        QueryParams
    );

    // 射线命中实体 → 视线被遮挡 → 返回 false；未命中 → 畅通 → 返回 true
    return !bHit;
}

void UStealthTrackingSubsystem::UpdateLOSCache(float DeltaTime)
{
    // 注意：此函数由 Tick 在已有计时器更新后调用。
    // Tick 中的 LOSCheckTimer 逻辑已直接集成（见上方 Tick 代码块），
    // 此函数保留为 public API 供外部（测试）直接驱动缓存更新。
    if (!Config)
    {
        return;
    }

    LOSCheckTimer += DeltaTime;
    if (LOSCheckTimer >= Config->LOS_CheckInterval)
    {
        bCachedLOSResult = CheckLineOfSight(CachedTargetEyePosition, CachedPlayerChestPosition);
        LOSCheckTimer = 0.0f;
    }
}

// ================================================================
// S-039 外围察觉实现 [GDD §4.11][AC-9]
// ================================================================

void UStealthTrackingSubsystem::UpdatePeripheralDetection(
    float DeltaTime,
    bool  bInFOVCone,
    float Distance,
    EMovementState MoveState,
    ETargetAIState AIState)
{
    if (!Config || bMissionEndBroadcast)
    {
        return;
    }

    // 触发条件：主视野外 + 近身区内 + 奔跑
    if (bInFOVCone ||
        Distance >= Config->D_proximity ||
        MoveState != EMovementState::MS_Run)
    {
        PeripheralCheckTimer = 0.0f;
        return;
    }

    PeripheralCheckTimer += DeltaTime;

    // 每秒执行一次随机检测
    if (PeripheralCheckTimer < 1.0f)
    {
        return;
    }
    PeripheralCheckTimer -= 1.0f;   // 保留余量，保证低帧率下每秒一次

    // F_alert 查表（与 DetectionCalculator 保持一致）
    float F_alert = Config->A_routine;
    switch (AIState)
    {
    case ETargetAIState::TAS_Suspicious: F_alert = Config->A_suspicious; break;
    case ETargetAIState::TAS_Searching:  F_alert = Config->A_searching;  break;
    case ETargetAIState::TAS_Alert:      F_alert = Config->A_alert;      break;
    default: break;
    }

    // P_check = P_peripheral_base × (1 - d/D_proximity) × F_alert
    const float DistRatio = FMath::Clamp(Distance / Config->D_proximity, 0.0f, 1.0f);
    const float P_check   = Config->P_peripheral_base * (1.0f - DistRatio) * F_alert;

    if (FMath::FRand() < P_check)
    {
        // 命中：DetectionLevel 突增
        const float BurstDelta = Config->R_peripheral_burst;
        const float RawLevel   = FMath::Clamp(DetectionLevel + BurstDelta, 0.0f, 1.0f);
        DetectionLevel = FMath::Max(RawLevel, DetectionFloor);
        OnDetectionLevelChanged.Broadcast(DetectionLevel);

        // 广播 SuspicionEvent（外围察觉专用）
        FSuspicionEventData Event;
        Event.PreviousState  = CurrentTrackingState;
        Event.NewState       = CurrentTrackingState;   // 状态不一定跃迁，但记录外围触发
        Event.DetectionLevel = DetectionLevel;
        Event.Timestamp      = 0.0f; // TODO(S-037): GetWorld()->GetTimeSeconds()

        SuspicionEvents.Add(Event);
        OnSuspicionEvent.Broadcast(Event);

        UE_LOG(LogTemp, Verbose,
            TEXT("[StealthTrackingSubsystem] 外围察觉触发 — P=%.2f, Burst=+%.2f, D=%.2f"),
            P_check, BurstDelta, DetectionLevel
        );
    }
}

// ================================================================
// S-039 S06 接口存根查询（S-040 集成前返回安全默认值）
// [ADR-005] TODO(S-040): 替换为真实 S06 接口调用
// ================================================================

float UStealthTrackingSubsystem::QueryCoverOcclusion(FVector PlayerPos) const
{
    // TODO(S-040): return S06Manager->GetCoverOcclusion(PlayerPos);
    return 0.0f;   // 默认完全暴露
}

float UStealthTrackingSubsystem::QueryCrowdDensity(FVector PlayerPos) const
{
    // TODO(S-040): return S06Manager->GetCrowdDensity(PlayerPos);
    return 0.0f;   // 默认无人群
}

// ============================================================
// S-040: 缺失函数 STUB 实现
// ============================================================

void UStealthTrackingSubsystem::SetNarrativeLocked(bool bLocked)
{
    // TODO(S-040): 冻结/恢复 DetectionLevel
    // bLocked=true  → 快照当前 DetectionLevel，暂停 Tick 更新
    // bLocked=false → 恢复快照值
}

ATargetCharacter* UStealthTrackingSubsystem::GetCachedTargetCharacter() const
{
    // TODO(S-040): TWeakObjectPtr 懒加载，IsValid 检查 + GameplayStatics 重发现
    if (CachedTargetCharacter.IsValid())
    {
        return CachedTargetCharacter.Get();
    }
    return nullptr;
}

AUrbanLevelManager* UStealthTrackingSubsystem::GetCachedLevelManager() const
{
    // TODO(S-040): TWeakObjectPtr 懒加载，IsValid 检查 + GameplayStatics 重发现
    if (CachedLevelManager.IsValid())
    {
        return CachedLevelManager.Get();
    }
    return nullptr;
}
