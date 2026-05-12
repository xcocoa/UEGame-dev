// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// PrototypeRuntimeModule.cpp — 主游戏模块注册
// IMPLEMENT_PRIMARY_GAME_MODULE 定义 GInternalProjectName / GIsGameAgnosticExe，
// 打包（Android / Shipping）时链接器需要这两个全局符号。

#include "PrototypeRuntimeModule.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, PrototypeRuntime, "ObserverProtocol");
