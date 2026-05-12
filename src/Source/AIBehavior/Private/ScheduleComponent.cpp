// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-033 — 日程路线系统 (DataAsset 驱动)
// File:  AIBehavior/Private/ScheduleComponent.cpp
//
// UScheduleComponent 完整实现
//
// 实现规范 (GDD §3.2.2 / §3.2.3):
//   · 路径点顺序: Waypoints[0] → [1] → ... → [N-1] → (bIsLoopEnd) → [0]
//   · PAUSE: 积累 DeltaTime 直到 PauseTimer >= PauseDuration
//   · LOOK_AROUND: 依次旋转到各 LookDirections[i].Yaw（±5° 容差），
//                  对齐后停留 LookDurationPerDirection 秒，完成全部方向后结束
//   · NARRATIVE_WAIT: 广播委托后切换 Paused，等待外部 ResumeFollowing()
//   · INTERACT_WITH_PROP: 当前为占位，等同 PASS_THROUGH（S-034 填充）
//   · NavMesh 失败: 等待 NavRetryDelay(3s) 后重试，最多 MaxNavRetries(3) 次，
//                   超过后直接跳过到下一路径点（GDD §3.2.3, AC-5）
//   · 移动速度: ALERT/SEARCHING 状态强制 FAST_WALK(180 cm/s)（GDD §3.2.3）

#include "ScheduleComponent.h"
#include "TargetCharacter.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "DrawDebugHelpers.h"

// ============================================================
// 构造与生命周期
// ============================================================

UScheduleComponent::UScheduleComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false; // StartFollowing() 时才启用

    CurrentSchedule = nullptr;
    FollowState     = EScheduleFollowState::Idle;
}

void UScheduleComponent::BeginPlay()
{
    Super::BeginPlay();
    // 注意: LoadSchedule / StartFollowing 由 ATargetCharacter::HandleEnvironmentReady 调用
    // 此处不直接初始化，遵守 ADR-005 初始化时序约束
}

void UScheduleComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                       FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    // 等待 NavMesh 重试计时
    if (bWaitingNavRetry)
    {
        NavRetryTimer -= DeltaTime;
        if (NavRetryTimer <= 0.0f)
        {
            bWaitingNavRetry = false;
            if (NavRetryCount < MaxNavRetries)
            {
                UE_LOG(LogTemp, Verbose,
                    TEXT("[ScheduleComponent] %s: NavMesh 重试 #%d / %d，路径点 [%d]"),
                    *GetOwner()->GetName(), NavRetryCount + 1, MaxNavRetries, CurrentWaypointIndex);
                MoveToCurrentWaypoint();
            }
            else
            {
                // 超过最大重试次数，跳过此路径点
                UE_LOG(LogTemp, Warning,
                    TEXT("[ScheduleComponent] %s: NavMesh 重试耗尽，跳过路径点 [%d]"),
                    *GetOwner()->GetName(), CurrentWaypointIndex);
                NavRetryCount = 0;
                FScheduleWaypoint Current;
                if (CurrentSchedule && CurrentSchedule->GetWaypointAt(CurrentWaypointIndex, Current))
                {
                    AdvanceToNextWaypoint(Current.bIsLoopEnd);
                }
            }
        }
        return;
    }

    switch (FollowState)
    {
    case EScheduleFollowState::Moving:
        // 检查是否到达
        if (HasArrivedAtCurrentWaypoint())
        {
            NavRetryCount = 0;
            StopNavMovement();
            BeginWaypointBehavior();
        }
        break;

    case EScheduleFollowState::Executing:
        TickWaypointBehavior(DeltaTime);
        break;

    case EScheduleFollowState::Idle:
    case EScheduleFollowState::Paused:
    default:
        break;
    }
}

// ============================================================
// 公共控制接口
// ============================================================

