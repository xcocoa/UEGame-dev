// CrowdDensityGrid.h
// S-025: 人群密度网格 — 均匀 200cm 网格 + 高斯加权采样
// Story: S-025 | Epic: E-004 城市环境系统
//
// ADR-003: 所有参数由 UCrowdConfig DataAsset 驱动
// Control Manifest C-BLOCK-04 (resolved):
//   GetDensityAtLocation 仅输出原始 ρ_crowd，不计算遮蔽加成
//
// 公式参考 (GDD §4.1):
//   GridX          = Floor((WorldX - OriginX) / CellSize)
//   GridY          = Floor((WorldY - OriginY) / CellSize)
//   CellDensity    = Clamp(NPC_Count / CellExpectedMax, 0, 1)
//   W(d)           = exp(-d² / (2σ²))
//   LocalDensity   = ΣCellDensity[x,y]×W(d) / ΣW(d)
//
// EC-05: 被 Cull 的格子密度冻结（不随刷新清零）
// EC-06: 越界查询返回 0.0，不崩溃

#pragma once

#include "CoreMinimal.h"
#include "CrowdDensityGrid.generated.h"

// ============================================================
// ECrowdCellLODState — 单元格 LOD 状态
// ============================================================

UENUM(BlueprintType)
enum class ECrowdCellLODState : uint8
{
    /** 正常刷新 */
    Active   UMETA(DisplayName = "Active"),
    /** 距离玩家 >3000cm，密度冻结（EC-05） */
    Frozen   UMETA(DisplayName = "Frozen"),
};

// ============================================================
// FCrowdDensityGrid — 均匀网格数据结构
//
// 内嵌于 AUrbanLevelManager（ADR-001）。
// 线程不安全：所有方法须在 Game Thread 调用。
// ============================================================

USTRUCT(BlueprintType)
struct URBANENVIRONMENT_API FCrowdDensityGrid
{
    GENERATED_BODY()

    // ----------------------------------------------------------
    // 网格元数据 (Grid Metadata)
    // ----------------------------------------------------------

    /** 网格世界坐标原点（左下角，XY 平面） */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrowdGrid|Meta")
    FVector Origin = FVector::ZeroVector;

    /** 网格 X 方向格数 */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrowdGrid|Meta")
    int32 Width = 0;

    /** 网格 Y 方向格数 */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrowdGrid|Meta")
    int32 Height = 0;

    /** 格子边长（cm），默认 200cm（GDD §3.3.3） */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrowdGrid|Meta")
    float CellSize = 200.0f;

    /** 高斯标准差（cm），控制密度空间平滑度，默认 300cm（DataAsset） */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrowdGrid|Meta")
    float GaussianSigma = 300.0f;

    /** 单格预期最大 NPC 数量，用于归一化 CellDensity（GDD §4.1） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CrowdGrid|Meta",
        meta = (ClampMin = "1.0", ClampMax = "20.0"))
    float CellExpectedMax = 4.0f;

    /** 高斯采样邻域半径（格数），默认 2 格 = 400cm（GDD §4.1） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CrowdGrid|Meta",
        meta = (ClampMin = "1", ClampMax = "6"))
    int32 GaussianSampleRadiusCells = 2;

    // ----------------------------------------------------------
    // 网格数据 (Grid Data)
    // ----------------------------------------------------------

    /**
     * 密度值数组，一维展开，索引 = GX * Height + GY。
     * 每个值 ∈ [0, 1]，0 = 无人，1 = 格子满员。
     * 由 Refresh() 每 0.5s 更新一次。
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CrowdGrid|Data")
    TArray<float> Cells;

    /**
     * 格子冻结标志（EC-05：Cull 区域密度冻结）。
     * true = 本格子在下次 Refresh 时保持当前值不清零。
     * AUrbanLevelManager 在 CrowdZone 进入/退出 Cull 距离时操作此标志。
     */
    UPROPERTY(VisibleAnywhere, Category = "CrowdGrid|LOD")
    TArray<bool> bFrozen;

    // ----------------------------------------------------------
    // 生命周期 (Lifecycle)
    // ----------------------------------------------------------

