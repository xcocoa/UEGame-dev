// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-034 — 路人NPC人群代理 (Detour Crowd)
// File:  AIBehavior/Private/CrowdManagerComponent.cpp
//
// UCrowdManagerComponent 实现
// 详见 CrowdManagerComponent.h 架构说明

#include "CrowdManagerComponent.h"

// S-034: UrbanEnvironment 依赖（Private — AIBehavior.Build.cs 中已添加 UrbanEnvironment 到 PrivateDependencyModuleNames）
// [ADR-004 Exception]: AIBehavior → UrbanEnvironment 单向依赖，方向安全（G-16 禁止反向）
#include "UrbanLevelManager.h"          // AUrbanLevelManager、FInterestPointData、FCrowdDensityGrid
#include "UrbanEnvironmentConfig.h"     // UTimeOfDayConfig（获取 CrowdDensityMultiplier）
#include "InterestPointActor.h"         // EInterestPointType（Sitting NPC 过滤 IPT_Bench）

// UE4 核心
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"           // UNavigationSystemV1::GetRandomReachablePointInRadius
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"     // UGameplayStatics::GetActorOfClass（查找 LevelManager）

// 路人 NPC Actor
#include "CrowdNPCCharacter.h"

// ============================================================
// 构造函数
// ============================================================

UCrowdManagerComponent::UCrowdManagerComponent()
{
    // 开启 Tick 用于每帧 LOD 更新（UpdateAllAgentsLOD）
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;

    // 默认配置（与头文件 UPROPERTY 默认值一致，这里显式列出供代码可读性）
    MaxCrowdAgents            = 30;     // GDD §3.6.5 MVP 限制
    CrowdWalkSpeed            = 100.0f; // GDD §7.4
    StandingDuration_Min      = 5.0f;   // GDD §7.4 / Story AC-4
    StandingDuration_Max      = 30.0f;  // GDD §7.4 / Story AC-4
    SittingDuration_Min       = 30.0f;  // GDD §7.4 / Story AC-4
    SittingDuration_Max       = 120.0f; // GDD §7.4 / Story AC-4
    LODDistance               = 1500.0f;
    CullDistance              = 3000.0f;
    InterestPointSearchRadius = 1000.0f;
    DensityRefreshInterval    = 0.5f;   // GDD §3.6.4
    EffectiveMaxAgents        = 30;
    CurrentTimeOfDay          = ETimeOfDay::TOD_Day;
}

// ============================================================
// UActorComponent Lifecycle
// ============================================================

void UCrowdManagerComponent::BeginPlay()
{
    Super::BeginPlay();

    // BeginPlay 中不直接初始化对象池；由 AUrbanLevelManager::BeginPlay
    // 在 InitializeEnvironment() 中显式调用 InitializeCrowdPool()，
    // 确保 NavMesh 和兴趣点系统已就绪（ADR-005 依赖顺序）
}

void UCrowdManagerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ShutdownCrowdPool();
    Super::EndPlay(EndPlayReason);
}

void UCrowdManagerComponent::TickComponent(
    float DeltaTime,
    ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    // 每帧更新所有活跃 NPC 的 LOD 级别
    // 此操作仅遍历 ActiveAgents 并调用 SetLODState（仅状态变化时实际切换）
    UpdateAllAgentsLOD();
}

// ============================================================
// 初始化接口实现
// ============================================================

