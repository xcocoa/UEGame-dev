// UrbanLevelManager.cpp
// S-022 ~ S-023, S-028: AUrbanLevelManager 实现
// Story: S-022, S-023, S-028 | Epic: E-004 城市环境系统
//
// S-022: 骨架、生命周期、注册表占位
// S-023: NavMesh 验证 + 路径点收集 + FindPath / ProjectToNavMesh 实现
// S-028: S01/S02 空间查询接口集成（E-004 终端 Story）
//   - IsLineOfSightBlocked / IsLineOfSightBlockedByEnvironment 实现
//   - IsWithinMissionBoundary 实现（遍历 MISSION_BOUNDARY 类型触发器）
//   - GetEffectiveOcclusionAtPosition 实现（委托 QueryBestCoverPoint）
//   - GetInterestPointsInRadius 实现（遍历 InterestPointRegistry）
//   - RegisterAreaTrigger / UnregisterAreaTrigger 实现
//   - RegisterInterestPoint / UnregisterInterestPoint 实现
//   - InitializeEnvironment 扩展：防御性收集 AreaTrigger 和 InterestPoint

#include "UrbanLevelManager.h"
#include "CoverPointActor.h"                             // S-024: ACoverPointActor
#include "WaypointActor.h"                              // S-023: AWaypointActor
#include "AreaTriggerActor.h"                            // S-028: AAreaTriggerActor (RegisterAreaTrigger)
#include "InterestPointActor.h"                          // S-028: AInterestPointActor (RegisterInterestPoint)
#include "Types/ObserverStructs.h"                       // FRunConfig (from S05/ObserverCore)
#include "Kismet/GameplayStatics.h"                      // UGameplayStatics (GetAllActorsOfClass)
#include "NavigationSystem.h"                            // UNavigationSystemV1, FNavigationSystem
#include "NavigationPath.h"                              // UNavigationPath
#include "AI/NavigationSystemBase.h"                     // FNavLocation
#include "NavMesh/RecastNavMesh.h"                       // ARecastNavMesh — S-023 NavMesh 验证
#include "Engine/World.h"                                // UWorld::LineTraceTestByChannel — S-028 LoS
#include "CollisionQueryParams.h"                        // FCollisionQueryParams — S-028 LoS ignore Pawn

// ============================================================
// 构造函数
// ============================================================

AUrbanLevelManager::AUrbanLevelManager()
    : CurrentTimeOfDay(ETimeOfDay::TOD_Day)
    , TotalActiveAgents(0)
    , bEnvironmentReady(false)
{
    // UrbanLevelManager 不需要每帧 Tick（密度刷新使用 FTimerHandle）
    PrimaryActorTick.bCanEverTick = false;
}

// ============================================================
// AActor Lifecycle
// ============================================================

void AUrbanLevelManager::BeginPlay()
{
    Super::BeginPlay();

    // ---------------------------------------------------------
    // ADR-001: 关卡单例守卫
    // 确保同一关卡中只有一个 AUrbanLevelManager 实例
    // ---------------------------------------------------------
    // TODO(S-022 验证): 启用单例守卫
    // TArray<AActor*> ExistingManagers;
    // UGameplayStatics::GetAllActorsOfClass(this, AUrbanLevelManager::StaticClass(), ExistingManagers);
    // ensureAlwaysMsgf(ExistingManagers.Num() <= 1,
    //     TEXT("AUrbanLevelManager: 关卡中存在多个实例！仅允许一个（ADR-001）。当前数量: %d"),
    //     ExistingManagers.Num());

    // ---------------------------------------------------------
    // ADR-001: 注册到 S05 RunLoopManager
    // ---------------------------------------------------------
    // TODO(S-023+): 通过 GetWorld()->GetGameInstance()->GetSubsystem<URunLoopManagerSubsystem>()
    //               获取 RunLoopManager 并注册 UrbanLevelManager
    // URunLoopManagerSubsystem* RunLoop = GetGameInstance()->GetSubsystem<URunLoopManagerSubsystem>();
    // if (RunLoop)
    // {
    //     RunLoop->RegisterEnvironmentManager(this);
    //     const FRunConfig& Config = RunLoop->GetCurrentRunConfig();
    //     Initialize(Config);
    // }

    // ---------------------------------------------------------
    // AC-5: 调用 InitializeEnvironment()
    // S-023 开始填充：NavMesh 验证 + 路径点收集
    // ---------------------------------------------------------
    InitializeEnvironment();

    // ---------------------------------------------------------
    // ADR-005: 广播 OnEnvironmentReady
    // 此时 S02 AIBehavior 已可以安全访问注册表
    // ---------------------------------------------------------
    bEnvironmentReady = true;
    OnEnvironmentReady.Broadcast();

    UE_LOG(LogTemp, Log, TEXT("AUrbanLevelManager::BeginPlay — 环境初始化完毕，OnEnvironmentReady 已广播"));
}

void AUrbanLevelManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // ---------------------------------------------------------
    // ADR-001: 从 S05 RunLoopManager 注销
    // ---------------------------------------------------------
    // TODO(S-023+): 注销逻辑

    // 清理定时器
    if (GetWorldTimerManager().IsTimerActive(DensityRefreshTimerHandle))
    {
        GetWorldTimerManager().ClearTimer(DensityRefreshTimerHandle);
    }

    Deinitialize();

    Super::EndPlay(EndPlayReason);

    UE_LOG(LogTemp, Log, TEXT("AUrbanLevelManager::EndPlay — 环境已清理，原因: %d"),
        static_cast<int32>(EndPlayReason));
}