    /**
     * 初始化网格。
     * 根据世界空间包围盒和格子尺寸计算 Width × Height，分配数组。
     *
     * @param InOrigin       网格原点（NavMeshBounds 左下角，XY 平面）
     * @param WorldSizeX_cm  X 方向世界尺寸（cm）
     * @param WorldSizeY_cm  Y 方向世界尺寸（cm）
     * @param InCellSize     格子边长（cm），默认 200
     * @param InSigma        高斯标准差（cm），默认 300
     * @param InExpectedMax  单格预期最大 NPC 数，默认 4
     * @param InSampleRadius 采样邻域半径（格数），默认 2
     */
    void Initialize(
        FVector InOrigin,
        float WorldSizeX_cm,
        float WorldSizeY_cm,
        float InCellSize    = 200.0f,
        float InSigma       = 300.0f,
        float InExpectedMax = 4.0f,
        int32 InSampleRadius = 2);

    /** 网格是否已初始化（Cells 已分配） */
    bool IsValid() const;

    // ----------------------------------------------------------
    // 密度刷新 (Density Refresh)
    // ----------------------------------------------------------

    /**
     * 刷新网格密度值。
     * 由 AUrbanLevelManager 的 0.5s 定时器调用。
     *
     * 流程：
     *   1. 未冻结的格子清零
     *   2. 统计每格 NPC 数量（WorldXY → GridXY）
     *   3. 归一化：CellDensity = Clamp(count / CellExpectedMax, 0, 1)
     *
     * @param AgentWorldPositions  当前帧所有已注册路人 NPC 的世界坐标列表
     *                             （由 AUrbanLevelManager::RegisteredCrowdAgents 提供）
     */
    void Refresh(const TArray<FVector>& AgentWorldPositions);

    // ----------------------------------------------------------
    // 密度查询 (Density Query)
    // ----------------------------------------------------------

    /**
     * 查询世界坐标处的人群密度（高斯加权采样）。
     *
     * 仅使用 WorldPos 的 XY 分量进行网格索引；Z 轴忽略。
     * 越界查询返回 0.0（EC-06）。
     * 单次调用目标 < 0.5ms（AC-CRD-08）。
     *
     * @param WorldPos  查询的世界坐标
     * @return 归一化密度值 ρ_crowd ∈ [0, 1]
     *
     * GDD §4.2: S06 仅输出原始 ρ_crowd，遮蔽加成由 S01 F_crowd 公式计算
     */
    float GetDensityAtLocation(FVector WorldPos) const;

    // ----------------------------------------------------------
    // LOD / 冻结控制 (EC-05)
    // ----------------------------------------------------------

    /**
     * 冻结指定格子（Cull 区域密度保持上次值）。
     * GX, GY 越界时静默忽略。
     */
    void FreezeCell(int32 GX, int32 GY);

    /**
     * 解冻所有格子（玩家进入 Cull 区域 100cm 范围时调用）。
     */
    void UnfreezeAll();

    /**
     * 将包围盒内所有格子设为冻结状态（CrowdZone Cull 时批量操作）。
     *
     * @param ZoneOriginWorld  CrowdZone 的世界坐标中心
     * @param ZoneExtent_cm    CrowdZone 的半径（cm）
     */
    void FreezeZone(FVector ZoneOriginWorld, float ZoneExtent_cm);

    /**
     * 解冻包围盒内所有格子（玩家重新进入时调用）。
     */
    void UnfreezeZone(FVector ZoneOriginWorld, float ZoneExtent_cm);

    // ----------------------------------------------------------
    // 辅助工具 (Helpers — public for unit testing)
    // ----------------------------------------------------------

    /**
     * 世界 X 坐标 → 格子列索引（不做越界检查）。
     * 若需越界检查，调用后配合 IsInBounds() 验证。
     */
    int32 WorldToGridX(float WorldX) const;

    /** 世界 Y 坐标 → 格子行索引（不做越界检查） */
    int32 WorldToGridY(float WorldY) const;

    /** 检查格子坐标是否在有效范围内 */
    bool IsInBounds(int32 GX, int32 GY) const;

    /** 格子 (GX, GY) 的中心世界坐标（XY） */
    FVector2D GridCellCenter(int32 GX, int32 GY) const;

    /** 一维数组索引（GX, GY → flat index） */
    int32 CellIndex(int32 GX, int32 GY) const;
};
