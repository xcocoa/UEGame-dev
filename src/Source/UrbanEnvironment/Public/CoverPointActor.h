// CoverPointActor.h
// S-024: 隐蔽点系统 — 编辑器可放置掩体点 Actor
// Story: S-024 | Epic: E-004 城市环境系统
// GDD §3.2: 隐蔽点子系统 — 6 种掩体类型 + 方向性遮蔽 + 状态机
// ADR-003: DataAsset 配置模式
//
// 依赖:
//   - FCoverPointData   (ObserverStructs.h)  — S01 消费的共享数据
//   - ECoverType        (ObserverEnums.h)    — 6 种掩体类型
//   - ETimeOfDay        (ObserverEnums.h)    — 昼夜状态
//   - EMovementState    (ObserverEnums.h)    — 玩家姿态（站立/蹲伏）
//   - AUrbanLevelManager                    — 注册中心
//
// 架构说明:
//   FCoverPointData 中 CoverDirection 为单向量（S01 接口约定），
//   但 ACoverPointActor 内部支持 TArray<FVector> CoverDirections（L形角落等），
//   ComputeEffectiveOcclusion 遍历全部方向并取最大遮蔽值写回 FCoverPointData。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ObserverStructs.h"    // FCoverPointData
#include "ObserverEnums.h"      // ECoverType, ETimeOfDay, EMovementState
#include "CoverPointActor.generated.h"

// 前向声明
class AUrbanLevelManager;
class UCoverSystemConfig;
class UArrowComponent;
class UBillboardComponent;

// ============================================================
// ECoverPointState — 掩体点运行时状态机
// GDD §3.2.3
// ============================================================

/**
 * 掩体点运行时状态枚举。
 * 状态转换由 AUrbanLevelManager 驱动（Tick/查询时更新）。
 *
 * 转换规则 (GDD §3.2.3):
 *   IDLE      → CANDIDATE : 玩家进入 InteriorRadius
 *   CANDIDATE → OCCUPIED  : AI 调用 OccupyCoverPoint()
 *   OCCUPIED  → IDLE      : 占用者离开 InteriorRadius × 1.5
 *   ANY       → BLOCKED   : 掩体被摧毁/不可用
 *   IDLE/OCCUPIED → INVALID : ShadowZone + 白天
 *   INVALID   → IDLE      : ShadowZone + 夜晚
 */
UENUM(BlueprintType)
enum class ECoverPointState : uint8
{
    /** 空闲，可供 AI 使用 */
    IDLE        UMETA(DisplayName = "Idle"),

    /** 候选：玩家/AI 在内圈，等待占用 */
    CANDIDATE   UMETA(DisplayName = "Candidate"),

    /** 已被某 AI 占用 */
    OCCUPIED    UMETA(DisplayName = "Occupied"),

    /** 物理阻塞，暂时不可用 */
    BLOCKED     UMETA(DisplayName = "Blocked"),

    /** 无效：ShadowZone 白天状态，或掩体被摧毁 */
    INVALID     UMETA(DisplayName = "Invalid"),
};

// ============================================================
// ACoverPointActor
// ============================================================

/**
 * ACoverPointActor
 * 编辑器可放置的掩体点 Actor。
 *
 * 功能:
 *   - 6 种掩体类型 (GDD §3.2.1)
 *   - 多方向遮蔽法线 TArray<FVector>（支持 L 形角落）
 *   - EffectiveOcclusion 计算 (GDD §4.3):
 *       * 方向扇区检测 + 5° 滞后去抖
 *       * CT_HalfWall 站立/蹲伏双模式
 *       * CT_ShadowZone 昼夜切换
 *       * 0.3s 平滑过渡 Lerp
 *   - 5 态状态机 (GDD §3.2.3)
 *   - BeginPlay 自动注册到 AUrbanLevelManager::CoverPointRegistry
 *   - 调试可视化：方向箭头 + 内圈/扇区
 *
 * 查询接口:
 *   ComputeEffectiveOcclusion()  — UrbanLevelManager 每帧/查询时调用
 *   OccupyCoverPoint()           — AI 占用
 *   ReleaseCoverPoint()          — AI 释放
 *   GetCoverState()              — 查询当前状态
 *   GetCoverPointData()          — 返回 FCoverPointData 引用供 S01 消费
 */