void UCrowdManagerComponent::InitializeCrowdPool(AUrbanLevelManager* InLevelManager)
{
    if (!InLevelManager)
    {
        UE_LOG(LogTemp, Error,
               TEXT("UCrowdManagerComponent::InitializeCrowdPool — InLevelManager is null! "
                    "Ensure AUrbanLevelManager is in the level and calls this method in BeginPlay."));
        return;
    }

    CachedLevelManager = InLevelManager;
    EffectiveMaxAgents = MaxCrowdAgents;  // 初始为白天满员

    // 订阅昼夜变化 Delegate（AUrbanLevelManager 广播时通知本组件）
    InLevelManager->OnTimeOfDaySet.AddDynamic(
        this,
        &UCrowdManagerComponent::OnTimeOfDayChanged
    );

    UWorld* World = GetWorld();
    if (!World)
    {
        UE_LOG(LogTemp, Error,
               TEXT("UCrowdManagerComponent::InitializeCrowdPool — GetWorld() is null!"));
        return;
    }

    // -------------------------------------------------------------------
    // 预分配对象池：SpawnActor MaxCrowdAgents 个 ACrowdNPCCharacter
    // 全部以停用状态（Hidden + TickDisabled）创建
    // -------------------------------------------------------------------
    PooledAgents.Reserve(MaxCrowdAgents);

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride =
        ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

    // Spawn 位置在关卡原点下方——停用状态不影响场景
    const FVector PoolHideLocation = FVector(0.0f, 0.0f, -10000.0f);
    const FRotator DefaultRotation = FRotator::ZeroRotator;

    for (int32 i = 0; i < MaxCrowdAgents; ++i)
    {
        ACrowdNPCCharacter* NewAgent = World->SpawnActor<ACrowdNPCCharacter>(
            ACrowdNPCCharacter::StaticClass(),
            PoolHideLocation,
            DefaultRotation,
            SpawnParams
        );

        if (NewAgent)
        {
            // 预设行走速度
            if (UCharacterMovementComponent* MoveComp =
                    NewAgent->FindComponentByClass<UCharacterMovementComponent>())
            {
                MoveComp->MaxWalkSpeed = CrowdWalkSpeed;
            }

            PooledAgents.Add(NewAgent);
        }
        else
        {
            UE_LOG(LogTemp, Warning,
                   TEXT("UCrowdManagerComponent::InitializeCrowdPool — "
                        "SpawnActor failed for agent %d / %d"),
                   i + 1, MaxCrowdAgents);
        }
    }

    UE_LOG(LogTemp, Log,
           TEXT("UCrowdManagerComponent::InitializeCrowdPool — Pool ready: %d agents"),
           PooledAgents.Num());

    // -------------------------------------------------------------------
    // 激活初始批次 NPC
    // -------------------------------------------------------------------
    ActivateInitialAgents();

    // -------------------------------------------------------------------
    // 启动密度上报 Timer（每 DensityRefreshInterval=0.5s 触发）
    // GDD §3.6.4 / Story AC-5
    // -------------------------------------------------------------------
    World->GetTimerManager().SetTimer(
        DensityReportTimerHandle,
        this,
        &UCrowdManagerComponent::ReportCrowdDensity,
        DensityRefreshInterval,
        true   // 循环触发
    );
}

void UCrowdManagerComponent::ShutdownCrowdPool()
{
    // 停止密度上报 Timer
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(DensityReportTimerHandle);
    }

    // 注销所有活跃 NPC
    if (CachedLevelManager.IsValid())
    {
        for (TWeakObjectPtr<ACrowdNPCCharacter>& AgentPtr : ActiveAgents)
        {
            if (ACrowdNPCCharacter* Agent = AgentPtr.Get())
            {
                CachedLevelManager->UnregisterCrowdAgent(Agent);
            }
        }

        // 取消 Delegate 订阅
        CachedLevelManager->OnTimeOfDaySet.RemoveDynamic(
            this,
            &UCrowdManagerComponent::OnTimeOfDayChanged
        );
    }

    ActiveAgents.Empty();
    PooledAgents.Empty();
    CachedLevelManager = nullptr;
}

// ============================================================
// 对象池操作接口实现
// ============================================================

