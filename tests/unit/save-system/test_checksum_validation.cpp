// test_checksum_validation.cpp
// Story: S-007 — UObserverSaveGame 完整数据结构和 CRC32 校验
// AC-4: CalculateChecksum 调用后 ValidateChecksum == true（幂等性）
// AC-5: 修改任意字段后 ValidateChecksum == false（完整性保护）
// AC-?: ResetToNewGame 后 SaveVersion == CURRENT_SAVE_VERSION 且校验通过
//
// 测试策略:
//   · 纯内存操作，无文件 IO / 网络依赖
//   · 使用 GetTransientPackage() 作为 Outer，保证测试隔离
//   · 每个 Test Case 独立构造对象，无共享可变状态

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "ObserverSaveGame.h"

// ============================================================
// 辅助函数
// ============================================================

namespace SaveChecksumTestHelpers
{
    /** 在 TransientPackage 下创建一个干净的 UObserverSaveGame 实例 */
    static UObserverSaveGame* MakeSaveGame()
    {
        return NewObject<UObserverSaveGame>(GetTransientPackage());
    }
}

// ============================================================
// Test 1: CalculateChecksum 后 ValidateChecksum == true
// AC-4: 幂等性 — 同一对象状态下连续调用结果一致，且每次计算后校验均通过
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSaveGame_Checksum_CalculateThenValidate_ReturnsTrue,
    "ObserverProtocol.SaveSystem.Checksum.CalculateThenValidate_ReturnsTrue",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSaveGame_Checksum_CalculateThenValidate_ReturnsTrue::RunTest(const FString& Parameters)
{
    // Arrange
    UObserverSaveGame* SaveGame = SaveChecksumTestHelpers::MakeSaveGame();
    if (!TestNotNull(TEXT("SaveGame should be valid"), SaveGame)) { return false; }

    // Act — 首次计算
    SaveGame->CalculateChecksum();

    // Assert — 计算后立即验证应通过
    TestTrue(
        TEXT("[AC-4] ValidateChecksum should return true immediately after CalculateChecksum"),
        SaveGame->ValidateChecksum()
    );

    // Act — 再次计算（验证幂等性：相同状态，结果一致）
    const uint32 FirstChecksum = SaveGame->Checksum;
    SaveGame->CalculateChecksum();
    const uint32 SecondChecksum = SaveGame->Checksum;

    // Assert — 幂等性
    TestEqual(
        TEXT("[AC-4] CalculateChecksum should produce the same value on repeated calls (idempotent)"),
        SecondChecksum,
        FirstChecksum
    );

    // Assert — 第二次计算后仍通过验证
    TestTrue(
        TEXT("[AC-4] ValidateChecksum should still return true after second CalculateChecksum"),
        SaveGame->ValidateChecksum()
    );

    return true;
}

// ============================================================
// Test 2: 修改 SaveVersion 字段后 ValidateChecksum == false
// AC-5: 完整性保护 — 任何字段篡改导致校验失败
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSaveGame_Checksum_AfterFieldMutation_ReturnsFalse,
    "ObserverProtocol.SaveSystem.Checksum.AfterFieldMutation_ReturnsFalse",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSaveGame_Checksum_AfterFieldMutation_ReturnsFalse::RunTest(const FString& Parameters)
{
    // Arrange
    UObserverSaveGame* SaveGame = SaveChecksumTestHelpers::MakeSaveGame();
    if (!TestNotNull(TEXT("SaveGame should be valid"), SaveGame)) { return false; }
    SaveGame->CalculateChecksum();

    // Precondition — 修改前校验通过
    if (!TestTrue(TEXT("Precondition: ValidateChecksum should pass before mutation"),
        SaveGame->ValidateChecksum()))
    {
        return false;
    }

    // Act — 直接修改 SaveVersion（绕过 API，模拟存档损坏或篡改）
    SaveGame->SaveVersion += 99;

    // Assert — 修改后校验应失败
    TestFalse(
        TEXT("[AC-5] ValidateChecksum should return false after SaveVersion is mutated"),
        SaveGame->ValidateChecksum()
    );

    return true;
}

