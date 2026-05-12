// UrbanNavAreas.cpp
// S-023: 城市环境自定义 NavArea 类型实现
// Story: S-023 | Epic: E-004 城市环境系统

#include "UrbanNavAreas.h"

// ============================================================
// UNavArea_LowCeiling 构造函数
// ============================================================

UNavArea_LowCeiling::UNavArea_LowCeiling()
{
    // DefaultCost = 1.5: 相对标准通道提高 50% 路径代价
    // AI 会优先绕行低矮区域，但必要时仍可通过
    DefaultCost = 1.5f;

    // 视觉颜色标识：黄色 — 可通行但受限
    DrawColor = FColor(255, 220, 0);  // 金黄色，区别于绿色默认区和红色障碍区
}

// ============================================================
// UNavArea_UrbanObstacle 构造函数
// ============================================================

UNavArea_UrbanObstacle::UNavArea_UrbanObstacle()
{
    // DefaultCost = MAX_FLT: 路径代价趋近无穷，路径规划器永远不会穿越此区域
    // 使用 TNumericLimits<float>::Max() 保证最大浮点值
    DefaultCost = TNumericLimits<float>::Max();

    // 视觉颜色标识：红色 — 不可通行
    DrawColor = FColor(255, 0, 0);
}

// ============================================================
// UNavArea_CrowdDense 构造函数
// ============================================================

UNavArea_CrowdDense::UNavArea_CrowdDense()
{
    // DefaultCost = 2.0: 路径代价翻倍
    // AI 强烈倾向绕行，但无法绕行时仍会穿过人群
    DefaultCost = 2.0f;

    // 视觉颜色标识：橙色 — 可通行但高代价
    DrawColor = FColor(255, 128, 0);  // 橙色，介于黄色（低矮）和红色（障碍）之间
}
