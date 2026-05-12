// UrbanLevelManager.h
// S-022: AUrbanLevelManager — 城市环境关卡单例 Actor
// S-023: NavMesh 验证 + 路径点系统扩展
// S-028: S01/S02 空间查询接口集成（E-004 终端 Story）
// Story: S-022~S-023, S-028 | Epic: E-004 城市环境系统
//
// ADR-001: S06 作为 AActor 关卡单例（非 UGameInstanceSubsystem）
//   - BeginPlay 中注册到 S05 RunLoopManager
//   - EndPlay 中注销
//   - BeginPlay 末尾广播 OnEnvironmentReady
//
// ADR-003: 通过三个 DataAsset 驱动配置
//   - UCoverSystemConfig, UCrowdConfig, UTimeOfDayConfig
//
// ADR-004: 共享类型来自 ObserverCore
//   - ETimeOfDay, ECoverType, FCoverPointData, FWaypointData (ObserverStructs.h)
//   - Delegate 类型 (ObserverDelegates.h)
//
// ADR-005: BeginPlay 末尾广播 OnEnvironmentReady，S02 订阅此事件
//
// Control Manifest G-16: 禁止直接 include AIBehavior 或 StealthSystem 头文件

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NavigationData.h"             // FNavLocation
#include "ObserverEnums.h"              // ETimeOfDay, ECoverType (from ObserverCore)
#include "ObserverStructs.h"            // FCoverPointData, FWaypointData, FRunConfig (from ObserverCore)
#include "ObserverDelegates.h"          // FOnTimeOfDaySet, FOnPlayerExitMissionBoundary, FOnMissionBoundaryFailed (from ObserverCore)
#include "UrbanEnvironmentConfig.h"     // UCoverSystemConfig, UCrowdConfig, UTimeOfDayConfig
#include "CrowdDensityGrid.h"           // FCrowdDensityGrid (S-025)
#include "UrbanLevelManager.generated.h"

// ============================================================
// 前向声明 (Forward Declarations)
// Actor 类型将在 S-023 ~ S-027 中完整定义
// ============================================================
class ACoverPointActor;       // S-023: 掩体点 Actor
class ACrowdZoneActor;        // S-024: 人群区域 Actor
class AAreaTriggerActor;      // S-025: 区域触发器 Actor (含任务边界)
class AWaypointActor;         // S-023: 路点 Actor（本 Story 完整定义于 WaypointActor.h）
class AInterestPointActor;    // S-027: 兴趣点 Actor

// ============================================================
// FInterestPointData — S06 本地定义（ObserverCore 未收录）
// Owner: S06 (UrbanEnvironment)
// Consumer: S02 (AIBehavior) via GetInterestPointsInRadius()
// NOTE: 若后续 ObserverCore 收录此类型，移除此处本地声明
// ============================================================

/**
 * FInterestPointData
 * NPC 兴趣点数据。S02 AIBehavior 通过 GetInterestPointsInRadius 查询。
 * 对应 GDD §6.2 GetInterestPointsInRadius 接口契约。
 */
USTRUCT(BlueprintType)
struct URBANENVIRONMENT_API FInterestPointData
{
    GENERATED_BODY()

    /** 兴趣点世界坐标 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "InterestPoint")
    FVector Location = FVector::ZeroVector;

    /** 兴趣点唯一标识符（关卡内唯一） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "InterestPoint")
    FName PointID = NAME_None;

    /** NPC 在此兴趣点的推荐停留时长（秒） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "InterestPoint",
        meta = (ClampMin = "0.0", ClampMax = "60.0"))
    float SuggestedStayDuration = 3.0f;

    /** 兴趣点优先级权重（S02 按优先级选择最优兴趣点） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "InterestPoint",
        meta = (ClampMin = "0.0", ClampMax = "10.0"))
    float Priority = 1.0f;

    /** 是否当前被某 NPC 占用（防止多个 NPC 拥挤同一兴趣点） */
    UPROPERTY(BlueprintReadOnly, Category = "InterestPoint")
    bool bOccupied = false;
};

// ============================================================
// OnEnvironmentReady Delegate (AC-4)
// ADR-005: S06 初始化完毕后广播，S02 订阅
// 使用 DECLARE_DYNAMIC_MULTICAST_DELEGATE 以支持 Blueprint 绑定
// ============================================================
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnEnvironmentReady);

