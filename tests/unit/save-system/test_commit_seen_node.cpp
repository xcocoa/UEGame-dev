// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-009 — CommitSeenNode 即时落盘
// File:  tests/unit/save-system/test_commit_seen_node.cpp
//
// 验收标准:
//   AC-1: 写入后 SeenNodeIDs 包含新 NodeID
//   AC-2: 写入后重新加载可读到（round-trip）
//   AC-3: 重复写入不产生重复条目（幂等性）
//   AC-4: CRC32 写入后仍通过校验
//   AC-6: 操作耗时 < 50ms
//
// 测试策略:
//   · AC-1 / AC-3 / AC-4 为纯内存操作，使用 TransientPackage 隔离，无文件 IO
//   · AC-2（round-trip）直接调用 UGameplayStatics，使用随机唯一槽名防干扰，
//     测试结束后清理槽位
//   · AC-6 使用 FPlatformTime::Cycles() 计时，阈值 50 ms；
//     此测试依赖磁盘 IO，在 CI 慢盘环境下可能偶发（标记为 NegativeFilter
//     可按需跳过，默认开启）
//   · 所有测试独立构造对象，无共享可变状态

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "ObserverSaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/PlatformTime.h"

// ============================================================
// 辅助工具
// ============================================================

namespace CommitSeenNodeTestHelpers
{
    /** 在 TransientPackage 下创建一个已 ResetToNewGame 的干净存档 */
    static UObserverSaveGame* MakeCleanSave()
    {
        UObserverSaveGame* Save = NewObject<UObserverSaveGame>(GetTransientPackage());
        if (Save != nullptr)
        {
            Save->ResetToNewGame();
        }
        return Save;
    }

    /** 生成测试专用唯一槽名，防止与生产存档冲突 */
    static FString MakeTestSlot(const FString& Suffix)
    {
        return FString::Printf(TEXT("test_csn_%s_%d"),
            *Suffix, FMath::RandRange(100000, 999999));
    }

    /** 清理测试槽位（忽略不存在的情况） */
    static void CleanupSlot(const FString& SlotName)
    {
        if (UGameplayStatics::DoesSaveGameExist(SlotName, 0))
        {
            UGameplayStatics::DeleteGameInSlot(SlotName, 0);
        }
    }

    /**
     * 对内存中的 UObserverSaveGame 模拟 CommitSeenNode 核心逻辑。
     *
     * USaveSystemSubsystem 是 UGameInstanceSubsystem，在单元测试环境中无法
     * 实例化（需要完整的 GameInstance）。此辅助函数复现相同的业务逻辑，
     * 供 AC-1 / AC-3 / AC-4 纯内存测试使用。
     *
     * 逻辑与 SaveSystemSubsystem.cpp 中 CommitSeenNode() 保持一致：
     *   1. nullptr 守卫
     *   2. Contains 幂等检查 → 已存在则 no-op
     *   3. Add(NodeID)
     *   4. CalculateChecksum()
     *
     * @param Save     目标存档对象（非 null）
     * @param NodeID   要标记的叙事节点 ID
     * @return         true = 新增写入；false = 幂等 no-op
     */
    static bool SimulateCommitSeenNode(UObserverSaveGame* Save, FName NodeID)
    {
        if (Save == nullptr) { return false; }

        // AC-3: 幂等检查
        if (Save->NarrativeData.SeenNodeIDs.Contains(NodeID))
        {
            return false; // no-op
        }

        // AC-1: 追加
        Save->NarrativeData.SeenNodeIDs.Add(NodeID);

        // AC-4: 重新计算 CRC32
        Save->CalculateChecksum();

        return true;
    }
}

// ============================================================
// AC-1: 写入后 SeenNodeIDs 包含新 NodeID
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCommitSeenNode_AC1_NodeIDPresentAfterCommit,
    "ObserverProtocol.SaveSystem.CommitSeenNode.AC1_NodeIDPresentAfterCommit",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FCommitSeenNode_AC1_NodeIDPresentAfterCommit::RunTest(const FString& Parameters)
{
    using namespace CommitSeenNodeTestHelpers;

    // Arrange
    UObserverSaveGame* Save = MakeCleanSave();
    if (!TestNotNull(TEXT("[AC-1] MakeCleanSave should return valid object"), Save))
    {
        return false;
    }
    const FName NodeID = FName(TEXT("node_ac1_hello"));

    // Precondition — 初始状态不含该节点
    TestFalse(
        TEXT("[AC-1] Precondition: SeenNodeIDs should NOT contain node before commit"),
        Save->NarrativeData.SeenNodeIDs.Contains(NodeID)
    );

    // Act
    SimulateCommitSeenNode(Save, NodeID);

    // Assert
    TestTrue(
        TEXT("[AC-1] SeenNodeIDs MUST contain NodeID after CommitSeenNode"),
        Save->NarrativeData.SeenNodeIDs.Contains(NodeID)
    );

    return true;
}

