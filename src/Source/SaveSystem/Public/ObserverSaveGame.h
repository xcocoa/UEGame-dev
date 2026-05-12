// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-007 — UObserverSaveGame 完整数据结构和 CRC32 校验
// File:  SaveSystem/Public/ObserverSaveGame.h
//
// UObserverSaveGame — 存档数据容器，继承 USaveGame 以使用 UE4 序列化系统。
// 每个字段均有默认值，确保首次启动（无存档）时行为正确。
//
// [S-006 AC-2] SaveVersion + Checksum 支持版本迁移与完整性校验
// [S-006 AC-3] bRunInProgress 支持崩溃恢复检测
// [S-007 AC-4] CalculateChecksum 幂等性：调用后 ValidateChecksum == true
// [S-007 AC-5] 完整性保护：修改任意字段后 ValidateChecksum == false

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Types/ObserverStructs.h"     // FProgressSaveData, FNarrativeSaveData
#include "ObserverSaveGame.generated.h"

/**
 * UObserverSaveGame
 *
 * Observer Protocol 存档数据容器。继承 USaveGame，由 UE4 序列化系统负责磁盘读写。
 *
 * 数据分区:
 *   ProgressData   — 全局进度（章节完成、评级、游玩时长等），S05 消费
 *   NarrativeData  — 叙事状态（已见节点、持久标记、规范选择等），S03 消费
 *
 * 版本控制 [S-006 AC-2]:
 *   SaveVersion 在每次存档结构变更时递增。
 *   FSaveMigrator 依据 SaveVersion 执行向前兼容迁移链。
 *
 *   版本历史:
 *     v1 — S-006 骨架阶段
 *     v2 — S-007 完整数据结构 + CRC32 校验（当前）
 *
 * 完整性校验 [S-007 AC-4][S-007 AC-5]:
 *   CalculateChecksum() 将 Checksum 字段置 0 → 序列化全对象字节流 → FCrc::MemCrc32
 *   ValidateChecksum()  重新计算后与存储值比对；不匹配则 USaveSystemSubsystem 广播 OnSaveCorrupted。
 *   计算时将 Checksum 置 0 以消除循环依赖，验证完成后恢复原值。
 *
 * 崩溃恢复 [S-006 AC-3]:
 *   bRunInProgress 在运行开始时设为 true，正常结束时清除。
 *   下次启动若发现 bRunInProgress == true，认定上次会话异常退出。
 *
 * 新游戏初始化:
 *   ResetToNewGame() 将所有数据重置为默认值并重新计算 Checksum，
 *   保证新存档从 CalculateChecksum 调用结束时起即处于校验通过状态。
 *
 * 使用规范:
 *   - 不在此类中放置任何游戏逻辑；业务校验由 USaveSystemSubsystem 负责
 *   - BlueprintReadOnly 防止 Blueprint 直接修改存档数据，必须通过 S11 API 操作
 *   - 所有 UPROPERTY 字段均参与 UE4 序列化；字段名变更必须配合迁移逻辑
 */
UCLASS(BlueprintType)
class SAVESYSTEM_API UObserverSaveGame : public USaveGame
{
    GENERATED_BODY()

public:

    // ==========================================================
    // 版本常量（必须先于使用它的字段声明）
    // ==========================================================

    /** 当前存档数据结构最新版本号（静态常量，编译期确定）
     *  每次存档结构变更时递增，并在 FSaveMigrator 中添加对应迁移函数。
     *  v1 — S-006 骨架阶段
     *  v2 — S-007 CRC32 校验实装（当前）
     */
    static constexpr int32 CURRENT_SAVE_VERSION = 2;

    /** 向后兼容别名 — 已有代码可继续使用 CurrentVersion */
    static constexpr int32 CurrentVersion = CURRENT_SAVE_VERSION;

    // ==========================================================
    // 游戏进度数据
    // ==========================================================

    /**
     * ProgressData
     * 全局游戏进度存档。
     * 包含: 章节完成次数、历史最佳评级、全局观察进度、总游玩时长等。
     * Consumer: S05 GameFlowSystem（章节解锁判断、大厅数据初始化）
     * Consumer: S08 UISystem（大厅进度展示）
     */
    UPROPERTY(SaveGame, BlueprintReadOnly, Category = "SaveData|Progress")
    FProgressSaveData ProgressData;