UCLASS(BlueprintType, Blueprintable,
       meta = (DisplayName = "Cover Point Actor"))
class URBANENVIRONMENT_API ACoverPointActor : public AActor
{
    GENERATED_BODY()

public:

    ACoverPointActor();

    // ----------------------------------------------------------
    // AActor 接口
    // ----------------------------------------------------------

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;

#if WITH_EDITOR
    virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
    virtual void OnConstruction(const FTransform& Transform) override;
#endif

    // ----------------------------------------------------------
    // 掩体类型与基础属性 (GDD §3.2.1)
    // ----------------------------------------------------------

    /**
     * 掩体物理类型。
     * 决定 BaseOcclusionRating / CrouchOcclusionRating 的默认值，以及 IsNightOnly 约束。
     * GDD §3.2.1 六种类型对应表:
     *   CT_FullWall   → 0.85 (WALL_CORNER / DOORWAY_ALCOVE 等实心遮蔽)
     *   CT_HalfWall   → 0.10(站立) / 0.75(蹲伏)  LOW_WALL
     *   CT_Pillar     → 0.65  (PILLAR / 柱体)
     *   CT_Corner     → 0.85  (L-CORNER)
     *   CT_Vehicle    → 0.65  (LARGE_OBJECT)
     *   CT_ShadowZone → 0.00(日) / 0.55(夜)
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cover|Type",
        meta = (ToolTip = "掩体物理类型，影响遮蔽效果与可用姿态。GDD §3.2.1"))
    ECoverType CoverType = ECoverType::CT_FullWall;

    /**
     * 基础遮蔽率（站立姿态）[0, 1]。
     * CT_HalfWall 站立下为 0.10（GDD §3.2.1 LOW_WALL）；
     * 其余类型推荐直接使用 CoverType 默认值，可手动覆盖。
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cover|Occlusion",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "站立姿态基础遮蔽率 [0,1]。CT_HalfWall=0.10，CT_FullWall=0.85。GDD §3.2.1"))
    float BaseOcclusionRating = 0.85f;

    /**
     * 蹲伏姿态遮蔽率 [0, 1]。
     * 仅对 CT_HalfWall 有意义（GDD §3.2.1: LOW_WALL 蹲伏=0.75）。
     * 其余类型蹲伏值等同 BaseOcclusionRating。
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cover|Occlusion",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "蹲伏姿态遮蔽率 [0,1]。仅 CT_HalfWall 有效 (=0.75)。GDD §3.2.1"))
    float CrouchOcclusionRating = 0.85f;

    // ----------------------------------------------------------
    // 方向遮蔽 (GDD §3.2.2 / §4.3)
    // ----------------------------------------------------------

    /**
     * 遮蔽方向法线数组（归一化 FVector，世界空间）。
     * 支持多个方向（L 形角落可设 2 个方向）。
     * FCoverPointData.CoverDirection = 第一个（或最佳匹配）方向，供 S01 使用。
     * GDD §3.2.2
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cover|Direction",
        meta = (ToolTip = "遮蔽方向法线数组（世界空间，归一化），支持多向（L 形角落）。GDD §3.2.2"))
    TArray<FVector> CoverDirections;

    /**
     * 遮蔽扇区半角（度）。以每个 CoverDirection 为轴对称展开。
     * 公式变量: ArcHalfAngle — GDD §4.3
     * 默认 60°，安全范围 [15, 90]。GDD §7.1: ArcHalfAngle_Default = 60°
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cover|Direction",
        meta = (ClampMin = "15.0", ClampMax = "90.0",
                ToolTip = "遮蔽扇区半角（度）。CoverAngle < ArcHalfAngle 时视线被遮蔽。GDD §4.3"))
    float CoverArcHalfAngle = 60.0f;

    /**
     * 方向遮蔽滞后角度（度）。防止边界处连续帧来回跳变。
     * 公式变量: DirectionHysteresis — GDD §4.3 / §7.1
     * 推出扇区阈值 = ArcHalfAngle + DirectionHysteresis
     * 默认 5°，安全范围 [0, 15]。
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cover|Direction",
        meta = (ClampMin = "0.0", ClampMax = "15.0",
                ToolTip = "方向遮蔽滞后角（度），防止边界来回跳变。推出阈值 = HalfAngle + Hysteresis。GDD §7.1"))
    float DirectionHysteresisDeg = 5.0f;

    // ----------------------------------------------------------
    // 空间占用范围 (GDD §3.2.3)
    // ----------------------------------------------------------

    /**
     * 内圈半径（厘米）。玩家/AI 进入此范围后掩体转为 CANDIDATE 状态。
     * 公式变量: InteriorRadius — GDD §3.2.3 / §7.1
     * 默认 75 cm。
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cover|Spatial",
        meta = (ClampMin = "10.0", ClampMax = "500.0",
                ToolTip = "内圈半径（cm）。进入后掩体变为 CANDIDATE。公式变量: InteriorRadius。GDD §7.1"))
    float InteriorRadius = 75.0f;

    // ----------------------------------------------------------
    // 夜间专属 & 特殊约束 (GDD §3.2.1 SHADOW_ZONE)
    // ----------------------------------------------------------

    /**
     * 是否为仅夜间有效的掩体（CT_ShadowZone 默认 true）。
     * 白天时此掩体进入 INVALID 状态，遮蔽率强制为 0。
     * GDD §3.2.1: SHADOW_ZONE — 白天无效，夜晚 0.55。
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cover|Constraint",
        meta = (ToolTip = "仅夜间有效。白天状态自动设为 INVALID，遮蔽率=0。GDD §3.2.1 SHADOW_ZONE"))
    bool bIsNightOnly = false;

    /**
     * 是否强制要求蹲伏才能获得完整遮蔽效果（CT_HalfWall 默认 true）。
     * 站立时使用 BaseOcclusionRating，蹲伏时使用 CrouchOcclusionRating。
     * GDD §3.2.1: LOW_WALL — 站立 0.10，蹲伏 0.75。
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cover|Constraint",
        meta = (ToolTip = "强制蹲伏获得全遮蔽。站立=BaseOcclusion，蹲伏=CrouchOcclusion。GDD §3.2.1"))
    bool bRequiresCrouch = false;

    // ----------------------------------------------------------
    // 遮蔽过渡 Lerp 控制 (GDD §4.3 E03: 0.3s 平滑切换)
    // ----------------------------------------------------------

    /**
     * 遮蔽值平滑过渡时间（秒）。
     * 公式变量: OcclusionTransitionTime — GDD §7.1
     * 默认 0.3s。当 EffectiveOcclusion 目标值变化时，以此速度 Lerp。
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cover|Occlusion",
        meta = (ClampMin = "0.0", ClampMax = "2.0",
                ToolTip = "遮蔽率平滑过渡时长（秒）。GDD §4.3 E03 / §7.1 OcclusionTransitionTime"))
    float OcclusionTransitionTime = 0.3f;

    // ----------------------------------------------------------
    // 运行时状态 (只读)
    // ----------------------------------------------------------

    /**
     * 当前掩体状态（IDLE / CANDIDATE / OCCUPIED / BLOCKED / INVALID）。
     * 由 AUrbanLevelManager 或 ACoverPointActor 自身维护。
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cover|Runtime",
        meta = (ToolTip = "掩体运行时状态，由系统驱动，不可手动编辑。"))
    ECoverPointState CoverState = ECoverPointState::IDLE;

    // ----------------------------------------------------------
    // 公共查询/操作接口
    // ----------------------------------------------------------

    /**
     * 计算对指定目标的有效遮蔽率，并写回 FCoverPointData.EffectiveOcclusion。
     *
     * 公式 (GDD §4.3):
     *   1. 对每个 CoverDirection 计算 CoverAngle = Degrees(Acos(Dot(CoverNormal, Dir_Cover→Target)))
     *   2. 滞后判定: 进入阈值 = ArcHalfAngle，推出阈值 = ArcHalfAngle + Hysteresis
     *   3. 在扇区内 → 使用 BaseOcclusionRating（站立）或 CrouchOcclusionRating（蹲伏）
     *   4. CT_ShadowZone: 白天返回 0.0，夜晚返回 ShadowZoneNightOcclusion（0.55）
     *   5. 多方向取最大值写入 FCoverPointData
     *   6. TargetEffectiveOcclusion 更新，Tick 中以 OcclusionTransitionTime Lerp
     *
     * @param TargetPos     目标（AI 视线来源）世界坐标
     * @param PlayerState   玩家/AI 当前运动状态（用于站立/蹲伏判断）
     * @param TimeOfDay     当前昼夜状态（影响 CT_ShadowZone）
     * @return              当前平滑后的有效遮蔽率 [0, 1]
     */
    UFUNCTION(BlueprintCallable, Category = "Cover",
        meta = (ToolTip = "计算对目标的有效遮蔽率（带滞后 + Lerp 平滑）。GDD §4.3"))
    float ComputeEffectiveOcclusion(
        const FVector& TargetPos,
        EMovementState PlayerState,
        ETimeOfDay      TimeOfDay);