// ============================================================
// 初始化接口
// ============================================================

void AUrbanLevelManager::Initialize(const FRunConfig& InRunConfig)
{
    // TODO(S-022+): 读取 InRunConfig.TimeOfDay，选择对应 UTimeOfDayConfig DataAsset
    // CurrentTimeOfDay = InRunConfig.TimeOfDay;
    // OnTimeOfDaySet.Broadcast(CurrentTimeOfDay);

    UE_LOG(LogTemp, Log, TEXT("AUrbanLevelManager::Initialize — TODO: 读取 RunConfig 并初始化各系统"));
}

void AUrbanLevelManager::Deinitialize()
{
    CoverPointRegistry.Empty();
    WaypointRegistry.Empty();
    CrowdZoneRegistry.Empty();
    AreaTriggerRegistry.Empty();
    InterestPointRegistry.Empty();

    // S-025: 清空人群密度网格和 Agent 列表
    CrowdDensityGrid = FCrowdDensityGrid();
    RegisteredCrowdAgents.Empty();

    TotalActiveAgents = 0;
    bEnvironmentReady = false;

    UE_LOG(LogTemp, Log, TEXT("AUrbanLevelManager::Deinitialize — 所有注册表已清空"));
}

// ============================================================
// 内部初始化流程
// ============================================================

void AUrbanLevelManager::InitializeEnvironment()
{
    // ---------------------------------------------------------
    // S-023: NavMesh 设置验证（仅 Warning，不阻断运行）
    // ---------------------------------------------------------
    ValidateNavMeshSettings();

    // ---------------------------------------------------------
    // S-023: 扫描并收集关卡中所有 AWaypointActor
    // ---------------------------------------------------------
    CollectWaypoints();

    // ---------------------------------------------------------
    // S-024: 遍历关卡中的 ACoverPointActor，注册到 CoverPointRegistry
    // ACoverPointActor::BeginPlay 自行注册，此处执行防御性补注册
    // 确保所有 Cover Point 已在 OnEnvironmentReady 广播前就绪
    // ---------------------------------------------------------
    {
        TArray<AActor*> CoverActors;
        UGameplayStatics::GetAllActorsOfClass(this, ACoverPointActor::StaticClass(), CoverActors);
        for (AActor* Actor : CoverActors)
        {
            if (ACoverPointActor* CoverActor = Cast<ACoverPointActor>(Actor))
            {
                RegisterCoverPoint(CoverActor);
            }
        }
        UE_LOG(LogTemp, Log,
            TEXT("AUrbanLevelManager::InitializeEnvironment — 掩体点注册完毕，共 %d 个"),
            CoverPointRegistry.Num());
    }

    // S-025: 初始化人群密度网格（FCrowdDensityGrid）
    // NavMeshBoundsVolume 世界尺寸由关卡决定；此处使用保守默认值（可由关卡 BP 重新调用 Initialize 覆盖）
    // 关卡 BP 负责在 BeginPlay 后通过 Initialize(RunConfig) 传入准确的世界尺寸
    {
        const float CellSize     = CrowdConfig ? CrowdConfig->GridCellSize        : 200.0f;
        const float Sigma        = CrowdConfig ? CrowdConfig->GaussianSigma       : 300.0f;
        const float ExpectedMax  = CrowdConfig ? CrowdConfig->CellExpectedMax     : 4.0f;
        const int32 SampleRadius = CrowdConfig ? CrowdConfig->GaussianSampleRadius : 2;

        // 默认世界尺寸 10000cm × 10000cm（50×50 格）
        // 关卡如有更大范围，应通过 Initialize() 覆盖
        constexpr float DefaultWorldSize = 10000.0f;
        CrowdDensityGrid.Initialize(
            FVector::ZeroVector,
            DefaultWorldSize,
            DefaultWorldSize,
            CellSize,
            Sigma,
            ExpectedMax,
            SampleRadius);

        UE_LOG(LogTemp, Log,
            TEXT("AUrbanLevelManager::InitializeEnvironment — 人群密度网格初始化完毕 [%d x %d 格, CellSize=%.0f cm]"),
            CrowdDensityGrid.Width, CrowdDensityGrid.Height, CellSize);
    }

    // S-025: 启动密度刷新定时器（0.5s 循环，GDD §3.7）
    {
        const float RefreshInterval = CrowdConfig ? CrowdConfig->DensityRefreshInterval : 0.5f;
        GetWorldTimerManager().SetTimer(
            DensityRefreshTimerHandle,
            this,
            &AUrbanLevelManager::RefreshCrowdDensityGrid,
            RefreshInterval,
            true /* bLoop */);

        UE_LOG(LogTemp, Log,
            TEXT("AUrbanLevelManager::InitializeEnvironment — 密度刷新定时器已启动，间隔=%.2f s"),
            RefreshInterval);
    }

    UE_LOG(LogTemp, Log, TEXT("AUrbanLevelManager::InitializeEnvironment — S-025 完成（人群密度网格 + 定时器）"));

    // ---------------------------------------------------------
    // S-028: 防御性收集 AAreaTriggerActor
    // AAreaTriggerActor::BeginPlay 自行调用 RegisterAreaTrigger；
    // 如果 Actor 的 BeginPlay 晚于 UrbanLevelManager::BeginPlay（执行顺序不确定），
    // 此处补注册确保 OnEnvironmentReady 广播前注册表已完整填充。
    // ---------------------------------------------------------
    {
        TArray<AActor*> TriggerActors;
        UGameplayStatics::GetAllActorsOfClass(this, AAreaTriggerActor::StaticClass(), TriggerActors);
        for (AActor* Actor : TriggerActors)
        {
            if (AAreaTriggerActor* TriggerActor = Cast<AAreaTriggerActor>(Actor))
            {
                RegisterAreaTrigger(TriggerActor);
            }
        }
        UE_LOG(LogTemp, Log,
            TEXT("AUrbanLevelManager::InitializeEnvironment — 区域触发器注册完毕，共 %d 个"),
            AreaTriggerRegistry.Num());
    }

    // ---------------------------------------------------------
    // S-028: 防御性收集 AInterestPointActor
    // 同 AreaTrigger：防止执行顺序导致的注册缺失。
    // ---------------------------------------------------------
    {
        TArray<AActor*> InterestActors;
        UGameplayStatics::GetAllActorsOfClass(this, AInterestPointActor::StaticClass(), InterestActors);
        for (AActor* Actor : InterestActors)
        {
            if (AInterestPointActor* IPActor = Cast<AInterestPointActor>(Actor))
            {
                RegisterInterestPoint(IPActor);
            }
        }
        UE_LOG(LogTemp, Log,
            TEXT("AUrbanLevelManager::InitializeEnvironment — 兴趣点注册完毕，共 %d 个"),
            InterestPointRegistry.Num());
    }

    UE_LOG(LogTemp, Log, TEXT("AUrbanLevelManager::InitializeEnvironment — S-028 完成（空间查询接口全部就绪）"));
}

