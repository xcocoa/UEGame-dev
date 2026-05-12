// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-034 — 路人NPC人群代理 (Detour Crowd)
// File:  AIBehavior/Public/CrowdNPCCharacter.h
//
// ACrowdNPCCharacter — 轻量路人 NPC Actor（Detour Crowd 驱动）
//
// 架构层次 (GDD §3.6.2):
//   ACrowdNPCCharacter (ACharacter 子类)
//   └── 由 ADetourCrowdAIController 自动 Possess（AutoPossessAI）
//       └── UCrowdFollowingComponent（UE4 内置 Detour Crowd 寻路）
//
// LOD 分级 (GDD §3.6.5 MVP 约束 / UCrowdConfig):
//   Full       (<1500cm)  完整动画 + 正常碰撞
//   Simplified (1500-3000cm) 关闭动画 Tick / 简化碰撞
//   Culled     (>3000cm)  SetActorHiddenInGame=true；密度计入但不渲染
//
// 行为状态 (GDD §3.6.3):
//   PASSERBY_WALKING   70% — 沿 Spline/路径点持续行走
//   PASSERBY_STANDING  15% — 在 InterestPoint 附近原地停留
//   PASSERBY_SITTING   15% — 在 IPT_Bench 类型 InterestPoint 坐下
//
// 停留时长 (GDD §7.4 Tuning Knobs / Story AC-4):
//   Standing: [5, 30] 秒（StandingDuration_Min/Max in UCrowdManagerComponent）
//   Sitting:  [30, 120] 秒（SittingDuration_Min/Max in UCrowdManagerComponent）
//
// 对象池 (GDD §3.6.2 / Story AC-6):
//   UCrowdManagerComponent 负责 SpawnActor 预分配；复用时调用 ActivateFromPool()。
//   停用时 SetActorHiddenInGame(true) + SetActorTickEnabled(false)，不 Destroy。
//
// MVP 约束 (GDD §3.6.5):
//   - 无 UAIPerceptionComponent（路人不感知玩家）
//   - 不与目标 NPC 交互
//   - MaxCrowdAgents = 30（由 UCrowdManagerComponent 控制）
//
// [ADR-004] 不引用 ObserverCore ETargetAIState（路人无警觉状态机）
// [ADR-004] 不引用 StealthSystem（Control Manifest 禁止）
// Control Manifest: 本文件不得 include 任何 StealthSystem 模块头文件

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "UrbanLevelManager.h"          // FInterestPointData (USTRUCT — UHT 需要完整类型)
#include "CrowdNPCCharacter.generated.h"

// ============================================================
// ECrowdNPCBehavior — 路人 NPC 行为状态枚举
// GDD §3.6.3: 行为比例 Walking 70% / Standing 15% / Sitting 15%
// ============================================================

/**
 * 路人 NPC 当前行为状态。
 * UCrowdManagerComponent 在 Spawn 时按 GDD §3.6.3 概率分配。
 */
UENUM(BlueprintType)
enum class ECrowdNPCBehavior : uint8
{
    /** 沿 Spline 路径或随机路径点持续行走（70% 概率分配）*/
    PASSERBY_WALKING  UMETA(DisplayName = "Passerby Walking"),

    /** 在 InterestPoint 附近原地站立停留（15% 概率分配）*/
    PASSERBY_STANDING UMETA(DisplayName = "Passerby Standing"),

    /** 在 IPT_Bench 类型兴趣点坐下休息（15% 概率分配）*/
    PASSERBY_SITTING  UMETA(DisplayName = "Passerby Sitting"),
};

// ============================================================
// ECrowdNPCLODState — 路人 NPC LOD 分级枚举
// GDD §3.6.5 MVP 约束 / UCrowdConfig LODDistance / CullDistance
// ============================================================

/**
 * 路人 NPC 的渲染/物理 LOD 级别。
 * UCrowdManagerComponent 每帧根据与玩家距离更新；ACrowdNPCCharacter 响应切换。
 */