void UScheduleComponent::LoadSchedule(UDA_TargetSchedule* InSchedule)
{
    if (!InSchedule || !InSchedule->IsValidSchedule())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[ScheduleComponent] %s: LoadSchedule 失败 — 传入 Schedule 为空或无有效路径点"),
            *GetOwner()->GetName());
        return;
    }

    CurrentSchedule      = InSchedule;
    CurrentWaypointIndex = 0;
    FollowState          = EScheduleFollowState::Idle;
    NavRetryCount        = 0;
    bWaitingNavRetry     = false;
    PauseTimer           = 0.0f;
    LookDirIndex         = 0;
    LookTimer            = 0.0f;

    UE_LOG(LogTemp, Log,
        TEXT("[ScheduleComponent] %s: 日程加载完成 — CharID=%s Ch=%d TOD=%d 路径点数=%d"),
        *GetOwner()->GetName(),
        *InSchedule->CharacterID.ToString(),
        InSchedule->ChapterIndex,
        (uint8)InSchedule->TimeOfDay,
        InSchedule->GetWaypointCount());
}

void UScheduleComponent::StartFollowing()
{
    if (!HasValidSchedule())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[ScheduleComponent] %s: StartFollowing 失败 — 无有效日程，请先调用 LoadSchedule()"),
            *GetOwner()->GetName());
        return;
    }

    CurrentWaypointIndex = 0;
    NavRetryCount        = 0;
    bWaitingNavRetry     = false;

    // 启用 Tick
    PrimaryComponentTick.SetTickFunctionEnable(true);

    FollowState = EScheduleFollowState::Moving;
    MoveToCurrentWaypoint();

    UE_LOG(LogTemp, Log,
        TEXT("[ScheduleComponent] %s: StartFollowing — 开始向路径点 [0] 移动"),
        *GetOwner()->GetName());
}

void UScheduleComponent::PauseFollowing()
{
    if (FollowState == EScheduleFollowState::Idle ||
        FollowState == EScheduleFollowState::Paused)
    {
        return;
    }

    StopNavMovement();
    FollowState = EScheduleFollowState::Paused;

    UE_LOG(LogTemp, Log,
        TEXT("[ScheduleComponent] %s: PauseFollowing — 暂停于路径点 [%d]"),
        *GetOwner()->GetName(), CurrentWaypointIndex);
}

void UScheduleComponent::ResumeFollowing()
{
    if (FollowState != EScheduleFollowState::Paused)
    {
        return;
    }

    if (!HasValidSchedule())
    {
        FollowState = EScheduleFollowState::Idle;
        return;
    }

    // 如果当前已到达路径点（可能是 NARRATIVE_WAIT 暂停），直接执行行为
    // 否则重新开始移动
    if (HasArrivedAtCurrentWaypoint())
    {
        FollowState = EScheduleFollowState::Moving; // BeginWaypointBehavior 内部会切 Executing
        BeginWaypointBehavior();
    }
    else
    {
        FollowState = EScheduleFollowState::Moving;
        MoveToCurrentWaypoint();
    }

    UE_LOG(LogTemp, Log,
        TEXT("[ScheduleComponent] %s: ResumeFollowing — 从路径点 [%d] 继续"),
        *GetOwner()->GetName(), CurrentWaypointIndex);
}

void UScheduleComponent::ResetSchedule()
{
    StopNavMovement();
    CurrentWaypointIndex = 0;
    NavRetryCount        = 0;
    bWaitingNavRetry     = false;
    PauseTimer           = 0.0f;
    LookDirIndex         = 0;
    LookTimer            = 0.0f;
    FollowState          = EScheduleFollowState::Idle;

    UE_LOG(LogTemp, Log,
        TEXT("[ScheduleComponent] %s: ResetSchedule — 路线重置到路径点 [0]"),
        *GetOwner()->GetName());
}

// ============================================================
// S-035: 叙事触发点 ID 过滤接口 [AC-5]
// ============================================================