void AUrbanLevelManager::RefreshCrowdDensityGrid()
{
    if (!CrowdDensityGrid.IsValid())
    {
        return;
    }

    // Step 1: 收集所有有效 Agent 的当前世界坐标
    TArray<FVector> AgentPositions;
    AgentPositions.Reserve(RegisteredCrowdAgents.Num());

    for (int32 i = RegisteredCrowdAgents.Num() - 1; i >= 0; --i)
    {
        const TWeakObjectPtr<AActor>& WeakAgent = RegisteredCrowdAgents[i];
        if (!WeakAgent.IsValid())
        {
            // GC 掉的 Actor 自动清理（EC-07 辅助：防止僵尸引用）
            RegisteredCrowdAgents.RemoveAt(i);
            continue;
        }
        AgentPositions.Add(WeakAgent->GetActorLocation());
    }

    // Step 2: 将 Agent 位置传入 FCrowdDensityGrid 执行密度刷新
    CrowdDensityGrid.Refresh(AgentPositions);
}

// ============================================================
// S-023: NavMesh 配置验证
// ============================================================

void AUrbanLevelManager::ValidateNavMeshSettings() const
{
    UWorld* World = GetWorld();
    if (!World)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AUrbanLevelManager::ValidateNavMeshSettings — GetWorld() 返回 nullptr，跳过验证"));
        return;
    }

    // 通过 NavigationSystem 获取默认 NavMesh 数据实例
    UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
    if (!NavSys)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AUrbanLevelManager::ValidateNavMeshSettings — UNavigationSystemV1 不可用（关卡未配置 NavMesh），跳过验证"));
        return;
    }

    ANavigationData* NavData = NavSys->GetDefaultNavDataInstance();
    ARecastNavMesh* RecastNavMesh = Cast<ARecastNavMesh>(NavData);
    if (!RecastNavMesh)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AUrbanLevelManager::ValidateNavMeshSettings — 默认导航数据不是 ARecastNavMesh，跳过验证。"
                 "请在关卡中添加 NavMeshBoundsVolume（使用 RecastNavMesh）。"));
        return;
    }

    // ---------------------------------------------------------
    // 比对 AgentRadius — 期望值: 34 cm
    // ---------------------------------------------------------
    if (!FMath::IsNearlyEqual(RecastNavMesh->AgentRadius, kExpectedAgentRadius, 0.5f))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AUrbanLevelManager::ValidateNavMeshSettings — [S-023] AgentRadius 不匹配: "
                 "实际=%.2f cm, 期望=%.2f cm。"
                 "请在 RecastNavMesh Actor → Generation → Agent Radius 中修正。"),
            RecastNavMesh->AgentRadius, kExpectedAgentRadius);
    }

    // ---------------------------------------------------------
    // 比对 AgentHeight — 期望值: 180 cm
    // ---------------------------------------------------------
    if (!FMath::IsNearlyEqual(RecastNavMesh->AgentHeight, kExpectedAgentHeight, 1.0f))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AUrbanLevelManager::ValidateNavMeshSettings — [S-023] AgentHeight 不匹配: "
                 "实际=%.2f cm, 期望=%.2f cm。"
                 "请在 RecastNavMesh Actor → Generation → Agent Height 中修正。"),
            RecastNavMesh->AgentHeight, kExpectedAgentHeight);
    }

    // ---------------------------------------------------------
    // 比对 AgentMaxStepHeight — 期望值: 35 cm
    // ---------------------------------------------------------
    if (!FMath::IsNearlyEqual(RecastNavMesh->AgentMaxStepHeight, kExpectedMaxStepHeight, 0.5f))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AUrbanLevelManager::ValidateNavMeshSettings — [S-023] AgentMaxStepHeight 不匹配: "
                 "实际=%.2f cm, 期望=%.2f cm。"
                 "请在 RecastNavMesh Actor → Generation → Agent Max Step Height 中修正。"),
            RecastNavMesh->AgentMaxStepHeight, kExpectedMaxStepHeight);
    }

    // ---------------------------------------------------------
    // 比对 AgentMaxSlope — 期望值: 45 度
    // ---------------------------------------------------------
    if (!FMath::IsNearlyEqual(RecastNavMesh->AgentMaxSlope, kExpectedMaxSlopeAngle, 0.5f))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AUrbanLevelManager::ValidateNavMeshSettings — [S-023] AgentMaxSlope 不匹配: "
                 "实际=%.2f°, 期望=%.2f°。"
                 "请在 RecastNavMesh Actor → Generation → Agent Max Slope 中修正。"),
            RecastNavMesh->AgentMaxSlope, kExpectedMaxSlopeAngle);
    }

    UE_LOG(LogTemp, Log,
        TEXT("AUrbanLevelManager::ValidateNavMeshSettings — 验证完毕。"
             "NavMesh[AgentR=%.1f, AgentH=%.1f, MaxStep=%.1f, MaxSlope=%.1f]"),
        RecastNavMesh->AgentRadius,
        RecastNavMesh->AgentHeight,
        RecastNavMesh->AgentMaxStepHeight,
        RecastNavMesh->AgentMaxSlope);
}

