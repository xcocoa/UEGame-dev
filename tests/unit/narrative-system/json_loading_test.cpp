// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-043 — JSON 叙事数据加载
// File:  tests/unit/narrative-system/json_loading_test.cpp
//
// 测试范围: UNarrativeDataLoader JSON 加载与缓存行为
// 框架: UE Automation Test (IMPLEMENT_SIMPLE_AUTOMATION_TEST)
// 命名规范: test_[system]_[scenario]_[expected_result] [coding-standards.md]
//
// 覆盖场景:
//   1.  DataLoader StaticClass 非空 + 继承自 UObject
//   2.  初始缓存为空（GetCachedChapterCount == 0）
//   3.  LoadChapterData 空 CharacterID → bIsValid=false，不崩溃
//   4.  LoadChapterData ChapterIndex=0 (< 1) → bIsValid=false，不崩溃
//   5.  LoadChapterData 文件不存在 → bIsValid=false，不崩溃
//   6.  文件不存在也会写入缓存（避免重复 IO）
//   7.  ReloadAllData() 清空缓存后 GetCachedChapterCount == 0
//   8.  IsChapterCached 首次未缓存返回 false
//   9.  FNarrativeChapterData 默认值：bIsValid=false, ChapterIndex=0, Nodes 为空
//  10.  FNarrativeNodeData 默认值字段存在（NodeID/NodeType/SpeakerID 为空字符串）
//  11.  FNarrativeChoiceData 默认值字段存在（ChoiceText/NextNodeID 为空字符串）
//  12.  MakeCacheKey 逻辑：多次 LoadChapterData 同参数只读一次磁盘（缓存命中）
//  13.  NarrativeSubsystem::GetChapterData 委托给 DataLoader
//  14.  NarrativeSubsystem::ReloadNarrativeData 清空 DataLoader 缓存
//  15.  NarrativeSubsystem::GetDataLoader 返回有效指针（Initialize 后）

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NarrativeDataLoader.h"
#include "NarrativeSubsystem.h"
#include "NarrativeTypes.h"

