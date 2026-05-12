// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-036 — StealthSystem 模块骨架 + UStealthTrackingSubsystem
// File:  StealthSystem/Private/StealthTrackingConfig.cpp
//
// UStealthTrackingConfig DataAsset 的静态预设路径常量定义（GDD §7.2）

#include "StealthTrackingConfig.h"

// ================================================================
// GDD §7.2 预设 DataAsset 资产路径
// 命名规范: DA_Stealth_[TimeOfDay]_[Difficulty]
// 资产实际路径在 Editor 中创建，此处仅定义供 C++ 引用的字符串常量
// ================================================================

/** DA_Stealth_Day_Tutorial — 教程难度：R_base=0.15, T_lost_grace=60, D_lost=50 */
const FString UStealthTrackingConfig::Preset_DayTutorial =
    TEXT("/Game/StealthSystem/DataAssets/DA_Stealth_Day_Tutorial");

/** DA_Stealth_Day_Normal — 正常白天：所有 GDD §7.1 默认值 */
const FString UStealthTrackingConfig::Preset_DayNormal =
    TEXT("/Game/StealthSystem/DataAssets/DA_Stealth_Day_Normal");

/** DA_Stealth_Night_Normal — 夜间难度：D_max=12, K_crowd_max=0.40, R_recovery=0.18 */
const FString UStealthTrackingConfig::Preset_NightNormal =
    TEXT("/Game/StealthSystem/DataAssets/DA_Stealth_Night_Normal");

/** DA_Stealth_Dusk — 黄昏难度：D_max=15, K_crowd_max=0.55 */
const FString UStealthTrackingConfig::Preset_Dusk =
    TEXT("/Game/StealthSystem/DataAssets/DA_Stealth_Dusk");

/** DA_Stealth_Day_Hard — 硬核白天：R_base=0.45, A_alert=3.0, T_lost_grace=15 */
const FString UStealthTrackingConfig::Preset_DayHard =
    TEXT("/Game/StealthSystem/DataAssets/DA_Stealth_Day_Hard");