UENUM(BlueprintType)
enum class ECrowdNPCLODState : uint8
{
    /** 距离 < LODDistance(1500cm)：完整动画 + 正常碰撞胶囊体 */
    LOD_Full       UMETA(DisplayName = "Full"),

    /** 距离 1500–3000cm：关闭 Mesh SkeletalMesh Tick / 简化碰撞（复杂→简单胶囊体）*/
    LOD_Simplified UMETA(DisplayName = "Simplified"),

    /** 距离 > CullDistance(3000cm)：SetActorHiddenInGame=true；密度计入，不渲染 */
    LOD_Culled     UMETA(DisplayName = "Culled"),
};

// ============================================================
// ACrowdNPCCharacter
// ============================================================

/**
 * ACrowdNPCCharacter
 *
 * 路人 NPC 轻量 Actor（S-034）。
 * 由 ADetourCrowdAIController 自动 Possess，使用 UE4 Detour Crowd 寻路与避让。
 *
 * 对外接口（供 UCrowdManagerComponent 调用）：
 *   · ActivateFromPool()   — 从对象池激活并配置行为
 *   · DeactivateToPool()   — 停用并归还对象池
 *   · SetLODState()        — 切换 LOD 级别（Full / Simplified / Culled）
 *   · SetBehavior()        — 设置行为状态（Walking / Standing / Sitting）
 *   · GetCurrentBehavior() — 查询当前行为状态（供密度上报聚合使用）
 *   · GetCurrentLOD()      — 查询当前 LOD 级别
 *
 * 停留目标点：Standing / Sitting 行为由 UCrowdManagerComponent 查询
 *   AUrbanLevelManager::GetInterestPointsInRadius 后注入到此 Actor。
 *
 * 注意（MVP 约束）：
 *   本类不持有 UAIPerceptionComponent；路人不感知玩家（GDD §3.6.5）。
 */
UCLASS(BlueprintType, Blueprintable,
       meta = (DisplayName = "Crowd NPC Character"))
class AIBEHAVIOR_API ACrowdNPCCharacter : public ACharacter
{
    GENERATED_BODY()

public:

    ACrowdNPCCharacter();

    // -----------------------------------------------------------------------
    // AActor / ACharacter Lifecycle
    // -----------------------------------------------------------------------

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // -----------------------------------------------------------------------
    // 对象池接口
    // GDD §3.6.2: UCrowdManagerComponent 管理对象池，通过此接口激活/停用 Actor
    // -----------------------------------------------------------------------

    /**
     * 从对象池激活此 NPC。
     * 调用方：UCrowdManagerComponent::SpawnOrRecycleAgent()
     *
     * 流程：
     *   1. SetActorLocation(SpawnLocation)
     *   2. SetActorHiddenInGame(false)
     *   3. SetActorTickEnabled(true)
     *   4. SetBehavior(InitialBehavior)
     *   5. 若行为为 STANDING / SITTING，缓存 TargetInterestPoint 并开始停留计时器
     *
     * @param SpawnLocation      世界坐标，NPC 激活后的初始位置
     * @param InitialBehavior    初始行为类型（由 UCrowdManagerComponent 按概率分配）
     * @param TargetPoint        停留目标点（仅 STANDING/SITTING 有效；WALKING 传 nullptr）
     * @param StayDuration       停留时长（秒）；WALKING 行为忽略此参数
     */
    UFUNCTION(BlueprintCallable, Category = "CrowdNPC|Pool")
    void ActivateFromPool(FVector SpawnLocation,
                          ECrowdNPCBehavior InitialBehavior,
                          const FInterestPointData& TargetPoint,
                          float StayDuration);

    /**
     * 停用此 NPC 并归还对象池。
     * 调用方：UCrowdManagerComponent::ReturnAgentToPool()
     *
     * 流程：
     *   1. 清除停留计时器（GetWorld()->GetTimerManager().ClearTimer）
     *   2. SetActorHiddenInGame(true)
     *   3. SetActorTickEnabled(false)
     *   4. 重置行为/LOD 状态
     *   5. 清空 CachedInterestPointID（避免影响下次复用）
     */
    UFUNCTION(BlueprintCallable, Category = "CrowdNPC|Pool")
    void DeactivateToPool();