/**
 * AUrbanLevelManager
 *
 * 城市环境系统关卡单例 Actor（S06）。
 * 负责持有并管理以下注册表：
 *   - CoverPointRegistry    (掩体点)
 *   - WaypointRegistry      (路点 Schedule)
 *   - CrowdZoneRegistry     (人群区域)
 *   - AreaTriggerRegistry   (区域触发器)
 *   - InterestPointRegistry (兴趣点)
 *   - CrowdDensityGrid      (动态密度网格)
 *
 * 初始化顺序（ADR-005）：
 *   BeginPlay → ReadRunConfig → InitializeEnvironment → OnEnvironmentReady.Broadcast()
 *
 * 查询接口供 S01(PlayerController), S02(AIBehavior), S07(StealthSystem) 使用。
 * 所有接口在 S-022 阶段为空占位实现，后续 Story 填充。
 *
 * 发现方式（ADR-001）：
 *   AUrbanLevelManager* Mgr = Cast<AUrbanLevelManager>(
 *       UGameplayStatics::GetActorOfClass(WorldContextObject, AUrbanLevelManager::StaticClass()));
 */
UCLASS(BlueprintType, Blueprintable, meta = (DisplayName = "Urban Level Manager"))
class URBANENVIRONMENT_API AUrbanLevelManager : public AActor
{
    GENERATED_BODY()

public:

    AUrbanLevelManager();

    // ============================================================
    // AActor Lifecycle Overrides
    // ============================================================

    /**
     * BeginPlay:
     *   1. 单例守卫 (ensureAlwaysMsgf)
     *   2. 注册到 S05 RunLoopManager (ADR-001)
     *   3. 读取 RunConfig.TimeOfDay → CurrentTimeOfDay
     *   4. 调用 InitializeEnvironment() (AC-5)
     *   5. 广播 OnEnvironmentReady (ADR-005)
     */
    virtual void BeginPlay() override;

    /**
     * EndPlay:
     *   从 S05 RunLoopManager 注销 (ADR-001)
     */
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // ============================================================
    // 初始化接口 (Initialization Interface)
    // ADR-001: 由 BeginPlay 内部调用，也可由测试直接调用
    // ============================================================

    /**
     * 从外部注入 FRunConfig 并初始化环境系统。
     * BeginPlay 内部调用。单测时可直接调用以绕过关卡加载。
     *
     * @param InRunConfig  来自 S05 RunLoopManager 的本次 Run 配置
     */
    UFUNCTION(BlueprintCallable, Category = "UrbanEnvironment|Init")
    void Initialize(const FRunConfig& InRunConfig);

    /**
     * 清理所有注册表并重置状态。
     * EndPlay 内部调用。
     */
    UFUNCTION(BlueprintCallable, Category = "UrbanEnvironment|Init")
    void Deinitialize();

    // ============================================================
    // 掩体系统查询接口 (Cover System Queries)
    // GDD §6.2 — 供 S01(PlayerController) 和 S07(StealthSystem) 使用
    // ============================================================

    /**
     * 注册掩体点到 CoverPointRegistry。
     * 由 ACoverPointActor::BeginPlay 调用。
     * 线程安全：仅在 GameThread 调用。
     *
     * @param CoverPoint  要注册的掩体点 Actor
     */
    UFUNCTION(BlueprintCallable, Category = "UrbanEnvironment|Cover")
    void RegisterCoverPoint(ACoverPointActor* CoverPoint);

    /**
     * 从 CoverPointRegistry 注销掩体点。
     * 由 ACoverPointActor::EndPlay 或关卡销毁时调用。
     *
     * @param CoverPoint  要注销的掩体点 Actor
     */
    UFUNCTION(BlueprintCallable, Category = "UrbanEnvironment|Cover")
    void UnregisterCoverPoint(ACoverPointActor* CoverPoint);

        /**
     * 查询玩家当前占用的掩体点。
     * @param Player     玩家 Actor（用于查找其占用记录）
     * @param OutData    [out] 占用掩体点的数据副本
     * @return true 表示正在占用掩体, false 表示未占用（OutData 无效）
     */
    UFUNCTION(BlueprintPure, Category = "UrbanEnvironment|Cover")
    bool GetOccupiedCoverPoint(const AActor* Player, FCoverPointData& OutData) const;

