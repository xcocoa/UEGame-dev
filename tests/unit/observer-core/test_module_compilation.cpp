// test_module_compilation.cpp
// 验证 ObserverCore 模块可独立编译
// Story: S-001, AC-5

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "ObserverCoreModule.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FObserverCoreModuleCompilationTest,
    "ObserverProtocol.ObserverCore.ModuleCompilation",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FObserverCoreModuleCompilationTest::RunTest(const FString& Parameters)
{
    // AC-5: 如果此测试编译并运行，证明 ObserverCore 模块可独立编译

    // 验证模块已注册
    IModuleInterface* Module = FModuleManager::Get().GetModule(TEXT("ObserverCore"));
    TestTrue(TEXT("ObserverCore module should be loaded"), Module != nullptr);

    return true;
}