    /** 查询此 NPC 当前是否在对象池中（已停用）*/
    UFUNCTION(BlueprintPure, Category = "CrowdNPC|Pool")
    bool IsInPool() const { return bIsInPool; }

    // -----------------------------------------------------------------------
    // LOD 控制接口
    // GDD §3.6.5: LOD 分级降低渲染/物理开销
    // -----------------------------------------------------------------------

    /**
     * 设置 NPC LOD 级别。
     * 调用方：UCrowdManagerComponent::UpdateAgentLOD()（每帧）
     *
     * LOD 切换逻辑：
     *   LOD_Full       → 开启 SkeletalMesh Tick / 恢复 QueryAndPhysics 碰撞
     *   LOD_Simplified → 关闭 SkeletalMesh Tick / 切换为 NoCollision（保留胶囊体）
     *   LOD_Culled     → SetActorHiddenInGame(true)，SkeletalMesh Tick 关闭
     *                    （密度由 Manager 持有 Actor 位置列表计入，不依赖 Tick）
     *
     * @param NewLODState  目标 LOD 级别
     */
    UFUNCTION(BlueprintCallable, Category = "CrowdNPC|LOD")
    void SetLODState(ECrowdNPCLODState NewLODState);

    /**
     * 查询当前 LOD 级别。
     * Consumer: UCrowdManagerComponent 聚合 LOD 统计用。
     */
    UFUNCTION(BlueprintPure, Category = "CrowdNPC|LOD")
    ECrowdNPCLODState GetCurrentLOD() const { return CurrentLOD; }

    // -----------------------------------------------------------------------
    // 行为状态接口
    // GDD §3.6.3: 行为状态由 UCrowdManagerComponent 在 Activate 时注入
    // -----------------------------------------------------------------------

    /**
     * 设置 NPC 行为状态。
     * 内部按行为类型配置 ADetourCrowdAIController 移动目标：
     *   WALKING  → 选取随机路径点或 Spline 目标，持续移动
     *   STANDING → 移动到 TargetInterestPoint.Location 后停止
     *   SITTING  → 移动到 TargetInterestPoint.Location 后停止并播放坐下动画
     *
     * @param NewBehavior  目标行为类型
     */
    UFUNCTION(BlueprintCallable, Category = "CrowdNPC|Behavior")
    void SetBehavior(ECrowdNPCBehavior NewBehavior);

    /**
     * 查询当前行为状态。
     * Consumer: UCrowdManagerComponent 统计行为比例（AC-7 验证用）。
     */
    UFUNCTION(BlueprintPure, Category = "CrowdNPC|Behavior")
    ECrowdNPCBehavior GetCurrentBehavior() const { return CurrentBehavior; }

    // -----------------------------------------------------------------------
    // 兴趣点接口（Standing / Sitting 行为专用）
    // -----------------------------------------------------------------------

    /**
     * 注入停留目标兴趣点数据（STANDING / SITTING 行为激活时调用）。
     * WALKING 行为不使用兴趣点，调用此方法无效（静默忽略）。
     *
     * @param PointData    来自 AUrbanLevelManager::GetInterestPointsInRadius 的兴趣点数据
     * @param StayDuration 停留时长（秒）；超时后通知 UCrowdManagerComponent 重新分配行为
     */
    UFUNCTION(BlueprintCallable, Category = "CrowdNPC|Behavior")
    void SetTargetInterestPoint(const FInterestPointData& PointData, float StayDuration);

    /**
     * 查询当前占用的兴趣点 ID。
     * NAME_None 表示此 NPC 未占用任何兴趣点（WALKING 行为或初始状态）。
     */
    UFUNCTION(BlueprintPure, Category = "CrowdNPC|Behavior")
    FName GetOccupiedInterestPointID() const { return CachedInterestPointID; }