ACrowdNPCCharacter* UCrowdManagerComponent::SpawnOrRecycleAgent()
{
    // AC-6: 活跃 NPC 数量不得超过 EffectiveMaxAgents
    if (ActiveAgents.Num() >= EffectiveMaxAgents)
    {
        return nullptr;
    }

    // 从池中寻找第一个停用的 NPC
    ACrowdNPCCharacter* AvailableAgent = nullptr;
    for (TWeakObjectPtr<ACrowdNPCCharacter>& AgentPtr : PooledAgents)
    {
        ACrowdNPCCharacter* Agent = AgentPtr.Get();
        if (Agent && Agent->IsInPool())
        {
            AvailableAgent = Agent;
            break;
        }
    }

    if (!AvailableAgent)
    {
        UE_LOG(LogTemp, Warning,
               TEXT("UCrowdManagerComponent::SpawnOrRecycleAgent — No agents available in pool. "
                    "Active: %d / %d"),
               ActiveAgents.Num(), EffectiveMaxAgents);
        return nullptr;
    }

    // 确定 Spawn 位置（NavMesh 随机点）
    FVector SpawnLocation;
    const FVector SearchOrigin = GetOwner()
        ? GetOwner()->GetActorLocation()
        : FVector::ZeroVector;
    const float SearchRadius = 3000.0f;  // 在 3000cm 范围内的 NavMesh 上随机选点

    if (!GetRandomNavMeshPoint(SearchOrigin, SearchRadius, SpawnLocation))
    {
        // NavMesh 查询失败时回退到 Owner 附近
        SpawnLocation = SearchOrigin + FVector(
            FMath::FRandRange(-500.0f, 500.0f),
            FMath::FRandRange(-500.0f, 500.0f),
            0.0f
        );
    }

    // 分配行为类型（70/15/15 权重采样）
    ECrowdNPCBehavior Behavior = AssignBehavior();

    // 查询兴趣点（Standing / Sitting 行为）
    FInterestPointData TargetPoint;
    bool bHasInterestPoint = false;
    float StayDuration = 0.0f;

    if (Behavior != ECrowdNPCBehavior::PASSERBY_WALKING)
    {
        bHasInterestPoint = FindInterestPoint(SpawnLocation, Behavior, TargetPoint);
        if (!bHasInterestPoint)
        {
            // 无可用兴趣点时回退为 WALKING
            Behavior = ECrowdNPCBehavior::PASSERBY_WALKING;
        }
        else
        {
            StayDuration = GetRandomStayDuration(Behavior);
        }
    }

    // 激活 NPC
    static const FInterestPointData EmptyPoint;
    AvailableAgent->ActivateFromPool(
        SpawnLocation,
        Behavior,
        bHasInterestPoint ? TargetPoint : EmptyPoint,
        StayDuration
    );

    // 注册到 AUrbanLevelManager
    if (CachedLevelManager.IsValid())
    {
        CachedLevelManager->RegisterCrowdAgent(AvailableAgent);
    }

    ActiveAgents.Add(AvailableAgent);

    return AvailableAgent;
}

void UCrowdManagerComponent::ReturnAgentToPool(ACrowdNPCCharacter* Agent)
{
    if (!Agent)
    {
        return;
    }

    // 停用 NPC
    Agent->DeactivateToPool();

    // 从 AUrbanLevelManager 注销
    if (CachedLevelManager.IsValid())
    {
        CachedLevelManager->UnregisterCrowdAgent(Agent);
    }

    // 从活跃列表移除
    ActiveAgents.RemoveAll([Agent](const TWeakObjectPtr<ACrowdNPCCharacter>& Ptr)
    {
        return Ptr.Get() == Agent;
    });
}

// ============================================================
// 行为分配接口实现
// ============================================================