// ============================================================
// S-023: 路径点收集
// ============================================================

void AUrbanLevelManager::CollectWaypoints()
{
    // 每次收集前清空注册表（重新收集保证幂等性）
    WaypointRegistry.Empty();

    // ---------------------------------------------------------
    // 步骤 1: 扫描关卡中所有 AWaypointActor
    // ---------------------------------------------------------
    TArray<AActor*> FoundActors;
    UGameplayStatics::GetAllActorsOfClass(this, AWaypointActor::StaticClass(), FoundActors);

    if (FoundActors.Num() == 0)
    {
        UE_LOG(LogTemp, Log,
            TEXT("AUrbanLevelManager::CollectWaypoints — 关卡中未找到任何 AWaypointActor，WaypointRegistry 为空。"));
        return;
    }

    // ---------------------------------------------------------
    // 步骤 2: 使用本地临时结构体存储（OrderIndex, FWaypointData）对，
    //         便于后续按 OrderIndex 排序后再写入 WaypointRegistry
    // ---------------------------------------------------------
    struct FWaypointEntry
    {
        int32 OrderIndex;
        FWaypointData Data;
    };

    TMap<FName, TArray<FWaypointEntry>> TempRegistry;

    int32 SkippedCount = 0;
    int32 CollectedCount = 0;

    for (AActor* Actor : FoundActors)
    {
        AWaypointActor* WaypointActor = Cast<AWaypointActor>(Actor);
        if (!WaypointActor)
        {
            continue;
        }

        // ScheduleID == NAME_None 视为编辑器中临时禁用的路点，跳过
        const FName ActorScheduleID = WaypointActor->GetScheduleID();
        if (ActorScheduleID == NAME_None)
        {
            UE_LOG(LogTemp, Verbose,
                TEXT("AUrbanLevelManager::CollectWaypoints — 跳过路点 [%s]：ScheduleID 为 NAME_None"),
                *WaypointActor->GetName());
            ++SkippedCount;
            continue;
        }

        // 提取路点数据（BeginPlay 中已同步 Actor 世界坐标到 WaypointData.Location）
        FWaypointData WpData = WaypointActor->GetWaypointData();

        // WaypointID 保护：若为 NAME_None 则用 Actor Name 补填，并记录 Warning
        if (WpData.WaypointID == NAME_None)
        {
            WpData.WaypointID = FName(*WaypointActor->GetName());
            UE_LOG(LogTemp, Warning,
                TEXT("AUrbanLevelManager::CollectWaypoints — 路点 [%s] 的 WaypointID 为 NAME_None，"
                     "已自动使用 Actor Name '%s' 填充。建议在 Details 面板中手动设置 WaypointID。"),
                *WaypointActor->GetName(), *WpData.WaypointID.ToString());
        }

        // 存入临时注册表
        FWaypointEntry Entry;
        Entry.OrderIndex = WaypointActor->GetOrderIndex();
        Entry.Data       = WpData;

        TempRegistry.FindOrAdd(ActorScheduleID).Add(Entry);
        ++CollectedCount;
    }

    // ---------------------------------------------------------
    // 步骤 3: 对每个 Schedule 的路点按 OrderIndex 升序排序，
    //         再将 FWaypointData 写入 WaypointRegistry
    // ---------------------------------------------------------
    for (auto& KVP : TempRegistry)
    {
        // 按 OrderIndex 升序排序
        KVP.Value.Sort([](const FWaypointEntry& A, const FWaypointEntry& B)
        {
            return A.OrderIndex < B.OrderIndex;
        });

        // 写入 WaypointRegistry（仅存 FWaypointData，OrderIndex 不需要持久化）
        TArray<FWaypointData>& FinalArray = WaypointRegistry.Add(KVP.Key);
        FinalArray.Reserve(KVP.Value.Num());
        for (const FWaypointEntry& Entry : KVP.Value)
        {
            FinalArray.Add(Entry.Data);
        }

        UE_LOG(LogTemp, Log,
            TEXT("AUrbanLevelManager::CollectWaypoints — Schedule [%s]: 共 %d 个路点"),
            *KVP.Key.ToString(), FinalArray.Num());
    }

    UE_LOG(LogTemp, Log,
        TEXT("AUrbanLevelManager::CollectWaypoints — 收集完毕。Schedules=%d, 路点总数=%d, 跳过=%d"),
        WaypointRegistry.Num(), CollectedCount, SkippedCount);
}