void UScheduleComponent::SetActiveTriggerIDs(const TArray<FName>& InIDs)
{
    ActiveNarrativeTriggerIDs.Empty();
    for (const FName& ID : InIDs)
    {
        if (ID != NAME_None)
        {
            ActiveNarrativeTriggerIDs.Add(ID);
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("[ScheduleComponent] %s: SetActiveTriggerIDs — 配置 %d 个有效触发 ID%s"),
        *GetOwner()->GetName(),
        ActiveNarrativeTriggerIDs.Num(),
        ActiveNarrativeTriggerIDs.Num() == 0
            ? TEXT("（降级：全部 ID 有效）")
            : TEXT(""));
}

bool UScheduleComponent::IsTriggerIDActive(FName TriggerID) const
{
    // NAME_None 始终无效
    if (TriggerID == NAME_None)
    {
        return false;
    }

    // 空集合 = 降级模式：全部非空 ID 视为有效（S03 未配置时向后兼容）
    if (ActiveNarrativeTriggerIDs.Num() == 0)
    {
        return true;
    }

    return ActiveNarrativeTriggerIDs.Contains(TriggerID);
}

// ============================================================
// 状态查询接口
// ============================================================

bool UScheduleComponent::HasValidSchedule() const
{
    return CurrentSchedule != nullptr && CurrentSchedule->IsValidSchedule();
}

bool UScheduleComponent::GetCurrentWaypoint(FScheduleWaypoint& OutWaypoint) const
{
    if (!HasValidSchedule())
    {
        return false;
    }
    return CurrentSchedule->GetWaypointAt(CurrentWaypointIndex, OutWaypoint);
}

// ============================================================
// 内部：移动逻辑
// ============================================================

void UScheduleComponent::MoveToCurrentWaypoint()
{
    FScheduleWaypoint Waypoint;
    if (!HasValidSchedule() || !CurrentSchedule->GetWaypointAt(CurrentWaypointIndex, Waypoint))
    {
        UE_LOG(LogTemp, Error,
            TEXT("[ScheduleComponent] %s: MoveToCurrentWaypoint — 无效路径点索引 [%d]"),
            *GetOwner()->GetName(), CurrentWaypointIndex);
        return;
    }

    const float Speed = ResolveMovementSpeed(Waypoint.MovementSpeed);
    const bool bMoveOK = RequestNavMoveTo(Waypoint.WorldPosition, Speed);

    if (!bMoveOK)
    {
        // 移动请求失败，启动重试计时
        NavRetryCount++;
        NavRetryTimer    = NavRetryDelay;
        bWaitingNavRetry = true;

        UE_LOG(LogTemp, Warning,
            TEXT("[ScheduleComponent] %s: NavMesh 移动请求失败，路径点 [%d]，%d s 后重试（%d/%d）"),
            *GetOwner()->GetName(), CurrentWaypointIndex,
            (int32)NavRetryDelay, NavRetryCount, MaxNavRetries);
    }
}

bool UScheduleComponent::HasArrivedAtCurrentWaypoint() const
{
    if (!HasValidSchedule() || !GetOwner()) { return false; }

    FScheduleWaypoint Waypoint;
    if (!CurrentSchedule->GetWaypointAt(CurrentWaypointIndex, Waypoint)) { return false; }

    const FVector ActorLoc = GetOwner()->GetActorLocation();
    // 仅比较水平距离（忽略 Z 轴差异，NavMesh 移动本身处理 Z）
    const float HorizDist = FVector::Dist2D(ActorLoc, Waypoint.WorldPosition);
    return HorizDist <= ArrivalTolerance;
}

bool UScheduleComponent::RequestNavMoveTo(const FVector& TargetLocation, float Speed)
{
    AActor* Owner = GetOwner();
    if (!Owner) { return false; }

    // 设置移动速度
    ACharacter* OwnerChar = Cast<ACharacter>(Owner);
    if (OwnerChar && OwnerChar->GetCharacterMovement())
    {
        OwnerChar->GetCharacterMovement()->MaxWalkSpeed = Speed;
    }

    // 通过 AIController 发起移动
    APawn* OwnerPawn = Cast<APawn>(Owner);
    if (!OwnerPawn) { return false; }

    AAIController* AIC = Cast<AAIController>(OwnerPawn->GetController());
    if (!AIC)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[ScheduleComponent] %s: RequestNavMoveTo — 无 AAIController，无法发起 NavMesh 移动"),
            *Owner->GetName());
        return false;
    }

    const FAIMoveRequest MoveReq(TargetLocation);
    const FPathFollowingRequestResult Result = AIC->MoveTo(MoveReq);

    // 接受 AlreadyAtGoal 和 RequestSuccessful 两种成功状态
    return (Result.Code == EPathFollowingRequestResult::RequestSuccessful ||
            Result.Code == EPathFollowingRequestResult::AlreadyAtGoal);
}