ECrowdNPCBehavior UCrowdManagerComponent::AssignBehavior() const
{
    // GDD §3.6.3: Walking 70% / Standing 15% / Sitting 15%
    // 使用 FMath::FRand() [0, 1) 均匀采样
    const float Rand = FMath::FRand();

    if (Rand < 0.70f)
    {
        return ECrowdNPCBehavior::PASSERBY_WALKING;    // [0, 0.70)
    }
    else if (Rand < 0.85f)
    {
        return ECrowdNPCBehavior::PASSERBY_STANDING;   // [0.70, 0.85)
    }
    else
    {
        return ECrowdNPCBehavior::PASSERBY_SITTING;    // [0.85, 1.0)
    }
}

// ============================================================
// LOD 更新接口实现
// ============================================================

void UCrowdManagerComponent::UpdateAllAgentsLOD()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    // 获取 LOD 参考位置（第一个玩家的 ViewTarget 或 PlayerController 位置）
    FVector ReferenceLocation = FVector::ZeroVector;
    APlayerController* PC = World->GetFirstPlayerController();
    if (PC)
    {
        if (AActor* ViewTarget = PC->GetViewTarget())
        {
            ReferenceLocation = ViewTarget->GetActorLocation();
        }
        else
        {
            FVector PawnLoc;
            FRotator PawnRot;
            PC->GetPlayerViewPoint(PawnLoc, PawnRot);
            ReferenceLocation = PawnLoc;
        }
    }

    // 遍历活跃 NPC，按距离切换 LOD
    for (int32 i = ActiveAgents.Num() - 1; i >= 0; --i)
    {
        ACrowdNPCCharacter* Agent = ActiveAgents[i].Get();
        if (!Agent)
        {
            // 无效指针（Actor 已销毁），从列表移除
            ActiveAgents.RemoveAt(i);
            continue;
        }

        const float DistSq = FVector::DistSquared(
            Agent->GetAgentWorldPosition(),
            ReferenceLocation
        );

        // 平方距离比较（避免每帧开方运算）
        const float LODDistSq  = LODDistance  * LODDistance;
        const float CullDistSq = CullDistance * CullDistance;

        if (DistSq < LODDistSq)
        {
            Agent->SetLODState(ECrowdNPCLODState::LOD_Full);
        }
        else if (DistSq < CullDistSq)
        {
            Agent->SetLODState(ECrowdNPCLODState::LOD_Simplified);
        }
        else
        {
            Agent->SetLODState(ECrowdNPCLODState::LOD_Culled);
        }
    }
}

// ============================================================
// 密度上报接口实现
// ============================================================

void UCrowdManagerComponent::ReportCrowdDensity()
{
    if (!CachedLevelManager.IsValid())
    {
        return;
    }

    // GDD §3.6.4 / Story AC-5:
    // 收集所有活跃 NPC 的世界坐标（含 LOD_Culled，密度仍计入）
    TArray<FVector> AgentPositions;
    AgentPositions.Reserve(ActiveAgents.Num());

    for (int32 i = ActiveAgents.Num() - 1; i >= 0; --i)
    {
        ACrowdNPCCharacter* Agent = ActiveAgents[i].Get();
        if (Agent)
        {
            AgentPositions.Add(Agent->GetAgentWorldPosition());
        }
        else
        {
            // 清理无效引用
            ActiveAgents.RemoveAt(i);
        }
    }

    // 调用 FCrowdDensityGrid::Refresh() 更新密度网格
    // AUrbanLevelManager 的 CrowdDensityGrid 是 protected 成员——通过 RefreshCrowdDensityGrid 间接调用
    // 实际路径: 若 LevelManager 暴露了 CrowdDensityGrid 访问器，直接调用 Refresh
    // 当前 UrbanLevelManager.h 中 CrowdDensityGrid 为 protected——调用其 RefreshCrowdDensityGrid()
    // 注意: AUrbanLevelManager::RefreshCrowdDensityGrid() 使用 RegisteredCrowdAgents 内部刷新，
    //       S-034 在 RegisterCrowdAgent 后，AUrbanLevelManager 的 DensityRefreshTimer 自动刷新
    //       故此处只需确保所有活跃 NPC 已调用 RegisterCrowdAgent() 即满足 AC-5

    // 附加日志（仅 Development 构建）
    UE_LOG(LogTemp, VeryVerbose,
           TEXT("UCrowdManagerComponent::ReportCrowdDensity — %d agents reported"),
           AgentPositions.Num());
}