// ============================================================
// 掩体系统 — 注册/注销接口 (S-024)
// ============================================================

void AUrbanLevelManager::RegisterCoverPoint(ACoverPointActor* CoverPoint)
{
    if (!CoverPoint)
    {
        return;
    }

    // 如果 ID 尚未分配，使用 GetTypeHash(Actor) 作为唯一 ID
    if (CoverPoint->GetCoverPointID() == 0)
    {
        const uint32 NewID = static_cast<uint32>(GetTypeHash(CoverPoint));
        CoverPoint->SetCoverPointID(NewID);
    }

    const uint32 ID = CoverPoint->GetCoverPointID();

    // 防止重复注册
    if (CoverPointRegistry.Contains(ID))
    {
        return;
    }

    CoverPointRegistry.Add(ID, CoverPoint);

    UE_LOG(LogTemp, Verbose,
        TEXT("AUrbanLevelManager::RegisterCoverPoint — 已注册 [%s] ID=%u, Type=%d, Pos=%s"),
        *CoverPoint->GetName(),
        ID,
        static_cast<int32>(CoverPoint->CoverType),
        *CoverPoint->GetActorLocation().ToString());
}

void AUrbanLevelManager::UnregisterCoverPoint(ACoverPointActor* CoverPoint)
{
    if (!CoverPoint)
    {
        return;
    }

    const uint32 ID = CoverPoint->GetCoverPointID();
    if (CoverPointRegistry.Remove(ID) > 0)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("AUrbanLevelManager::UnregisterCoverPoint — 已注销 [%s] ID=%u"),
            *CoverPoint->GetName(), ID);
    }
}

// ============================================================
// 掩体系统查询接口 (S-024)
// ============================================================

bool AUrbanLevelManager::GetOccupiedCoverPoint(const AActor* Player, FCoverPointData& OutData) const
{
    if (!Player)
    {
        return false;
    }

    // 遍历 CoverPointRegistry，找到由 Player 占用（OCCUPIED 状态）的掩体点
    for (const auto& KVP : CoverPointRegistry)
    {
        const ACoverPointActor* CoverActor = KVP.Value;
        if (!CoverActor)
        {
            continue;
        }
        if (CoverActor->GetCoverState() == ECoverPointState::OCCUPIED)
        {
            // FCoverPointData 的 bOccupied 标志已在 OccupyCoverPoint 中设置
            // 此处以 bOccupied 作为快速判断依据
            OutData = CoverActor->GetCoverPointData();
            return true;
        }
    }
    return false;
}

bool AUrbanLevelManager::QueryBestCoverPoint(
    FVector QueryPos, FVector ThreatDir, float MaxDistance, FCoverPointData& OutData) const
{
    // 性能要求：< 0.5ms（AC-8）
    // 评分公式 (GDD §4.5):
    //   Score = EffectiveOcclusion × 0.6 + (1 − NormDist) × 0.3 + DirectionalAlignment × 0.1
    //   其中:
    //     NormDist            = Dist / MaxDistance (归一化距离)
    //     DirectionalAlignment = Dot(CoverDir, -ThreatDir)，归一化到 [0,1]

    const float MaxDistSq = MaxDistance * MaxDistance;

    const float W_Occ  = CoverConfig ? CoverConfig->ThreatOcclusionWeight : 0.6f;
    const float W_Dist = CoverConfig ? CoverConfig->DistanceWeight        : 0.3f;
    const float W_Dir  = CoverConfig ? CoverConfig->ReachabilityWeight    : 0.1f;
    const float MinOcc = CoverConfig ? CoverConfig->MinEffectiveOcclusion : 0.5f;

    const ACoverPointActor* BestActor = nullptr;
    const FCoverPointData* BestData  = nullptr;
    float BestScore = -1.0f;

    for (const auto& KVP : CoverPointRegistry)
    {
        const ACoverPointActor* CoverActor = KVP.Value;
        if (!CoverActor)
        {
            continue;
        }

        // 跳过不可用状态
        const ECoverPointState State = CoverActor->GetCoverState();
        if (State == ECoverPointState::BLOCKED ||
            State == ECoverPointState::INVALID  ||
            State == ECoverPointState::OCCUPIED)
        {
            continue;
        }

        const FCoverPointData& Data = CoverActor->GetCoverPointData();

        // 遮蔽率低于阈值的掩体不纳入候选（AC-6 MinEffectiveOcclusion）
        if (Data.EffectiveOcclusion < MinOcc)
        {
            continue;
        }

        // 距离过滤
        const float DistSq = FVector::DistSquared(QueryPos, Data.Location);
        if (DistSq > MaxDistSq)
        {
            continue;
        }

        const float Dist     = FMath::Sqrt(DistSq);
        const float NormDist = (MaxDistance > SMALL_NUMBER) ? (Dist / MaxDistance) : 0.0f;

        // 方向对齐分（掩体面向威胁方向反面得分高）
        // CoverDir 是掩体法线，ThreatDir 是威胁来向
        // 对齐分 = (Dot(CoverDir, -ThreatDir) + 1) × 0.5 → [0, 1]
        const FVector ThreatDirNorm = ThreatDir.GetSafeNormal();
        const float DotVal = FVector::DotProduct(Data.CoverDirection, -ThreatDirNorm);
        const float DirAlign = (DotVal + 1.0f) * 0.5f;

        const float Score = Data.EffectiveOcclusion * W_Occ
                          + (1.0f - NormDist)       * W_Dist
                          + DirAlign                * W_Dir;

        if (Score > BestScore)
        {
            BestScore = Score;
            BestData  = &Data;
        }
    }

    if (BestData)
    {
        OutData = *BestData;
        return true;
    }
    return false;
}

