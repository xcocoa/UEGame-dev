// test_version_migration.cpp
// Story: S-007 — UObserverSaveGame 完整数据结构和 CRC32 校验
// AC-6: 低版本存档迁移成功（SaveVersion < CURRENT_SAVE_VERSION → true）
// AC-7: 高版本存档拒绝加载（SaveVersion > CURRENT_SAVE_VERSION → false）
//
// 测试策略:
//   · 纯内存操作，无文件 IO / 网络依赖
//   · 通过直接设置 SaveVersion 模拟不同版本的存档文件
//   · 验证迁移后 SaveVersion、Checksum 和数据字段均处于正确状态

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "ObserverSaveGame.h"
#include "SaveMigrator.h"

// ============================================================
// 辅助函数
// ============================================================

namespace SaveMigrationTestHelpers
{
    /** 创建一个指定版本的 SaveGame 模拟对象 */
    static UObserverSaveGame* MakeSaveGameAtVersion(int32 Version)
    {
        UObserverSaveGame* SaveGame = NewObject<UObserverSaveGame>(GetTransientPackage());
        if (SaveGame)
        {
            SaveGame->SaveVersion = Version;
            // 模拟旧版存档：Checksum 为 0（v1 时尚未实现校验）
            SaveGame->Checksum = 0;
        }
        return SaveGame;
    }
}

// ============================================================
// Test 1: v1 存档迁移至 CURRENT_SAVE_VERSION 成功
// AC-6: 低版本迁移成功
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSaveMigrator_V1Save_MigratesSuccessfully,
    "ObserverProtocol.SaveSystem.Migration.V1Save_MigratesSuccessfully",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSaveMigrator_V1Save_MigratesSuccessfully::RunTest(const FString& Parameters)
{
    // Arrange
    UObserverSaveGame* SaveGame =
        SaveMigrationTestHelpers::MakeSaveGameAtVersion(1);
    if (!TestNotNull(TEXT("SaveGame should be valid"), SaveGame)) { return false; }

    FSaveMigrator Migrator;

    // Act
    const bool bResult = Migrator.MigrateIfNeeded(SaveGame);

    // Assert — 迁移返回值为 true
    TestTrue(
        TEXT("[AC-6] MigrateIfNeeded should return true for v1 save"),
        bResult
    );

    // Assert — SaveVersion 已更新为当前版本
    TestEqual(
        TEXT("[AC-6] SaveVersion should equal CURRENT_SAVE_VERSION after migration"),
        SaveGame->SaveVersion,
        UObserverSaveGame::CURRENT_SAVE_VERSION
    );

    // Assert — 迁移后 Checksum 被重新计算（非零）
    TestNotEqual(
        TEXT("[AC-6] Checksum should be recalculated (non-zero) after migration"),
        SaveGame->Checksum,
        static_cast<uint32>(0)
    );

    // Assert — 迁移后 ValidateChecksum 通过
    TestTrue(
        TEXT("[AC-6] ValidateChecksum should pass after successful migration"),
        SaveGame->ValidateChecksum()
    );

    return true;
}

// ============================================================
// Test 2: 高版本存档被拒绝
// AC-7: SaveVersion > CURRENT_SAVE_VERSION → MigrateIfNeeded 返回 false
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSaveMigrator_FutureSave_IsRejected,
    "ObserverProtocol.SaveSystem.Migration.FutureSave_IsRejected",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSaveMigrator_FutureSave_IsRejected::RunTest(const FString& Parameters)
{
    // Arrange — 版本号超过当前代码所知的最大版本
    const int32 FutureVersion = UObserverSaveGame::CURRENT_SAVE_VERSION + 1;
    UObserverSaveGame* SaveGame =
        SaveMigrationTestHelpers::MakeSaveGameAtVersion(FutureVersion);
    if (!TestNotNull(TEXT("SaveGame should be valid"), SaveGame)) { return false; }

    FSaveMigrator Migrator;

    // Act
    const bool bResult = Migrator.MigrateIfNeeded(SaveGame);

    // Assert — 高版本拒绝加载
    TestFalse(
        TEXT("[AC-7] MigrateIfNeeded should return false for a future-version save"),
        bResult
    );

    // Assert — SaveVersion 未被修改（拒绝时不应变动数据）
    TestEqual(
        TEXT("[AC-7] SaveVersion should remain unchanged when rejected"),
        SaveGame->SaveVersion,
        FutureVersion
    );

    return true;
}

// ============================================================
// Test 3: 当前版本存档无需迁移，直接返回 true
// 边界情况：已是最新版本时不执行任何迁移步骤
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSaveMigrator_CurrentVersionSave_NoOpReturnsTrue,
    "ObserverProtocol.SaveSystem.Migration.CurrentVersionSave_NoOpReturnsTrue",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSaveMigrator_CurrentVersionSave_NoOpReturnsTrue::RunTest(const FString& Parameters)
{
    // Arrange
    UObserverSaveGame* SaveGame =
        SaveMigrationTestHelpers::MakeSaveGameAtVersion(
            UObserverSaveGame::CURRENT_SAVE_VERSION);
    if (!TestNotNull(TEXT("SaveGame should be valid"), SaveGame)) { return false; }

    // 先计算一个有效 Checksum，确认 no-op 时不会被重置
    SaveGame->CalculateChecksum();
    const uint32 OriginalChecksum = SaveGame->Checksum;

    FSaveMigrator Migrator;

    // Act
    const bool bResult = Migrator.MigrateIfNeeded(SaveGame);

    // Assert — 无需迁移，返回 true
    TestTrue(
        TEXT("MigrateIfNeeded should return true when save is already at current version"),
        bResult
    );

    // Assert — SaveVersion 未变
    TestEqual(
        TEXT("SaveVersion should remain at CURRENT_SAVE_VERSION"),
        SaveGame->SaveVersion,
        UObserverSaveGame::CURRENT_SAVE_VERSION
    );

    // Assert — Checksum 未被重算（no-op 路径不调用 CalculateChecksum）
    TestEqual(
        TEXT("Checksum should not be modified when no migration is needed"),
        SaveGame->Checksum,
        OriginalChecksum
    );

    return true;
}

// ============================================================
// Test 4: nullptr 入参安全处理
// MigrateIfNeeded 不应 crash，应返回 false 并记录日志
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSaveMigrator_NullSaveGame_ReturnsFalseSafely,
    "ObserverProtocol.SaveSystem.Migration.NullSaveGame_ReturnsFalseSafely",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSaveMigrator_NullSaveGame_ReturnsFalseSafely::RunTest(const FString& Parameters)
{
    // Arrange
    FSaveMigrator Migrator;

    // Act — 传入 nullptr，期望安全返回而非 crash
    const bool bResult = Migrator.MigrateIfNeeded(nullptr);

    // Assert
    TestFalse(
        TEXT("MigrateIfNeeded(nullptr) should return false without crashing"),
        bResult
    );

    return true;
}