    // -----------------------------------------------------------------------
    // 空间查询接口（供 UCrowdManagerComponent 密度上报使用）
    // -----------------------------------------------------------------------

    /**
     * 返回 NPC 当前世界坐标（等同 GetActorLocation()）。
     * UCrowdManagerComponent 每 0.5s 聚合所有活跃 NPC 位置列表，
     * 调用 FCrowdDensityGrid::Refresh() 更新密度网格（GDD §3.6.4 / AC-5）。
     *
     * @return 世界坐标（cm），仅 XY 用于密度网格索引
     */
    UFUNCTION(BlueprintPure, Category = "CrowdNPC|Query")
    FVector GetAgentWorldPosition() const { return GetActorLocation(); }

protected:

    // -----------------------------------------------------------------------
    // 内部状态
    // -----------------------------------------------------------------------

    /**
     * 当前行为状态（ECrowdNPCBehavior）。
     * 由 SetBehavior() / ActivateFromPool() 写入；GetCurrentBehavior() 读取。
     */
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "CrowdNPC|State",
        meta = (ToolTip = "当前路人行为状态（GDD §3.6.3）"))
    ECrowdNPCBehavior CurrentBehavior = ECrowdNPCBehavior::PASSERBY_WALKING;

    /**
     * 当前 LOD 级别（ECrowdNPCLODState）。
     * 由 UCrowdManagerComponent::UpdateAgentLOD() 每帧写入。
     */
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "CrowdNPC|State",
        meta = (ToolTip = "当前 LOD 级别（Full/Simplified/Culled）"))
    ECrowdNPCLODState CurrentLOD = ECrowdNPCLODState::LOD_Full;

    /**
     * NPC 是否当前在对象池中（停用状态）。
     * true = 停用（Hidden + TickDisabled）；false = 活跃中。
     */
    bool bIsInPool = true;

    /**
     * 当前占用的兴趣点 ID（STANDING / SITTING 行为使用）。
     * NAME_None = 未占用任何兴趣点。
     * DeactivateToPool() 时清零。
     */
    FName CachedInterestPointID = NAME_None;

    /**
     * 停留超时回调——时间到后通知 Manager 重新分配行为。
     * Timer: SetTimer → OnStayDurationExpired（UFUNCTION）
     */
    FTimerHandle StayTimerHandle;

    /**
     * 当前停留目标世界位置（STANDING / SITTING 有效）。
     * SetTargetInterestPoint 时缓存，用于移动命令。
     */
    FVector CachedTargetLocation = FVector::ZeroVector;

    // -----------------------------------------------------------------------
    // 内部辅助方法
    // -----------------------------------------------------------------------

    /**
     * 停留计时器过期回调。
     * 由 StayTimerHandle 触发；通知 UCrowdManagerComponent 重新分配此 NPC 行为。
     * 实现：广播 OnStayExpired 或直接通知 Manager（通过 GetOwner / GetWorld 查找）。
     */
    UFUNCTION()
    void OnStayDurationExpired();

    /**
     * 发送移动指令到 ADetourCrowdAIController。
     * 封装 Cast<AAIController>(GetController())->MoveToLocation()。
     *
     * @param Destination  目标世界坐标
     */
    void RequestMoveTo(FVector Destination);

    /**
     * 重置 LOD 相关组件状态（Simplified / Culled → Full 时调用）。
     * 开启 SkeletalMesh Tick、恢复碰撞 Profile（"Pawn"）、SetActorHiddenInGame(false)。
     */
    void ApplyFullLOD();

    /**
     * 应用 Simplified LOD：关闭 SkeletalMesh Tick，切换碰撞为 "BlockAll"（仅胶囊体）。
     * 不改变 Hidden 状态。
     */
    void ApplySimplifiedLOD();

    /**
     * 应用 Culled LOD：SetActorHiddenInGame(true) + 关闭 SkeletalMesh Tick。
     * 位置仍由 Manager 持有，密度计入但不渲染。
     */
    void ApplyCulledLOD();
};
