// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-034 — 路人NPC人群代理 (Detour Crowd)
// File:  AIBehavior/Public/CrowdManagerComponent.h
//
// UCrowdManagerComponent — 路人 NPC 对象池 + 密度上报组件
//
// 挂载对象（GDD §3.6.2）:
//   AUrbanLevelManager（关卡单例）
//
// 核心职责:
//   1. 对象池管理 — 预分配 MaxCrowdAgents 个 ACrowdNPCCharacter，按需激活/回收
//   2. 行为分配    — 按 70/15/15 比例随机分配 Walking/Standing/Sitting（GDD §3.6.3）
//   3. LOD 更新    — 每帧 UpdateAllAgentsLOD()，按摄像机距离切换 LOD 分级（GDD §3.6.5）
//   4. 密度上报    — 每 0.5s 收集活跃 NPC 位置 → FCrowdDensityGrid::Refresh()（GDD §3.6.4）
//   5. 昼夜响应    — 订阅 AUrbanLevelManager::OnTimeOfDaySet，夜间缩减活跃 NPC 数量（GDD §7.4）
//   6. 兴趣点查询  — Standing/Sitting NPC 从 GetInterestPointsInRadius 获取目标点（S-027 集成）
//
// 对象池协议 (GDD §3.6.2 / Story AC-6):
//   · 初始化时 SpawnActor MaxCrowdAgents 个 ACrowdNPCCharacter（全部隐藏+停用 Tick）
//   · SpawnOrRecycleAgent() 从池中取出第一个 bIsInPool=true 的 NPC 并 ActivateFromPool()
//   · ReturnAgentToPool() 调用 NPC.DeactivateToPool()
//   · 活跃 NPC 数量 = ActiveAgents.Num()，永不超过 MaxCrowdAgents（EC-06 AC-6）
//
// 行为比例约束 (Story AC-7):
//   目标: Walking ≈70±5%, Standing ≈15±5%, Sitting ≈15±5%
//   实现: AssignBehavior() 使用 FMath::FRand() 权重采样
//
// 密度上报集成 (Story AC-5):
//   · Timer 每 DensityRefreshInterval(0.5s) 触发 ReportCrowdDensity()
//   · 收集所有 ActiveAgents 的 GetAgentWorldPosition()，含 LOD_Culled（密度仍计入）
//   · 调用 AUrbanLevelManager::CrowdDensityGrid.Refresh(AgentPositions)
//
// 夜间人群缩减 (GDD §7.4):
//   · OnTimeOfDayChanged() 回调：夜间 EffectiveMaxAgents = MaxCrowdAgents × CrowdDensityMultiplier
//   · CrowdDensityMultiplier 来自 UTimeOfDayConfig（夜间默认 0.3）
//   · 若当前活跃 NPC 超过 EffectiveMaxAgents，逐步 ReturnAgentToPool
//
// 依赖关系 (Story 文件):
//   · S-025 CrowdDensityGrid：FCrowdDensityGrid::Refresh() 接口
//   · S-027 InterestPoints：GetInterestPointsInRadius() 接口
//   · S-029 AIBehavior 骨架：模块构建基础
//
// [ADR-004] include UrbanLevelManager.h 仅在 .cpp 中（头文件仅前向声明）
// Control Manifest: 本文件不得 include 任何 StealthSystem 模块头文件

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CrowdNPCCharacter.h"          // ECrowdNPCBehavior, ECrowdNPCLODState
#include "Types/ObserverEnums.h"        // ETimeOfDay
#include "CrowdManagerComponent.generated.h"

// 前向声明（.cpp 中 include 完整头文件，避免污染头文件依赖链）
class AUrbanLevelManager;
class ACrowdNPCCharacter;

// ============================================================
// UCrowdManagerComponent
// ============================================================

/**
 * UCrowdManagerComponent
 *
 * 路人 NPC 人群代理管理组件（S-034）。
 * 挂载在 AUrbanLevelManager 上，负责路人 NPC 的完整生命周期管理。
 *
 * 使用方式（关卡设置）：
 *   1. 在 AUrbanLevelManager 的 BeginPlay 中调用 InitializeCrowdPool()
 *   2. 组件自动订阅 OnTimeOfDaySet Delegate
 *   3. 每帧自动执行 LOD 更新（TickComponent）
 *   4. 每 0.5s 自动执行密度上报（Timer）
 *
 * 可配置参数（UE 编辑器 Details 面板）：
 *   · MaxCrowdAgents         最大路人 NPC 数量（GDD MVP = 30）
 *   · CrowdWalkSpeed         行走速度（cm/s，默认 100）
 *   · StandingDuration_Min/Max  站立停留时长范围（秒）
 *   · SittingDuration_Min/Max   坐姿停留时长范围（秒）
 *   · LODDistance            LOD 降频距离阈值（cm，默认 1500）
 *   · CullDistance           Cull 剔除距离阈值（cm，默认 3000）
 *   · InterestPointSearchRadius 兴趣点搜索半径（cm，默认 1000）
 */
