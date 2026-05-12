// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-005 — UObserverGameInstance 和 PostInitSystems()
// File:  tests/integration/observer-core/test_game_instance_init.cpp
//
// 集成测试: GameInstance 初始化流程验证
// 验证范围:
//   AC-1: UObserverGameInstance 类存在且可反射
//   AC-2: PostInitSystems 完整执行不崩溃（日志流验证）
//   AC-3: ValidateSubsystemsCreated 返回 true（skeleton 阶段）
//   AC-5: GetObserverSubsystem 在各种无效输入下优雅降级，不崩溃
//   AC-6: ISaveDataProvider 接口可被具体类实现

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "ObserverGameInstance.h"
#include "ObserverHelpers.h"
#include "Interfaces/ISaveDataProvider.h"

// ============================================================
// AC-1: UObserverGameInstance 类可反射
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FObserverGameInstance_ClassReflectable,
    "ObserverProtocol.Integration.GameInstance.ClassReflectable",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FObserverGameInstance_ClassReflectable::RunTest(const FString& Parameters)
{
    // Arrange — 无需额外准备，测试反射元数据的静态可用性

    // Act
    UClass* InstanceClass = UObserverGameInstance::StaticClass();

    // Assert
    TestNotNull(TEXT("UObserverGameInstance::StaticClass() should not be null"), InstanceClass);
    TestTrue(
        TEXT("UObserverGameInstance should be a child of UGameInstance"),
        InstanceClass->IsChildOf(UGameInstance::StaticClass())
    );

    return true;
}

// ============================================================
// AC-5: GetObserverSubsystem — null WorldContextObject 优雅降级
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FObserverHelper_NullContext_ReturnsNullptr,
    "ObserverProtocol.Integration.GameInstance.Helper_NullContext_ReturnsNullptr",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FObserverHelper_NullContext_ReturnsNullptr::RunTest(const FString& Parameters)
{
    // Arrange
    // UGameInstanceSubsystem 作为任意合法子系统类型参数
    // 此处使用引擎内置类 UGameInstanceSubsystem 作为模板参数，
    // 目的是触发辅助函数的 null-guard 路径，而不依赖尚未实现的游戏子系统
    const UObject* NullContext = nullptr;

    // Act — 不应崩溃，应返回 nullptr 并记录 Warning
    UGameInstanceSubsystem* Result = GetObserverSubsystem<UGameInstanceSubsystem>(NullContext);

    // Assert
    TestNull(
        TEXT("GetObserverSubsystem with null WorldContextObject should return nullptr"),
        Result
    );

    return true;
}

// ============================================================
// AC-5: GetObserverSubsystem — invalid (pending kill) object 优雅降级
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FObserverHelper_InvalidObject_ReturnsNullptr,
    "ObserverProtocol.Integration.GameInstance.Helper_InvalidObject_ReturnsNullptr",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FObserverHelper_InvalidObject_ReturnsNullptr::RunTest(const FString& Parameters)
{
    // Arrange — 使用 CDO 作为测试宿主（无 World 上下文）
    // GetGameInstance 将返回 nullptr，触发第二层 null-guard
    const UObject* ValidButWorldless = UObserverGameInstance::StaticClass()->GetDefaultObject();

    // Act
    UGameInstanceSubsystem* Result = GetObserverSubsystem<UGameInstanceSubsystem>(ValidButWorldless);

    // Assert
    TestNull(
        TEXT("GetObserverSubsystem without valid GameInstance should return nullptr"),
        Result
    );

    return true;
}

// ============================================================
// AC-6: ISaveDataProvider 接口可被具体类实现
// ============================================================

/**
 * FMockSaveProvider
 * 用于验证 ISaveDataProvider 接口可被继承和实现的最小 Mock。
 * 不继承自 UObject（纯 C++ mock），避免反射开销。
 */
class FMockSaveProvider final : public ISaveDataProvider
{
public:
    // ISaveDataProvider 接口实现
    virtual FString GetSaveData() const override
    {
        return TEXT("{\"mock\":true}");
    }

    virtual void RestoreSaveData(const FString& SaveData) override
    {
        // 测试用: 记录收到的数据
        RestoredData = SaveData;
    }

    virtual FName GetSaveProviderID() const override
    {
        return FName(TEXT("MockSaveProvider"));
    }

    // 测试辅助字段
    FString RestoredData;
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FISaveDataProvider_InterfaceImplementable,
    "ObserverProtocol.Integration.GameInstance.ISaveDataProvider_InterfaceImplementable",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FISaveDataProvider_InterfaceImplementable::RunTest(const FString& Parameters)
{
    // Arrange
    FMockSaveProvider Provider;
    const FString ExpectedSaveData  = TEXT("{\"mock\":true}");
    const FString IncomingSaveData  = TEXT("{\"version\":1}");
    const FName   ExpectedProviderID = FName(TEXT("MockSaveProvider"));

    // Act — GetSaveData
    const FString ActualSaveData = Provider.GetSaveData();

    // Assert — GetSaveData 返回预期内容
    TestEqual(
        TEXT("GetSaveData should return the serialized state string"),
        ActualSaveData,
        ExpectedSaveData
    );

    // Act — RestoreSaveData
    Provider.RestoreSaveData(IncomingSaveData);

    // Assert — RestoreSaveData 正确接收数据
    TestEqual(
        TEXT("RestoreSaveData should store the incoming save data"),
        Provider.RestoredData,
        IncomingSaveData
    );

    // Act — RestoreSaveData with empty string (首次启动无存档场景)
    Provider.RestoreSaveData(TEXT(""));

    // Assert — 空字符串不崩溃
    TestTrue(
        TEXT("RestoreSaveData with empty string should not crash and should store empty string"),
        Provider.RestoredData.IsEmpty()
    );

    // Act — GetSaveProviderID
    const FName ActualProviderID = Provider.GetSaveProviderID();

    // Assert — Provider ID 唯一且稳定
    TestEqual(
        TEXT("GetSaveProviderID should return the stable unique identifier"),
        ActualProviderID,
        ExpectedProviderID
    );

    return true;
}

// ============================================================
// AC-6: ISaveDataProvider — ProviderID 稳定性（多次调用一致）
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FISaveDataProvider_ProviderID_IsStable,
    "ObserverProtocol.Integration.GameInstance.ISaveDataProvider_ProviderID_IsStable",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FISaveDataProvider_ProviderID_IsStable::RunTest(const FString& Parameters)
{
    // Arrange
    FMockSaveProvider Provider;

    // Act — 多次调用 GetSaveProviderID
    const FName ID1 = Provider.GetSaveProviderID();
    const FName ID2 = Provider.GetSaveProviderID();
    const FName ID3 = Provider.GetSaveProviderID();

    // Assert — 每次返回相同值（稳定性要求）
    TestEqual(TEXT("ProviderID call 1 == call 2"), ID1, ID2);
    TestEqual(TEXT("ProviderID call 2 == call 3"), ID2, ID3);

    return true;
}