    /**
     * 查询最优候选掩体点。
     * 评分公式：Score = W_ThreatOcclusion * OcclusionDot + W_Distance * (1 - Dist/MaxDist) + W_Reachability * bReachable
     *
     * @param QueryPos     查询世界位置
     * @param ThreatDir    威胁方向（单位向量，背向威胁的掩体得分更高）
     * @param MaxDistance  最大搜索半径（cm），默认 400 cm（来自 UCoverSystemConfig）
     * @param OutData      [out] 最优掩体点数据副本
     * @return true 表示找到合适掩体, false 表示无合适掩体（OutData 无效）
     */
    UFUNCTION(BlueprintPure, Category = "UrbanEnvironment|Cover")
    bool QueryBestCoverPoint(FVector QueryPos, FVector ThreatDir,
                             float MaxDistance, FCoverPointData& OutData) const;

    /**
     * 查询距离玩家最近的候选掩体点（不考虑威胁方向）。
     * 供 S07 StealthSystem 用于判断玩家是否接近掩体。
     *
     * @param PlayerPos    玩家世界位置
     * @param MaxDistance  最大搜索半径（cm），默认 75 cm
     * @param OutData      [out] 最近候选掩体点数据副本
     * @return true 表示范围内找到掩体, false 表示范围内无掩体（OutData 无效）
     */
    UFUNCTION(BlueprintPure, Category = "UrbanEnvironment|Cover")
    bool GetNearestCandidateCoverPoint(FVector PlayerPos,
                                       float MaxDistance, FCoverPointData& OutData) const;

    // ============================================================
    // 人群密度查询接口 (Crowd Density Queries)
    // GDD §6.2 — 供 S01 使用
    // ============================================================

    /**
     * 获取世界坐标处的人群密度（归一化值 [0, 1]）。
     * 使用高斯加权采样周围 GridCellSize 邻域。
     *
     * @param WorldPos  查询世界位置（仅 XY 用于网格索引）
     * @return 归一化密度值，0 = 无人，1 = 满员
     */
    UFUNCTION(BlueprintPure, Category = "UrbanEnvironment|Crowd")
    float GetCrowdDensityAtLocation(FVector WorldPos) const;

    /**
     * 注册路人 NPC 到人群密度系统（S-025）。
     * 由 ACrowdZoneActor 在 NPC Spawn 时调用。
     *
     * 超出 MaxCrowdAgents 限制时静默忽略（EC-07）。
     *
     * @param Agent  要注册的路人 NPC Actor
     */
    UFUNCTION(BlueprintCallable, Category = "UrbanEnvironment|Crowd")
    void RegisterCrowdAgent(AActor* Agent);

    /**
     * 从人群密度系统注销路人 NPC（S-025）。
     * 由 ACrowdZoneActor 在 NPC Despawn 时调用。
     *
     * @param Agent  要注销的路人 NPC Actor
     */
    UFUNCTION(BlueprintCallable, Category = "UrbanEnvironment|Crowd")
    void UnregisterCrowdAgent(AActor* Agent);

    /**
     * 查询当前已注册路人 NPC 数量（S-025）。
     * 供 ACrowdZoneActor 判断是否可以继续 Spawn（EC-07）。
     *
     * @return 当前已注册 NPC 数量，上限 MaxCrowdAgents
     */
    UFUNCTION(BlueprintPure, Category = "UrbanEnvironment|Crowd")
    int32 GetRegisteredCrowdAgentCount() const { return RegisteredCrowdAgents.Num(); }

    // ============================================================
    // 视野与边界查询接口 (LoS & Boundary Queries)
    // GDD §6.2 — 供 S01, S07 使用
    // ============================================================

    /**
     * 检查两点之间视线是否被遮挡（通用接口）。
     * 使用 UWorld::LineTraceTestByChannel 射线检测。
     *
     * @param From     射线起始世界位置
     * @param To       射线目标世界位置
     * @param Channel  碰撞通道，默认 ECC_Visibility
     * @return true = 视线被遮挡（存在障碍物）；false = 视线畅通
     */
    UFUNCTION(BlueprintPure, Category = "UrbanEnvironment|LineOfSight")
    bool IsLineOfSightBlocked(FVector From, FVector To,
                               ECollisionChannel Channel = ECC_Visibility) const;