void UScheduleComponent::StopNavMovement()
{
    AActor* Owner = GetOwner();
    if (!Owner) { return; }

    APawn* OwnerPawn = Cast<APawn>(Owner);
    if (!OwnerPawn) { return; }

    AAIController* AIC = Cast<AAIController>(OwnerPawn->GetController());
    if (AIC)
    {
        AIC->StopMovement();
    }
}

float UScheduleComponent::ResolveMovementSpeed(EMovementSpeed WaypointSpeed) const
{
    // ALERT / SEARCHING 状态强制 FAST_WALK（GDD §3.2.3）
    AActor* Owner = GetOwner();
    if (Owner)
    {
        ATargetCharacter* TC = Cast<ATargetCharacter>(Owner);
        if (TC)
        {
            const ETargetAIState AIState = TC->GetCurrentAIState();
            if (AIState == ETargetAIState::TAS_Alert ||
                AIState == ETargetAIState::TAS_Searching)
            {
                return FastWalkSpeed;
            }
        }
    }

    // 普通状态：根据路径点配置选择速度
    return (WaypointSpeed == EMovementSpeed::FAST_WALK) ? FastWalkSpeed : WalkSpeed;
}

// ============================================================
// 内部：路径点行为执行
// ============================================================

void UScheduleComponent::BeginWaypointBehavior()
{
    FScheduleWaypoint Waypoint;
    if (!HasValidSchedule() || !CurrentSchedule->GetWaypointAt(CurrentWaypointIndex, Waypoint))
    {
        UE_LOG(LogTemp, Error,
            TEXT("[ScheduleComponent] %s: BeginWaypointBehavior — 无效路径点 [%d]"),
            *GetOwner()->GetName(), CurrentWaypointIndex);
        return;
    }

    FollowState = EScheduleFollowState::Executing;

    // 广播 OnWaypointReached
    OnWaypointReached.Broadcast(CurrentWaypointIndex, Waypoint);

    // NarrativeTriggerID 非空时，检查是否在有效列表中再广播（GDD §3.2.1, ADR-002, S-035/AC-5）
    if (Waypoint.NarrativeTriggerID != NAME_None)
    {
        if (IsTriggerIDActive(Waypoint.NarrativeTriggerID))
        {
            ATargetCharacter* TC = Cast<ATargetCharacter>(GetOwner());
            if (TC)
            {
                TC->OnNarrativeTriggerReached.Broadcast(Waypoint.NarrativeTriggerID);

                UE_LOG(LogTemp, Log,
                    TEXT("[ScheduleComponent] %s: 广播叙事触发 '%s'，路径点 [%d]"),
                    *GetOwner()->GetName(),
                    *Waypoint.NarrativeTriggerID.ToString(),
                    CurrentWaypointIndex);
            }
        }
        else
        {
            // AC-5: 不在有效列表中的 TriggerID — 跳过广播，直接记录日志
            UE_LOG(LogTemp, Verbose,
                TEXT("[ScheduleComponent] %s: 叙事触发 '%s' 不在本次运行有效列表中，跳过广播，路径点 [%d]"),
                *GetOwner()->GetName(),
                *Waypoint.NarrativeTriggerID.ToString(),
                CurrentWaypointIndex);
        }
    }

    // 根据 BehaviorType 初始化执行状态
    switch (Waypoint.BehaviorType)
    {
    case EWaypointBehavior::PASS_THROUGH:
        // 立即完成
        FinishWaypointBehavior();
        break;

    case EWaypointBehavior::PAUSE:
        PauseTimer = 0.0f;
        UE_LOG(LogTemp, Verbose,
            TEXT("[ScheduleComponent] %s: PAUSE %.1fs，路径点 [%d]"),
            *GetOwner()->GetName(), Waypoint.PauseDuration, CurrentWaypointIndex);
        break;

    case EWaypointBehavior::LOOK_AROUND:
        LookDirIndex = 0;
        LookTimer    = 0.0f;
        if (Waypoint.LookDirections.Num() == 0)
        {
            // 空方向列表：退化为 PASS_THROUGH
            UE_LOG(LogTemp, Warning,
                TEXT("[ScheduleComponent] %s: LOOK_AROUND LookDirections 为空，退化为 PASS_THROUGH，路径点 [%d]"),
                *GetOwner()->GetName(), CurrentWaypointIndex);
            FinishWaypointBehavior();
        }
        break;

    case EWaypointBehavior::NARRATIVE_WAIT:
        if (Waypoint.NarrativeTriggerID == NAME_None)
        {
            // NarrativeTriggerID 为空：退化为 PASS_THROUGH（叙事系统无法响应）
            UE_LOG(LogTemp, Warning,
                TEXT("[ScheduleComponent] %s: NARRATIVE_WAIT NarrativeTriggerID 为空，退化为 PASS_THROUGH，路径点 [%d]"),
                *GetOwner()->GetName(), CurrentWaypointIndex);
            FinishWaypointBehavior();
        }
        else if (!IsTriggerIDActive(Waypoint.NarrativeTriggerID))
        {
            // S-035/AC-5: TriggerID 不在本次运行有效列表中，跳过等待直接继续
            UE_LOG(LogTemp, Verbose,
                TEXT("[ScheduleComponent] %s: NARRATIVE_WAIT '%s' 未在有效列表中，跳过等待继续路线，路径点 [%d]"),
                *GetOwner()->GetName(),
                *Waypoint.NarrativeTriggerID.ToString(),
                CurrentWaypointIndex);
            FinishWaypointBehavior();
        }
        else
        {
            // 进入暂停等待叙事系统调用 ResumeFollowing()
            FollowState = EScheduleFollowState::Paused;
            UE_LOG(LogTemp, Log,
                TEXT("[ScheduleComponent] %s: NARRATIVE_WAIT — 等待叙事 '%s' 完成，路径点 [%d]"),
                *GetOwner()->GetName(),
                *Waypoint.NarrativeTriggerID.ToString(),
                CurrentWaypointIndex);
        }
        break;

    case EWaypointBehavior::INTERACT_WITH_PROP:
        // 当前占位：等同 PASS_THROUGH（S-034 填充真实交互逻辑）
        UE_LOG(LogTemp, Verbose,
            TEXT("[ScheduleComponent] %s: INTERACT_WITH_PROP（占位，等同 PASS_THROUGH），路径点 [%d]"),
            *GetOwner()->GetName(), CurrentWaypointIndex);
        FinishWaypointBehavior();
        break;

    default:
        UE_LOG(LogTemp, Warning,
            TEXT("[ScheduleComponent] %s: 未知 BehaviorType %d，退化为 PASS_THROUGH，路径点 [%d]"),
            *GetOwner()->GetName(), (uint8)Waypoint.BehaviorType, CurrentWaypointIndex);
        FinishWaypointBehavior();
        break;
    }
}