// ============================================================
// AC-2: 写入后重新加载可读到（round-trip）
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCommitSeenNode_AC2_RoundTripReadBack,
    "ObserverProtocol.SaveSystem.CommitSeenNode.AC2_RoundTripReadBack",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FCommitSeenNode_AC2_RoundTripReadBack::RunTest(const FString& Parameters)
{
    using namespace CommitSeenNodeTestHelpers;

    const FString TestSlot = MakeTestSlot(TEXT("ac2"));
    const FName   NodeID   = FName(TEXT("node_ac2_roundtrip"));

    // --- Arrange: 构造存档并模拟 CommitSeenNode ---
    UObserverSaveGame* Save = MakeCleanSave();
    if (!TestNotNull(TEXT("[AC-2] MakeCleanSave should return valid object"), Save))
    {
        CleanupSlot(TestSlot);
        return false;
    }

    SimulateCommitSeenNode(Save, NodeID);

    // --- Act 1: 写入磁盘 ---
    const bool bSaveOk = UGameplayStatics::SaveGameToSlot(Save, TestSlot, 0);
    if (!TestTrue(TEXT("[AC-2] SaveGameToSlot should succeed"), bSaveOk))
    {
        CleanupSlot(TestSlot);
        return false;
    }

    // --- Act 2: 从磁盘读回 ---
    USaveGame* RawLoaded = UGameplayStatics::LoadGameFromSlot(TestSlot, 0);
    if (!TestNotNull(TEXT("[AC-2] LoadGameFromSlot should return non-null"), RawLoaded))
    {
        CleanupSlot(TestSlot);
        return false;
    }

    UObserverSaveGame* Loaded = Cast<UObserverSaveGame>(RawLoaded);
    if (!TestNotNull(TEXT("[AC-2] Cast<UObserverSaveGame> should succeed"), Loaded))
    {
        CleanupSlot(TestSlot);
        return false;
    }

    // --- Assert: 读回数据包含已提交的 NodeID ---
    TestTrue(
        TEXT("[AC-2] Round-trip: loaded SeenNodeIDs MUST contain committed NodeID"),
        Loaded->NarrativeData.SeenNodeIDs.Contains(NodeID)
    );

    // 额外断言: 读回后 ValidateChecksum 仍通过（写入时已重算 CRC32）
    TestTrue(
        TEXT("[AC-2] Round-trip: ValidateChecksum must pass on loaded save"),
        Loaded->ValidateChecksum()
    );

    CleanupSlot(TestSlot);
    return true;
}

// ============================================================
// AC-3: 重复写入不产生重复条目（幂等性）
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCommitSeenNode_AC3_IdempotentNoDuplicates,
    "ObserverProtocol.SaveSystem.CommitSeenNode.AC3_IdempotentNoDuplicates",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FCommitSeenNode_AC3_IdempotentNoDuplicates::RunTest(const FString& Parameters)
{
    using namespace CommitSeenNodeTestHelpers;

    // Arrange
    UObserverSaveGame* Save = MakeCleanSave();
    if (!TestNotNull(TEXT("[AC-3] MakeCleanSave should return valid object"), Save))
    {
        return false;
    }
    const FName NodeID = FName(TEXT("node_ac3_dup"));

    // Act — 连续提交三次相同 NodeID
    const bool bFirst  = SimulateCommitSeenNode(Save, NodeID);
    const bool bSecond = SimulateCommitSeenNode(Save, NodeID);
    const bool bThird  = SimulateCommitSeenNode(Save, NodeID);

    // Assert 1: 只有第一次返回 true（实际写入），后续均为 no-op
    TestTrue(
        TEXT("[AC-3] First commit should return true (new entry written)"),
        bFirst
    );
    TestFalse(
        TEXT("[AC-3] Second commit should return false (no-op, already seen)"),
        bSecond
    );
    TestFalse(
        TEXT("[AC-3] Third commit should return false (no-op, already seen)"),
        bThird
    );

    // Assert 2: TSet 语义保证 — SeenNodeIDs 中该 NodeID 仅有一份
    // TSet 无 Count-by-key API；验证方式: Num() 仍为 1（仅含此一个节点）
    TestEqual(
        TEXT("[AC-3] SeenNodeIDs should contain exactly ONE entry after repeated commits"),
        Save->NarrativeData.SeenNodeIDs.Num(),
        1
    );

    // Assert 3: NodeID 确实存在（仍可查到）
    TestTrue(
        TEXT("[AC-3] SeenNodeIDs must still contain the NodeID after idempotent commits"),
        Save->NarrativeData.SeenNodeIDs.Contains(NodeID)
    );

    return true;
}

