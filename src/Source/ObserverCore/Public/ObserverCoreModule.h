// ObserverCoreModule.h
// ObserverCore 模块接口 — 所有游戏系统的共享类型定义源
// [ADR-004] 此模块不依赖任何游戏模块

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

/**
 * FObserverCoreModule
 *
 * 共享类型模块。不包含游戏逻辑，仅定义:
 * - 共享枚举 (Types/ObserverEnums.h)
 * - 共享结构体 (Types/ObserverStructs.h)
 * - 共享 Delegate (Types/ObserverDelegates.h)
 * - 系统接口 (Interfaces/)
 *
 * 规则 [ADR-004, Control Manifest N-07]:
 * - 禁止 #include 任何游戏模块头文件
 * - 禁止在此模块中实现游戏逻辑
 */
class FObserverCoreModule : public IModuleInterface
{
public:
    /** IModuleInterface implementation */
    virtual void StartupModule() override;
    virtual void ShutdownModule() override;
};
