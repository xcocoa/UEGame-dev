// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-045 — 两层标志系统
// File:  tests/unit/narrative-system/flag_system_test.cpp
//
// 测试范围: UNarrativeSubsystem 两层标志系统（SessionFlags / PersistentFlags）
//           + CheckPrerequisites 布尔表达式求值
//           + SeenNodeIDs 管理（CommitSeenNode / IsNodeSeen）
// 框架: UE Automation Test (IMPLEMENT_SIMPLE_AUTOMATION_TEST)
// 命名规范: test_[system]_[scenario]_[expected_result] [coding-standards.md]
//
// 覆盖场景:
// [SessionFlags]
//   1.  SetSessionFlag → GetSessionFlags 包含正确值
//   2.  SetSessionFlag — FlagName 为 None 不崩溃，不写入
//   3.  ClearSessionFlags — 清空后 Num == 0
//   4.  ClearSessionFlags 不影响 PersistentFlags
//   5.  ClearSessionFlags 不影响 SeenNodeIDs
//
// [PersistentFlags]
//   6.  SetPersistentFlag → GetPersistentFlags 包含正确值
//   7.  SetPersistentFlag — FlagName 为 None 不崩溃
//
// [MergeSessionToPersistent]
//   8.  MergeSessionToPersistent — SessionFlags 合并入 PersistentFlags
//   9.  MergeSessionToPersistent — 合并后 SessionFlags 被清空
//  10.  MergeSessionToPersistent — SessionFlags 中的值覆盖 PersistentFlags 同名键
//  11.  MergeSessionToPersistent — SessionFlags 为空时安全（不崩溃，不改变 PersistentFlags）
//
// [GetFlag — 两层综合查询]
//  12.  GetFlag — SessionFlags 优先于 PersistentFlags
//  13.  GetFlag — SessionFlags 不存在时查 PersistentFlags
//  14.  GetFlag — 两层均不存在返回 false
//  15.  GetFlag — 两层均存在时 Session 值覆盖 Persistent 值
//
// [CheckPrerequisites — 布尔表达式]
//  16.  空数组 → true（无前置条件）
//  17.  单元素 FLAG_A = true → true
//  18.  单元素 FLAG_A = false → false
//  19.  AND 语义：["FLAG_A", "FLAG_B"] — 两者均 true → true
//  20.  AND 语义：["FLAG_A", "FLAG_B"] — 一者 false → false
//  21.  OR 语义：["FLAG_A|FLAG_B"] — FLAG_A=false, FLAG_B=true → true
//  22.  OR 语义：["FLAG_A|FLAG_B"] — 两者均 false → false
//  23.  NOT 语义：["!FLAG_A"] — FLAG_A=false → true（取反）
//  24.  NOT 语义：["!FLAG_A"] — FLAG_A=true → false（取反）
//  25.  组合：AND + NOT + OR：["FLAG_A", "!FLAG_B", "FLAG_C|FLAG_D"]
//  26.  "!" 后无标志名（格式错误）— 不崩溃，视为 false
//  27.  空字符串子项 — 跳过，不影响结果
//  28.  CheckPrerequisites 查询顺序：SessionFlags 优先于 PersistentFlags
//
// [SeenNodeIDs]
//  29.  CommitSeenNode — 节点写入后 IsNodeSeen 返回 true
//  30.  CommitSeenNode — 幂等性：重复提交不增加 Num
//  31.  CommitSeenNode — NodeID 为 None 不崩溃，不写入
//  32.  IsNodeSeen — 未提交节点返回 false
//  33.  ClearSessionFlags — 不影响 SeenNodeIDs（独立持久化）
//  34.  MergeSessionToPersistent — 不影响 SeenNodeIDs
//  35.  CommitSeenNode 在 PostInit 后与存档数据共存

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "NarrativeSubsystem.h"
#include "Types/ObserverStructs.h"

