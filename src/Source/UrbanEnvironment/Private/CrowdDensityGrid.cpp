// CrowdDensityGrid.cpp
// S-025: 人群密度网格实现
// Story: S-025 | Epic: E-004 城市环境系统
//
// ADR-003: 所有参数由 UCrowdConfig DataAsset 驱动
// Control Manifest C-BLOCK-04 (resolved):
//   GetDensityAtLocation 仅输出原始 ρ_crowd，不计算遮蔽加成
//
// EC-05: 被 Cull 的格子密度冻结（不随刷新清零）
// EC-06: 越界查询返回 0.0，不崩溃

#include "CrowdDensityGrid.h"
#include "Math/UnrealMathUtility.h"

// ============================================================
// 生命周期 (Lifecycle)
// ============================================================

void FCrowdDensityGrid::Initialize(
    FVector InOrigin,
    float WorldSizeX_cm,
    float WorldSizeY_cm,
    float InCellSize,
    float InSigma,
    float InExpectedMax,
    int32 InSampleRadius)
{
    Origin       = InOrigin;
    CellSize     = FMath::Max(InCellSize, 1.0f);       // 防止除零
    GaussianSigma           = FMath::Max(InSigma, 1.0f);
    CellExpectedMax         = FMath::Max(InExpectedMax, 1.0f);
    GaussianSampleRadiusCells = FMath::Max(InSampleRadius, 1);

    // 向上取整：确保覆盖整个世界区域（GDD §3.3.3）
    Width  = FMath::CeilToInt(WorldSizeX_cm / CellSize);
    Height = FMath::CeilToInt(WorldSizeY_cm / CellSize);

    // 防御性下限：至少 1×1 网格
    Width  = FMath::Max(Width,  1);
    Height = FMath::Max(Height, 1);

    const int32 TotalCells = Width * Height;
    Cells.Init(0.0f, TotalCells);
    bFrozen.Init(false, TotalCells);
}

bool FCrowdDensityGrid::IsValid() const
{
    return Cells.Num() > 0 && Cells.Num() == Width * Height;
}

// ============================================================
// 密度刷新 (Density Refresh)
// ============================================================

void FCrowdDensityGrid::Refresh(const TArray<FVector>& AgentWorldPositions)
{
    if (!IsValid())
    {
        return;
    }

    const int32 TotalCells = Cells.Num();

    // Step 1: 未冻结格子清零（EC-05：冻结格子保持上次值）
    for (int32 i = 0; i < TotalCells; ++i)
    {
        if (!bFrozen[i])
        {
            Cells[i] = 0.0f;
        }
    }

    // Step 2: 统计每格 NPC 数量
    // 使用临时计数数组，避免对冻结格子的累加干扰
    TArray<int32> Counts;
    Counts.Init(0, TotalCells);

    for (const FVector& AgentPos : AgentWorldPositions)
    {
        const int32 GX = WorldToGridX(AgentPos.X);
        const int32 GY = WorldToGridY(AgentPos.Y);

        if (IsInBounds(GX, GY))
        {
            Counts[CellIndex(GX, GY)]++;
        }
        // EC-06: 越界 NPC 静默忽略，不崩溃
    }

    // Step 3: 归一化（GDD §4.1）
    //   CellDensity = Clamp(NPC_Count / CellExpectedMax, 0, 1)
    // 仅更新未冻结格子
    for (int32 i = 0; i < TotalCells; ++i)
    {
        if (!bFrozen[i])
        {
            Cells[i] = FMath::Clamp(
                static_cast<float>(Counts[i]) / CellExpectedMax,
                0.0f,
                1.0f);
        }
    }
}

// ============================================================
// 密度查询 (Density Query)
// ============================================================

float FCrowdDensityGrid::GetDensityAtLocation(FVector WorldPos) const
{
    if (!IsValid())
    {
        return 0.0f;
    }

    const int32 CenterGX = WorldToGridX(WorldPos.X);
    const int32 CenterGY = WorldToGridY(WorldPos.Y);

    // EC-06: 查询中心点越界 → 返回 0.0
    if (!IsInBounds(CenterGX, CenterGY))
    {
        return 0.0f;
    }

    // 高斯加权采样（GDD §4.1）
    //   W(d) = exp(-d² / (2σ²))
    //   LocalDensity = Σ CellDensity[x,y] × W(d) / Σ W(d)
    //
    // d 使用网格中心之间的世界坐标距离（cm）
    // σ = GaussianSigma (cm)

    const float InvTwoSigmaSq = 1.0f / (2.0f * GaussianSigma * GaussianSigma);
    const int32 R = GaussianSampleRadiusCells;

    // 查询点世界坐标（XY 平面）
    const float QueryX = WorldPos.X;
    const float QueryY = WorldPos.Y;

    float WeightedSum = 0.0f;
    float WeightTotal = 0.0f;

    for (int32 DX = -R; DX <= R; ++DX)
    {
        for (int32 DY = -R; DY <= R; ++DY)
        {
            const int32 NX = CenterGX + DX;
            const int32 NY = CenterGY + DY;

            if (!IsInBounds(NX, NY))
            {
                // EC-06: 邻域格子越界时跳过（不累加），不崩溃
                continue;
            }

            // 格子中心世界坐标（XY）
            const FVector2D CellCenter = GridCellCenter(NX, NY);
            const float DiffX = QueryX - CellCenter.X;
            const float DiffY = QueryY - CellCenter.Y;
            const float DistSq = DiffX * DiffX + DiffY * DiffY;

            const float W = FMath::Exp(-DistSq * InvTwoSigmaSq);
            WeightedSum += Cells[CellIndex(NX, NY)] * W;
            WeightTotal += W;
        }
    }

    if (WeightTotal <= SMALL_NUMBER)
    {
        // 避免除零；理论上不会发生（中心格子始终在邻域内）
        return Cells[CellIndex(CenterGX, CenterGY)];
    }

    // C-BLOCK-04 resolved: 仅返回原始 ρ_crowd，不加遮蔽加成
    return FMath::Clamp(WeightedSum / WeightTotal, 0.0f, 1.0f);
}