    /**
     * 检查两点之间视线是否被环境静态遮挡（S01 专用接口）。
     * 与 IsLineOfSightBlocked 不同：查询参数中忽略所有 Pawn，
     * 仅检测墙体、建筑等静态环境碰撞体。
     * 供 S01 PlayerController 判断玩家与 NPC 之间的环境遮挡。
     *
     * @param Start  射线起始世界位置（通常为玩家位置）
     * @param End    射线目标世界位置（通常为 NPC 位置）
     * @return true = 环境静态障碍物遮挡视线；false = 视线畅通或无 World
     */
    UFUNCTION(BlueprintPure, Category = "UrbanEnvironment|LineOfSight")
    bool IsLineOfSightBlockedByEnvironment(FVector Start, FVector End) const;

    /**
     * 查询玩家位置最优掩体对目标位置的有效遮蔽率（S01 接口）。
     * 委托 QueryBestCoverPoint 查找最近掩体，返回其 EffectiveOcclusion 字段。
     * 用于 S07 StealthSystem 计算玩家对 NPC 的隐蔽程度。
     *
     * @param PlayerPos   玩家世界位置（查询原点）
     * @param TargetPos   目标（NPC）世界位置（用于评分方向）
     * @return [0, 1] 遮蔽率，0.0 = 无遮蔽，1.0 = 完全遮蔽；无掩体时返回 0.0
     */
    UFUNCTION(BlueprintPure, Category = "UrbanEnvironment|Cover")
    float GetEffectiveOcclusionAtPosition(FVector PlayerPos, FVector TargetPos) const;

    /**
     * 检查世界坐标是否在当前任务边界内。
     * 遍历 AreaTriggerRegistry 中类型为 MISSION_BOUNDARY 的触发器。
     * 若无任何 MISSION_BOUNDARY 触发器已注册，返回 true（安全降级）。
     *
     * @param WorldPos  要检测的世界位置
     * @return true = 在边界内或无边界定义；false = 越界
     */
    UFUNCTION(BlueprintPure, Category = "UrbanEnvironment|Boundary")
    bool IsWithinMissionBoundary(FVector WorldPos) const;

    // ============================================================
    // 区域触发器注册接口 (AreaTrigger Registry)
    // S-028: 补全 AreaTriggerActor.cpp 调用的缺失接口
    // ============================================================

    /**
     * 注册区域触发器到 AreaTriggerRegistry。
     * 由 AAreaTriggerActor::BeginPlay 调用。
     *
     * @param Trigger  要注册的区域触发器 Actor（nullptr 时安全忽略）
     */
    UFUNCTION(BlueprintCallable, Category = "UrbanEnvironment|AreaTrigger")
    void RegisterAreaTrigger(AAreaTriggerActor* Trigger);

    /**
     * 从 AreaTriggerRegistry 注销区域触发器。
     * 由 AAreaTriggerActor::EndPlay 调用。
     *
     * @param Trigger  要注销的区域触发器 Actor（nullptr 时安全忽略）
     */
    UFUNCTION(BlueprintCallable, Category = "UrbanEnvironment|AreaTrigger")
    void UnregisterAreaTrigger(AAreaTriggerActor* Trigger);

    // ============================================================
    // 兴趣点注册接口 (InterestPoint Registry)
    // S-028: 补全 InterestPointActor.cpp 调用的缺失接口
    // ============================================================

    /**
     * 注册兴趣点到 InterestPointRegistry。
     * 由 AInterestPointActor::BeginPlay 调用。
     *
     * @param InterestPoint  要注册的兴趣点 Actor（nullptr 时安全忽略）
     */
    UFUNCTION(BlueprintCallable, Category = "UrbanEnvironment|InterestPoint")
    void RegisterInterestPoint(AInterestPointActor* InterestPoint);

    /**
     * 从 InterestPointRegistry 注销兴趣点。
     * 由 AInterestPointActor::EndPlay 调用。
     *
     * @param InterestPoint  要注销的兴趣点 Actor（nullptr 时安全忽略）
     */
    UFUNCTION(BlueprintCallable, Category = "UrbanEnvironment|InterestPoint")
    void UnregisterInterestPoint(AInterestPointActor* InterestPoint);