// ─────────────────────────────────────────────────────────────────────────────
// Test 1: SetSessionFlag → GetSessionFlags 包含正确值
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_SetSessionFlag_ValueStoredCorrectly,
    "ObserverProtocol.NarrativeSystem.FlagSystem_SetSessionFlag_ValueStoredCorrectly",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_SetSessionFlag_ValueStoredCorrectly::RunTest(const FString& Parameters)
{
    // Arrange
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 应可创建"), Sub);
    if (!Sub) { return false; }

    // Act
    Sub->SetSessionFlag(FName("flag_met_informant"), true);
    Sub->SetSessionFlag(FName("flag_betrayed"), false);

    // Assert
    const TMap<FName, bool>& Flags = Sub->GetSessionFlags();
    TestEqual(TEXT("SessionFlags 数量应为 2"), Flags.Num(), 2);

    const bool* MetInformant = Flags.Find(FName("flag_met_informant"));
    TestNotNull(TEXT("flag_met_informant 应存在"), MetInformant);
    if (MetInformant) { TestTrue(TEXT("flag_met_informant 值应为 true"), *MetInformant); }

    const bool* Betrayed = Flags.Find(FName("flag_betrayed"));
    TestNotNull(TEXT("flag_betrayed 应存在"), Betrayed);
    if (Betrayed) { TestFalse(TEXT("flag_betrayed 值应为 false"), *Betrayed); }

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 2: SetSessionFlag — FlagName 为 None 不崩溃，不写入
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_SetSessionFlag_NoneName_IsSafe,
    "ObserverProtocol.NarrativeSystem.FlagSystem_SetSessionFlag_NoneName_IsSafe",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_SetSessionFlag_NoneName_IsSafe::RunTest(const FString& Parameters)
{
    // Arrange
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 应可创建"), Sub);
    if (!Sub) { return false; }

    // Act — FName() 默认构造 = NAME_None
    Sub->SetSessionFlag(FName(), true);

    // Assert — 不崩溃，SessionFlags 仍为空 [S-045]
    TestEqual(TEXT("FlagName=None 时 SetSessionFlag 不写入 SessionFlags"),
              Sub->GetSessionFlags().Num(), 0);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 3: ClearSessionFlags — 清空后 Num == 0
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_ClearSessionFlags_EmptiesAllFlags,
    "ObserverProtocol.NarrativeSystem.FlagSystem_ClearSessionFlags_EmptiesAllFlags",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_ClearSessionFlags_EmptiesAllFlags::RunTest(const FString& Parameters)
{
    // Arrange
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 应可创建"), Sub);
    if (!Sub) { return false; }

    Sub->SetSessionFlag(FName("flag_a"), true);
    Sub->SetSessionFlag(FName("flag_b"), false);
    Sub->SetSessionFlag(FName("flag_c"), true);
    TestEqual(TEXT("Arrange: SessionFlags 数量应为 3"), Sub->GetSessionFlags().Num(), 3);

    // Act
    Sub->ClearSessionFlags();

    // Assert [S-045]
    TestEqual(
        TEXT("ClearSessionFlags() 后 GetSessionFlags().Num() 应为 0 [S-045]"),
        Sub->GetSessionFlags().Num(), 0);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 4: ClearSessionFlags 不影响 PersistentFlags
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_ClearSessionFlags_DoesNotAffectPersistentFlags,
    "ObserverProtocol.NarrativeSystem.FlagSystem_ClearSessionFlags_DoesNotAffectPersistentFlags",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_ClearSessionFlags_DoesNotAffectPersistentFlags::RunTest(
    const FString& Parameters)
{
    // Arrange
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 应可创建"), Sub);
    if (!Sub) { return false; }

    Sub->SetPersistentFlag(FName("persist_flag"), true);
    Sub->SetSessionFlag(FName("session_flag"), true);

    // Act
    Sub->ClearSessionFlags();

    // Assert — PersistentFlags 不受影响 [S-045]
    TestEqual(
        TEXT("ClearSessionFlags() 后 PersistentFlags 数量应不变"),
        Sub->GetPersistentFlags().Num(), 1);

    const bool* PersistVal = Sub->GetPersistentFlags().Find(FName("persist_flag"));
    TestNotNull(TEXT("ClearSessionFlags() 后 persist_flag 应仍存在"), PersistVal);
    if (PersistVal) { TestTrue(TEXT("persist_flag 值应为 true"), *PersistVal); }

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 5: ClearSessionFlags 不影响 SeenNodeIDs
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_ClearSessionFlags_DoesNotAffectSeenNodeIDs,
    "ObserverProtocol.NarrativeSystem.FlagSystem_ClearSessionFlags_DoesNotAffectSeenNodeIDs",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_ClearSessionFlags_DoesNotAffectSeenNodeIDs::RunTest(const FString& Parameters)
{
    // Arrange
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 应可创建"), Sub);
    if (!Sub) { return false; }

    Sub->CommitSeenNode(FName("node_ch1_intro"));
    Sub->SetSessionFlag(FName("flag_temp"), true);

    // Act
    Sub->ClearSessionFlags();

    // Assert — SeenNodeIDs 不受 ClearSessionFlags 影响 [S-045 §5.1]
    TestEqual(TEXT("ClearSessionFlags() 后 SeenNodeIDs 数量应不变"),
              Sub->GetSeenNodeIDs().Num(), 1);
    TestTrue(TEXT("ClearSessionFlags() 后 node_ch1_intro 应仍被标记为已见"),
             Sub->IsNodeSeen(FName("node_ch1_intro")));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 6: SetPersistentFlag → GetPersistentFlags 包含正确值
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_SetPersistentFlag_ValueStoredCorrectly,
    "ObserverProtocol.NarrativeSystem.FlagSystem_SetPersistentFlag_ValueStoredCorrectly",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_SetPersistentFlag_ValueStoredCorrectly::RunTest(const FString& Parameters)
{
    // Arrange
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 应可创建"), Sub);
    if (!Sub) { return false; }

    // Act
    Sub->SetPersistentFlag(FName("p_flag_chapter_cleared"), true);
    Sub->SetPersistentFlag(FName("p_flag_traitor_known"), false);

    // Assert [S-045]
    const TMap<FName, bool>& Flags = Sub->GetPersistentFlags();
    TestEqual(TEXT("PersistentFlags 数量应为 2"), Flags.Num(), 2);

    const bool* ChapterCleared = Flags.Find(FName("p_flag_chapter_cleared"));
    TestNotNull(TEXT("p_flag_chapter_cleared 应存在"), ChapterCleared);
    if (ChapterCleared) { TestTrue(TEXT("p_flag_chapter_cleared 值应为 true"), *ChapterCleared); }

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 7: SetPersistentFlag — FlagName 为 None 不崩溃
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_SetPersistentFlag_NoneName_IsSafe,
    "ObserverProtocol.NarrativeSystem.FlagSystem_SetPersistentFlag_NoneName_IsSafe",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_SetPersistentFlag_NoneName_IsSafe::RunTest(const FString& Parameters)
{
    // Arrange
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 应可创建"), Sub);
    if (!Sub) { return false; }

    // Act + Assert — 不崩溃 [S-045]
    Sub->SetPersistentFlag(FName(), true);
    TestEqual(TEXT("FlagName=None 时 SetPersistentFlag 不写入 PersistentFlags"),
              Sub->GetPersistentFlags().Num(), 0);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 8: MergeSessionToPersistent — SessionFlags 合并入 PersistentFlags
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_MergeSessionToPersistent_MergesCorrectly,
    "ObserverProtocol.NarrativeSystem.FlagSystem_MergeSessionToPersistent_MergesCorrectly",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_MergeSessionToPersistent_MergesCorrectly::RunTest(const FString& Parameters)
{
    // Arrange
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 应可创建"), Sub);
    if (!Sub) { return false; }

    Sub->SetSessionFlag(FName("sess_flag_a"), true);
    Sub->SetSessionFlag(FName("sess_flag_b"), false);

    // Act
    Sub->MergeSessionToPersistent();

    // Assert — 两个 Session 标志应出现在 PersistentFlags [S-045]
    const TMap<FName, bool>& Persistent = Sub->GetPersistentFlags();
    TestEqual(TEXT("合并后 PersistentFlags 数量应为 2"), Persistent.Num(), 2);

    const bool* A = Persistent.Find(FName("sess_flag_a"));
    TestNotNull(TEXT("sess_flag_a 应在 PersistentFlags 中"), A);
    if (A) { TestTrue(TEXT("sess_flag_a 值应为 true"), *A); }

    const bool* B = Persistent.Find(FName("sess_flag_b"));
    TestNotNull(TEXT("sess_flag_b 应在 PersistentFlags 中"), B);
    if (B) { TestFalse(TEXT("sess_flag_b 值应为 false"), *B); }

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 9: MergeSessionToPersistent — 合并后 SessionFlags 被清空
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_MergeSessionToPersistent_ClearsSessionFlags,
    "ObserverProtocol.NarrativeSystem.FlagSystem_MergeSessionToPersistent_ClearsSessionFlags",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_MergeSessionToPersistent_ClearsSessionFlags::RunTest(const FString& Parameters)
{
    // Arrange
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 应可创建"), Sub);
    if (!Sub) { return false; }

    Sub->SetSessionFlag(FName("tmp_flag"), true);

    // Act
    Sub->MergeSessionToPersistent();

    // Assert — 合并后 SessionFlags 应被清空 [S-045]
    TestEqual(
        TEXT("MergeSessionToPersistent() 后 SessionFlags 应为空 [S-045]"),
        Sub->GetSessionFlags().Num(), 0);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 10: MergeSessionToPersistent — Session 值覆盖 Persistent 同名键
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_MergeSessionToPersistent_SessionOverridesPersistent,
    "ObserverProtocol.NarrativeSystem.FlagSystem_MergeSessionToPersistent_SessionOverridesPersistent",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_MergeSessionToPersistent_SessionOverridesPersistent::RunTest(
    const FString& Parameters)
{
    // Arrange — 同名标志：Persistent=true，Session=false（Session 应覆盖）
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 应可创建"), Sub);
    if (!Sub) { return false; }

    Sub->SetPersistentFlag(FName("shared_flag"), true);   // Persistent = true
    Sub->SetSessionFlag(FName("shared_flag"), false);      // Session = false (覆盖)

    // Act
    Sub->MergeSessionToPersistent();

    // Assert — Session 值应覆盖 Persistent 同名键 [S-045]
    const TMap<FName, bool>& Persistent = Sub->GetPersistentFlags();
    const bool* SharedVal = Persistent.Find(FName("shared_flag"));
    TestNotNull(TEXT("合并后 shared_flag 应存在于 PersistentFlags"), SharedVal);
    if (SharedVal)
    {
        TestFalse(
            TEXT("Session 值(false) 应覆盖 Persistent 值(true) [S-045]"),
            *SharedVal);
    }

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 11: MergeSessionToPersistent — SessionFlags 为空时安全
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_MergeSessionToPersistent_EmptySession_IsSafe,
    "ObserverProtocol.NarrativeSystem.FlagSystem_MergeSessionToPersistent_EmptySession_IsSafe",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_MergeSessionToPersistent_EmptySession_IsSafe::RunTest(const FString& Parameters)
{
    // Arrange
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 应可创建"), Sub);
    if (!Sub) { return false; }

    Sub->SetPersistentFlag(FName("existing_flag"), true);

    // Act — SessionFlags 为空，应安全执行
    Sub->MergeSessionToPersistent();

    // Assert — PersistentFlags 不受影响 [S-045]
    TestEqual(TEXT("空 SessionFlags 合并后 PersistentFlags 数量不变"),
              Sub->GetPersistentFlags().Num(), 1);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 12: GetFlag — SessionFlags 优先于 PersistentFlags
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_GetFlag_SessionTakesPriorityOverPersistent,
    "ObserverProtocol.NarrativeSystem.FlagSystem_GetFlag_SessionTakesPriorityOverPersistent",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_GetFlag_SessionTakesPriorityOverPersistent::RunTest(const FString& Parameters)
{
    // Arrange — 同名标志：Persistent=false，Session=true
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 应可创建"), Sub);
    if (!Sub) { return false; }

    Sub->SetPersistentFlag(FName("prio_flag"), false);
    Sub->SetSessionFlag(FName("prio_flag"), true);

    // Assert — GetFlag 应返回 Session 值（true），而非 Persistent 值（false）[S-045]
    TestTrue(
        TEXT("GetFlag 应返回 SessionFlag 值（优先级高于 PersistentFlag）[S-045]"),
        Sub->GetFlag(FName("prio_flag")));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 13: GetFlag — SessionFlags 不存在时查 PersistentFlags
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_GetFlag_FallsBackToPersistent,
    "ObserverProtocol.NarrativeSystem.FlagSystem_GetFlag_FallsBackToPersistent",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_GetFlag_FallsBackToPersistent::RunTest(const FString& Parameters)
{
    // Arrange — 仅在 PersistentFlags 中存在
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 应可创建"), Sub);
    if (!Sub) { return false; }

    Sub->SetPersistentFlag(FName("persist_only_flag"), true);

    // Assert — SessionFlags 无此标志，应回退查 PersistentFlags [S-045]
    TestTrue(
        TEXT("SessionFlags 无此标志时 GetFlag 应回退查 PersistentFlags [S-045]"),
        Sub->GetFlag(FName("persist_only_flag")));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 14: GetFlag — 两层均不存在返回 false
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_GetFlag_NotFound_ReturnsFalse,
    "ObserverProtocol.NarrativeSystem.FlagSystem_GetFlag_NotFound_ReturnsFalse",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_GetFlag_NotFound_ReturnsFalse::RunTest(const FString& Parameters)
{
    // Arrange
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 应可创建"), Sub);
    if (!Sub) { return false; }

    // Assert — 两层均无此标志，应返回 false [S-045]
    TestFalse(
        TEXT("两层均不存在的标志 GetFlag 应返回 false [S-045]"),
        Sub->GetFlag(FName("nonexistent_flag_xyz")));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 15: GetFlag — 两层均存在时 Session 值覆盖 Persistent 值
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_GetFlag_BothExist_SessionWins,
    "ObserverProtocol.NarrativeSystem.FlagSystem_GetFlag_BothExist_SessionWins",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_GetFlag_BothExist_SessionWins::RunTest(const FString& Parameters)
{
    // Arrange — Session=false 覆盖 Persistent=true
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    TestNotNull(TEXT("UNarrativeSubsystem 应可创建"), Sub);
    if (!Sub) { return false; }

    Sub->SetPersistentFlag(FName("override_flag"), true);
    Sub->SetSessionFlag(FName("override_flag"), false);

    // Assert [S-045]
    TestFalse(
        TEXT("两层均存在时 GetFlag 返回 Session 值(false)，而非 Persistent 值(true) [S-045]"),
        Sub->GetFlag(FName("override_flag")));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 16: CheckPrerequisites — 空数组返回 true
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_CheckPrerequisites_EmptyArray_ReturnsTrue,
    "ObserverProtocol.NarrativeSystem.FlagSystem_CheckPrerequisites_EmptyArray_ReturnsTrue",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_CheckPrerequisites_EmptyArray_ReturnsTrue::RunTest(const FString& Parameters)
{
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    if (!Sub) { return false; }

    // 空数组 = 无前置条件，无条件通过 [S-045]
    TestTrue(
        TEXT("CheckPrerequisites([]) 应返回 true（无前置条件）[S-045]"),
        Sub->CheckPrerequisites(TArray<FString>{}));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 17: CheckPrerequisites — 单元素 FLAG=true → true
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_CheckPrerequisites_SingleTrueFlag_ReturnsTrue,
    "ObserverProtocol.NarrativeSystem.FlagSystem_CheckPrerequisites_SingleTrueFlag_ReturnsTrue",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_CheckPrerequisites_SingleTrueFlag_ReturnsTrue::RunTest(const FString& Parameters)
{
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    if (!Sub) { return false; }

    Sub->SetSessionFlag(FName("flag_a"), true);

    TestTrue(
        TEXT("CheckPrerequisites(['flag_a']) 且 flag_a=true 应返回 true [S-045]"),
        Sub->CheckPrerequisites(TArray<FString>{ TEXT("flag_a") }));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 18: CheckPrerequisites — 单元素 FLAG=false → false
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_CheckPrerequisites_SingleFalseFlag_ReturnsFalse,
    "ObserverProtocol.NarrativeSystem.FlagSystem_CheckPrerequisites_SingleFalseFlag_ReturnsFalse",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_CheckPrerequisites_SingleFalseFlag_ReturnsFalse::RunTest(
    const FString& Parameters)
{
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    if (!Sub) { return false; }

    Sub->SetSessionFlag(FName("flag_b"), false);

    TestFalse(
        TEXT("CheckPrerequisites(['flag_b']) 且 flag_b=false 应返回 false [S-045]"),
        Sub->CheckPrerequisites(TArray<FString>{ TEXT("flag_b") }));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 19: CheckPrerequisites — AND 语义：两者均 true → true
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_CheckPrerequisites_AND_BothTrue_ReturnsTrue,
    "ObserverProtocol.NarrativeSystem.FlagSystem_CheckPrerequisites_AND_BothTrue_ReturnsTrue",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_CheckPrerequisites_AND_BothTrue_ReturnsTrue::RunTest(const FString& Parameters)
{
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    if (!Sub) { return false; }

    Sub->SetSessionFlag(FName("flag_x"), true);
    Sub->SetSessionFlag(FName("flag_y"), true);

    TestTrue(
        TEXT("CheckPrerequisites(['flag_x','flag_y']) 两者均 true 应返回 true（AND）[S-045]"),
        Sub->CheckPrerequisites(TArray<FString>{ TEXT("flag_x"), TEXT("flag_y") }));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 20: CheckPrerequisites — AND 语义：一者 false → false
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_CheckPrerequisites_AND_OneFalse_ReturnsFalse,
    "ObserverProtocol.NarrativeSystem.FlagSystem_CheckPrerequisites_AND_OneFalse_ReturnsFalse",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_CheckPrerequisites_AND_OneFalse_ReturnsFalse::RunTest(const FString& Parameters)
{
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    if (!Sub) { return false; }

    Sub->SetSessionFlag(FName("flag_p"), true);
    Sub->SetSessionFlag(FName("flag_q"), false); // q = false

    TestFalse(
        TEXT("CheckPrerequisites(['flag_p','flag_q']) flag_q=false 应返回 false（AND）[S-045]"),
        Sub->CheckPrerequisites(TArray<FString>{ TEXT("flag_p"), TEXT("flag_q") }));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 21: CheckPrerequisites — OR 语义：任一为 true → true
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_CheckPrerequisites_OR_OneTrue_ReturnsTrue,
    "ObserverProtocol.NarrativeSystem.FlagSystem_CheckPrerequisites_OR_OneTrue_ReturnsTrue",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_CheckPrerequisites_OR_OneTrue_ReturnsTrue::RunTest(const FString& Parameters)
{
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    if (!Sub) { return false; }

    Sub->SetSessionFlag(FName("flag_or_a"), false); // false
    Sub->SetSessionFlag(FName("flag_or_b"), true);  // true

    TestTrue(
        TEXT("CheckPrerequisites(['flag_or_a|flag_or_b']) flag_or_b=true 应返回 true（OR）[S-045]"),
        Sub->CheckPrerequisites(TArray<FString>{ TEXT("flag_or_a|flag_or_b") }));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 22: CheckPrerequisites — OR 语义：两者均 false → false
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_CheckPrerequisites_OR_AllFalse_ReturnsFalse,
    "ObserverProtocol.NarrativeSystem.FlagSystem_CheckPrerequisites_OR_AllFalse_ReturnsFalse",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_CheckPrerequisites_OR_AllFalse_ReturnsFalse::RunTest(const FString& Parameters)
{
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    if (!Sub) { return false; }

    // flag_or_x 和 flag_or_y 均不存在，视为 false
    TestFalse(
        TEXT("CheckPrerequisites(['flag_or_x|flag_or_y']) 两者均不存在(false) 应返回 false（OR）[S-045]"),
        Sub->CheckPrerequisites(TArray<FString>{ TEXT("flag_or_x|flag_or_y") }));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 23: CheckPrerequisites — NOT：FLAG=false → true（取反）
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_CheckPrerequisites_NOT_FlagFalse_ReturnsTrue,
    "ObserverProtocol.NarrativeSystem.FlagSystem_CheckPrerequisites_NOT_FlagFalse_ReturnsTrue",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_CheckPrerequisites_NOT_FlagFalse_ReturnsTrue::RunTest(const FString& Parameters)
{
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    if (!Sub) { return false; }

    Sub->SetSessionFlag(FName("flag_betrayed"), false);

    // NOT(false) = true [S-045]
    TestTrue(
        TEXT("CheckPrerequisites(['!flag_betrayed']) flag_betrayed=false 应返回 true（NOT）[S-045]"),
        Sub->CheckPrerequisites(TArray<FString>{ TEXT("!flag_betrayed") }));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 24: CheckPrerequisites — NOT：FLAG=true → false（取反）
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_CheckPrerequisites_NOT_FlagTrue_ReturnsFalse,
    "ObserverProtocol.NarrativeSystem.FlagSystem_CheckPrerequisites_NOT_FlagTrue_ReturnsFalse",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_CheckPrerequisites_NOT_FlagTrue_ReturnsFalse::RunTest(const FString& Parameters)
{
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    if (!Sub) { return false; }

    Sub->SetSessionFlag(FName("flag_enemy_alerted"), true);

    // NOT(true) = false [S-045]
    TestFalse(
        TEXT("CheckPrerequisites(['!flag_enemy_alerted']) flag_enemy_alerted=true 应返回 false（NOT）[S-045]"),
        Sub->CheckPrerequisites(TArray<FString>{ TEXT("!flag_enemy_alerted") }));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 25: CheckPrerequisites — 组合：AND + NOT + OR
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_CheckPrerequisites_Combined_AND_NOT_OR,
    "ObserverProtocol.NarrativeSystem.FlagSystem_CheckPrerequisites_Combined_AND_NOT_OR",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_CheckPrerequisites_Combined_AND_NOT_OR::RunTest(const FString& Parameters)
{
    // Prerequisites = ["flag_contact_alive", "!flag_traitor", "flag_key_found|flag_door_unlocked"]
    // flag_contact_alive = true
    // flag_traitor = false → NOT(false) = true
    // flag_key_found = false, flag_door_unlocked = true → true OR false = true
    // 结果: true AND true AND true = true

    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    if (!Sub) { return false; }

    Sub->SetSessionFlag(FName("flag_contact_alive"), true);
    Sub->SetSessionFlag(FName("flag_traitor"), false);
    Sub->SetSessionFlag(FName("flag_key_found"), false);
    Sub->SetSessionFlag(FName("flag_door_unlocked"), true);

    const TArray<FString> Prereqs = {
        TEXT("flag_contact_alive"),
        TEXT("!flag_traitor"),
        TEXT("flag_key_found|flag_door_unlocked")
    };

    TestTrue(
        TEXT("AND+NOT+OR 组合：所有子项满足 → true [S-045]"),
        Sub->CheckPrerequisites(Prereqs));

    // 反例：将 flag_traitor 设为 true，NOT(true) = false → 整体 false
    Sub->SetSessionFlag(FName("flag_traitor"), true);
    TestFalse(
        TEXT("AND+NOT+OR 组合：flag_traitor=true 导致 !flag_traitor=false → 整体 false [S-045]"),
        Sub->CheckPrerequisites(Prereqs));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 26: CheckPrerequisites — "!" 后无标志名（格式错误）不崩溃，视为 false
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_CheckPrerequisites_BangAlone_IsSafe,
    "ObserverProtocol.NarrativeSystem.FlagSystem_CheckPrerequisites_BangAlone_IsSafe",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_CheckPrerequisites_BangAlone_IsSafe::RunTest(const FString& Parameters)
{
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    if (!Sub) { return false; }

    // "!" 单独出现，后无标志名 — 应不崩溃 [S-045]
    // NOT of nothing → false；false 导致整个表达式 false
    const bool Result = Sub->CheckPrerequisites(TArray<FString>{ TEXT("!") });
    TestFalse(
        TEXT("CheckPrerequisites(['!']) 格式错误 → 不崩溃，视为 false [S-045]"),
        Result);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 27: CheckPrerequisites — 空字符串子项跳过，不影响结果
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_CheckPrerequisites_EmptyStringItem_IsSkipped,
    "ObserverProtocol.NarrativeSystem.FlagSystem_CheckPrerequisites_EmptyStringItem_IsSkipped",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_CheckPrerequisites_EmptyStringItem_IsSkipped::RunTest(const FString& Parameters)
{
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    if (!Sub) { return false; }

    Sub->SetSessionFlag(FName("real_flag"), true);

    // 空字符串子项应被跳过，不影响有效子项的结果
    const TArray<FString> Prereqs = { TEXT(""), TEXT("real_flag"), TEXT("") };
    TestTrue(
        TEXT("CheckPrerequisites(['', 'real_flag', '']) 空子项跳过，real_flag=true → true [S-045]"),
        Sub->CheckPrerequisites(Prereqs));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 28: CheckPrerequisites — 查询优先级 Session > Persistent
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_CheckPrerequisites_SessionOverridesPersistentInQuery,
    "ObserverProtocol.NarrativeSystem.FlagSystem_CheckPrerequisites_SessionOverridesPersistentInQuery",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_CheckPrerequisites_SessionOverridesPersistentInQuery::RunTest(
    const FString& Parameters)
{
    // Persistent=true, Session=false → CheckPrerequisites 应用 Session 值 false → false
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    if (!Sub) { return false; }

    Sub->SetPersistentFlag(FName("query_flag"), true);
    Sub->SetSessionFlag(FName("query_flag"), false);

    TestFalse(
        TEXT("CheckPrerequisites(['query_flag']) Session=false 优先，应返回 false [S-045]"),
        Sub->CheckPrerequisites(TArray<FString>{ TEXT("query_flag") }));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 29: CommitSeenNode — 节点写入后 IsNodeSeen 返回 true
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_CommitSeenNode_IsNodeSeen_ReturnsTrue,
    "ObserverProtocol.NarrativeSystem.FlagSystem_CommitSeenNode_IsNodeSeen_ReturnsTrue",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_CommitSeenNode_IsNodeSeen_ReturnsTrue::RunTest(const FString& Parameters)
{
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    if (!Sub) { return false; }

    // Act
    Sub->CommitSeenNode(FName("ch1_intro_001"));
    Sub->CommitSeenNode(FName("ch1_choice_spy"));

    // Assert [S-045]
    TestTrue(
        TEXT("CommitSeenNode 后 IsNodeSeen('ch1_intro_001') 应返回 true [S-045]"),
        Sub->IsNodeSeen(FName("ch1_intro_001")));
    TestTrue(
        TEXT("CommitSeenNode 后 IsNodeSeen('ch1_choice_spy') 应返回 true [S-045]"),
        Sub->IsNodeSeen(FName("ch1_choice_spy")));
    TestEqual(
        TEXT("CommitSeenNode 两次后 SeenNodeIDs.Num() 应为 2"),
        Sub->GetSeenNodeIDs().Num(), 2);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 30: CommitSeenNode — 幂等性：重复提交不增加 Num
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_CommitSeenNode_Idempotent,
    "ObserverProtocol.NarrativeSystem.FlagSystem_CommitSeenNode_Idempotent",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_CommitSeenNode_Idempotent::RunTest(const FString& Parameters)
{
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    if (!Sub) { return false; }

    Sub->CommitSeenNode(FName("node_alpha"));
    Sub->CommitSeenNode(FName("node_alpha")); // 重复提交
    Sub->CommitSeenNode(FName("node_alpha")); // 再次重复

    // Assert — 幂等性：重复提交不增加 SeenNodeIDs 数量 [S-045]
    TestEqual(
        TEXT("CommitSeenNode 同节点重复提交后 SeenNodeIDs.Num() 应为 1（幂等）[S-045]"),
        Sub->GetSeenNodeIDs().Num(), 1);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 31: CommitSeenNode — NodeID 为 None 不崩溃，不写入
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_CommitSeenNode_NoneName_IsSafe,
    "ObserverProtocol.NarrativeSystem.FlagSystem_CommitSeenNode_NoneName_IsSafe",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_CommitSeenNode_NoneName_IsSafe::RunTest(const FString& Parameters)
{
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    if (!Sub) { return false; }

    // Act — NAME_None 应被忽略 [S-045]
    Sub->CommitSeenNode(FName());

    TestEqual(TEXT("CommitSeenNode(None) 不写入 SeenNodeIDs"),
              Sub->GetSeenNodeIDs().Num(), 0);

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 32: IsNodeSeen — 未提交节点返回 false
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_IsNodeSeen_NeverCommitted_ReturnsFalse,
    "ObserverProtocol.NarrativeSystem.FlagSystem_IsNodeSeen_NeverCommitted_ReturnsFalse",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_IsNodeSeen_NeverCommitted_ReturnsFalse::RunTest(const FString& Parameters)
{
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    if (!Sub) { return false; }

    TestFalse(
        TEXT("从未 CommitSeenNode 的节点 IsNodeSeen 应返回 false [S-045]"),
        Sub->IsNodeSeen(FName("unseen_node_999")));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 33: ClearSessionFlags 不影响 SeenNodeIDs（重复确认，独立测试）
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_SeenNodeIDs_IndependentFromSessionFlags,
    "ObserverProtocol.NarrativeSystem.FlagSystem_SeenNodeIDs_IndependentFromSessionFlags",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_SeenNodeIDs_IndependentFromSessionFlags::RunTest(const FString& Parameters)
{
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    if (!Sub) { return false; }

    Sub->CommitSeenNode(FName("persistent_node_a"));
    Sub->CommitSeenNode(FName("persistent_node_b"));
    Sub->SetSessionFlag(FName("temp_flag_1"), true);

    Sub->ClearSessionFlags();

    // SeenNodeIDs 完全不受 ClearSessionFlags 影响 [S-045 §5.1]
    TestEqual(TEXT("ClearSessionFlags 后 SeenNodeIDs 数量不变"),
              Sub->GetSeenNodeIDs().Num(), 2);
    TestTrue(TEXT("ClearSessionFlags 后 persistent_node_a 仍可见"),
             Sub->IsNodeSeen(FName("persistent_node_a")));
    TestTrue(TEXT("ClearSessionFlags 后 persistent_node_b 仍可见"),
             Sub->IsNodeSeen(FName("persistent_node_b")));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 34: MergeSessionToPersistent 不影响 SeenNodeIDs
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_MergeSessionToPersistent_DoesNotAffectSeenNodeIDs,
    "ObserverProtocol.NarrativeSystem.FlagSystem_MergeSessionToPersistent_DoesNotAffectSeenNodeIDs",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_MergeSessionToPersistent_DoesNotAffectSeenNodeIDs::RunTest(
    const FString& Parameters)
{
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    if (!Sub) { return false; }

    Sub->CommitSeenNode(FName("seen_node_xyz"));
    Sub->SetSessionFlag(FName("some_flag"), true);

    Sub->MergeSessionToPersistent();

    // SeenNodeIDs 不受 Merge 影响 [S-045 §5.1]
    TestEqual(TEXT("MergeSessionToPersistent 后 SeenNodeIDs 数量不变"),
              Sub->GetSeenNodeIDs().Num(), 1);
    TestTrue(TEXT("MergeSessionToPersistent 后 seen_node_xyz 仍可见"),
             Sub->IsNodeSeen(FName("seen_node_xyz")));

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Test 35: CommitSeenNode 与 PostInit SeenNodeIDs 数据共存
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FFlagSystem_CommitSeenNode_CoexistsWithPostInitData,
    "ObserverProtocol.NarrativeSystem.FlagSystem_CommitSeenNode_CoexistsWithPostInitData",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FFlagSystem_CommitSeenNode_CoexistsWithPostInitData::RunTest(const FString& Parameters)
{
    // Arrange — 通过 PostInit 恢复两个历史节点
    UNarrativeSubsystem* Sub = NewObject<UNarrativeSubsystem>();
    if (!Sub) { return false; }

    FNarrativeSaveData SaveData;
    SaveData.SeenNodeIDs.Add(FName("history_node_1"));
    SaveData.SeenNodeIDs.Add(FName("history_node_2"));
    Sub->PostInit(SaveData);

    // Act — 运行时新提交一个节点
    Sub->CommitSeenNode(FName("new_runtime_node"));

    // Assert — 历史节点 + 新节点共存 [S-045 §5.1 + S11 CommitSeenNode]
    TestEqual(TEXT("PostInit 2个节点 + CommitSeenNode 1个 = 共 3个"),
              Sub->GetSeenNodeIDs().Num(), 3);
    TestTrue(TEXT("history_node_1 应存在"),
             Sub->IsNodeSeen(FName("history_node_1")));
    TestTrue(TEXT("history_node_2 应存在"),
             Sub->IsNodeSeen(FName("history_node_2")));
    TestTrue(TEXT("new_runtime_node 应存在"),
             Sub->IsNodeSeen(FName("new_runtime_node")));

    return true;
}