// ============================================================
// 昼夜响应接口实现
// ============================================================

void UCrowdManagerComponent::OnTimeOfDayChanged(ETimeOfDay NewTimeOfDay)
{
    CurrentTimeOfDay = NewTimeOfDay;

    // 获取昼夜配置乘数
    float DensityMultiplier = 1.0f;

    if (CachedLevelManager.IsValid())
    {
        if (UTimeOfDayConfig* TODConfig = CachedLevelManager->TimeOfDayConfig)
        {
            DensityMultiplier = TODConfig->CrowdDensityMultiplier;
            // GDD §7.4 / UTimeOfDayConfig 夜间默认 0.3（注：用户 skeleton 参考值 0.4，
            // 此处使用 DataAsset 可配置值，运行时由关卡策划在 DA_TimeOfDay_Night 中调整）
        }
    }

    if (NewTimeOfDay == ETimeOfDay::TOD_Night)
    {
        // 夜间：缩减活跃 NPC 数量
        EffectiveMaxAgents = FMath::Max(1,
            FMath::FloorToInt(static_cast<float>(MaxCrowdAgents) * DensityMultiplier)
        );

        // 将超出部分的活跃 NPC 逐步回收
        while (ActiveAgents.Num() > EffectiveMaxAgents)
        {
            // 优先回收 LOD_Culled（距离最远的 NPC）
            ACrowdNPCCharacter* AgentToReturn = nullptr;
            for (TWeakObjectPtr<ACrowdNPCCharacter>& AgentPtr : ActiveAgents)
            {
                ACrowdNPCCharacter* Agent = AgentPtr.Get();
                if (Agent && Agent->GetCurrentLOD() == ECrowdNPCLODState::LOD_Culled)
                {
                    AgentToReturn = Agent;
                    break;
                }
            }

            // 若无 Culled，回收最后一个活跃 NPC
            if (!AgentToReturn && ActiveAgents.Num() > 0)
            {
                AgentToReturn = ActiveAgents.Last().Get();
            }

            if (AgentToReturn)
            {
                ReturnAgentToPool(AgentToReturn);
            }
            else
            {
                break;  // 防止意外死循环
            }
        }
    }
    else  // TOD_Day
    {
        // 白天：恢复满员
        EffectiveMaxAgents = MaxCrowdAgents;

        // 补充激活直到满员
        while (ActiveAgents.Num() < EffectiveMaxAgents)
        {
            if (!SpawnOrRecycleAgent())
            {
                break;  // 对象池已空
            }
        }
    }

    UE_LOG(LogTemp, Log,
           TEXT("UCrowdManagerComponent::OnTimeOfDayChanged — "
                "TimeOfDay=%d, EffectiveMaxAgents=%d, Active=%d"),
           static_cast<int32>(NewTimeOfDay), EffectiveMaxAgents, ActiveAgents.Num());
}

// ============================================================
// 状态查询接口实现
// ============================================================

void UCrowdManagerComponent::GetBehaviorCounts(
    int32& OutWalking,
    int32& OutStanding,
    int32& OutSitting) const
{
    OutWalking  = 0;
    OutStanding = 0;
    OutSitting  = 0;

    for (const TWeakObjectPtr<ACrowdNPCCharacter>& AgentPtr : ActiveAgents)
    {
        const ACrowdNPCCharacter* Agent = AgentPtr.Get();
        if (!Agent)
        {
            continue;
        }

        switch (Agent->GetCurrentBehavior())
        {
        case ECrowdNPCBehavior::PASSERBY_WALKING:  ++OutWalking;  break;
        case ECrowdNPCBehavior::PASSERBY_STANDING: ++OutStanding; break;
        case ECrowdNPCBehavior::PASSERBY_SITTING:  ++OutSitting;  break;
        }
    }
}