    /**
     * NarrativeData
     * 叙事状态存档。
     * 包含: 持久叙事标记、已见节点集合、规范选择记录、角色关系状态。
     * Consumer: S03 NarrativeSubsystem（对话分支判断、重复内容跳过）
     */
    UPROPERTY(SaveGame, BlueprintReadOnly, Category = "SaveData|Narrative")
    FNarrativeSaveData NarrativeData;

    // ==========================================================
    // 存档元数据
    // ==========================================================

    /**
     * SaveVersion
     * 存档结构版本号（1-based）。
     * FSaveMigrator 读取此值并执行版本升级链至 CURRENT_SAVE_VERSION。
     * 结构变更时递增，并在 FSaveMigrator::MigrateToVersion() 中添加对应迁移函数。
     */
    UPROPERTY(SaveGame, BlueprintReadOnly, Category = "SaveData|Meta")
    int32 SaveVersion = CURRENT_SAVE_VERSION;

    /**
     * Checksum
     * 存档完整性校验值（CRC32）[S-007]。
     * 写入时由 CalculateChecksum() 计算并填充；
     * 读取时通过 ValidateChecksum() 重新计算并比对，
     * 不一致则触发 OnSaveCorrupted。
     *
     * 计算时将本字段置 0 以消除循环依赖，计算结束后写入结果。
     */
    UPROPERTY(SaveGame)
    int32 Checksum = 0;

    /**
     * bRunInProgress
     * 运行中标记，用于崩溃恢复检测 [S-006 AC-3]。
     *
     * 生命周期:
     *   RunStart（GMS_RunStart）时由 S05 通过 S11 API 设为 true 并立即刷盘
     *   正常 RunEnd（GMS_RunEnd）时清除为 false 并立即刷盘
     *   下次启动 PostInit() 检测此值以判断崩溃
     */
    UPROPERTY(SaveGame, BlueprintReadOnly, Category = "SaveData|Meta")
    bool bRunInProgress = false;

    /**
     * SaveTimestamp
     * 最后一次成功写入的 UTC 时间戳。
     * Consumer: S08 存档管理界面（显示存档时间）
     * 由 USaveSystemSubsystem::SaveToSlot() 在每次写入前更新为 FDateTime::UtcNow()。
     */
    UPROPERTY(SaveGame, BlueprintReadOnly, Category = "SaveData|Meta")
    FDateTime SaveTimestamp;

    // ==========================================================
    // 方法
    // ==========================================================

    /**
     * CalculateChecksum [S-007 AC-4]
     *
     * 计算并写入当前存档状态的 CRC32 校验值。
     *
     * 算法:
     *   1. 暂存并将 Checksum 置 0（消除循环依赖）
     *   2. 通过 FObjectAndNameAsStringProxyArchive 序列化全部 SaveGame 字段为字节流
     *   3. 对字节流调用 FCrc::MemCrc32，结果写入 Checksum
     *
     * 调用时机: 每次准备写盘前（SaveToSlot）及 ResetToNewGame() 末尾。
     * 幂等性: 连续多次调用返回相同结果（前提是对象状态未变化）。
     */
    void CalculateChecksum();

    /**
     * ValidateChecksum [S-007 AC-5]
     *
     * 重新计算 Checksum 并与存储值比对。
     *
     * 实现说明:
     *   使用 const_cast 在 const 上下文中临时修改 Checksum 字段以复用 CalculateChecksum()，
     *   操作完毕后恢复原值，对外表现为 const 行为。
     *
     * @return true  校验通过（数据完整）
     * @return false 校验失败（数据已被篡改或损坏）
     */
    bool ValidateChecksum() const;

    /**
     * ResetToNewGame
     *
     * 将所有数据重置为新游戏初始状态，并重新计算 Checksum。
     * 调用结束后对象处于校验通过状态（ValidateChecksum() == true）。
     *
     * 使用场景: 创建新存档槽、重置全局进度时由 USaveSystemSubsystem 调用。
     */
    void ResetToNewGame();
};
