// UrbanEnvironmentConfig.h
// S-022: 城市环境系统 DataAsset 配置类定义
// Story: S-022 | Epic: E-004 城市环境系统
// ADR-003: DataAsset Configuration Pattern
// GDD §7: 所有可调参数（Tuning Knobs）定义
//
// 包含三个 UDataAsset 子类：
//   UCoverSystemConfig   — 掩体系统参数
//   UCrowdConfig         — 人群密度系统参数
//   UTimeOfDayConfig     — 昼夜系统参数

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ObserverEnums.h"   // ETimeOfDay (from ObserverCore)
#include "UrbanEnvironmentConfig.generated.h"

// ============================================================
// UCoverSystemConfig — 掩体系统配置 DataAsset
// Asset naming convention (ADR-003): DA_Cover_Config.uasset
// Location: Content/Data/Environment/
// ============================================================

/**
 * UCoverSystemConfig
 * 控制掩体系统的所有可调参数。
 * GDD §7 掩体系统调参旋钮。
 * Asset: Content/Data/Environment/DA_Cover_Config.uasset
 */
UCLASS(BlueprintType, Blueprintable)
class URBANENVIRONMENT_API UCoverSystemConfig : public UDataAsset
{
    GENERATED_BODY()

public:

    // ----------------------------------------------------------
    // 掩体查询参数 (GDD §7.1 Cover Query Parameters)
    // ----------------------------------------------------------

    /**
     * 掩体查询最大距离（厘米）。
     * 对应公式变量: MaxDistance_Cover
     * 范围: [100, 2000] cm，默认 400 cm (GDD §6.2 QueryBestCoverPoint 默认值)
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cover|Query",
        meta = (ClampMin = "100.0", ClampMax = "2000.0", UIMin = "100.0", UIMax = "2000.0",
                ToolTip = "掩体查询最大搜索距离（cm）。公式变量: MaxDistance_Cover，默认 400 cm"))
    float MaxQueryDistance = 400.0f;

    /**
     * 候选掩体点最近搜索距离（厘米）。
     * 对应公式变量: MaxDistance_Nearest
     * 范围: [50, 500] cm，默认 75 cm (GDD §6.2 GetNearestCandidateCoverPoint 默认值)
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cover|Query",
        meta = (ClampMin = "50.0", ClampMax = "500.0", UIMin = "50.0", UIMax = "500.0",
                ToolTip = "最近候选掩体查询半径（cm）。公式变量: MaxDistance_Nearest，默认 75 cm"))
    float NearestCoverSearchRadius = 75.0f;

    /**
     * 掩体评分中威胁遮蔽权重。
     * 对应公式变量: W_ThreatOcclusion
     * 范围: [0, 1]，越高越优先选择正对威胁方向的掩体
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cover|Scoring",
        meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0",
                ToolTip = "掩体评分权重：威胁遮蔽。公式变量: W_ThreatOcclusion"))
    float ThreatOcclusionWeight = 0.6f;

    /**
     * 掩体评分中距离权重（越近分越高）。
     * 对应公式变量: W_Distance
     * 范围: [0, 1]
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cover|Scoring",
        meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0",
                ToolTip = "掩体评分权重：距离因子（近 = 高分）。公式变量: W_Distance"))
    float DistanceWeight = 0.3f;

    /**
     * 掩体评分中可达性权重（有 NavMesh 路径得分更高）。
     * 对应公式变量: W_Reachability
     * 范围: [0, 1]
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cover|Scoring",
        meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0",
                ToolTip = "掩体评分权重：可达性（导航可达 = 高分）。公式变量: W_Reachability"))
    float ReachabilityWeight = 0.1f;

    // ----------------------------------------------------------
    // 掩体点属性 (GDD §7.2 Cover Point Properties)
    // ----------------------------------------------------------

    /**
     * 掩体遮蔽弧角半径（度）。
     * 对应公式变量: ArcHalfAngle_Default
     * 范围: [15, 90] 度
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cover|Properties",
        meta = (ClampMin = "15.0", ClampMax = "90.0", UIMin = "15.0", UIMax = "90.0",
                ToolTip = "掩体遮蔽弧角半角（度）。公式变量: ArcHalfAngle_Default"))
    float DefaultCoverArcHalfAngle = 45.0f;

    /**
     * 掩体有效遮蔽率阈值（低于此值的掩体不纳入候选）。
     * 对应公式变量: MinEffectiveOcclusion
     * 范围: [0, 1]，默认 0.5（50% 遮蔽）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cover|Properties",
        meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0",
                ToolTip = "最低有效遮蔽率阈值，低于此值不纳入候选。公式变量: MinEffectiveOcclusion"))
    float MinEffectiveOcclusion = 0.5f;

    /**
     * 掩体占用锁定时间（秒）。AI 占用掩体后多久允许其他 AI 抢占。
     * 对应公式变量: CoverOccupancyLockDuration
     * 范围: [0.5, 10.0] 秒
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cover|Properties",
        meta = (ClampMin = "0.5", ClampMax = "10.0", UIMin = "0.5", UIMax = "10.0",
                ToolTip = "掩体占用锁定时长（秒）。公式变量: CoverOccupancyLockDuration"))
    float CoverOccupancyLockDuration = 3.0f;

    /**
     * 掩体可见性检测射线碰撞通道（默认 ECC_Visibility）。
     * 用于 IsLineOfSightBlocked 和掩体效果检测。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cover|Properties",
        meta = (ToolTip = "LoS 检测碰撞通道，默认 ECC_Visibility"))
    TEnumAsByte<ECollisionChannel> LineOfSightChannel = ECC_Visibility;

    // ----------------------------------------------------------
    // 调试选项 (GDD §7.3)
    // ----------------------------------------------------------

    /**
     * 是否在编辑器中绘制掩体点调试可视化。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cover|Debug",
        meta = (ToolTip = "启用掩体系统调试可视化（仅编辑器）"))
    bool bDrawCoverDebug = false;

    /**
     * 掩体调试可视化持续时间（秒）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cover|Debug",
        meta = (ClampMin = "0.0", ClampMax = "10.0",
                ToolTip = "调试绘制持续时间（秒）"))
    float CoverDebugDrawDuration = 0.0f;
};


// ============================================================
// UCrowdConfig — 人群密度系统配置 DataAsset
// Asset naming convention (ADR-003): DA_Crowd_Config.uasset
// Location: Content/Data/Environment/
// ============================================================

/**
 * UCrowdConfig
 * 控制人群密度网格的所有可调参数。
 * GDD §7 人群密度系统调参旋钮。
 * Asset: Content/Data/Environment/DA_Crowd_Config.uasset
 */
UCLASS(BlueprintType, Blueprintable)
class URBANENVIRONMENT_API UCrowdConfig : public UDataAsset
{
    GENERATED_BODY()

public:

    // ----------------------------------------------------------
    // 密度网格参数 (GDD §7.4 Crowd Density Grid)
    // ----------------------------------------------------------

    /**
     * 人群密度网格单元格边长（厘米）。
     * 对应公式变量: GridCellSize
     * 范围: [50, 500] cm，默认 200 cm（GDD §3.4）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crowd|Grid",
        meta = (ClampMin = "50.0", ClampMax = "500.0", UIMin = "50.0", UIMax = "500.0",
                ToolTip = "密度网格单元格边长（cm）。公式变量: GridCellSize，GDD 默认 200 cm"))
    float GridCellSize = 200.0f;

    /**
     * 密度网格刷新间隔（秒）。
     * 对应公式变量: DensityRefreshInterval
     * 范围: [0.1, 5.0] 秒，默认 0.5 秒（GDD §3.7）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crowd|Grid",
        meta = (ClampMin = "0.1", ClampMax = "5.0", UIMin = "0.1", UIMax = "5.0",
                ToolTip = "密度网格刷新时间间隔（秒）。公式变量: DensityRefreshInterval，默认 0.5 s"))
    float DensityRefreshInterval = 0.5f;

    /**
     * 高斯权重采样半径（单元格数）。
     * 对应公式变量: GaussianSampleRadius
     * 范围: [1, 10]，默认 3（覆盖 3x3 邻域）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crowd|Grid",
        meta = (ClampMin = "1", ClampMax = "10", UIMin = "1", UIMax = "10",
                ToolTip = "高斯加权密度采样邻域半径（单元格数）。公式变量: GaussianSampleRadius"))
    int32 GaussianSampleRadius = 3;

    /**
     * 高斯标准差（厘米）。控制密度空间平滑度。
     * 对应公式变量: GaussianSigma
     * 范围: [50, 1000] cm，默认 300 cm（GDD §4.1, DataAsset 规范）
     * 注意: 此字段单位为 cm，与 FCrowdDensityGrid::GaussianSigma 字段一致。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crowd|Grid",
        meta = (ClampMin = "50.0", ClampMax = "1000.0", UIMin = "50.0", UIMax = "1000.0",
                ToolTip = "高斯密度采样标准差（cm）。公式变量: GaussianSigma，GDD 默认 300 cm"))
    float GaussianSigma = 300.0f;

    // ----------------------------------------------------------
    // 密度值范围 (GDD §7.5)
    // ----------------------------------------------------------

    /**
     * 单个单元格最大密度值（归一化为此值）。
     * 对应公式变量: MaxDensityValue
     * 范围: [1, 100]，默认 10
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crowd|Density",
        meta = (ClampMin = "1.0", ClampMax = "100.0", UIMin = "1.0", UIMax = "100.0",
                ToolTip = "单元格最大密度值（用于归一化）。公式变量: MaxDensityValue"))
    float MaxDensityValue = 10.0f;

    /**
     * 密度衰减半衰期（秒）。AI 离开区域后密度值的衰减速度。
     * 对应公式变量: DensityDecayHalfLife
     * 范围: [0.5, 30.0] 秒，默认 5.0 秒
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crowd|Density",
        meta = (ClampMin = "0.5", ClampMax = "30.0", UIMin = "0.5", UIMax = "30.0",
                ToolTip = "人群密度衰减半衰期（秒）。公式变量: DensityDecayHalfLife"))
    float DensityDecayHalfLife = 5.0f;

    // ----------------------------------------------------------
    // 人群密度 AI 行为影响参数 (GDD §7.6)
    // ----------------------------------------------------------

    /**
     * 人群密度高阈值——超过此值时 AI 考虑回避拥挤区域。
     * 对应公式变量: CrowdDensity_HighThreshold
     * 范围: [0, 1]（归一化），默认 0.7
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crowd|Thresholds",
        meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0",
                ToolTip = "高人群密度阈值（归一化）。公式变量: CrowdDensity_HighThreshold，默认 0.7"))
    float HighDensityThreshold = 0.7f;

    /**
     * 人群密度低阈值——低于此值时 AI 认为区域空旷。
     * 对应公式变量: CrowdDensity_LowThreshold
     * 范围: [0, 1]（归一化），默认 0.2
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crowd|Thresholds",
        meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0",
                ToolTip = "低人群密度阈值（归一化）。公式变量: CrowdDensity_LowThreshold，默认 0.2"))
    float LowDensityThreshold = 0.2f;

    /**
     * 人群密度对玩家潜行暴露加成系数。
     * 对应公式变量: DensityExposureMultiplier
     * 范围: [0, 2]，默认 1.0（无加成）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crowd|Stealth",
        meta = (ClampMin = "0.0", ClampMax = "2.0", UIMin = "0.0", UIMax = "2.0",
                ToolTip = "人群密度对潜行暴露的乘数。公式变量: DensityExposureMultiplier"))
    float DensityExposureMultiplier = 1.0f;

    // ----------------------------------------------------------
    // 调试选项
    // ----------------------------------------------------------

    // ----------------------------------------------------------
    // S-025: 人群 NPC 上限与 LOD 距离 (GDD §3.3.2)
    // ----------------------------------------------------------

    /**
     * 关卡内同时存在的路人 NPC 最大数量（EC-07）。
     * 对应公式变量: MaxCrowdAgents
     * 范围: [1, 200]，默认 60（GDD §3.3.2）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crowd|LOD",
        meta = (ClampMin = "1", ClampMax = "200", UIMin = "1", UIMax = "200",
                ToolTip = "路人 NPC 最大数量上限（EC-07）。公式变量: MaxCrowdAgents，GDD 默认 60"))
    int32 MaxCrowdAgents = 60;

    /**
     * 路人 NPC LOD 降频距离（cm）。
     * 超过此距离的 NPC 降低 Tick 频率（GDD §3.3.2）。
     * 范围: [500, 5000] cm，默认 1500 cm
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crowd|LOD",
        meta = (ClampMin = "500.0", ClampMax = "5000.0", UIMin = "500.0", UIMax = "5000.0",
                ToolTip = "路人 NPC LOD 降频阈值距离（cm）。GDD 默认 1500 cm"))
    float LODDistance = 1500.0f;

    /**
     * 路人 NPC Cull（剔除）距离（cm）。
     * 超过此距离的 NPC 被剔除，其密度格子冻结（EC-05）。
     * 范围: [1000, 10000] cm，默认 3000 cm（GDD §3.3.2）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crowd|LOD",
        meta = (ClampMin = "1000.0", ClampMax = "10000.0", UIMin = "1000.0", UIMax = "10000.0",
                ToolTip = "路人 NPC Cull 剔除距离（cm）。EC-05：超出此距离格子密度冻结。GDD 默认 3000 cm"))
    float CullDistance = 3000.0f;

    /**
     * 单格预期最大 NPC 数量，用于归一化 CellDensity（GDD §4.1）。
     * CellDensity = Clamp(NPC_Count / CellExpectedMax, 0, 1)
     * 范围: [1, 20]，默认 4
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crowd|Grid",
        meta = (ClampMin = "1.0", ClampMax = "20.0", UIMin = "1.0", UIMax = "20.0",
                ToolTip = "单格预期最大 NPC 数量，用于 CellDensity 归一化。GDD §4.1 默认 4"))
    float CellExpectedMax = 4.0f;

    // ----------------------------------------------------------
    // 调试选项
    // ----------------------------------------------------------

    /**
     * 是否绘制人群密度网格调试可视化。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crowd|Debug",
        meta = (ToolTip = "启用人群密度网格调试可视化（仅编辑器）"))
    bool bDrawDensityGrid = false;
};


// ============================================================
// UTimeOfDayConfig — 昼夜系统配置 DataAsset
// Asset naming convention (ADR-003):
//   DA_TimeOfDay_Day.uasset   — 白天配置
//   DA_TimeOfDay_Night.uasset — 夜晚配置
// Location: Content/Data/Environment/
// ============================================================

/**
 * UTimeOfDayConfig
 * 控制昼夜系统的所有可调参数（每个 ETimeOfDay 值对应一个 DataAsset 实例）。
 * GDD §7 昼夜系统调参旋钮。
 * Assets:
 *   DA_TimeOfDay_Day.uasset   (ETimeOfDay::TOD_Day)
 *   DA_TimeOfDay_Night.uasset (ETimeOfDay::TOD_Night)
 */
UCLASS(BlueprintType, Blueprintable)
class URBANENVIRONMENT_API UTimeOfDayConfig : public UDataAsset
{
    GENERATED_BODY()

public:

    // ----------------------------------------------------------
    // 昼夜识别 (GDD §7.7)
    // ----------------------------------------------------------

    /**
     * 此配置对应的昼夜枚举值。
     * 用于 AUrbanLevelManager 三级 Fallback 匹配。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TimeOfDay",
        meta = (ToolTip = "此 DataAsset 对应的昼夜状态枚举值"))
    ETimeOfDay TimeOfDay = ETimeOfDay::TOD_Day;

    // ----------------------------------------------------------
    // 光照与视觉参数 (GDD §7.8 Visual Settings)
    // ----------------------------------------------------------

    /**
     * 全局环境光强度乘数。
     * 对应公式变量: AmbientLightMultiplier
     * 范围: [0, 2]，白天 1.0，夜晚 0.2
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TimeOfDay|Lighting",
        meta = (ClampMin = "0.0", ClampMax = "2.0", UIMin = "0.0", UIMax = "2.0",
                ToolTip = "环境光强度乘数。公式变量: AmbientLightMultiplier。白天=1.0，夜晚=0.2"))
    float AmbientLightMultiplier = 1.0f;

    /**
     * 影子区域对潜行检测的衰减系数。
     * 对应公式变量: ShadowDetectionReduction
     * 范围: [0, 1]，0 = 影子区域完全无法被发现，1 = 无减益
     * 夜晚建议值: 0.4（影子区域 AI 视觉降低 60%）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TimeOfDay|Stealth",
        meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0",
                ToolTip = "阴影区域内 AI 检测率衰减系数。公式变量: ShadowDetectionReduction"))
    float ShadowDetectionReduction = 0.0f;  // 白天默认无减益，夜晚 DataAsset 覆盖为 0.4

    // ----------------------------------------------------------
    // AI 行为参数 (GDD §7.9 AI Behavior per TimeOfDay)
    // ----------------------------------------------------------

    /**
     * 本昼夜状态下 NPC 巡逻速度乘数。
     * 对应公式变量: PatrolSpeedMultiplier
     * 范围: [0.1, 2.0]，白天 1.0，夜晚 0.7（夜间巡逻更慢更谨慎）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TimeOfDay|AI",
        meta = (ClampMin = "0.1", ClampMax = "2.0", UIMin = "0.1", UIMax = "2.0",
                ToolTip = "NPC 巡逻速度乘数。公式变量: PatrolSpeedMultiplier。白天=1.0，夜晚=0.7"))
    float PatrolSpeedMultiplier = 1.0f;

    /**
     * 本昼夜状态下 NPC AI 视觉范围乘数。
     * 对应公式变量: AIVisionRangeMultiplier
     * 范围: [0.1, 2.0]，白天 1.0，夜晚 0.5（夜间视野减半）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TimeOfDay|AI",
        meta = (ClampMin = "0.1", ClampMax = "2.0", UIMin = "0.1", UIMax = "2.0",
                ToolTip = "AI 视觉范围乘数。公式变量: AIVisionRangeMultiplier。白天=1.0，夜晚=0.5"))
    float AIVisionRangeMultiplier = 1.0f;

    /**
     * 本昼夜状态下人群密度系数（相对于基准密度的倍率）。
     * 对应公式变量: CrowdDensityMultiplier
     * 范围: [0, 2]，白天 1.0，夜晚 0.3（夜间人少）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TimeOfDay|Crowd",
        meta = (ClampMin = "0.0", ClampMax = "2.0", UIMin = "0.0", UIMax = "2.0",
                ToolTip = "人群密度乘数。公式变量: CrowdDensityMultiplier。白天=1.0，夜晚=0.3"))
    float CrowdDensityMultiplier = 1.0f;

    /**
     * 本昼夜状态下 NPC 警觉基础值偏移量（加到 S07 StealthSystem 基础警觉度）。
     * 对应公式变量: BaseAlertnessBias
     * 范围: [-0.5, 0.5]，正值更警觉，负值更松懈
     * 夜晚推荐: +0.1（夜间警卫更紧张）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TimeOfDay|AI",
        meta = (ClampMin = "-0.5", ClampMax = "0.5", UIMin = "-0.5", UIMax = "0.5",
                ToolTip = "AI 基础警觉度偏移量。公式变量: BaseAlertnessBias。正=更警觉"))
    float BaseAlertnessBias = 0.0f;

    // ----------------------------------------------------------
    // 任务边界参数 (GDD §7.10 Mission Boundary)
    // ----------------------------------------------------------

    /**
     * 玩家越界后任务失败倒计时（秒）。
     * 对应公式变量: BoundaryFailDelay
     * 范围: [1.0, 10.0] 秒，默认 3.0 秒（GDD §5.3）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TimeOfDay|Boundary",
        meta = (ClampMin = "1.0", ClampMax = "10.0", UIMin = "1.0", UIMax = "10.0",
                ToolTip = "越界后任务失败倒计时（秒）。公式变量: BoundaryFailDelay，GDD 默认 3.0 s"))
    float BoundaryFailDelay = 3.0f;

    /**
     * 关卡初始化宽限期（秒）。在此时间内玩家越界不触发警告。
     * 对应公式变量: BoundaryInitGracePeriod
     * 范围: [0, 10] 秒，默认 3.0 秒（防止关卡加载瞬间触发）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TimeOfDay|Boundary",
        meta = (ClampMin = "0.0", ClampMax = "10.0", UIMin = "0.0", UIMax = "10.0",
                ToolTip = "关卡初始宽限期（秒），期间越界不触发失败。公式变量: BoundaryInitGracePeriod"))
    float BoundaryInitGracePeriod = 3.0f;
};