// ============================================================
// LOD / 冻结控制 (EC-05)
// ============================================================

void FCrowdDensityGrid::FreezeCell(int32 GX, int32 GY)
{
    if (!IsInBounds(GX, GY))
    {
        return;  // EC-06: 越界静默忽略
    }
    bFrozen[CellIndex(GX, GY)] = true;
}

void FCrowdDensityGrid::UnfreezeAll()
{
    for (bool& Flag : bFrozen)
    {
        Flag = false;
    }
}

void FCrowdDensityGrid::FreezeZone(FVector ZoneOriginWorld, float ZoneExtent_cm)
{
    if (!IsValid() || ZoneExtent_cm <= 0.0f)
    {
        return;
    }

    // 计算包围盒内的格子范围（GDD §3.3.2 CrowdZone Cull）
    const int32 MinGX = FMath::Max(WorldToGridX(ZoneOriginWorld.X - ZoneExtent_cm), 0);
    const int32 MaxGX = FMath::Min(WorldToGridX(ZoneOriginWorld.X + ZoneExtent_cm), Width  - 1);
    const int32 MinGY = FMath::Max(WorldToGridY(ZoneOriginWorld.Y - ZoneExtent_cm), 0);
    const int32 MaxGY = FMath::Min(WorldToGridY(ZoneOriginWorld.Y + ZoneExtent_cm), Height - 1);

    for (int32 GX = MinGX; GX <= MaxGX; ++GX)
    {
        for (int32 GY = MinGY; GY <= MaxGY; ++GY)
        {
            bFrozen[CellIndex(GX, GY)] = true;
        }
    }
}

void FCrowdDensityGrid::UnfreezeZone(FVector ZoneOriginWorld, float ZoneExtent_cm)
{
    if (!IsValid() || ZoneExtent_cm <= 0.0f)
    {
        return;
    }

    const int32 MinGX = FMath::Max(WorldToGridX(ZoneOriginWorld.X - ZoneExtent_cm), 0);
    const int32 MaxGX = FMath::Min(WorldToGridX(ZoneOriginWorld.X + ZoneExtent_cm), Width  - 1);
    const int32 MinGY = FMath::Max(WorldToGridY(ZoneOriginWorld.Y - ZoneExtent_cm), 0);
    const int32 MaxGY = FMath::Min(WorldToGridY(ZoneOriginWorld.Y + ZoneExtent_cm), Height - 1);

    for (int32 GX = MinGX; GX <= MaxGX; ++GX)
    {
        for (int32 GY = MinGY; GY <= MaxGY; ++GY)
        {
            bFrozen[CellIndex(GX, GY)] = false;
        }
    }
}

// ============================================================
// 辅助工具 (Helpers)
// ============================================================

int32 FCrowdDensityGrid::WorldToGridX(float WorldX) const
{
    // GDD §4.1: GridX = Floor((WorldX - OriginX) / CellSize)
    return FMath::FloorToInt((WorldX - Origin.X) / CellSize);
}

int32 FCrowdDensityGrid::WorldToGridY(float WorldY) const
{
    // GDD §4.1: GridY = Floor((WorldY - OriginY) / CellSize)
    return FMath::FloorToInt((WorldY - Origin.Y) / CellSize);
}

bool FCrowdDensityGrid::IsInBounds(int32 GX, int32 GY) const
{
    return GX >= 0 && GX < Width && GY >= 0 && GY < Height;
}

FVector2D FCrowdDensityGrid::GridCellCenter(int32 GX, int32 GY) const
{
    // 格子左下角 + 半格偏移 = 中心点
    const float CX = Origin.X + (static_cast<float>(GX) + 0.5f) * CellSize;
    const float CY = Origin.Y + (static_cast<float>(GY) + 0.5f) * CellSize;
    return FVector2D(CX, CY);
}

int32 FCrowdDensityGrid::CellIndex(int32 GX, int32 GY) const
{
    // 一维展开：GX * Height + GY（列优先存储）
    return GX * Height + GY;
}