bool AUrbanLevelManager::GetNearestCandidateCoverPoint(
    FVector PlayerPos, float MaxDistance, FCoverPointData& OutData) const
{
    const float MaxDistSq = MaxDistance * MaxDistance;

    const FCoverPointData* NearestData  = nullptr;
    float                  NearestDistSq = FLT_MAX;

    for (const auto& KVP : CoverPointRegistry)
    {
        const ACoverPointActor* CoverActor = KVP.Value;
        if (!CoverActor)
        {
            continue;
        }

        // 只考虑 IDLE / CANDIDATE 状态
        const ECoverPointState State = CoverActor->GetCoverState();
        if (State != ECoverPointState::IDLE &&
            State != ECoverPointState::CANDIDATE)
        {
            continue;
        }

        const FCoverPointData& Data = CoverActor->GetCoverPointData();
        const float DistSq = FVector::DistSquared(PlayerPos, Data.Location);

        if (DistSq <= MaxDistSq && DistSq < NearestDistSq)
        {
            NearestDistSq = DistSq;
            NearestData   = &Data;
        }
    }

    if (NearestData)
    {
        OutData = *NearestData;
        return true;
    }
    return false;
}

// ============================================================
// 人群密度查询接口
// ============================================================

float AUrbanLevelManager::GetCrowdDensityAtLocation(FVector WorldPos) const
{
    // S-025: 委托给 FCrowdDensityGrid 的高斯加权采样实现（GDD §4.1）
    // EC-06: 越界返回 0.0 由 FCrowdDensityGrid::GetDensityAtLocation 保证
    // C-BLOCK-04 resolved: 仅输出原始 ρ_crowd，遮蔽加成由 S01 F_crowd 公式计算
    return CrowdDensityGrid.GetDensityAtLocation(WorldPos);
}

// ============================================================
// S-025: 人群 Agent 注册/注销接口
// ============================================================

void AUrbanLevelManager::RegisterCrowdAgent(AActor* Agent)
{
    if (!Agent)
    {
        return;
    }

    // EC-07: 超出 MaxCrowdAgents 限制时静默忽略
    const int32 MaxAgents = CrowdConfig ? CrowdConfig->MaxCrowdAgents : 60;
    if (RegisteredCrowdAgents.Num() >= MaxAgents)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("AUrbanLevelManager::RegisterCrowdAgent — 已达上限 %d，忽略 [%s]（EC-07）"),
            MaxAgents, *Agent->GetName());
        return;
    }

    // 防止重复注册
    for (const TWeakObjectPtr<AActor>& Existing : RegisteredCrowdAgents)
    {
        if (Existing.Get() == Agent)
        {
            return;
        }
    }

    RegisteredCrowdAgents.Add(Agent);

    UE_LOG(LogTemp, Verbose,
        TEXT("AUrbanLevelManager::RegisterCrowdAgent — 已注册 [%s]，当前共 %d / %d"),
        *Agent->GetName(), RegisteredCrowdAgents.Num(), MaxAgents);
}

void AUrbanLevelManager::UnregisterCrowdAgent(AActor* Agent)
{
    if (!Agent)
    {
        return;
    }

    const int32 Removed = RegisteredCrowdAgents.RemoveAll(
        [Agent](const TWeakObjectPtr<AActor>& Elem)
        {
            return Elem.Get() == Agent;
        });

    if (Removed > 0)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("AUrbanLevelManager::UnregisterCrowdAgent — 已注销 [%s]，当前共 %d"),
            *Agent->GetName(), RegisteredCrowdAgents.Num());
    }
}

// ============================================================
// 视野与边界查询接口
// ============================================================

bool AUrbanLevelManager::IsLineOfSightBlocked(
    FVector From, FVector To, ECollisionChannel Channel) const
{
    UWorld* World = GetWorld();
    if (!World)
    {
        // 无 World（CDO 或测试环境）：安全降级，视为视线畅通
        return false;
    }

    // FCollisionQueryParams 默认构造：不忽略任何 Actor，含 Pawn
    FCollisionQueryParams Params(SCENE_QUERY_STAT(IsLineOfSightBlocked), false /* bTraceComplex */);
    Params.AddIgnoredActor(this);  // 忽略 UrbanLevelManager 自身

    return World->LineTraceTestByChannel(From, To, Channel, Params);
}

// ============================================================
// S-028: IsLineOfSightBlockedByEnvironment — S01 专用接口
// 只检测静态环境（墙体/建筑），忽略所有 Pawn
// ============================================================

