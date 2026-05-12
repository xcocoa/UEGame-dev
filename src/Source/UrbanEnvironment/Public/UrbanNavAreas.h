// UrbanNavAreas.h
// S-023: 城市环境自定义 NavArea 类型
// Story: S-023 | Epic: E-004 城市环境系统
//
// 定义四种城市场景专用 NavArea，供 NavMesh Volume 和 NavModifierComponent 引用。
// 规则 [G-16]: 本文件不得 include AIBehavior 或 StealthSystem 头文件。
//
// 使用方式（关卡配置）：
//   - 在 NavModifierVolume 或 NavModifierComponent 的 Area Class 属性中选择对应类型
//   - 默认区域（Cost=1.0）使用引擎内置 UNavArea_Default，无需额外定义
//
// Cost 语义：
//   - LowCeiling  (1.5): 低矮空间，AI 可通行但路径代价提高 50%
//   - Obstacle    (MAX_FLT): 障碍物区域，路径规划完全绕行
//   - CrowdDense  (2.0): 高密度人群区域，路径代价加倍
//   - Default     (1.0): 标准可通行区域（引擎 UNavArea_Default，非本模块）

#pragma once

#include "CoreMinimal.h"
#include "NavAreas/NavArea.h"
#include "UrbanNavAreas.generated.h"

// ============================================================
// UNavArea_LowCeiling
// 低矮空间区域 — 天花板低于标准站立高度，AI 可弯腰通行但速度减慢。
// Cost = 1.5（相对于标准通道代价提高 50%）
// ============================================================

/**
 * UNavArea_LowCeiling
 *
 * 城市低矮空间 NavArea，适用于管道间、车底、低矮门廊等区域。
 * DefaultCost = 1.5 — 路径规划权重 150%，AI 优先绕行但不拒绝通过。
 * 在关卡中通过 NavModifierVolume 的 Area Class 属性引用此类型。
 */
UCLASS(DisplayName = "Nav Area: Low Ceiling (Cost=1.5)")
class URBANENVIRONMENT_API UNavArea_LowCeiling : public UNavArea
{
    GENERATED_BODY()

public:
    UNavArea_LowCeiling();
};

// ============================================================
// UNavArea_Obstacle
// 障碍物区域 — 完全不可通行的区域（如临时路障、建筑废料堆）。
// Cost = MAX_FLT（AI 路径规划完全绕行，不会穿越）
// ============================================================

/**
 * UNavArea_Obstacle
 *
 * 城市障碍物 NavArea，适用于动态设置的临时不可通行区域。
 * DefaultCost = MAX_FLT — 路径规划实际上永远不会选择穿越此区域。
 * 相比直接删除 NavMesh，此类型允许在运行时动态改变通行性。
 *
 * 注意：与引擎内置的 UNavArea_Null (bIsBlocked=true) 的区别：
 *   UNavArea_Null 在 NavMesh 生成期间直接排除面；
 *   UNavArea_Obstacle 在运行时通过超高代价软性阻断，支持 NavModifierComponent 动态修改。
 */
UCLASS(DisplayName = "Nav Area: Urban Obstacle (Impassable)")
class URBANENVIRONMENT_API UNavArea_UrbanObstacle : public UNavArea
{
    GENERATED_BODY()

public:
    UNavArea_UrbanObstacle();
};

// ============================================================
// UNavArea_CrowdDense
// 高密度人群区域 — AI 可通行，但受人群拥挤影响路径代价翻倍。
// Cost = 2.0（路径规划权重 200%，AI 强烈倾向于绕行）
// ============================================================

/**
 * UNavArea_CrowdDense
 *
 * 城市高密度人群 NavArea，适用于市场、广场、演出区域等人群密集场所。
 * DefaultCost = 2.0 — 路径规划权重 200%，AI 倾向于选择人少的替代路线。
 * S-024 ACrowdZoneActor 通过 NavModifierComponent 动态切换此 Area Class。
 * 切换触发条件：CrowdDensityGrid 格子密度 >= UCrowdConfig.HighDensityThreshold。
 */
UCLASS(DisplayName = "Nav Area: Crowd Dense (Cost=2.0)")
class URBANENVIRONMENT_API UNavArea_CrowdDense : public UNavArea
{
    GENERATED_BODY()

public:
    UNavArea_CrowdDense();
};