    /**
     * AI 占用此掩体点。将状态切换为 OCCUPIED，设置占用者引用。
     * @param Occupant  占用此掩体的 Actor（用于释放时验证）
     * @return          是否成功占用（IDLE/CANDIDATE 状态才可占用）
     */
    UFUNCTION(BlueprintCallable, Category = "Cover",
        meta = (ToolTip = "AI 占用掩体，状态 → OCCUPIED。只有 IDLE/CANDIDATE 可占用。"))
    bool OccupyCoverPoint(AActor* Occupant);

    /**
     * 释放掩体占用。将状态切换回 IDLE。
     * @param Occupant  请求释放的 Actor（与当前占用者不符时返回 false）
     * @return          是否成功释放
     */
    UFUNCTION(BlueprintCallable, Category = "Cover",
        meta = (ToolTip = "释放掩体占用，状态 → IDLE。"))
    bool ReleaseCoverPoint(AActor* Occupant);

    /**
     * 强制设置掩体状态（供 AUrbanLevelManager 内部调用）。
     * @param NewState  目标状态
     */
    UFUNCTION(BlueprintCallable, Category = "Cover",
        meta = (ToolTip = "强制设置掩体状态（仅供系统内部使用）。"))
    void ForceSetCoverState(ECoverPointState NewState);