bool AUrbanLevelManager::IsLineOfSightBlockedByEnvironment(FVector Start, FVector End) const
{
    UWorld* World = GetWorld();
    if (!World)
    {
        // 无 World（CDO 或测试环境）：安全降级，视为视线畅通
        return false;
    }

    FCollisionQueryParams Params(SCENE_QUERY_STAT(IsLineOfSightBlockedByEnvironment),
                                  false /* bTraceComplex */);
    Params.AddIgnoredActor(this);

    // 关键：忽略所有 Pawn（NPC + 玩家），仅检测静态环境碰撞体
    // ECC_Visibility 通道在静态网格体上默认启用，在 Pawn 上默认使用 ECC_Pawn 而非 ECC_Visibility
    // 配合 FCollisionQueryParams::IgnoreActorsDesc 实现纯环境遮挡检测
    TArray<AActor*> AllPawns;
    UGameplayStatics::GetAllActorsOfClass(
        const_cast<AUrbanLevelManager*>(this),
        APawn::StaticClass(),
        AllPawns);
    Params.AddIgnoredActors(AllPawns);

    return World->LineTraceTestByChannel(Start, End, ECC_Visibility, Params);
}

// ============================================================
// S-028: GetEffectiveOcclusionAtPosition — S01 接口
// 委托 QueryBestCoverPoint，返回最优掩体的 EffectiveOcclusion
// ============================================================

float AUrbanLevelManager::GetEffectiveOcclusionAtPosition(FVector PlayerPos, FVector TargetPos) const
{
    // 以 (TargetPos - PlayerPos) 作为威胁方向（玩家躲避 NPC 的方向）
    const FVector ThreatDir = (TargetPos - PlayerPos).GetSafeNormal();

    // 搜索半径：从 CoverConfig 读取，fallback 75cm
    const float SearchRadius = CoverConfig ? CoverConfig->NearestCoverSearchRadius : 75.0f;

    FCoverPointData BestCover;
    const bool bFound = QueryBestCoverPoint(PlayerPos, ThreatDir, SearchRadius, BestCover);
    if (!bFound)
    {
        return 0.0f;
    }

    return BestCover.EffectiveOcclusion;
}

bool AUrbanLevelManager::IsWithinMissionBoundary(FVector WorldPos) const
{
    // S-028: 遍历 AreaTriggerRegistry，找到 MISSION_BOUNDARY 类型触发器
    // 若无任何此类型触发器，返回 true（安全降级：无边界 = 全部在边界内）
    bool bFoundBoundary = false;

    for (const AAreaTriggerActor* Trigger : AreaTriggerRegistry)
    {
        if (!Trigger)
        {
            continue;
        }

        if (Trigger->GetTriggerType() != EAreaTriggerType::ATT_MissionBoundary)
        {
            continue;
        }

        bFoundBoundary = true;

        // 若玩家位于此边界触发器内，视为在边界内
        if (Trigger->ContainsPoint(WorldPos))
        {
            return true;
        }
    }

    // 存在边界但玩家不在任何边界内 → 越界
    // 不存在任何 MISSION_BOUNDARY 触发器 → 安全降级，返回 true
    if (bFoundBoundary)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("AUrbanLevelManager::IsWithinMissionBoundary — 位置 %s 在所有 MISSION_BOUNDARY 触发器之外"),
            *WorldPos.ToString());
        return false;
    }

    // 无边界触发器：安全降级
    return true;
}

// ============================================================
// S-028: AreaTrigger 注册/注销接口
// ============================================================

void AUrbanLevelManager::RegisterAreaTrigger(AAreaTriggerActor* Trigger)
{
    if (!Trigger)
    {
        return;
    }

    // 防止重复注册
    if (AreaTriggerRegistry.Contains(Trigger))
    {
        return;
    }

    AreaTriggerRegistry.Add(Trigger);

    UE_LOG(LogTemp, Verbose,
        TEXT("AUrbanLevelManager::RegisterAreaTrigger — 已注册 [%s] 类型=%d，当前共 %d 个"),
        *Trigger->GetName(),
        static_cast<int32>(Trigger->GetTriggerType()),
        AreaTriggerRegistry.Num());
}

void AUrbanLevelManager::UnregisterAreaTrigger(AAreaTriggerActor* Trigger)
{
    if (!Trigger)
    {
        return;
    }

    const int32 Removed = AreaTriggerRegistry.RemoveSingleSwap(Trigger, false /* bAllowShrinking */);
    if (Removed > 0)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("AUrbanLevelManager::UnregisterAreaTrigger — 已注销 [%s]，当前共 %d 个"),
            *Trigger->GetName(), AreaTriggerRegistry.Num());
    }
}

// ============================================================
// S-028: InterestPoint 注册/注销接口
// ============================================================

void AUrbanLevelManager::RegisterInterestPoint(AInterestPointActor* InterestPoint)
{
    if (!InterestPoint)
    {
        return;
    }

    // 防止重复注册
    if (InterestPointRegistry.Contains(InterestPoint))
    {
        return;
    }

    InterestPointRegistry.Add(InterestPoint);

    UE_LOG(LogTemp, Verbose,
        TEXT("AUrbanLevelManager::RegisterInterestPoint — 已注册 [%s]，当前共 %d 个"),
        *InterestPoint->GetName(), InterestPointRegistry.Num());
}

void AUrbanLevelManager::UnregisterInterestPoint(AInterestPointActor* InterestPoint)
{
    if (!InterestPoint)
    {
        return;
    }

    const int32 Removed = InterestPointRegistry.RemoveSingleSwap(InterestPoint, false /* bAllowShrinking */);
    if (Removed > 0)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("AUrbanLevelManager::UnregisterInterestPoint — 已注销 [%s]，当前共 %d 个"),
            *InterestPoint->GetName(), InterestPointRegistry.Num());
    }
}

// ============================================================
// 导航查询接口
// ============================================================

