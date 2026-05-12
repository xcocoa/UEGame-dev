// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-034 — 路人NPC人群代理 (Detour Crowd)
// File:  AIBehavior/Private/CrowdNPCCharacter.cpp
//
// ACrowdNPCCharacter 实现
// 详见 CrowdNPCCharacter.h 架构说明

#include "CrowdNPCCharacter.h"

// UE4 核心组件
#include "AIController.h"                       // Cast<AAIController>
#include "Components/SkeletalMeshComponent.h"   // GetMesh()->SetComponentTickEnabled
#include "Components/CapsuleComponent.h"        // GetCapsuleComponent()->SetCollisionProfileName
#include "GameFramework/CharacterMovementComponent.h"
#include "TimerManager.h"

// S-027 兴趣点数据类型（前向声明 + 完整类型，仅 cpp）
// UrbanLevelManager.h 定义了 FInterestPointData（与 S-027 InterestPointActor 共用）
#include "UrbanLevelManager.h"

// Detour Crowd AI Controller（UE4 内置）
#include "Navigation/CrowdFollowingComponent.h"
#include "AIController.h"

// ============================================================
// 构造函数
// ============================================================

ACrowdNPCCharacter::ACrowdNPCCharacter()
{
    // S-034: 路人 NPC 由 ADetourCrowdAIController 自动 Possess（UE4 内置）
    // AutoPossessAI = PlacedInWorldOrSpawned 确保 Spawned 后立即有 Controller
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

    // 初始状态：在对象池中（Hidden + 无 Tick）
    // UCrowdManagerComponent::InitializeCrowdPool 预分配时保持此状态
    SetActorHiddenInGame(true);
    PrimaryActorTick.bCanEverTick = false;  // UCrowdManagerComponent 统一管理 LOD 和激活

    // 初始碰撞配置（Full LOD 状态）
    // SkeletalMesh 默认开启 Tick（LOD_Full 状态下使用）
    if (GetMesh())
    {
        GetMesh()->SetComponentTickEnabled(true);
    }

    // 路人 NPC MVP 约束（GDD §3.6.5）:
    // 无 UAIPerceptionComponent — 路人不感知玩家
    // 初始行为为 WALKING
    CurrentBehavior = ECrowdNPCBehavior::PASSERBY_WALKING;
    CurrentLOD      = ECrowdNPCLODState::LOD_Full;
    bIsInPool       = true;
}

// ============================================================
// AActor Lifecycle
// ============================================================

void ACrowdNPCCharacter::BeginPlay()
{
    Super::BeginPlay();

    // 在对象池中的 NPC 保持隐藏状态
    // UCrowdManagerComponent::SpawnOrRecycleAgent() 调用 ActivateFromPool 时才显示
    if (bIsInPool)
    {
        SetActorHiddenInGame(true);
        SetActorTickEnabled(false);
    }
}

void ACrowdNPCCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // 清除停留计时器，防止 Actor 销毁后触发回调
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(StayTimerHandle);
    }

    Super::EndPlay(EndPlayReason);
}

// ============================================================
// 对象池接口实现
// ============================================================

void ACrowdNPCCharacter::ActivateFromPool(
    FVector SpawnLocation,
    ECrowdNPCBehavior InitialBehavior,
    const FInterestPointData& TargetPoint,
    float StayDuration)
{
    // 1. 设置位置
    SetActorLocation(SpawnLocation);

    // 2. 显示 + 开启 Actor Tick（即使路人本身无逻辑 Tick，维持 Controller 正常运行）
    SetActorHiddenInGame(false);
    SetActorTickEnabled(true);

    // 3. 更新状态标记
    bIsInPool = false;

    // 4. 重置 LOD 为 Full（激活后由 UCrowdManagerComponent 每帧重新评估）
    SetLODState(ECrowdNPCLODState::LOD_Full);

    // 5. 配置行为
    if (InitialBehavior != ECrowdNPCBehavior::PASSERBY_WALKING)
    {
        SetTargetInterestPoint(TargetPoint, StayDuration);
    }
    else
    {
        // WALKING 行为——清空兴趣点缓存
        CachedInterestPointID = NAME_None;
        CachedTargetLocation  = FVector::ZeroVector;
    }

    // 6. 设置行为（SetBehavior 内部会发送移动命令）
    SetBehavior(InitialBehavior);
}