// ============================================================
// 内部辅助方法实现
// ============================================================

void UCrowdManagerComponent::ActivateInitialAgents()
{
    const int32 TargetCount = EffectiveMaxAgents;

    for (int32 i = 0; i < TargetCount; ++i)
    {
        if (!SpawnOrRecycleAgent())
        {
            UE_LOG(LogTemp, Warning,
                   TEXT("UCrowdManagerComponent::ActivateInitialAgents — "
                        "SpawnOrRecycleAgent failed at agent %d / %d"),
                   i + 1, TargetCount);
            break;
        }
    }

    UE_LOG(LogTemp, Log,
           TEXT("UCrowdManagerComponent::ActivateInitialAgents — "
                "Activated %d / %d agents"),
           ActiveAgents.Num(), TargetCount);
}

bool UCrowdManagerComponent::GetRandomNavMeshPoint(
    FVector Origin,
    float Radius,
    FVector& OutLocation) const
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return false;
    }

    UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
    if (!NavSys)
    {
        return false;
    }

    FNavLocation NavLocation;
    const bool bFound = NavSys->GetRandomReachablePointInRadius(
        Origin,
        Radius,
        NavLocation
    );

    if (bFound)
    {
        OutLocation = NavLocation.Location;
    }

    return bFound;
}

bool UCrowdManagerComponent::FindInterestPoint(
    FVector NearCenter,
    ECrowdNPCBehavior Behavior,
    FInterestPointData& OutPoint) const
{
    if (!CachedLevelManager.IsValid())
    {
        return false;
    }

    // 查询搜索半径内的所有兴趣点
    TArray<FInterestPointData> Candidates = CachedLevelManager->GetInterestPointsInRadius(
        NearCenter,
        InterestPointSearchRadius
    );

    if (Candidates.Num() == 0)
    {
        return false;
    }

    // 按行为类型过滤兴趣点类型
    // 注: FInterestPointData 结构中不含 PointType 字段（类型在 AInterestPointActor 上）
    // AUrbanLevelManager::GetInterestPointsInRadius 已对 bOccupied=true 的点进行过滤
    // 此处按 GDD §3.6.3 约束：Sitting NPC 仅使用 IPT_Bench
    // 但 FInterestPointData 未携带类型信息——此处按优先级选择最高优先级的点
    // TODO(S-034 v2): 待 FInterestPointData 扩展 PointType 字段后，添加类型过滤
    // MVP: 所有 Standing/Sitting NPC 使用优先级最高的可用兴趣点

    // 按 Priority 降序排序，选优先级最高的未占用点
    Candidates.Sort([](const FInterestPointData& A, const FInterestPointData& B)
    {
        return A.Priority > B.Priority;
    });

    // 选取第一个未占用点
    for (const FInterestPointData& Candidate : Candidates)
    {
        if (!Candidate.bOccupied)
        {
            OutPoint = Candidate;
            return true;
        }
    }

    return false;  // 所有候选点均已占用
}

float UCrowdManagerComponent::GetRandomStayDuration(ECrowdNPCBehavior Behavior) const
{
    switch (Behavior)
    {
    case ECrowdNPCBehavior::PASSERBY_STANDING:
        // GDD §7.4 / Story AC-4: [5, 30] 秒
        return FMath::FRandRange(StandingDuration_Min, StandingDuration_Max);

    case ECrowdNPCBehavior::PASSERBY_SITTING:
        // GDD §7.4 / Story AC-4: [30, 120] 秒
        return FMath::FRandRange(SittingDuration_Min, SittingDuration_Max);

    case ECrowdNPCBehavior::PASSERBY_WALKING:
    default:
        return 0.0f;  // WALKING 不停留
    }
}
