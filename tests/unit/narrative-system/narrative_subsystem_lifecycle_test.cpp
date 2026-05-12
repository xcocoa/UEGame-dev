// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-042 — NarrativeSystem 模块骨架 + UNarrativeSubsystem
// File:  tests/unit/narrative-system/narrative_subsystem_lifecycle_test.cpp
//
// 测试范围: UNarrativeSubsystem 生命周期与不变量
// 框架: UE Automation Test (IMPLEMENT_SIMPLE_AUTOMATION_TEST)
// 命名规范: test_[system]_[scenario]_[expected_result] [coding-standards.md]
//
// 覆盖场景:
//   1. StaticClass() 非空 + 继承自 UGameInstanceSubsystem
//   2. CDO 默认值验证（MaxNodeChainDepth=50、DefaultAutoAdvanceDelay=3.0 等）
//   3. NarrativeConfig ClampMin/ClampMax 边界检查
//   4. PostInit() 后状态正确恢复（SeenNodeIDs、PersistentFlags）
//   5. IsNarrativeLocked() 初始值为 false
//   6. SetNarrativeLocked() 切换后 IsNarrativeLocked() 返回新值
//   7. GetNarrativeSaveData() 不包含 SessionFlags

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NarrativeSubsystem.h"
#include "NarrativeConfig.h"
#include "Types/ObserverStructs.h"