    /**
     * 返回 FCoverPointData 的 const 引用，供 S01 StealthTracking 查询。
     * EffectiveOcclusion 在 Tick 中持续更新。
     */
    UFUNCTION(BlueprintPure, Category = "Cover",
        meta = (ToolTip = "返回共享 FCoverPointData，供 S01 消费。"))
    const FCoverPointData& GetCoverPointData() const { return CoverData; }

    /** 返回当前运行时状态 */
    UFUNCTION(BlueprintPure, Category = "Cover")
    ECoverPointState GetCoverState() const { return CoverState; }

    /** 返回当前平滑后的有效遮蔽率（与 CoverData.EffectiveOcclusion 同步） */
    UFUNCTION(BlueprintPure, Category = "Cover")
    float GetCurrentEffectiveOcclusion() const { return CurrentEffectiveOcclusion; }

    /** 返回掩体点唯一 ID（由 AUrbanLevelManager 注册时分配） */
    UFUNCTION(BlueprintPure, Category = "Cover")
    int32 GetCoverPointID() const { return CoverPointID; }

    /** 由 AUrbanLevelManager::RegisterCoverPoint 调用，分配唯一 ID */
    void SetCoverPointID(int32 InID) { CoverPointID = InID; }

    /**
     * 返回当前占用此掩体的 Actor（OCCUPIED 状态时有效，其余返回 nullptr）。
     * 供 AUrbanLevelManager::GetOccupiedCoverPoint() 反向查询使用。
     */
    UFUNCTION(BlueprintPure, Category = "Cover")
    AActor* GetOccupantActor() const { return OccupyingActor.Get(); }

    // ----------------------------------------------------------
    // 调试可视化 (GDD §3.2 调试 Gizmo)
    // ----------------------------------------------------------

#if WITH_EDITOR
    /**
     * 在编辑器中绘制掩体点调试信息：
     *   - 方向箭头（每个 CoverDirection 一个）
     *   - 内圈半径圆（InteriorRadius）
     *   - 扇区弧线（ArcHalfAngle）
     *   - 状态颜色编码球体
     */
    void DrawDebugCoverGizmo() const;
#endif

protected:

    // ----------------------------------------------------------
    // 内部辅助
    // ----------------------------------------------------------

