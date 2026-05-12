// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-007 — UObserverSaveGame 完整数据结构和 CRC32 校验
// File:  SaveSystem/Private/SaveMigrator.h
//
// FSaveMigrator — 存档版本迁移器。
// 职责: 将旧版本 UObserverSaveGame 升级到目标版本，保证向前兼容。
//
// 设计原则:
//   · 单向升级链: v1→v2→v3，不支持降级
//   · 每个版本跃迁对应一个私有 Migrate_vN_to_vM() 函数
//   · MigrateIfNeeded() 自动执行所有中间步骤（如 v1→v3 经过 v1→v2→v3）
//   · 高版本存档（SaveVersion > CURRENT_SAVE_VERSION）拒绝加载，返回 false
//   · 迁移失败（数据异常）: 记录 Error 日志，不 crash，由调用方决定降级策略
//   · 迁移成功后重新计算 Checksum，保证写盘时校验值有效
//
// 扩展指南:
//   1. 在 UObserverSaveGame 添加新字段，CURRENT_SAVE_VERSION++
//   2. 在 SaveMigrator.cpp 添加 Migrate_v(N-1)_to_vN() 函数
//   3. 在 switch 中添加对应 case
//   4. 添加单元测试覆盖迁移逻辑
//
// [S-007 AC-6] 低版本迁移成功
// [S-007 AC-7] 高版本拒绝加载（SaveVersion > CURRENT_SAVE_VERSION → false）

#pragma once

#include "CoreMinimal.h"

class UObserverSaveGame;

/**
 * FSaveMigrator
 *
 * 存档版本迁移器。无状态结构体，通过 MigrateIfNeeded() 驱动迁移链。
 *
 * 使用示例（在 USaveSystemSubsystem::PostInit() 中）:
 *   FSaveMigrator Migrator;
 *   if (!Migrator.MigrateIfNeeded(LoadedSaveData))
 *   {
 *       // 高版本存档或迁移失败 — 触发降级策略
 *   }
 */
struct SAVESYSTEM_API FSaveMigrator
{
    /**
     * MigrateIfNeeded [S-007 AC-6][S-007 AC-7]
     *
     * 检查 SaveGame 版本并按需执行迁移链。
     *
     * 行为规则:
     *   · SaveVersion == CURRENT_SAVE_VERSION → 无操作，返回 true
     *   · SaveVersion <  CURRENT_SAVE_VERSION → 逐版本升级至当前版本，返回 true/false
     *   · SaveVersion >  CURRENT_SAVE_VERSION → 拒绝（高版本存档），返回 false [AC-7]
     *
     * 成功迁移后:
     *   · SaveGame->SaveVersion 更新为 CURRENT_SAVE_VERSION
     *   · 重新调用 CalculateChecksum() 使校验值有效
     *
     * @param SaveGame  待迁移的存档数据对象（in/out），不得为 nullptr
     * @return true   已是最新版本 或 迁移成功
     * @return false  高版本存档 或 迁移失败
     */
    bool MigrateIfNeeded(UObserverSaveGame* SaveGame);

private:

    // ----------------------------------------------------------
    // 版本跃迁函数（每次结构变更添加一个）
    // ----------------------------------------------------------

    /**
     * Migrate_v1_to_v2 [S-007 AC-6]
     *
     * v1（S-006 骨架）→ v2（S-007 完整结构 + CRC32）迁移逻辑。
     *
     * 迁移内容:
     *   · v1 存档无 Checksum；迁移后由 CalculateChecksum() 补算
     *   · 其余字段在 v1/v2 结构相同，无需补全或转换
     *   · 迁移成功后将 SaveVersion 更新为 2
     *
     * @param SaveGame  待迁移的存档对象（非空）
     * @return true 迁移成功
     */
    bool Migrate_v1_to_v2(UObserverSaveGame* SaveGame);
};