void UScheduleComponent::TickWaypointBehavior(float DeltaTime)
{
    FScheduleWaypoint Waypoint;
    if (!HasValidSchedule() || !CurrentSchedule->GetWaypointAt(CurrentWaypointIndex, Waypoint))
    {
        return;
    }

    switch (Waypoint.BehaviorType)
    {
    case EWaypointBehavior::PAUSE:
    {
        PauseTimer += DeltaTime;
        if (PauseTimer >= Waypoint.PauseDuration)
        {
            FinishWaypointBehavior();
        }
        break;
    }

    case EWaypointBehavior::LOOK_AROUND:
    {
        if (!Waypoint.LookDirections.IsValidIndex(LookDirIndex))
        {
            // 所有方向完成
            FinishWaypointBehavior();
            break;
        }

        const float TargetYaw = Waypoint.LookDirections[LookDirIndex].Yaw;
        const bool bAligned   = RotateTowardsYaw(TargetYaw, DeltaTime);

        if (bAligned)
        {
            // 当前方向已对齐，累积停留时间
            LookTimer += DeltaTime;
            if (LookTimer >= Waypoint.LookDurationPerDirection)
            {
                // 当前方向停留完成，推进到下一方向
                LookDirIndex++;
                LookTimer = 0.0f;

                if (!Waypoint.LookDirections.IsValidIndex(LookDirIndex))
                {
                    // 所有方向完成
                    FinishWaypointBehavior();
                }
            }
        }
        break;
    }

    // PASS_THROUGH / INTERACT_WITH_PROP / NARRATIVE_WAIT 在 BeginWaypointBehavior 处理，
    // 不会进入 Executing 的 Tick
    default:
        break;
    }
}

