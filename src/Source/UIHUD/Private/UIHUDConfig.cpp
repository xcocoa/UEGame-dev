// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-049 — UIHUD 模块骨架 + 屏幕状态机
// File:  UIHUD/Private/UIHUDConfig.cpp
//
// UUIHUDConfig 默认值构造（实际默认值已在头文件 UPROPERTY 初始化器中定义）

#include "UIHUDConfig.h"

UUIHUDConfig::UUIHUDConfig()
{
    // 所有默认值已在头文件 UPROPERTY 成员初始化器中定义。
    // 此构造函数保持为空，以符合 UDataAsset 惯例。
    //
    // 颜色值对应关系（sRGB 线性近似）:
    //   ColorSafe    = #22DD44 → (0.133, 0.867, 0.267, 1.0)
    //   ColorCaution = #FFCC00 → (1.0,   0.8,   0.0,   1.0)
    //   ColorDanger  = #FF3300 → (1.0,   0.2,   0.0,   1.0)
    //   ColorLost    = #0088FF → (0.0,   0.533, 1.0,   1.0)
    //   ColorDetected= #FF0000 → (1.0,   0.0,   0.0,   1.0)
}