void ACrowdNPCCharacter::DeactivateToPool()
{
    // 1. 清除停留计时器
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(StayTimerHandle);
    }

    // 2. 隐藏 + 关闭 Tick
    SetActorHiddenInGame(true);
    SetActorTickEnabled(false);

    // 3. 停止移动命令（通知 AI Controller 取消当前移动请求）
    if (AAIController* AIC = Cast<AAIController>(GetController()))
    {
        AIC->StopMovement();
    }

    // 4. 重置状态
    bIsInPool = true;
    CurrentBehavior = ECrowdNPCBehavior::PASSERBY_WALKING;
    CurrentLOD      = ECrowdNPCLODState::LOD_Full;

    // 5. 清空兴趣点引用（防止影响下次复用）
    CachedInterestPointID = NAME_None;
    CachedTargetLocation  = FVector::ZeroVector;
}

// ============================================================
// LOD 控制接口实现
// ============================================================

void ACrowdNPCCharacter::SetLODState(ECrowdNPCLODState NewLODState)
{
    if (CurrentLOD == NewLODState)
    {
        return;  // 状态未变，跳过无效切换
    }

    CurrentLOD = NewLODState;

    switch (NewLODState)
    {
    case ECrowdNPCLODState::LOD_Full:
        ApplyFullLOD();
        break;

    case ECrowdNPCLODState::LOD_Simplified:
        ApplySimplifiedLOD();
        break;

    case ECrowdNPCLODState::LOD_Culled:
        ApplyCulledLOD();
        break;
    }
}

void ACrowdNPCCharacter::ApplyFullLOD()
{
    // 确保 NPC 可见（从 Culled 回 Full 时需要恢复可见性）
    SetActorHiddenInGame(false);

    // 恢复 SkeletalMesh Tick（动画）
    if (USkeletalMeshComponent* Mesh = GetMesh())
    {
        Mesh->SetComponentTickEnabled(true);
    }

    // 恢复正常碰撞 Profile（Pawn：胶囊体 BlockAll + Mesh OverlapAll）
    if (UCapsuleComponent* Capsule = GetCapsuleComponent())
    {
        Capsule->SetCollisionProfileName(TEXT("Pawn"));
    }
}

void ACrowdNPCCharacter::ApplySimplifiedLOD()
{
    // 不改变可见性（Simplified 仍然渲染，只是关闭骨骼动画）

    // 关闭 SkeletalMesh Tick（骨骼动画更新停止，节省 CPU）
    if (USkeletalMeshComponent* Mesh = GetMesh())
    {
        Mesh->SetComponentTickEnabled(false);
    }

    // 碰撞保持正常（Simplified 距离仍需参与 Detour Crowd 避让）
    // 仅关闭动画，不简化碰撞——路人在 1500-3000cm 范围内仍可能与玩家接近
}

void ACrowdNPCCharacter::ApplyCulledLOD()
{
    // 隐藏 Actor（不渲染）
    // 注意：位置数据由 UCrowdManagerComponent 维护，密度计算仍使用 GetActorLocation()
    SetActorHiddenInGame(true);

    // 关闭 SkeletalMesh Tick（无渲染时无需动画）
    if (USkeletalMeshComponent* Mesh = GetMesh())
    {
        Mesh->SetComponentTickEnabled(false);
    }

    // 停止移动命令（Culled 区域 NPC 暂停移动，减少 AI 开销）
    // 注意：Detour Crowd 寻路仍在 Controller 中运行；此处仅暂停外观更新
    // GDD §3.6.5 MVP: Culled NPC 位置冻结（不再更新移动目标）
    if (AAIController* AIC = Cast<AAIController>(GetController()))
    {
        AIC->StopMovement();
    }
}

// ============================================================
// 行为状态接口实现
// ============================================================