    // ============================================================
    // 导航查询接口 (Navigation Queries)
    // GDD §6.2 — 供 S02 AIBehavior 使用
    // ============================================================

    // --------------------------------------------------------
    // S-023: NavMesh 配置验证
    // --------------------------------------------------------

    /**
     * 验证关卡 NavMesh 设置是否符合项目规范。
     * 通过 ARecastNavMesh 读取运行时 NavMesh 属性并与期望值对比。
     *
     * 期望值（GDD §NavMesh 规范）：
     *   AgentRadius    = 34 cm
     *   AgentHeight    = 180 cm
     *   MaxStepHeight  = 35 cm
     *   MaxSlopeAngle  = 45 度
     *
     * 不匹配时：记录 UE_LOG(LogTemp, Warning, ...) 警告日志，不中断运行。
     * 关卡开发者需在 NavMeshBoundsVolume 的 RecastNavMesh 配置中手动修正。
     *
     * 调用时机：InitializeEnvironment() 内部调用，也可在编辑器中手动触发。
     */
    UFUNCTION(BlueprintCallable, Category = "UrbanEnvironment|Navigation")
    void ValidateNavMeshSettings() const;

    // --------------------------------------------------------
    // S-023: 路径点收集与查询
    // --------------------------------------------------------

    /**
     * 扫描关卡中所有 AWaypointActor，按 ScheduleID 分组并注册到 WaypointRegistry。
     * 每个 ScheduleID 对应的路点数组按 OrderIndex 升序排序。
     *
     * 调用时机：InitializeEnvironment() 内部调用（BeginPlay 阶段）。
     * 重复调用安全：每次调用前清空 WaypointRegistry，重新收集。
     *
     * 边界情况：
     *   - ScheduleID 为 NAME_None 的路点跳过（视为编辑器调试禁用状态）
     *   - WaypointData.WaypointID 为 NAME_None 的路点记录 Warning 后仍收集（使用 Actor Name）
     *   - 关卡中无 AWaypointActor 时：WaypointRegistry 为空，记录 Log 信息
     */
    UFUNCTION(BlueprintCallable, Category = "UrbanEnvironment|Navigation")
    void CollectWaypoints();

    /**
     * 查询指定 Schedule ID 的路点列表。
     *
     * @param ScheduleID  路点 Schedule 标识符
     * @return 该 Schedule 的路点数组（按 OrderIndex 升序排序），若不存在返回空数组
     */
    UFUNCTION(BlueprintPure, Category = "UrbanEnvironment|Navigation")
    TArray<FWaypointData> GetWaypointsForSchedule(FName ScheduleID) const;

    /**
     * 查询指定半径内的兴趣点列表。
     *
     * @param Center  查询中心世界位置
     * @param Radius  搜索半径（cm）
     * @return 范围内兴趣点数组
     */
    UFUNCTION(BlueprintPure, Category = "UrbanEnvironment|Navigation")
    TArray<FInterestPointData> GetInterestPointsInRadius(FVector Center, float Radius) const;

    /**
     * 在 NavMesh 上查找从 StartPos 到 EndPos 的路径。
     * 封装 UNavigationSystemV1::FindPathToLocationSynchronously。
     *
     * @param StartPos       路径起始世界位置
     * @param EndPos         路径目标世界位置
     * @param OutPathPoints  输出路径点数组（世界坐标）
     * @param bOutIsPartial  输出：是否为部分路径（无法到达目标时为 true）
     * @return true = 找到路径（含部分路径）；false = 完全无路径
     */
    UFUNCTION(BlueprintCallable, Category = "UrbanEnvironment|Navigation")
    bool FindPath(FVector StartPos, FVector EndPos,
                  TArray<FVector>& OutPathPoints, bool& bOutIsPartial) const;

    /**
     * 将世界坐标投影到 NavMesh 上最近的可导航点。
     * 封装 UNavigationSystemV1::ProjectPointToNavigation。
     *
     * @param WorldPos         要投影的世界位置
     * @param OutNavPoint     输出：NavMesh 上最近可导航点的世界坐标
     * @return true = 投影成功；false = 附近无 NavMesh
     */
    UFUNCTION(BlueprintCallable, Category = "UrbanEnvironment|Navigation")
    bool ProjectToNavMesh(FVector WorldPos, FVector& OutNavPoint) const;

