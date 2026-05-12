// ObserverCoreModule.cpp
// [ADR-004] ObserverCore 模块注册

#include "ObserverCoreModule.h"

IMPLEMENT_MODULE(FObserverCoreModule, ObserverCore)

void FObserverCoreModule::StartupModule()
{
    // ObserverCore 是纯类型定义模块，无需启动逻辑
}

void FObserverCoreModule::ShutdownModule()
{
    // ObserverCore 是纯类型定义模块，无需关闭逻辑
}
