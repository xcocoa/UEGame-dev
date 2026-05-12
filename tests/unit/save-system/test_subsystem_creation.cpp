// test_subsystem_creation.cpp
// Story: S-006 — SaveSystem 模块骨架
// AC: 验证 USaveSystemSubsystem 类存在，UObserverSaveGame 可实例化
//
// 测试策略:
//   · 编译验证: include 头文件后如果编译成功，证明类声明正确
//   · 运行时验证: 通过 UClass 反射确认类型已注册到 UE4 对象系统
//   · 不依赖外部 IO / 文件系统 — 纯内存操作
//
// 注意: UObserverSaveGame 使用 NewObject<> 实例化（需要外部对象作为 Outer）；
//        此处使用 GetTransientPackage() 作为 Outer，符合单元测试隔离原则。

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "SaveSystemSubsystem.h"
#include "ObserverSaveGame.h"

// ============================================================
// Test 1: USaveSystemSubsystem 类型已注册
// AC: USaveSystemSubsystem 类存在于 UE4 对象系统
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSaveSystemSubsystemClassExistsTest,
    "ObserverProtocol.SaveSystem.SubsystemClassExists",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSaveSystemSubsystemClassExistsTest::RunTest(const FString& Parameters)
{
    // Arrange
    // （无需 arrange — 测试 UClass 静态注册状态）

    // Act
    UClass* SubsystemClass = USaveSystemSubsystem::StaticClass();

    // Assert
    TestNotNull(
        TEXT("USaveSystemSubsystem::StaticClass() should return a valid UClass pointer"),
        SubsystemClass
    );

    if (SubsystemClass != nullptr)
    {
        TestTrue(
            TEXT("USaveSystemSubsystem should be a subclass of UGameInstanceSubsystem"),
            SubsystemClass->IsChildOf(UGameInstanceSubsystem::StaticClass())
        );
    }

    return true;
}

// ============================================================
// Test 2: UObserverSaveGame 可实例化
// AC: NewObject<UObserverSaveGame> 返回非空对象，字段含合理默认值
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FObserverSaveGameInstantiationTest,
    "ObserverProtocol.SaveSystem.SaveGameInstantiation",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FObserverSaveGameInstantiationTest::RunTest(const FString& Parameters)
{
    // Arrange
    // GetTransientPackage() 作为 Outer，避免污染任何持久化 Package
    UObject* Outer = GetTransientPackage();

    // Act
    UObserverSaveGame* SaveGame = NewObject<UObserverSaveGame>(Outer);

    // Assert — 对象创建
    TestNotNull(
        TEXT("NewObject<UObserverSaveGame> should return a valid instance"),
        SaveGame
    );

    if (SaveGame == nullptr)
    {
        // 后续断言依赖 SaveGame 非空，提前终止避免 nullptr 访问
        return false;
    }

    // Assert — 默认字段值（对应 ObserverSaveGame.h 中的默认值声明）
    TestEqual(
        TEXT("SaveVersion should default to 1"),
        SaveGame->SaveVersion,
        1
    );

    TestEqual(
        TEXT("Checksum should default to 0"),
        SaveGame->Checksum,
        static_cast<uint32>(0)
    );

    TestFalse(
        TEXT("bRunInProgress should default to false"),
        SaveGame->bRunInProgress
    );

    // Assert — CurrentVersion 常量一致性
    TestEqual(
        TEXT("SaveVersion default should equal CurrentVersion (both are 1 at skeleton stage)"),
        SaveGame->SaveVersion,
        UObserverSaveGame::CurrentVersion
    );

    // Assert — 类型层级
    TestTrue(
        TEXT("UObserverSaveGame should be a subclass of USaveGame"),
        SaveGame->GetClass()->IsChildOf(USaveGame::StaticClass())
    );

    return true;
}

// ============================================================
// Test 3: UObserverSaveGame UClass 注册验证
// AC: StaticClass() 返回有效 UClass，UE4 反射系统已注册此类型
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FObserverSaveGameClassRegisteredTest,
    "ObserverProtocol.SaveSystem.SaveGameClassRegistered",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FObserverSaveGameClassRegisteredTest::RunTest(const FString& Parameters)
{
    // Arrange
    // （无需 arrange）

    // Act
    UClass* SaveGameClass = UObserverSaveGame::StaticClass();

    // Assert
    TestNotNull(
        TEXT("UObserverSaveGame::StaticClass() should return a valid UClass pointer"),
        SaveGameClass
    );

    if (SaveGameClass != nullptr)
    {
        TestTrue(
            TEXT("UObserverSaveGame should inherit from USaveGame"),
            SaveGameClass->IsChildOf(USaveGame::StaticClass())
        );
    }

    return true;
}