    // ============================================================
    // Delegates (AC-4)
    // ADR-004: 类型定义在 ObserverDelegates.h (ObserverCore)
    // ADR-005: OnEnvironmentReady 在 BeginPlay 末尾广播
    // ============================================================

    /**
     * 环境初始化完毕通知。
     * S02 AIBehavior 订阅此事件以确认环境就绪（ADR-005）。
     */
    UPROPERTY(BlueprintAssignable, Category = "UrbanEnvironment|Events")
    FOnEnvironmentReady OnEnvironmentReady;

    /**
     * 昼夜状态设置通知。
     * 广播时机：Initialize() 读取 RunConfig.TimeOfDay 后。
     * ADR-004: 类型 FOnTimeOfDaySet 定义于 ObserverDelegates.h
     *   DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTimeOfDaySet, ETimeOfDay, NewTimeOfDay)
     */
    UPROPERTY(BlueprintAssignable, Category = "UrbanEnvironment|Events")
    FOnTimeOfDaySet OnTimeOfDaySet;

    /**
     * 玩家离开任务边界通知。
     * 广播时机：AAreaTriggerActor 检测到 MISSION_BOUNDARY 类型越界时。
     * ADR-004: 类型 FOnPlayerExitMissionBoundary 定义于 ObserverDelegates.h
     *   DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPlayerExitMissionBoundary) — 无参数
     */
    UPROPERTY(BlueprintAssignable, Category = "UrbanEnvironment|Events")
    FOnPlayerExitMissionBoundary OnPlayerExitMissionBoundary;

    /**
     * 任务边界失败通知（越界超时后广播）。
     * 广播时机：BoundaryFailDelay 倒计时结束，玩家仍未返回。
     * ADR-004: 类型 FOnMissionBoundaryFailed 定义于 ObserverDelegates.h
     *   DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMissionBoundaryFailed)
     */
    UPROPERTY(BlueprintAssignable, Category = "UrbanEnvironment|Events")
    FOnMissionBoundaryFailed OnMissionBoundaryFailed;

    // ============================================================
    // DataAsset 配置引用 (ADR-003)
    // 在关卡 BP 或 Details 面板中赋值
    // ============================================================

    /** 掩体系统配置 DataAsset（DA_Cover_Config.uasset）*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UrbanEnvironment|Config")
    UCoverSystemConfig* CoverConfig;

    /** 人群密度系统配置 DataAsset（DA_Crowd_Config.uasset）*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UrbanEnvironment|Config")
    UCrowdConfig* CrowdConfig;

    /** 当前昼夜配置 DataAsset（运行时由 Initialize 根据 RunConfig.TimeOfDay 选择）*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UrbanEnvironment|Config")
    UTimeOfDayConfig* TimeOfDayConfig;

    // ============================================================
    // 只读状态查询（供 Blueprint 和其他系统读取）
    // ============================================================

    /** 当前昼夜状态（由 Initialize 从 RunConfig 读取）*/
    UFUNCTION(BlueprintPure, Category = "UrbanEnvironment|State")
    ETimeOfDay GetCurrentTimeOfDay() const { return CurrentTimeOfDay; }

    /** 当前活跃 AI Agent 数量（由 S02 更新）*/
    UFUNCTION(BlueprintPure, Category = "UrbanEnvironment|State")
    int32 GetTotalActiveAgents() const { return TotalActiveAgents; }

    /** 环境是否已完成初始化（OnEnvironmentReady 是否已广播）*/
    UFUNCTION(BlueprintPure, Category = "UrbanEnvironment|State")
    bool IsEnvironmentReady() const { return bEnvironmentReady; }

protected:

    // ============================================================
    // 内部注册表 (Registries) — Appendix B
    // AC-2: 以下容器必须存在且编译通过
    // ============================================================

    /** 掩体点注册表。Key: CoverPoint UID (int32), Value: ACoverPointActor* */
    UPROPERTY()
    TMap<int32, ACoverPointActor*> CoverPointRegistry;