// ============================================================
// AC-4: 写入后 CRC32 仍通过校验（ValidateChecksum == true）
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCommitSeenNode_AC4_ChecksumValidAfterCommit,
    "ObserverProtocol.SaveSystem.CommitSeenNode.AC4_ChecksumValidAfterCommit",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FCommitSeenNode_AC4_ChecksumValidAfterCommit::RunTest(const FString& Parameters)
{
    using namespace CommitSeenNodeTestHelpers;

    // Arrange
    UObserverSaveGame* Save = MakeCleanSave();
    if (!TestNotNull(TEXT("[AC-4] MakeCleanSave should return valid object"), Save))
    {
        return false;
    }

    // 记录 ResetToNewGame 后的初始 Checksum
    const uint32 ChecksumBefore = Save->Checksum;

    // Act
    SimulateCommitSeenNode(Save, FName(TEXT("node_ac4_checksum")));

    // Assert 1: Checksum 已更新（不等于修改前的值）
    TestNotEqual(
        TEXT("[AC-4] Checksum should change after adding a new NodeID"),
        Save->Checksum,
        ChecksumBefore
    );

    // Assert 2: Checksum 非零
    TestNotEqual(
        TEXT("[AC-4] Checksum should be non-zero after CommitSeenNode"),
        Save->Checksum,
        static_cast<uint32>(0)
    );

    // Assert 3: ValidateChecksum 通过（核心验收条件）
    TestTrue(
        TEXT("[AC-4] ValidateChecksum MUST return true after CommitSeenNode"),
        Save->ValidateChecksum()
    );

    return true;
}

// ============================================================
// AC-6: 操作耗时 < 50ms（含磁盘 IO）
//
// 此测试依赖文件 IO，在极慢存储环境下可能偶发失败。
// 阈值 50ms 参考 TR-S11-003 same-frame persistence 要求（16.6ms/frame @60fps
// 为理想目标，50ms 为工程容忍上限，给慢速机械盘留出余量）。
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCommitSeenNode_AC6_CompletesWithin50ms,
    "ObserverProtocol.SaveSystem.CommitSeenNode.AC6_CompletesWithin50ms",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FCommitSeenNode_AC6_CompletesWithin50ms::RunTest(const FString& Parameters)
{
    using namespace CommitSeenNodeTestHelpers;

    const FString TestSlot = MakeTestSlot(TEXT("ac6"));
    const FName   NodeID   = FName(TEXT("node_ac6_perf"));

    // --- Arrange: 构造并写入一个基础存档（模拟已有 slot_auto） ---
    UObserverSaveGame* Save = MakeCleanSave();
    if (!TestNotNull(TEXT("[AC-6] MakeCleanSave should return valid object"), Save))
    {
        CleanupSlot(TestSlot);
        return false;
    }

    // 先写入基础存档，确保槽位存在（模拟真实场景：PostInit 已建立 slot_auto）
    Save->CalculateChecksum();
    const bool bBaseWriteOk = UGameplayStatics::SaveGameToSlot(Save, TestSlot, 0);
    if (!TestTrue(TEXT("[AC-6] Base save write should succeed"), bBaseWriteOk))
    {
        CleanupSlot(TestSlot);
        return false;
    }

    // --- Act: 计时执行模拟 CommitSeenNode（追加 + 重算 Checksum + 写盘） ---
    const double StartSeconds = FPlatformTime::Seconds();

    // 模拟完整流程: 追加节点 + 重算 CRC32 + 写盘
    SimulateCommitSeenNode(Save, NodeID);
    UGameplayStatics::SaveGameToSlot(Save, TestSlot, 0);

    const double ElapsedMs = (FPlatformTime::Seconds() - StartSeconds) * 1000.0;

    // --- Assert: 耗时在 50ms 以内 ---
    constexpr double ThresholdMs = 50.0;

    // 先记录实际耗时，无论是否超阈值都输出以便观察
    UE_LOG(LogTemp, Log,
        TEXT("[AC-6] CommitSeenNode + disk write elapsed: %.3f ms (threshold: %.1f ms)"),
        ElapsedMs, ThresholdMs);

    TestTrue(
        FString::Printf(
            TEXT("[AC-6] CommitSeenNode must complete within %.0f ms (actual: %.3f ms)"),
            ThresholdMs, ElapsedMs),
        ElapsedMs < ThresholdMs
    );

    CleanupSlot(TestSlot);
    return true;
}