// ─────────────────────────────────────────────────────────────────────────────
// Test: UNarrativeSubsystem — StaticClass 非空且继承自 UGameInstanceSubsystem
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeSubsystem_StaticClass_IsValid,
    "ObserverProtocol.NarrativeSystem.Subsystem_StaticClass_IsValid",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeSubsystem_StaticClass_IsValid::RunTest(const FString& Parameters)
{
    // Arrange — (无需 arrange，测试反射元数据)

    // Act
    UClass* NarrativeClass = UNarrativeSubsystem::StaticClass();

    // Assert
    TestNotNull(TEXT("UNarrativeSubsystem::StaticClass() 应非空"), NarrativeClass);
    TestTrue(
        TEXT("UNarrativeSubsystem 应继承自 UGameInstanceSubsystem"),
        NarrativeClass->IsChildOf(UGameInstanceSubsystem::StaticClass()));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test: UNarrativeConfig — CDO 默认值正确
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeConfig_CDO_DefaultValues_AreCorrect,
    "ObserverProtocol.NarrativeSystem.Config_CDO_DefaultValues_AreCorrect",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeConfig_CDO_DefaultValues_AreCorrect::RunTest(const FString& Parameters)
{
    // Arrange
    const UNarrativeConfig* CDO = GetDefault<UNarrativeConfig>();

    // Assert — 验证 GDD §7 Tuning Knobs 默认值 [S03 GDD §7]
    TestNotNull(TEXT("UNarrativeConfig CDO 应非空"), CDO);
    if (!CDO) { return false; }

    TestEqual(
        TEXT("MaxNodeChainDepth CDO 默认值应为 50 [S03 GDD §7]"),
        CDO->MaxNodeChainDepth, 50);

    TestEqual(
        TEXT("DefaultAutoAdvanceDelay CDO 默认值应为 3.0 [S03 GDD §7]"),
        CDO->DefaultAutoAdvanceDelay, 3.0f);

    TestEqual(
        TEXT("ChoiceDisplayDuration CDO 默认值应为 -1.0（禁用超时）[S03 GDD §7]"),
        CDO->ChoiceDisplayDuration, -1.0f);

    TestEqual(
        TEXT("NarrativeDataBasePath CDO 默认值应为 /Game/Data/Narrative/"),
        CDO->NarrativeDataBasePath, FString(TEXT("/Game/Data/Narrative/")));

    TestEqual(
        TEXT("FlagRegistryFileName CDO 默认值应为 flag-registry.json"),
        CDO->FlagRegistryFileName, FString(TEXT("flag-registry.json")));

    TestEqual(
        TEXT("MaxSeenNodeCacheSize CDO 默认值应为 500 [S03 GDD §7]"),
        CDO->MaxSeenNodeCacheSize, 500);

    TestEqual(
        TEXT("MaxSessionFlagCacheSize CDO 默认值应为 200 [S03 GDD §7]"),
        CDO->MaxSessionFlagCacheSize, 200);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test: UNarrativeConfig — MaxNodeChainDepth ClampMin/ClampMax 边界
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeConfig_MaxNodeChainDepth_ClampRange_IsEnforced,
    "ObserverProtocol.NarrativeSystem.Config_MaxNodeChainDepth_ClampRange_IsEnforced",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeConfig_MaxNodeChainDepth_ClampRange_IsEnforced::RunTest(const FString& Parameters)
{
    // Arrange — 通过元数据读取 ClampMin / ClampMax（验证属性声明正确）
    const UNarrativeConfig* CDO = GetDefault<UNarrativeConfig>();
    TestNotNull(TEXT("UNarrativeConfig CDO 应非空"), CDO);
    if (!CDO) { return false; }

    FProperty* Prop = UNarrativeConfig::StaticClass()->FindPropertyByName(
        TEXT("MaxNodeChainDepth"));
    TestNotNull(TEXT("MaxNodeChainDepth 属性应存在"), Prop);
    if (!Prop) { return false; }

    // Assert — ClampMin = 10, ClampMax = 200 [NarrativeConfig.h 声明]
    const FString ClampMin = Prop->GetMetaData(TEXT("ClampMin"));
    const FString ClampMax = Prop->GetMetaData(TEXT("ClampMax"));

    TestEqual(TEXT("MaxNodeChainDepth ClampMin 应为 \"10\""), ClampMin, FString(TEXT("10")));
    TestEqual(TEXT("MaxNodeChainDepth ClampMax 应为 \"200\""), ClampMax, FString(TEXT("200")));

    // CDO 默认值应在安全范围内
    TestTrue(
        TEXT("MaxNodeChainDepth CDO 默认值应 >= ClampMin (10)"),
        CDO->MaxNodeChainDepth >= 10);
    TestTrue(
        TEXT("MaxNodeChainDepth CDO 默认值应 <= ClampMax (200)"),
        CDO->MaxNodeChainDepth <= 200);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test: UNarrativeSubsystem — NarrativeLock 初始状态为 false
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeSubsystem_NarrativeLock_InitialState_IsFalse,
    "ObserverProtocol.NarrativeSystem.Subsystem_NarrativeLock_InitialState_IsFalse",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeSubsystem_NarrativeLock_InitialState_IsFalse::RunTest(const FString& Parameters)
{
    // Arrange
    UNarrativeSubsystem* Subsystem = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 实例应可创建"), Subsystem);
    if (!Subsystem) { return false; }

    // Act — 未调用 SetNarrativeLocked()，检查初始值

    // Assert
    TestFalse(
        TEXT("IsNarrativeLocked() 初始值应为 false [ADR-007]"),
        Subsystem->IsNarrativeLocked());

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test: UNarrativeSubsystem — SetNarrativeLocked(true) 后 IsNarrativeLocked() 返回 true
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeSubsystem_SetNarrativeLocked_True_ReturnsTrue,
    "ObserverProtocol.NarrativeSystem.Subsystem_SetNarrativeLocked_True_ReturnsTrue",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeSubsystem_SetNarrativeLocked_True_ReturnsTrue::RunTest(const FString& Parameters)
{
    // Arrange
    UNarrativeSubsystem* Subsystem = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 实例应可创建"), Subsystem);
    if (!Subsystem) { return false; }

    // Act
    Subsystem->SetNarrativeLocked(true);

    // Assert
    TestTrue(
        TEXT("SetNarrativeLocked(true) 后 IsNarrativeLocked() 应返回 true [ADR-007]"),
        Subsystem->IsNarrativeLocked());

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test: UNarrativeSubsystem — SetNarrativeLocked(true→false) 后解锁
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeSubsystem_SetNarrativeLocked_Unlock_ReturnsFalse,
    "ObserverProtocol.NarrativeSystem.Subsystem_SetNarrativeLocked_Unlock_ReturnsFalse",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeSubsystem_SetNarrativeLocked_Unlock_ReturnsFalse::RunTest(const FString& Parameters)
{
    // Arrange
    UNarrativeSubsystem* Subsystem = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 实例应可创建"), Subsystem);
    if (!Subsystem) { return false; }

    Subsystem->SetNarrativeLocked(true); // 先锁定

    // Act
    Subsystem->SetNarrativeLocked(false); // 再解锁

    // Assert
    TestFalse(
        TEXT("SetNarrativeLocked(false) 后 IsNarrativeLocked() 应返回 false [ADR-007]"),
        Subsystem->IsNarrativeLocked());

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test: UNarrativeSubsystem — PostInit 后 SeenNodeIDs 正确恢复
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeSubsystem_PostInit_SeenNodeIDs_RestoredCorrectly,
    "ObserverProtocol.NarrativeSystem.Subsystem_PostInit_SeenNodeIDs_RestoredCorrectly",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeSubsystem_PostInit_SeenNodeIDs_RestoredCorrectly::RunTest(const FString& Parameters)
{
    // Arrange
    UNarrativeSubsystem* Subsystem = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 实例应可创建"), Subsystem);
    if (!Subsystem) { return false; }

    FNarrativeSaveData SaveData;
    SaveData.SeenNodeIDs.Add(FName("prologue_intro_001"));
    SaveData.SeenNodeIDs.Add(FName("ch1_arrival_scene"));
    SaveData.SeenNodeIDs.Add(FName("ch1_choice_npc_first_meet"));

    // Act
    Subsystem->PostInit(SaveData);

    // Assert
    const TSet<FName>& SeenIDs = Subsystem->GetSeenNodeIDs();
    TestEqual(
        TEXT("PostInit 后 GetSeenNodeIDs().Num() 应与存档一致"),
        SeenIDs.Num(), 3);

    TestTrue(
        TEXT("PostInit 后应包含 'prologue_intro_001'"),
        SeenIDs.Contains(FName("prologue_intro_001")));
    TestTrue(
        TEXT("PostInit 后应包含 'ch1_arrival_scene'"),
        SeenIDs.Contains(FName("ch1_arrival_scene")));
    TestTrue(
        TEXT("PostInit 后应包含 'ch1_choice_npc_first_meet'"),
        SeenIDs.Contains(FName("ch1_choice_npc_first_meet")));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test: UNarrativeSubsystem — PostInit 后 PersistentFlags 正确恢复
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeSubsystem_PostInit_PersistentFlags_RestoredCorrectly,
    "ObserverProtocol.NarrativeSystem.Subsystem_PostInit_PersistentFlags_RestoredCorrectly",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeSubsystem_PostInit_PersistentFlags_RestoredCorrectly::RunTest(const FString& Parameters)
{
    // Arrange
    UNarrativeSubsystem* Subsystem = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 实例应可创建"), Subsystem);
    if (!Subsystem) { return false; }

    FNarrativeSaveData SaveData;
    SaveData.PersistentFlags.Add(FName("flag_met_informant"), true);
    SaveData.PersistentFlags.Add(FName("flag_betrayed_contact"), false);

    // Act
    Subsystem->PostInit(SaveData);

    // Assert
    const TMap<FName, bool>& Flags = Subsystem->GetPersistentFlags();
    TestEqual(
        TEXT("PostInit 后 GetPersistentFlags().Num() 应与存档一致"),
        Flags.Num(), 2);

    const bool* MetInformant = Flags.Find(FName("flag_met_informant"));
    TestNotNull(TEXT("PersistentFlag 'flag_met_informant' 应存在"), MetInformant);
    if (MetInformant)
    {
        TestTrue(TEXT("'flag_met_informant' 值应为 true"), *MetInformant);
    }

    const bool* BetrayedContact = Flags.Find(FName("flag_betrayed_contact"));
    TestNotNull(TEXT("PersistentFlag 'flag_betrayed_contact' 应存在"), BetrayedContact);
    if (BetrayedContact)
    {
        TestFalse(TEXT("'flag_betrayed_contact' 值应为 false"), *BetrayedContact);
    }

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test: UNarrativeSubsystem — PostInit 后 SessionFlags 为空（不从存档恢复）
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeSubsystem_PostInit_SessionFlags_AreEmpty,
    "ObserverProtocol.NarrativeSystem.Subsystem_PostInit_SessionFlags_AreEmpty",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeSubsystem_PostInit_SessionFlags_AreEmpty::RunTest(const FString& Parameters)
{
    // Arrange
    UNarrativeSubsystem* Subsystem = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 实例应可创建"), Subsystem);
    if (!Subsystem) { return false; }

    FNarrativeSaveData SaveData;
    // 即使存档中有持久旗标，SessionFlags 也不应被恢复
    SaveData.PersistentFlags.Add(FName("flag_some_persistent"), true);

    // Act
    Subsystem->PostInit(SaveData);

    // Assert — SessionFlags 为单局临时数据，PostInit 后应为空 [S03 GDD §5.3]
    TestEqual(
        TEXT("PostInit 后 GetSessionFlags().Num() 应为 0（SessionFlags 不从存档恢复）[S03 GDD §5.3]"),
        Subsystem->GetSessionFlags().Num(), 0);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test: UNarrativeSubsystem — GetNarrativeSaveData() 不包含 SessionFlags
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeSubsystem_GetNarrativeSaveData_DoesNotContainSessionFlags,
    "ObserverProtocol.NarrativeSystem.Subsystem_GetNarrativeSaveData_DoesNotContainSessionFlags",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeSubsystem_GetNarrativeSaveData_DoesNotContainSessionFlags::RunTest(
    const FString& Parameters)
{
    // Arrange
    UNarrativeSubsystem* Subsystem = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 实例应可创建"), Subsystem);
    if (!Subsystem) { return false; }

    FNarrativeSaveData InitData;
    InitData.PersistentFlags.Add(FName("flag_chapter1_complete"), true);
    InitData.SeenNodeIDs.Add(FName("prologue_end"));
    Subsystem->PostInit(InitData);

    // TODO (S-043): 当 SessionFlags 写入 API 完成后，在此添加 SessionFlag 并验证其不出现在快照中
    // 当前 SessionFlags 为空，验证快照完整性：

    // Act
    FNarrativeSaveData Snapshot = Subsystem->GetNarrativeSaveData();

    // Assert — 持久数据应在快照中
    TestEqual(
        TEXT("GetNarrativeSaveData() PersistentFlags 数量应与 PostInit 数据一致"),
        Snapshot.PersistentFlags.Num(), 1);

    TestEqual(
        TEXT("GetNarrativeSaveData() SeenNodeIDs 数量应与 PostInit 数据一致"),
        Snapshot.SeenNodeIDs.Num(), 1);

    // 验证快照的值正确
    const bool* ChapterComplete = Snapshot.PersistentFlags.Find(FName("flag_chapter1_complete"));
    TestNotNull(TEXT("快照中应包含 'flag_chapter1_complete'"), ChapterComplete);
    if (ChapterComplete)
    {
        TestTrue(TEXT("'flag_chapter1_complete' 快照值应为 true"), *ChapterComplete);
    }

    TestTrue(
        TEXT("快照中应包含 SeenNodeID 'prologue_end'"),
        Snapshot.SeenNodeIDs.Contains(FName("prologue_end")));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test: UNarrativeSubsystem — GetNarrativeSaveData() 返回值拷贝（修改不影响内部状态）
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FNarrativeSubsystem_GetNarrativeSaveData_ReturnsByValue_NotReference,
    "ObserverProtocol.NarrativeSystem.Subsystem_GetNarrativeSaveData_ReturnsByValue_NotReference",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNarrativeSubsystem_GetNarrativeSaveData_ReturnsByValue_NotReference::RunTest(
    const FString& Parameters)
{
    // Arrange
    UNarrativeSubsystem* Subsystem = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 实例应可创建"), Subsystem);
    if (!Subsystem) { return false; }

    FNarrativeSaveData InitData;
    InitData.SeenNodeIDs.Add(FName("node_alpha"));
    Subsystem->PostInit(InitData);

    // Act — 修改返回的快照，验证不影响内部状态
    FNarrativeSaveData Snapshot = Subsystem->GetNarrativeSaveData();
    Snapshot.SeenNodeIDs.Add(FName("node_injected_externally")); // 外部修改快照

    // Assert — 内部 SeenNodeIDs 不应包含外部注入的 ID
    TestEqual(
        TEXT("外部修改快照不应影响 GetSeenNodeIDs() 内部状态"),
        Subsystem->GetSeenNodeIDs().Num(), 1);

    TestFalse(
        TEXT("GetSeenNodeIDs() 不应包含外部注入的 'node_injected_externally'"),
        Subsystem->GetSeenNodeIDs().Contains(FName("node_injected_externally")));

    return true;
}