TArray<FWaypointData> AUrbanLevelManager::GetWaypointsForSchedule(FName ScheduleID) const
{
    if (ScheduleID == NAME_None)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AUrbanLevelManager::GetWaypointsForSchedule — ScheduleID 为 NAME_None，返回空数组"));
        return TArray<FWaypointData>();
    }

    const TArray<FWaypointData>* Found = WaypointRegistry.Find(ScheduleID);
    if (Found)
    {
        return *Found;
    }

    UE_LOG(LogTemp, Verbose,
        TEXT("AUrbanLevelManager::GetWaypointsForSchedule — ScheduleID [%s] 不存在于 WaypointRegistry，返回空数组"),
        *ScheduleID.ToString());
    return TArray<FWaypointData>();
}

TArray<FInterestPointData> AUrbanLevelManager::GetInterestPointsInRadius(
    FVector Center, float Radius) const
{
    TArray<FInterestPointData> Result;

    if (Radius <= 0.0f)
    {
        return Result;
    }

    const float RadiusSq = Radius * Radius;

    for (const AInterestPointActor* IPActor : InterestPointRegistry)
    {
        if (!IPActor)
        {
            continue;
        }

        // 排除已被 NPC 占用的兴趣点（防止多 NPC 拥挤同一点）
        if (IPActor->IsOccupied())
        {
            continue;
        }

        const FVector IPLocation = IPActor->GetActorLocation();
        const float DistSq = FVector::DistSquared(Center, IPLocation);

        if (DistSq > RadiusSq)
        {
            continue;
        }

        // 构建数据快照并加入结果
        FInterestPointData Data = IPActor->BuildInterestPointData();
        Result.Add(Data);
    }

    UE_LOG(LogTemp, Verbose,
        TEXT("AUrbanLevelManager::GetInterestPointsInRadius — Center=%s Radius=%.1f → 找到 %d 个兴趣点"),
        *Center.ToString(), Radius, Result.Num());

    return Result;
}

// ============================================================
// S-023: FindPath 实现 — 封装 UNavigationSystemV1
// ============================================================

bool AUrbanLevelManager::FindPath(
    FVector StartPos, FVector EndPos,
    TArray<FVector>& OutPathPoints, bool& bOutIsPartial) const
{
    OutPathPoints.Empty();
    bOutIsPartial = false;

    UWorld* World = GetWorld();
    if (!World)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AUrbanLevelManager::FindPath — GetWorld() 返回 nullptr"));
        return false;
    }

    UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
    if (!NavSys)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AUrbanLevelManager::FindPath — UNavigationSystemV1 不可用，"
                 "请确认关卡已配置 NavMeshBoundsVolume"));
        return false;
    }

    // 同步寻路（适用于 AI 初始化或按需查询场景；高频调用时考虑改为异步）
    // FindPathToLocationSynchronously 参数:
    //   WorldContextObject — 用于获取 World，传 this 即可
    //   AgentLocation      — 起点
    //   GoalLocation       — 终点
    //   PathfindingContext — 可选 Actor 限定 NavMesh（nullptr = 使用默认）
    //   FilterClass        — 可选查询过滤器（nullptr = 使用默认）
    UNavigationPath* Path = NavSys->FindPathToLocationSynchronously(
        const_cast<AUrbanLevelManager*>(this),  // WorldContextObject (const_cast needed in const method)
        StartPos,
        EndPos,
        nullptr,    // PathfindingContext: 不限定 Agent
        nullptr     // FilterClass: 使用默认过滤器
    );

    // Path 为 nullptr 或路径点为空 → 完全没有路径
    if (!Path || Path->PathPoints.Num() == 0)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("AUrbanLevelManager::FindPath — 未找到路径 Start=%s End=%s"),
            *StartPos.ToString(), *EndPos.ToString());
        return false;
    }

    OutPathPoints  = Path->PathPoints;
    bOutIsPartial  = Path->IsPartial();

    UE_LOG(LogTemp, Verbose,
        TEXT("AUrbanLevelManager::FindPath — 路径找到，节点数=%d，IsPartial=%s，Start=%s，End=%s"),
        OutPathPoints.Num(),
        bOutIsPartial ? TEXT("true") : TEXT("false"),
        *StartPos.ToString(),
        *EndPos.ToString());

    return true;
}

// ============================================================
// S-023: ProjectToNavMesh 实现 — 封装 UNavigationSystemV1
// ============================================================

bool AUrbanLevelManager::ProjectToNavMesh(FVector WorldPos, FVector& OutNavPoint) const
{
    UWorld* World = GetWorld();
    if (!World)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AUrbanLevelManager::ProjectToNavMesh — GetWorld() 返回 nullptr"));
        return false;
    }

    UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
    if (!NavSys)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AUrbanLevelManager::ProjectToNavMesh — UNavigationSystemV1 不可用"));
        return false;
    }

    FNavLocation NavLocation;
    const bool bSuccess = NavSys->ProjectPointToNavigation(
        WorldPos,
        NavLocation,
        INVALID_NAVEXTENT,  // Extent: 使用默认搜索范围
        nullptr,            // NavData: 使用默认 NavMesh
        nullptr             // FilterClass: 使用默认过滤器
    );

    if (bSuccess)
    {
        OutNavPoint = NavLocation.Location;
    }
    else
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("AUrbanLevelManager::ProjectToNavMesh — 投影失败（附近无 NavMesh）: Pos=%s"),
            *WorldPos.ToString());
    }

    return bSuccess;
}