void UScheduleComponent::FinishWaypointBehavior()
{
    FScheduleWaypoint Waypoint;
    const bool bValidWaypoint = HasValidSchedule() &&
                                CurrentSchedule->GetWaypointAt(CurrentWaypointIndex, Waypoint);

    const bool bIsLoopEnd = bValidWaypoint && Waypoint.bIsLoopEnd;

    // 重置执行状态
    PauseTimer   = 0.0f;
    LookDirIndex = 0;
    LookTimer    = 0.0f;

    if (bIsLoopEnd)
    {
        OnScheduleLoopCompleted.Broadcast();
        UE_LOG(LogTemp, Log,
            TEXT("[ScheduleComponent] %s: 路线循环完成（路径点 [%d] bIsLoopEnd=true）"),
            *GetOwner()->GetName(), CurrentWaypointIndex);
    }

    AdvanceToNextWaypoint(bIsLoopEnd);
}

void UScheduleComponent::AdvanceToNextWaypoint(bool bCurrentIsLoopEnd)
{
    if (!HasValidSchedule()) { return; }

    if (bCurrentIsLoopEnd)
    {
        CurrentWaypointIndex = 0;
    }
    else
    {
        CurrentWaypointIndex++;
        // 防御性检查：越界时归零（正常情况应有 bIsLoopEnd 路径点）
        if (CurrentWaypointIndex >= CurrentSchedule->GetWaypointCount())
        {
            UE_LOG(LogTemp, Warning,
                TEXT("[ScheduleComponent] %s: 路径点索引越界 [%d >= %d]，归零（建议检查 bIsLoopEnd 配置）"),
                *GetOwner()->GetName(),
                CurrentWaypointIndex, CurrentSchedule->GetWaypointCount());
            CurrentWaypointIndex = 0;
        }
    }

    NavRetryCount    = 0;
    bWaitingNavRetry = false;
    FollowState      = EScheduleFollowState::Moving;
    MoveToCurrentWaypoint();
}

bool UScheduleComponent::RotateTowardsYaw(float TargetYaw, float DeltaTime)
{
    if (!GetOwner()) { return false; }

    const FRotator CurrentRot = GetOwner()->GetActorRotation();
    const float CurrentYaw    = CurrentRot.Yaw;
    const float YawDiff       = FMath::FindDeltaAngleDegrees(CurrentYaw, TargetYaw);

    if (FMath::Abs(YawDiff) <= LookYawTolerance)
    {
        return true; // 已对齐
    }

    // 平滑旋转速度：90 度/秒（可后续提取为可配置常数）
    constexpr float RotateSpeed = 90.0f;
    const float Step = FMath::Sign(YawDiff) * FMath::Min(FMath::Abs(YawDiff), RotateSpeed * DeltaTime);

    FRotator NewRot = CurrentRot;
    NewRot.Yaw      = FRotator::NormalizeAxis(CurrentYaw + Step);
    GetOwner()->SetActorRotation(NewRot);

    return false;
}