// ============================================================
// Test 3: 修改 bRunInProgress 字段后 ValidateChecksum == false
// AC-5: 完整性保护覆盖 bool 字段
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSaveGame_Checksum_AfterBoolMutation_ReturnsFalse,
    "ObserverProtocol.SaveSystem.Checksum.AfterBoolMutation_ReturnsFalse",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSaveGame_Checksum_AfterBoolMutation_ReturnsFalse::RunTest(const FString& Parameters)
{
    // Arrange
    UObserverSaveGame* SaveGame = SaveChecksumTestHelpers::MakeSaveGame();
    if (!TestNotNull(TEXT("SaveGame should be valid"), SaveGame)) { return false; }
    SaveGame->CalculateChecksum();

    // Precondition
    if (!TestTrue(TEXT("Precondition: ValidateChecksum should pass before mutation"),
        SaveGame->ValidateChecksum()))
    {
        return false;
    }

    // Act — 翻转 bRunInProgress
    SaveGame->bRunInProgress = !SaveGame->bRunInProgress;

    // Assert
    TestFalse(
        TEXT("[AC-5] ValidateChecksum should return false after bRunInProgress is toggled"),
        SaveGame->ValidateChecksum()
    );

    return true;
}

// ============================================================
// Test 4: ValidateChecksum 不修改存储的 Checksum 值
// 确保验证操作本身不产生副作用
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSaveGame_Checksum_ValidateIsNonMutating,
    "ObserverProtocol.SaveSystem.Checksum.ValidateIsNonMutating",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSaveGame_Checksum_ValidateIsNonMutating::RunTest(const FString& Parameters)
{
    // Arrange
    UObserverSaveGame* SaveGame = SaveChecksumTestHelpers::MakeSaveGame();
    if (!TestNotNull(TEXT("SaveGame should be valid"), SaveGame)) { return false; }
    SaveGame->CalculateChecksum();
    const uint32 ChecksumBeforeValidate = SaveGame->Checksum;

    // Act — 调用 ValidateChecksum（const 操作）
    SaveGame->ValidateChecksum();
    const uint32 ChecksumAfterValidate = SaveGame->Checksum;

    // Assert — Checksum 字段值未被修改
    TestEqual(
        TEXT("ValidateChecksum must not modify the stored Checksum value"),
        ChecksumAfterValidate,
        ChecksumBeforeValidate
    );

    return true;
}

// ============================================================
// Test 5: ResetToNewGame 后 SaveVersion == CURRENT_SAVE_VERSION 且校验通过
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSaveGame_ResetToNewGame_VersionAndChecksumCorrect,
    "ObserverProtocol.SaveSystem.Checksum.ResetToNewGame_VersionAndChecksumCorrect",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSaveGame_ResetToNewGame_VersionAndChecksumCorrect::RunTest(const FString& Parameters)
{
    // Arrange — 故意制造一个"脏"对象
    UObserverSaveGame* SaveGame = SaveChecksumTestHelpers::MakeSaveGame();
    if (!TestNotNull(TEXT("SaveGame should be valid"), SaveGame)) { return false; }
    SaveGame->SaveVersion    = 999; // 人为设置错误版本
    SaveGame->bRunInProgress = true;
    SaveGame->Checksum       = 0xDEADBEEF; // 故意设置错误校验值

    // Act
    SaveGame->ResetToNewGame();

    // Assert — SaveVersion 等于当前最新版本
    TestEqual(
        TEXT("ResetToNewGame: SaveVersion should equal CURRENT_SAVE_VERSION"),
        SaveGame->SaveVersion,
        UObserverSaveGame::CURRENT_SAVE_VERSION
    );

    // Assert — bRunInProgress 被清除
    TestFalse(
        TEXT("ResetToNewGame: bRunInProgress should be false"),
        SaveGame->bRunInProgress
    );

    // Assert — Checksum 非零（已被 CalculateChecksum 填充）
    TestNotEqual(
        TEXT("ResetToNewGame: Checksum should be non-zero after reset"),
        SaveGame->Checksum,
        static_cast<uint32>(0)
    );

    // Assert — 校验通过（ResetToNewGame 内部调用了 CalculateChecksum）
    TestTrue(
        TEXT("ResetToNewGame: ValidateChecksum should return true after reset"),
        SaveGame->ValidateChecksum()
    );

    return true;
}