    /**
     * 根据 CoverType 初始化 BaseOcclusionRating / CrouchOcclusionRating / bIsNightOnly / bRequiresCrouch 默认值。
     * 仅在 CoverType 被修改时（OnConstruction / PostEditChangeProperty）调用。
     * GDD §3.2.1 各类型默认值。
     */
    void ApplyCoverTypeDefaults();

    /**
     * 判断目标方向是否在指定方向的遮蔽扇区内（含 5° 滞后）。
     *
     * @param CoverNormal       此方向的遮蔽法线（世界空间，归一化）
     * @param DirCoverToTarget  从掩体到目标的单位向量
     * @param bWasPreviouslyInside 上一帧是否在扇区内（用于滞后判定）
     * @return                  本帧是否在扇区内
     */
    bool IsInsideCoverArc(
        const FVector& CoverNormal,
        const FVector& DirCoverToTarget,
        bool           bWasPreviouslyInside) const;

    /**
     * 根据 CoverType + PlayerState + TimeOfDay + 扇区判定结果，返回原始目标遮蔽值。
     * 不含 Lerp，直接返回 [0,1] 浮点数。
     * GDD §4.3 全路径：FullWall / HalfWall / ShadowZone / 扇区外。
     *
     * @param bInsideAnyArc  是否命中至少一个方向的扇区
     * @param PlayerState    玩家运动状态
     * @param TimeOfDay      当前昼夜
     * @return               原始目标遮蔽值
     */
    float ComputeRawOcclusion(
        bool          bInsideAnyArc,
        EMovementState PlayerState,
        ETimeOfDay     TimeOfDay) const;

    // ----------------------------------------------------------
    // 内部运行时数据
    // ----------------------------------------------------------

    /** 共享数据包，S01 通过 GetCoverPointData() 消费 */
    FCoverPointData CoverData;

    /** 掩体点全局唯一 ID，由 UrbanLevelManager 注册时分配 */
    int32 CoverPointID = 0;

    /** 当前平滑后的有效遮蔽率（Lerp 中间值），与 CoverData.EffectiveOcclusion 同步 */
    float CurrentEffectiveOcclusion = 0.0f;

    /** 目标遮蔽率（Lerp 目标，由 ComputeEffectiveOcclusion 更新） */
    float TargetEffectiveOcclusion = 0.0f;

    /**
     * 每个方向的上一帧扇区内/外状态（滞后使用）。
     * 数组长度与 CoverDirections 保持同步。
     * Index i → CoverDirections[i] 对应的滞后状态位。
     */
    TArray<bool> DirectionHysteresisState;

    /** 当前占用此掩体的 Actor（OCCUPIED 状态时有效，其余为 nullptr） */
    UPROPERTY(Transient)
    TWeakObjectPtr<AActor> OccupyingActor;

    // ----------------------------------------------------------
    // ShadowZone 夜间遮蔽率常量 (GDD §3.2.1 / §4.3)
    // ----------------------------------------------------------
    static constexpr float SHADOW_ZONE_NIGHT_OCCLUSION = 0.55f;

    // ----------------------------------------------------------
    // 各 CoverType 默认遮蔽率常量 (GDD §3.2.1)
    // ----------------------------------------------------------
    static constexpr float OCCLUSION_FULL_WALL   = 0.85f;  // CT_FullWall  (WALL_CORNER)
    static constexpr float OCCLUSION_HALF_WALL_STAND  = 0.10f;  // CT_HalfWall 站立
    static constexpr float OCCLUSION_HALF_WALL_CROUCH = 0.75f;  // CT_HalfWall 蹲伏
    static constexpr float OCCLUSION_PILLAR      = 0.65f;  // CT_Pillar
    static constexpr float OCCLUSION_CORNER      = 0.85f;  // CT_Corner   (L-CORNER)
    static constexpr float OCCLUSION_VEHICLE     = 0.65f;  // CT_Vehicle  (LARGE_OBJECT)

#if WITH_EDITORONLY_DATA
    /** 调试箭头组件（编辑器 Gizmo，每个 CoverDirection 一个，运行时不占用资源） */
    UPROPERTY(Transient)
    TArray<UArrowComponent*> DebugArrows;

    /** 编辑器 Gizmo Billboard（掩体图标） */
    UPROPERTY(VisibleAnywhere, Category = "Cover|Debug")
    UBillboardComponent* EditorBillboard = nullptr;
#endif
};