UCLASS(ClassGroup=(CrowdAI), meta = (BlueprintSpawnableComponent,
       DisplayName = "Crowd Manager Component"))
class AIBEHAVIOR_API UCrowdManagerComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UCrowdManagerComponent();

    // -----------------------------------------------------------------------
    // UActorComponent Lifecycle
    // -----------------------------------------------------------------------

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    /**
     * TickComponent — 每帧更新所有活跃 NPC 的 LOD 状态。
     * PrimaryComponentTick.bCanEverTick = true（构造函数中设置）。
     * 实现 UpdateAllAgentsLOD()，按摄像机/玩家距离分档。
     */
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
                                FActorComponentTickFunction* ThisTickFunction) override;

    // -----------------------------------------------------------------------
    // 初始化接口
    // -----------------------------------------------------------------------

    /**
     * 初始化路人 NPC 对象池。
     * 由 AUrbanLevelManager::BeginPlay 在 OnEnvironmentReady 广播之前调用。
     *
     * 流程：
     *   1. 查找场景中 PlayerController 或 ViewTarget 作为 LOD 参考原点
     *   2. SpawnActor MaxCrowdAgents 个 ACrowdNPCCharacter（全部 bIsInPool=true）
     *   3. 调用 ActivateInitialAgents()：按 EffectiveMaxAgents 激活初始批次
     *   4. 注册 AUrbanLevelManager::RegisterCrowdAgent（每个活跃 NPC）
     *   5. 启动密度上报 Timer（DensityRefreshInterval = 0.5s）
     *
     * @param InLevelManager  拥有此 Component 的 AUrbanLevelManager 引用
     */
    UFUNCTION(BlueprintCallable, Category = "CrowdManager|Init")
    void InitializeCrowdPool(AUrbanLevelManager* InLevelManager);

    /**
     * 清空对象池并注销所有已注册 NPC。
     * 由 AUrbanLevelManager::EndPlay 调用。
     */
    UFUNCTION(BlueprintCallable, Category = "CrowdManager|Init")
    void ShutdownCrowdPool();

    // -----------------------------------------------------------------------
    // 对象池操作接口
    // -----------------------------------------------------------------------

    /**
     * 从对象池激活一个空闲 NPC（或返回 nullptr 若全部已用完）。
     * 调用方：内部 ActivateInitialAgents / 夜间结束后补充激活。
     *
     * 流程：
     *   1. 查找 PooledAgents 中第一个 bIsInPool=true 的 Actor
     *   2. 确定 SpawnLocation（NavMesh 上随机点 / CrowdZone 内随机点）
     *   3. 调用 AssignBehavior() 按概率分配行为类型
     *   4. 调用 Agent.ActivateFromPool(Location, Behavior, TargetPoint, StayDuration)
     *   5. 调用 LevelManager.RegisterCrowdAgent(Agent)
     *   6. 加入 ActiveAgents 列表
     *
     * @return 成功激活的 ACrowdNPCCharacter*，失败返回 nullptr
     */
    ACrowdNPCCharacter* SpawnOrRecycleAgent();

    /**
     * 将活跃 NPC 归还对象池。
     * 由 OnStayDurationExpired / 夜间缩减逻辑调用。
     *
     * 流程：
     *   1. Agent.DeactivateToPool()
     *   2. LevelManager.UnregisterCrowdAgent(Agent)
     *   3. 从 ActiveAgents 移除
     *
     * @param Agent  要归还的 ACrowdNPCCharacter*（必须在 ActiveAgents 中）
     */
    void ReturnAgentToPool(ACrowdNPCCharacter* Agent);

    // -----------------------------------------------------------------------
    // 行为分配接口
    // -----------------------------------------------------------------------

    /**
     * 按 GDD §3.6.3 概率权重分配行为类型。
     * Walking 70% / Standing 15% / Sitting 15%（±5% 容差，AC-7）。
     *
     * Sitting NPC 额外检查：查询附近是否有空闲 IPT_Bench 兴趣点；
     *   若无空闲 Bench，回退为 PASSERBY_STANDING。
     *
     * @return 分配的行为类型
     */
    ECrowdNPCBehavior AssignBehavior() const;

    // -----------------------------------------------------------------------
    // LOD 更新接口（每帧调用，由 TickComponent 驱动）
    // -----------------------------------------------------------------------

    /**
     * 更新所有活跃 NPC 的 LOD 状态。
     * 由 TickComponent 每帧调用。
     *
     * 距离参考点：GetWorld()->GetFirstPlayerController()->GetViewTarget() 位置。
     * 分档规则（GDD §3.6.5 / UCrowdConfig 默认值）：
     *   < LODDistance(1500cm)  → LOD_Full
     *   [1500, CullDistance)   → LOD_Simplified
     *   >= CullDistance(3000cm) → LOD_Culled（位置仍计入密度）
     */
    void UpdateAllAgentsLOD();

    // -----------------------------------------------------------------------
    // 密度上报接口（每 0.5s 定时器触发）
    // -----------------------------------------------------------------------

    /**
     * 密度上报定时器回调。
     * 每 DensityRefreshInterval(0.5s) 触发，采集所有 ActiveAgents（含 Culled）的世界坐标，
     * 调用 AUrbanLevelManager::CrowdDensityGrid.Refresh(AgentPositions)（AC-5）。
     */
    UFUNCTION()
    void ReportCrowdDensity();

    // -----------------------------------------------------------------------
    // 昼夜响应接口
    // -----------------------------------------------------------------------

    /**
     * 昼夜变化回调（订阅 AUrbanLevelManager::OnTimeOfDaySet）。
     * 夜间 EffectiveMaxAgents = MaxCrowdAgents × CrowdDensityMultiplier（约 0.3）。
     * 若当前活跃 NPC 超出 EffectiveMaxAgents，逐步 ReturnAgentToPool。
     * 白天则补充激活直到 MaxCrowdAgents。
     *
     * @param NewTimeOfDay  新的昼夜状态（TOD_Day / TOD_Night）
     */
    UFUNCTION()
    void OnTimeOfDayChanged(ETimeOfDay NewTimeOfDay);

    // -----------------------------------------------------------------------
    // 状态查询接口
    // -----------------------------------------------------------------------

    /** 当前活跃 NPC 数量（供 AC-1 AC-6 测试查询）*/
    UFUNCTION(BlueprintPure, Category = "CrowdManager|Query")
    int32 GetActiveAgentCount() const { return ActiveAgents.Num(); }

    /** 对象池总容量（= MaxCrowdAgents）*/
    UFUNCTION(BlueprintPure, Category = "CrowdManager|Query")
    int32 GetPoolSize() const { return PooledAgents.Num(); }

    /**
     * 统计当前各行为类型的 NPC 数量（供 AC-7 行为比例验证）。
     *
     * @param OutWalking   PASSERBY_WALKING 数量
     * @param OutStanding  PASSERBY_STANDING 数量
     * @param OutSitting   PASSERBY_SITTING 数量
     */
    UFUNCTION(BlueprintCallable, Category = "CrowdManager|Query")
    void GetBehaviorCounts(int32& OutWalking, int32& OutStanding, int32& OutSitting) const;

    // -----------------------------------------------------------------------
    // 可配置参数（Tuning Knobs — GDD §7.4）
    // -----------------------------------------------------------------------

    /**
     * 关卡内同时存在的路人 NPC 最大数量（GDD §3.6.5 MVP 限制 = 30）。
     * 与 UCrowdConfig::MaxCrowdAgents（默认 60）不同——此 Component 使用独立配置。
     * [ADR-003] 可在 DataAsset 中覆盖。
     * 安全范围: [1, 200]
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CrowdManager|Config",
        meta = (ClampMin = "1", ClampMax = "200",
                ToolTip = "路人 NPC 最大数量（GDD MVP = 30）。对象池大小由此决定。GDD §7.4"))
    int32 MaxCrowdAgents = 30;

    /**
     * 路人行走速度（cm/s）。
     * 注入到 ACrowdNPCCharacter 的 UCharacterMovementComponent::MaxWalkSpeed。
     * GDD §7.4 默认: 100 cm/s（慢步）
     * 安全范围: [50, 400] cm/s
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CrowdManager|Config",
        meta = (ClampMin = "50.0", ClampMax = "400.0",
                ToolTip = "路人 NPC 行走速度（cm/s）。GDD §7.4 默认 100 cm/s"))
    float CrowdWalkSpeed = 100.0f;

    /**
     * 站立停留最短时间（秒）。
     * GDD §7.4 / Story AC-4: StandingDuration_Min = 5s
     * 安全范围: [1, 300] 秒
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CrowdManager|Config",
        meta = (ClampMin = "1.0", ClampMax = "300.0",
                ToolTip = "站立停留最短时间（秒）。GDD §7.4 默认 5s"))
    float StandingDuration_Min = 5.0f;

    /**
     * 站立停留最长时间（秒）。
     * GDD §7.4 / Story AC-4: StandingDuration_Max = 30s
     * 安全范围: [1, 300] 秒（必须 >= StandingDuration_Min）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CrowdManager|Config",
        meta = (ClampMin = "1.0", ClampMax = "300.0",
                ToolTip = "站立停留最长时间（秒）。GDD §7.4 默认 30s"))
    float StandingDuration_Max = 30.0f;

    /**
     * 坐姿停留最短时间（秒）。
     * GDD §7.4 / Story AC-4: SittingDuration_Min = 30s
     * 安全范围: [1, 600] 秒
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CrowdManager|Config",
        meta = (ClampMin = "1.0", ClampMax = "600.0",
                ToolTip = "坐姿停留最短时间（秒）。GDD §7.4 默认 30s"))
    float SittingDuration_Min = 30.0f;

    /**
     * 坐姿停留最长时间（秒）。
     * GDD §7.4 / Story AC-4: SittingDuration_Max = 120s
     * 安全范围: [1, 600] 秒（必须 >= SittingDuration_Min）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CrowdManager|Config",
        meta = (ClampMin = "1.0", ClampMax = "600.0",
                ToolTip = "坐姿停留最长时间（秒）。GDD §7.4 默认 120s"))
    float SittingDuration_Max = 120.0f;

    /**
     * LOD 降频距离阈值（cm）。
     * 超过此距离的 NPC 切换到 LOD_Simplified（关闭动画 Tick）。
     * 默认值来自 UCrowdConfig::LODDistance = 1500 cm。
     * 安全范围: [500, 5000] cm
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CrowdManager|LOD",
        meta = (ClampMin = "500.0", ClampMax = "5000.0",
                ToolTip = "LOD 降频距离（cm）。超过此距离关闭动画 Tick。默认 1500 cm"))
    float LODDistance = 1500.0f;

    /**
     * Cull 剔除距离阈值（cm）。
     * 超过此距离的 NPC 切换到 LOD_Culled（Hidden，密度仍计入）。
     * 默认值来自 UCrowdConfig::CullDistance = 3000 cm。
     * 安全范围: [1000, 10000] cm
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CrowdManager|LOD",
        meta = (ClampMin = "1000.0", ClampMax = "10000.0",
                ToolTip = "Cull 剔除距离（cm）。超过此距离隐藏 NPC，密度计入。默认 3000 cm"))
    float CullDistance = 3000.0f;

    /**
     * 兴趣点搜索半径（cm）。
     * Standing / Sitting NPC 调用 GetInterestPointsInRadius(AgentLocation, Radius) 时使用。
     * 安全范围: [100, 5000] cm
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CrowdManager|Config",
        meta = (ClampMin = "100.0", ClampMax = "5000.0",
                ToolTip = "兴趣点搜索半径（cm）。Standing/Sitting NPC 查询目标点时使用"))
    float InterestPointSearchRadius = 1000.0f;

    /**
     * 密度上报时间间隔（秒）。
     * 对应 GDD §3.6.4：每 0.5s 上报一次 NPC 位置列表到 FCrowdDensityGrid。
     * 安全范围: [0.1, 5.0] 秒
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CrowdManager|Config",
        meta = (ClampMin = "0.1", ClampMax = "5.0",
                ToolTip = "密度上报时间间隔（秒）。GDD §3.6.4 默认 0.5s"))
    float DensityRefreshInterval = 0.5f;

private:

    // -----------------------------------------------------------------------
    // 内部引用（运行时缓存）
    // -----------------------------------------------------------------------

    /**
     * 宿主 AUrbanLevelManager 引用（InitializeCrowdPool 时缓存）。
     * 使用 TWeakObjectPtr 避免悬挂指针（关卡卸载时自动无效化）。
     */
    UPROPERTY(Transient)
    TWeakObjectPtr<AUrbanLevelManager> CachedLevelManager;

    // -----------------------------------------------------------------------
    // 对象池容器
    // -----------------------------------------------------------------------

    /**
     * 对象池：所有 ACrowdNPCCharacter 实例（含激活和停用）。
     * 容量固定为 MaxCrowdAgents（InitializeCrowdPool 时 SpawnActor 填充）。
     * 使用 TWeakObjectPtr 避免阻止 GC（Actor 销毁时自动变无效）。
     */
    UPROPERTY(Transient)
    TArray<TWeakObjectPtr<ACrowdNPCCharacter>> PooledAgents;

    /**
     * 当前活跃的 NPC 列表（bIsInPool=false 的子集）。
     * LOD 更新、密度上报均遍历此列表。
     * 容量 <= MaxCrowdAgents（EC-06 约束）。
     */
    UPROPERTY(Transient)
    TArray<TWeakObjectPtr<ACrowdNPCCharacter>> ActiveAgents;

    // -----------------------------------------------------------------------
    // 定时器
    // -----------------------------------------------------------------------

    /** 密度上报定时器句柄（每 DensityRefreshInterval 触发 ReportCrowdDensity）*/
    FTimerHandle DensityReportTimerHandle;

    // -----------------------------------------------------------------------
    // 运行时状态
    // -----------------------------------------------------------------------

    /**
     * 当前昼夜状态（OnTimeOfDayChanged 时更新）。
     * 用于计算 EffectiveMaxAgents。
     */
    ETimeOfDay CurrentTimeOfDay = ETimeOfDay::TOD_Day;

    /**
     * 当前有效最大 NPC 数量（考虑昼夜乘数后的实际上限）。
     * Day: MaxCrowdAgents；Night: FMath::FloorToInt(MaxCrowdAgents × CrowdDensityMultiplier)
     * InitializeCrowdPool 时初始化为 MaxCrowdAgents。
     */
    int32 EffectiveMaxAgents = 30;

    // -----------------------------------------------------------------------
    // 内部辅助方法
    // -----------------------------------------------------------------------

    /**
     * 激活初始批次 NPC（InitializeCrowdPool 结束时调用）。
     * 循环调用 SpawnOrRecycleAgent() 直到 ActiveAgents.Num() == EffectiveMaxAgents。
     */
    void ActivateInitialAgents();

    /**
     * 查询 NavMesh 上的随机可达点（供 WALKING NPC 选取目标）。
     * 封装 UNavigationSystemV1::GetRandomReachablePointInRadius。
     *
     * @param Origin       查询中心世界坐标
     * @param Radius       搜索半径（cm）
     * @param OutLocation  输出随机可达点
     * @return true = 找到可达点；false = 附近无 NavMesh
     */
    bool GetRandomNavMeshPoint(FVector Origin, float Radius, FVector& OutLocation) const;

    /**
     * 为 Standing / Sitting NPC 查询合适的兴趣点。
     * 调用 AUrbanLevelManager::GetInterestPointsInRadius 并筛选：
     *   · SITTING NPC 仅选 EInterestPointType::IPT_Bench 类型
     *   · STANDING NPC 选非 IPT_Bench 类型（其他任意类型）
     *   · 排除 bOccupied=true 的兴趣点
     *   · 按 Priority 降序选优先级最高的
     *
     * @param NearCenter   查询中心位置（NPC 将要激活的位置）
     * @param Behavior     NPC 行为类型（决定兴趣点类型过滤）
     * @param OutPoint     输出兴趣点数据
     * @return true = 找到合适兴趣点；false = 无可用兴趣点（行为应回退到 WALKING）
     */
    bool FindInterestPoint(FVector NearCenter, ECrowdNPCBehavior Behavior,
                           struct FInterestPointData& OutPoint) const;

    /**
     * 计算随机停留时长（秒）。
     * STANDING: FMath::FRandRange(StandingDuration_Min, StandingDuration_Max)
     * SITTING:  FMath::FRandRange(SittingDuration_Min,  SittingDuration_Max)
     * WALKING:  返回 0（WALKING NPC 不停留）
     *
     * @param Behavior  行为类型
     * @return 停留时长（秒）
     */
    float GetRandomStayDuration(ECrowdNPCBehavior Behavior) const;
};
