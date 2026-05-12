// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-007 — UObserverSaveGame 完整数据结构和 CRC32 校验
// File:  SaveSystem/Private/SaveMigrator.cpp
//
// FSaveMigrator 实现。
// 当前版本链: v1 → v2（S-007 引入 CRC32 校验）
//
// [S-007 AC-6] 低版本（v1）迁移至当前版本（v2）成功
// [S-007 AC-7] 高版本（>v2）拒绝加载，返回 false

#include "SaveMigrator.h"
#include "ObserverSaveGame.h"

DEFINE_LOG_CATEGORY_STATIC(LogSaveMigrator, Log, All);

// ============================================================
// 公共接口
// ============================================================

bool FSaveMigrator::MigrateIfNeeded(UObserverSaveGame* SaveGame)
{
    if (SaveGame == nullptr)
    {
        UE_LOG(LogSaveMigrator, Error,
            TEXT("MigrateIfNeeded: SaveGame is null — migration aborted"));
        return false;
    }

    const int32 TargetVersion = UObserverSaveGame::CURRENT_SAVE_VERSION;
    const int32 CurrentVersion = SaveGame->SaveVersion;

    // --------------------------------------------------------
    // 无需迁移
    // --------------------------------------------------------
    if (CurrentVersion == TargetVersion)
    {
        UE_LOG(LogSaveMigrator, Verbose,
            TEXT("MigrateIfNeeded: already at v%d — no migration needed"), TargetVersion);
        return true;
    }

    // --------------------------------------------------------
    // [AC-7] 高版本拒绝加载
    // 存档来自更新版本的引擎，当前代码无法安全解读其字段。
    // --------------------------------------------------------
    if (CurrentVersion > TargetVersion)
    {
        UE_LOG(LogSaveMigrator, Error,
            TEXT("MigrateIfNeeded: REJECTED — save v%d is newer than code v%d. "
                 "Please update the game."),
            CurrentVersion, TargetVersion);
        return false;
    }

    // --------------------------------------------------------
    // [AC-6] 低版本升级链
    // --------------------------------------------------------
    UE_LOG(LogSaveMigrator, Log,
        TEXT("MigrateIfNeeded: migrating v%d → v%d"),
        CurrentVersion, TargetVersion);

    bool bSuccess = true;
    while (SaveGame->SaveVersion < TargetVersion && bSuccess)
    {
        const int32 FromVersion = SaveGame->SaveVersion;
        UE_LOG(LogSaveMigrator, Log,
            TEXT("  applying v%d → v%d"), FromVersion, FromVersion + 1);

        switch (FromVersion)
        {
        case 1:
            bSuccess = Migrate_v1_to_v2(SaveGame);
            break;

        default:
            UE_LOG(LogSaveMigrator, Error,
                TEXT("  Unknown source version v%d — migration chain broken"),
                FromVersion);
            bSuccess = false;
            break;
        }
    }

    if (bSuccess)
    {
        // 迁移完成后重新计算 Checksum，使存档处于校验通过状态
        SaveGame->CalculateChecksum();

        UE_LOG(LogSaveMigrator, Log,
            TEXT("MigrateIfNeeded: migration complete — now at v%d"),
            SaveGame->SaveVersion);
    }
    else
    {
        UE_LOG(LogSaveMigrator, Error,
            TEXT("MigrateIfNeeded: migration FAILED at v%d"),
            SaveGame->SaveVersion);
    }

    return bSuccess;
}

// ============================================================
// 版本跃迁函数（私有）
// ============================================================

bool FSaveMigrator::Migrate_v1_to_v2(UObserverSaveGame* SaveGame)
{
    // v1 → v2 迁移内容:
    //   S-007 将 CURRENT_SAVE_VERSION 从 1 升至 2，并引入 CRC32 Checksum。
    //   字段结构本身无变化——新字段（Checksum、方法）在 v1 存档中缺失或为 0，
    //   迁移只需更新版本号；Checksum 由调用方 MigrateIfNeeded() 在迁移链结束后统一重算。
    //
    //   若后续 v2 引入了实际新字段，在此补全默认值即可。

    UE_LOG(LogSaveMigrator, Log,
        TEXT("  Migrate_v1_to_v2: no field changes required — bumping version"));

    SaveGame->SaveVersion = 2;
    return true;
}