    /** 路点 Schedule 注册表。Key: ScheduleID (FName), Value: 路点数组（按 OrderIndex 排序）
     *  非反射容器 — UHT 不支持嵌套 TMap<K, TArray<V>> */
    TMap<FName, TArray<FWaypointData>> WaypointRegistry;

    /** 人群区域注册表（由 S-024 ACrowdZoneActor 注册）— 非反射，类尚未实现 */
    TArray<ACrowdZoneActor*> CrowdZoneRegistry;

    /** 区域触发器注册表（含任务边界 MISSION_BOUNDARY 类型）— 非反射，类尚未实现 */
    TArray<AAreaTriggerActor*> AreaTriggerRegistry;

    /**
     * 兴趣点注册表（S-027/S-028）。
     * Key 由 AInterestPointActor 持有的 PointID 唯一标识。
     * GetInterestPointsInRadius 遍历此数组进行距离过滤。
     * bOccupied=true 的兴趣点将从查询结果中排除。
     */
    UPROPERTY()
    TArray<AInterestPointActor*> InterestPointRegistry;

    /**
     * 人群密度网格（S-025）。
     * 均匀 200cm 网格 + 高斯加权采样。
     * 每 DensityRefreshInterval 秒由定时器刷新一次（GDD §3.3.3）。
     * 取代原始 TArray<float> CrowdDensityGrid。
     */
    UPROPERTY()
    FCrowdDensityGrid CrowdDensityGrid;

    /**
     * 当前已注册的路人 NPC Actor 列表（S-025, EC-07）。
     * 最多 MaxCrowdAgents（默认 60）个。
     * 每次 RefreshCrowdDensityGrid 时提取 Actor 世界坐标传入 FCrowdDensityGrid::Refresh。
     */
    UPROPERTY()
    TArray<TWeakObjectPtr<AActor>> RegisteredCrowdAgents;

    /** 当前昼夜状态（从 RunConfig.TimeOfDay 读取）*/
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "UrbanEnvironment|State")
    ETimeOfDay CurrentTimeOfDay;

    /** 当前活跃 AI Agent 总数（由 S02 AIBehavior 通过注册/注销接口维护）*/
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "UrbanEnvironment|State")
    int32 TotalActiveAgents;

    /** 环境是否已初始化完毕（防止 S02 在 OnEnvironmentReady 广播前访问注册表）*/
    bool bEnvironmentReady;

    // ============================================================
    // 内部初始化流程 (AC-5)
    // ============================================================

    /**
     * 环境初始化函数。
     * 在 BeginPlay 中调用（AC-5）。
     * 各 Story 实现进度：
     *   S-023 (本 Story): ValidateNavMeshSettings + CollectWaypoints ✓
     *   S-024: CrowdZoneRegistry + CrowdDensityGrid 刷新
     *   S-025: AreaTriggerRegistry + 边界检测
     *   S-027: InterestPoint 查询
     */
    UFUNCTION()
    void InitializeEnvironment();

    /**
     * 密度网格刷新 Tick 处理函数。
     * 由 FTimerHandle DensityRefreshTimer 每 DensityRefreshInterval 秒触发。
     * 当前为空实现，S-024 填充实际逻辑。
     */
    UFUNCTION()
    void RefreshCrowdDensityGrid();

private:

    // ============================================================
    // S-023: NavMesh 期望规格常量（GDD NavMesh 规范）
    // 由 ValidateNavMeshSettings() 用于比对 ARecastNavMesh 运行时属性
    // ============================================================

    /** 期望 AgentRadius（cm）— NPC 碰撞胶囊体半径 */
    static constexpr float kExpectedAgentRadius   = 34.0f;

    /** 期望 AgentHeight（cm）— NPC 碰撞胶囊体高度 */
    static constexpr float kExpectedAgentHeight   = 180.0f;

    /** 期望 MaxStepHeight（cm）— 台阶最大高度 */
    static constexpr float kExpectedMaxStepHeight = 35.0f;

    /** 期望 MaxSlopeAngle（度）— 可导航最大坡角 */
    static constexpr float kExpectedMaxSlopeAngle = 45.0f;

    // ============================================================
    // 内部定时器句柄
    // ============================================================

    /** 人群密度网格刷新定时器（GDD §3.7: 0.5s 刷新间隔）*/
    FTimerHandle DensityRefreshTimerHandle;
};