void ACrowdNPCCharacter::SetBehavior(ECrowdNPCBehavior NewBehavior)
{
    CurrentBehavior = NewBehavior;

    switch (NewBehavior)
    {
    case ECrowdNPCBehavior::PASSERBY_WALKING:
        // WALKING：移动目标由 UCrowdManagerComponent 设置（随机 NavMesh 点）
        // 此处仅重置内部状态；实际目标点由外部 RequestMoveTo 注入
        CachedTargetLocation  = FVector::ZeroVector;
        CachedInterestPointID = NAME_None;
        break;

    case ECrowdNPCBehavior::PASSERBY_STANDING:
    case ECrowdNPCBehavior::PASSERBY_SITTING:
        // STANDING / SITTING：移动到 CachedTargetLocation（由 SetTargetInterestPoint 预设）
        // 此处仅触发移动命令（兴趣点位置已在 ActivateFromPool → SetTargetInterestPoint 时设置）
        if (!CachedTargetLocation.IsZero())
        {
            RequestMoveTo(CachedTargetLocation);
        }
        break;
    }
}

void ACrowdNPCCharacter::SetTargetInterestPoint(const FInterestPointData& PointData, float StayDuration)
{
    // 仅 STANDING / SITTING 行为使用兴趣点
    if (CurrentBehavior == ECrowdNPCBehavior::PASSERBY_WALKING)
    {
        return;  // WALKING NPC 不使用兴趣点（静默忽略）
    }

    // 缓存兴趣点信息
    CachedTargetLocation  = PointData.Location;
    CachedInterestPointID = PointData.PointID;

    // 发送移动命令
    RequestMoveTo(PointData.Location);

    // 设置停留计时器（时间到后通知 UCrowdManagerComponent）
    if (StayDuration > 0.0f && GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(StayTimerHandle);  // 防止重复
        GetWorld()->GetTimerManager().SetTimer(
            StayTimerHandle,
            this,
            &ACrowdNPCCharacter::OnStayDurationExpired,
            StayDuration,
            false  // 不循环，仅触发一次
        );
    }
}

// ============================================================
// 内部辅助方法实现
// ============================================================

void ACrowdNPCCharacter::OnStayDurationExpired()
{
    // 清空兴趣点引用（停留结束）
    CachedInterestPointID = NAME_None;

    // 通知 UCrowdManagerComponent 重新分配此 NPC 的行为
    // 查找宿主组件的方式：通过 UWorld 查找 AUrbanLevelManager，再获取其 UCrowdManagerComponent
    // 此处使用 AActor 接口直接通知（简化实现，避免循环依赖）
    // UCrowdManagerComponent 实现中监听此行为变化，实际由 Manager 的 Timer 处理复用逻辑
    // MVP: 停留结束后切换为 WALKING 行为，等待下次 Manager 统一分配
    SetBehavior(ECrowdNPCBehavior::PASSERBY_WALKING);

    // 在 Manager 的下一帧 LOD 更新周期中，Manager 检测到此 NPC 行为变化后会重新分配目标点
    // （UCrowdManagerComponent 维护 ActiveAgents 列表，定期为 WALKING NPC 设置新目标）
}

void ACrowdNPCCharacter::RequestMoveTo(FVector Destination)
{
    AAIController* AIC = Cast<AAIController>(GetController());
    if (!AIC)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("ACrowdNPCCharacter::RequestMoveTo — No AIController on %s. "
                    "Ensure AutoPossessAI is set and ADetourCrowdAIController is configured."),
               *GetName());
        return;
    }

    // 使用 MoveToLocation（Detour Crowd Controller 内部使用 UCrowdFollowingComponent）
    // AcceptanceRadius = 50cm（到达目标点停止条件）
    // bStopOnOverlap = true（防止 NPC 叠堆在目标点）
    const float AcceptanceRadius = 50.0f;
    AIC->MoveToLocation(
        Destination,
        AcceptanceRadius,
        /* bStopOnOverlap = */ true,
        /* bUsePathfinding = */ true,
        /* bProjectDestinationToNavigation = */ true
    );
}