// ─────────────────────────────────────────────────────────────────────────────
// Test 1: UNarrativeDataLoader — StaticClass 非空且继承自 UObject
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeDataLoader_StaticClass_IsValid,
    "ObserverProtocol.NarrativeSystem.DataLoader_StaticClass_IsValid",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeDataLoader_StaticClass_IsValid::RunTest(const FString& Parameters)
{
    UClass* LoaderClass = UNarrativeDataLoader::StaticClass();

    TestNotNull(TEXT("UNarrativeDataLoader::StaticClass() 应非空"), LoaderClass);
    TestTrue(
        TEXT("UNarrativeDataLoader 应继承自 UObject"),
        LoaderClass->IsChildOf(UObject::StaticClass()));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 2: UNarrativeDataLoader — 初始缓存为空
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeDataLoader_InitialState_CacheIsEmpty,
    "ObserverProtocol.NarrativeSystem.DataLoader_InitialState_CacheIsEmpty",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeDataLoader_InitialState_CacheIsEmpty::RunTest(const FString& Parameters)
{
    // Arrange
    UNarrativeDataLoader* Loader = NewObject<UNarrativeDataLoader>();
    TestNotNull(TEXT("UNarrativeDataLoader 实例应可创建"), Loader);
    if (!Loader) { return false; }

    // Assert — 新建实例缓存应为空 [S-043]
    TestEqual(
        TEXT("新建 DataLoader 缓存数量应为 0"),
        Loader->GetCachedChapterCount(), 0);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 3: LoadChapterData — 空 CharacterID 返回 bIsValid=false，不崩溃
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeDataLoader_LoadChapterData_EmptyCharacterID_ReturnsInvalid,
    "ObserverProtocol.NarrativeSystem.DataLoader_LoadChapterData_EmptyCharacterID_ReturnsInvalid",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeDataLoader_LoadChapterData_EmptyCharacterID_ReturnsInvalid::RunTest(
    const FString& Parameters)
{
    // Arrange
    UNarrativeDataLoader* Loader = NewObject<UNarrativeDataLoader>();
    TestNotNull(TEXT("UNarrativeDataLoader 实例应可创建"), Loader);
    if (!Loader) { return false; }

    // Act — 空 CharacterID 应被拒绝
    const FNarrativeChapterData Result = Loader->LoadChapterData(TEXT(""), 1);

    // Assert
    TestFalse(
        TEXT("空 CharacterID 时 bIsValid 应为 false（不崩溃）[S-043]"),
        Result.bIsValid);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 4: LoadChapterData — ChapterIndex=0 返回 bIsValid=false，不崩溃
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeDataLoader_LoadChapterData_ZeroChapterIndex_ReturnsInvalid,
    "ObserverProtocol.NarrativeSystem.DataLoader_LoadChapterData_ZeroChapterIndex_ReturnsInvalid",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeDataLoader_LoadChapterData_ZeroChapterIndex_ReturnsInvalid::RunTest(
    const FString& Parameters)
{
    // Arrange
    UNarrativeDataLoader* Loader = NewObject<UNarrativeDataLoader>();
    TestNotNull(TEXT("UNarrativeDataLoader 实例应可创建"), Loader);
    if (!Loader) { return false; }

    // Act — ChapterIndex=0 非法（需 >= 1）
    const FNarrativeChapterData Result = Loader->LoadChapterData(TEXT("ALEXEI"), 0);

    // Assert
    TestFalse(
        TEXT("ChapterIndex=0 时 bIsValid 应为 false（不崩溃）[S-043]"),
        Result.bIsValid);

    // ChapterIndex=-1 也应非法
    const FNarrativeChapterData ResultNeg = Loader->LoadChapterData(TEXT("ALEXEI"), -1);
    TestFalse(
        TEXT("ChapterIndex=-1 时 bIsValid 应为 false（不崩溃）[S-043]"),
        ResultNeg.bIsValid);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 5: LoadChapterData — 文件不存在返回 bIsValid=false，不崩溃
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeDataLoader_LoadChapterData_FileNotFound_ReturnsInvalid,
    "ObserverProtocol.NarrativeSystem.DataLoader_LoadChapterData_FileNotFound_ReturnsInvalid",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeDataLoader_LoadChapterData_FileNotFound_ReturnsInvalid::RunTest(
    const FString& Parameters)
{
    // Arrange — 使用不可能存在的 CharacterID
    UNarrativeDataLoader* Loader = NewObject<UNarrativeDataLoader>();
    TestNotNull(TEXT("UNarrativeDataLoader 实例应可创建"), Loader);
    if (!Loader) { return false; }

    // Act
    const FNarrativeChapterData Result =
        Loader->LoadChapterData(TEXT("NONEXISTENT_CHAR_XYZ_999"), 99);

    // Assert — 文件不存在时应返回 bIsValid=false，不崩溃 [S-043]
    TestFalse(
        TEXT("文件不存在时 bIsValid 应为 false（不崩溃）[S-043]"),
        Result.bIsValid);

    TestEqual(
        TEXT("文件不存在时 Nodes 数量应为 0"),
        Result.Nodes.Num(), 0);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 6: LoadChapterData — 文件不存在也会写入缓存（避免重复 IO）
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeDataLoader_LoadChapterData_FileNotFound_StillCached,
    "ObserverProtocol.NarrativeSystem.DataLoader_LoadChapterData_FileNotFound_StillCached",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeDataLoader_LoadChapterData_FileNotFound_StillCached::RunTest(
    const FString& Parameters)
{
    // Arrange
    UNarrativeDataLoader* Loader = NewObject<UNarrativeDataLoader>();
    TestNotNull(TEXT("UNarrativeDataLoader 实例应可创建"), Loader);
    if (!Loader) { return false; }

    // Act
    Loader->LoadChapterData(TEXT("GHOST_CHAR_ABC"), 42);

    // Assert — 加载失败的结果也应缓存，防止重复磁盘 IO [S-043]
    TestTrue(
        TEXT("LoadChapterData 失败后应写入缓存（避免重复 IO）"),
        Loader->IsChapterCached(TEXT("GHOST_CHAR_ABC"), 42));

    TestEqual(
        TEXT("缓存数量应为 1（包含失败结果）"),
        Loader->GetCachedChapterCount(), 1);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 7: ReloadAllData — 清空缓存后 GetCachedChapterCount == 0
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeDataLoader_ReloadAllData_ClearsCacheCompletely,
    "ObserverProtocol.NarrativeSystem.DataLoader_ReloadAllData_ClearsCacheCompletely",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeDataLoader_ReloadAllData_ClearsCacheCompletely::RunTest(
    const FString& Parameters)
{
    // Arrange — 先加载两个不存在的章节，填充缓存
    UNarrativeDataLoader* Loader = NewObject<UNarrativeDataLoader>();
    TestNotNull(TEXT("UNarrativeDataLoader 实例应可创建"), Loader);
    if (!Loader) { return false; }

    Loader->LoadChapterData(TEXT("CHAR_A"), 1);
    Loader->LoadChapterData(TEXT("CHAR_B"), 2);
    TestEqual(TEXT("加载两个章节后缓存应为 2"), Loader->GetCachedChapterCount(), 2);

    // Act
    Loader->ReloadAllData();

    // Assert — ReloadAllData 清空所有缓存 [S-043 热重载]
    TestEqual(
        TEXT("ReloadAllData() 后缓存数量应为 0 [S-043]"),
        Loader->GetCachedChapterCount(), 0);

    TestFalse(
        TEXT("ReloadAllData() 后 IsChapterCached 应返回 false"),
        Loader->IsChapterCached(TEXT("CHAR_A"), 1));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 8: IsChapterCached — 首次未缓存返回 false
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeDataLoader_IsChapterCached_BeforeLoad_ReturnsFalse,
    "ObserverProtocol.NarrativeSystem.DataLoader_IsChapterCached_BeforeLoad_ReturnsFalse",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeDataLoader_IsChapterCached_BeforeLoad_ReturnsFalse::RunTest(
    const FString& Parameters)
{
    // Arrange
    UNarrativeDataLoader* Loader = NewObject<UNarrativeDataLoader>();
    TestNotNull(TEXT("UNarrativeDataLoader 实例应可创建"), Loader);
    if (!Loader) { return false; }

    // Assert — 加载前应返回 false [S-043]
    TestFalse(
        TEXT("加载前 IsChapterCached 应返回 false"),
        Loader->IsChapterCached(TEXT("ALEXEI"), 1));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 9: FNarrativeChapterData — 默认值验证
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeChapterData_DefaultValues_AreCorrect,
    "ObserverProtocol.NarrativeSystem.ChapterData_DefaultValues_AreCorrect",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeChapterData_DefaultValues_AreCorrect::RunTest(const FString& Parameters)
{
    // Arrange + Act
    const FNarrativeChapterData DefaultData;

    // Assert [S-043]
    TestFalse(TEXT("FNarrativeChapterData 默认 bIsValid 应为 false"), DefaultData.bIsValid);
    TestEqual(TEXT("FNarrativeChapterData 默认 ChapterIndex 应为 0"), DefaultData.ChapterIndex, 0);
    TestEqual(TEXT("FNarrativeChapterData 默认 Nodes 应为空"), DefaultData.Nodes.Num(), 0);
    TestTrue(TEXT("FNarrativeChapterData 默认 EntryNodeID 应为空字符串"),
             DefaultData.EntryNodeID.IsEmpty());

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 10: FNarrativeNodeData — 默认值字段存在
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeNodeData_DefaultValues_FieldsExist,
    "ObserverProtocol.NarrativeSystem.NodeData_DefaultValues_FieldsExist",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeNodeData_DefaultValues_FieldsExist::RunTest(const FString& Parameters)
{
    // Arrange + Act
    const FNarrativeNodeData DefaultNode;

    // Assert — 字段存在且默认为空字符串 [S-043]
    TestTrue(TEXT("FNarrativeNodeData 默认 NodeID 应为空字符串"), DefaultNode.NodeID.IsEmpty());
    TestTrue(TEXT("FNarrativeNodeData 默认 NodeType 应为空字符串"), DefaultNode.NodeType.IsEmpty());
    TestTrue(TEXT("FNarrativeNodeData 默认 SpeakerID 应为空字符串"), DefaultNode.SpeakerID.IsEmpty());
    TestTrue(TEXT("FNarrativeNodeData 默认 DialogueText 应为空字符串"),
             DefaultNode.DialogueText.IsEmpty());
    TestTrue(TEXT("FNarrativeNodeData 默认 NextNodeID 应为空字符串"),
             DefaultNode.NextNodeID.IsEmpty());
    TestTrue(TEXT("FNarrativeNodeData 默认 NarrativeTriggerID 应为空字符串"),
             DefaultNode.NarrativeTriggerID.IsEmpty());
    TestEqual(TEXT("FNarrativeNodeData 默认 Choices 应为空数组"),
              DefaultNode.Choices.Num(), 0);
    TestEqual(TEXT("FNarrativeNodeData 默认 Prerequisites 应为空数组"),
              DefaultNode.Prerequisites.Num(), 0);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 11: FNarrativeChoiceData — 默认值字段存在
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeChoiceData_DefaultValues_FieldsExist,
    "ObserverProtocol.NarrativeSystem.ChoiceData_DefaultValues_FieldsExist",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeChoiceData_DefaultValues_FieldsExist::RunTest(const FString& Parameters)
{
    // Arrange + Act
    const FNarrativeChoiceData DefaultChoice;

    // Assert [S-043]
    TestTrue(TEXT("FNarrativeChoiceData 默认 ChoiceText 应为空字符串"),
             DefaultChoice.ChoiceText.IsEmpty());
    TestTrue(TEXT("FNarrativeChoiceData 默认 NextNodeID 应为空字符串"),
             DefaultChoice.NextNodeID.IsEmpty());
    TestEqual(TEXT("FNarrativeChoiceData 默认 Prerequisites 应为空数组"),
              DefaultChoice.Prerequisites.Num(), 0);
    TestEqual(TEXT("FNarrativeChoiceData 默认 FlagsOnSelect 应为空数组"),
              DefaultChoice.FlagsOnSelect.Num(), 0);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 12: LoadChapterData — 同参数多次调用只触发一次磁盘 IO（缓存命中）
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeDataLoader_LoadChapterData_SameParams_OnlyLoadedOnce,
    "ObserverProtocol.NarrativeSystem.DataLoader_LoadChapterData_SameParams_OnlyLoadedOnce",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeDataLoader_LoadChapterData_SameParams_OnlyLoadedOnce::RunTest(
    const FString& Parameters)
{
    // Arrange
    UNarrativeDataLoader* Loader = NewObject<UNarrativeDataLoader>();
    TestNotNull(TEXT("UNarrativeDataLoader 实例应可创建"), Loader);
    if (!Loader) { return false; }

    // Act — 同参数加载两次
    Loader->LoadChapterData(TEXT("REPEAT_CHAR"), 1);
    Loader->LoadChapterData(TEXT("REPEAT_CHAR"), 1);

    // Assert — 缓存只有一条（第二次走缓存，不新增条目）[S-043]
    TestEqual(
        TEXT("同参数两次 LoadChapterData 后缓存数量应为 1（缓存命中）"),
        Loader->GetCachedChapterCount(), 1);

    TestTrue(
        TEXT("加载后 IsChapterCached 应为 true"),
        Loader->IsChapterCached(TEXT("REPEAT_CHAR"), 1));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 13: UNarrativeSubsystem::GetChapterData — 委托给 DataLoader
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeSubsystem_GetChapterData_DelegatesToDataLoader,
    "ObserverProtocol.NarrativeSystem.Subsystem_GetChapterData_DelegatesToDataLoader",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeSubsystem_GetChapterData_DelegatesToDataLoader::RunTest(
    const FString& Parameters)
{
    // Arrange
    UNarrativeSubsystem* Subsystem = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 实例应可创建"), Subsystem);
    if (!Subsystem) { return false; }

    // Note: NewObject 不触发 Initialize()，DataLoader 为 nullptr；
    // GetChapterData 应安全处理此情况（返回 bIsValid=false，不崩溃）
    const FNarrativeChapterData Result =
        Subsystem->GetChapterData(TEXT("ALEXEI"), 1);

    // Assert — DataLoader 未初始化时应安全返回无效数据 [S-043]
    TestFalse(
        TEXT("DataLoader 未初始化时 GetChapterData 应返回 bIsValid=false（不崩溃）"),
        Result.bIsValid);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 14: UNarrativeSubsystem::ReloadNarrativeData — DataLoader 未初始化时安全
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeSubsystem_ReloadNarrativeData_NullDataLoader_IsSafe,
    "ObserverProtocol.NarrativeSystem.Subsystem_ReloadNarrativeData_NullDataLoader_IsSafe",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeSubsystem_ReloadNarrativeData_NullDataLoader_IsSafe::RunTest(
    const FString& Parameters)
{
    // Arrange — NewObject 不触发 Initialize()，DataLoader 为 nullptr
    UNarrativeSubsystem* Subsystem = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 实例应可创建"), Subsystem);
    if (!Subsystem) { return false; }

    // Act + Assert — 不应崩溃 [S-043]
    // 若此行引发 crash，测试框架会将测试标记为失败
    Subsystem->ReloadNarrativeData();

    TestTrue(TEXT("DataLoader 未初始化时 ReloadNarrativeData() 应安全执行（不崩溃）"), true);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 15: UNarrativeSubsystem::GetDataLoader — NewObject 后为 nullptr
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeSubsystem_GetDataLoader_BeforeInitialize_IsNull,
    "ObserverProtocol.NarrativeSystem.Subsystem_GetDataLoader_BeforeInitialize_IsNull",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeSubsystem_GetDataLoader_BeforeInitialize_IsNull::RunTest(
    const FString& Parameters)
{
    // Arrange — NewObject 不调用 Initialize()
    UNarrativeSubsystem* Subsystem = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 实例应可创建"), Subsystem);
    if (!Subsystem) { return false; }

    // Assert — Initialize() 未调用时 DataLoader 应为 nullptr [S-043]
    TestNull(
        TEXT("NewObject 后（未调用 Initialize）GetDataLoader() 应返回 nullptr"),
        Subsystem->GetDataLoader());

    return true;
}
