// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-006 — SaveSystem 模块骨架
// Story: S-008 — SaveSystem 存档/读档核心流程
// Story: S-009 — CommitSeenNode 即时落盘
// Story: S-010 — 自动存档和崩溃恢复
// File:  SaveSystem/Public/SaveSystemSubsystem.h
//
// [ADR-001] 持久化系统作为 UGameInstanceSubsystem 挂载
// [ADR-005] PostInit() 为 Phase 2 Step 1 入口 — 最先初始化（其他系统依赖存档数据）
// [ADR-004] 只依赖 ObserverCore；禁止 include 其他游戏模块头文件

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Types/ObserverStructs.h"      // FProgressSaveData, FNarrativeSaveData, FRunConfig, ERunResult
#include "SaveSystemConfig.h"           // USaveSystemConfig DataAsset
#include "SaveSystemSubsystem.generated.h"

// ============================================================
// S11 — Save System Delegates (declared locally for UHT compatibility)
// UE4.26 UHT 跨模块 delegate 识别问题：声明在使用 UPROPERTY 的同文件中
// ============================================================

/** 存档数据损坏时广播 — Consumer: S08 显示警告, S05 回退到默认状态 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSaveCorrupted);

/** 存档写入完成时广播 — Consumer: S08 隐藏存档中 indicator */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSaveComplete);

/** 存档读取完成时广播 — Consumer: S05 启动大厅界面初始化 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnLoadComplete);

class UObserverSaveGame;

DECLARE_LOG_CATEGORY_EXTERN(LogSaveSystem, Log, All);

/**
 * USaveSystemSubsystem
 *
 * S11 存档系统 — 负责游戏进度与叙事数据的持久化读写。
 *
 * 职责:
 *   - 存档槽的增删查改（SaveToSlot / LoadFromSlot / SlotExists / DeleteSlot）
 *   - 崩溃恢复检测（WasLastSessionCrash / GetCrashRecoveryRunID / ClearCrashFlag）
 *   - 叙事节点已见标记（CommitSeenNode）
 *   - 自动存档定时器（StartAutoSaveTimer / StopAutoSaveTimer）
 *   - 向其他子系统暴露已加载的存档数据（GetLoadedSaveData）
 *   - S05 RunLoop 事件响应（OnHandleRunStarted / OnHandleRunEnded）
 *
 * 初始化顺序 [ADR-005]:
 *   PostInit() 由 UObserverGameInstance::PostInitSystems() Step 1 调用，
 *   早于 S05/S03/S10/S01，确保存档数据在其他系统初始化时已就绪。
 *
 * 存档数据流:
 *   磁盘 → LoadFromSlot → UObserverSaveGame → GetLoadedSaveData() → 各子系统
 *   各子系统 → SaveToSlot → FSaveMigrator（版本迁移）→ Checksum → 磁盘
 *
 * 校验机制 [S-006 AC-2]:
 *   每次写入时计算 UObserverSaveGame::Checksum；
 *   每次读取时验证校验和，失败则广播 OnSaveCorrupted。
 *
 * 崩溃恢复 [S-006 AC-3]:
 *   启动时检测 bRunInProgress 标记；若为 true 则认定上次会话崩溃。
 *   CrashRecoveryRunID 用于向玩家展示崩溃前的进度信息。
 */
UCLASS()
class SAVESYSTEM_API USaveSystemSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:

    // ==========================================================
    // UGameInstanceSubsystem Interface
    // ==========================================================

    /** USubsystem 生命周期：子系统实例化后由引擎调用，执行 Phase 1 轻量初始化 */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /** USubsystem 生命周期：游戏实例销毁前调用，停止计时器并确保存档落盘 */
    virtual void Deinitialize() override;

    // ==========================================================
    // Phase 2 初始化入口 [ADR-005 Step 1]
    // ==========================================================

    /**
     * PostInit
     *
     * Phase 2 有序初始化入口 [ADR-005 Step 1]。
     * 由 UObserverGameInstance::PostInitSystems() 在所有子系统 Initialize() 完成后调用。
     *
     * 执行顺序:
     *   1. 加载 USaveSystemConfig DataAsset（三级回退）
     *   2. 从默认存档槽加载 UObserverSaveGame
     *   3. 验证校验和；失败则广播 OnSaveCorrupted 并重建空存档
     *   4. 检测崩溃恢复标记（bRunInProgress）
     *   5. 运行版本迁移（FSaveMigrator）
     *   6. 尝试绑定 S05 RunLoop 事件（降级模式兼容：S05 不存在时只输出 Warning 日志）
     *   7. 记录带耗时的 Log 日志 [AC-2]
     *
     * [AC-1] 此函数执行完毕后 GetLoadedSaveData() 必须返回有效指针
     */
    UFUNCTION(BlueprintCallable, Category = "SaveSystem|Init")
    void PostInit();

    // ==========================================================
    // 存档槽操作
    // ==========================================================

    /**
     * SaveToSlot
     *
     * 将当前 LoadedSaveData 持久化到指定槽位。
     * 写入前更新 Checksum 与 SaveTimestamp。
     *
     * @param SlotName   目标存档槽名称（如 "AutoSave"、"ManualSave_01"）
     * @param UserIndex  玩家索引（单人固定为 0）
     * @return true  写入成功
     * @return false 写入失败（磁盘满、序列化异常等）
     *
     * TODO [E-002]: 实现 AsyncSaveGameToSlot 以避免主线程卡顿
     */
    UFUNCTION(BlueprintCallable, Category = "SaveSystem|Slot")
    bool SaveToSlot(const FString& SlotName, int32 UserIndex = 0);

    /**
     * LoadFromSlot
     *
     * 从指定槽位加载存档并替换 LoadedSaveData。
     * 加载成功后广播 OnLoadComplete；失败则保留当前 LoadedSaveData 不变。
     *
     * @param SlotName   来源存档槽名称
     * @param UserIndex  玩家索引
     * @return true  加载成功
     * @return false 槽位不存在或数据损坏
     *
     * TODO [E-002]: 实现 AsyncLoadGameFromSlot 以避免主线程卡顿
     */
    UFUNCTION(BlueprintCallable, Category = "SaveSystem|Slot")
    bool LoadFromSlot(const FString& SlotName, int32 UserIndex = 0);

    /**
     * SlotExists
     *
     * 检查指定存档槽是否存在对应文件。
     *
     * @param SlotName   存档槽名称
     * @param UserIndex  玩家索引
     * @return true 槽位文件存在
     */
    UFUNCTION(BlueprintCallable, Category = "SaveSystem|Slot")
    bool SlotExists(const FString& SlotName, int32 UserIndex = 0) const;

    /**
     * DeleteSlot
     *
     * 删除指定存档槽文件。
     * 若 LoadedSaveData 正是该槽位的数据，内存中的对象不受影响（GC 负责）。
     *
     * @param SlotName   要删除的存档槽名称
     * @param UserIndex  玩家索引
     * @return true  删除成功或槽位本不存在
     * @return false 删除失败（权限不足等）
     */
    UFUNCTION(BlueprintCallable, Category = "SaveSystem|Slot")
    bool DeleteSlot(const FString& SlotName, int32 UserIndex = 0);

    // ==========================================================
    // 叙事标记
    // ==========================================================

    /**
     * CommitSeenNode [S-009]
     *
     * 将指定对话节点标记为"已见"，立即同步落盘（TR-S11-003: same-frame persistence）。
     * S03 NarrativeSubsystem 在播放完一个节点后调用此方法。
     *
     * 行为保证:
     *   · AC-1: 调用后 SeenNodeIDs 包含 NodeID
     *   · AC-3: 幂等 — NodeID 已存在则 no-op（不触发重复写盘）
     *   · AC-4: 写入前重新计算 CRC32，落盘数据通过 ValidateChecksum
     *   · TR-S11-003: 同帧内完成磁盘写入（同步阻塞，绕过 FIFO 队列）
     *   · AC-5: 等待 FIFO 队列完成后再执行，防止并发写入冲突
     *
     * @param CharacterID  当前运行使用的角色 ID（保留参数，用于未来分角色叙事追踪）
     * @param NodeID       已播放完的叙事节点 ID
     */
    UFUNCTION(BlueprintCallable, Category = "SaveSystem|Narrative")
    void CommitSeenNode(FName CharacterID, FName NodeID);

    // ==========================================================
    // 崩溃恢复
    // ==========================================================

    /**
     * WasLastSessionCrash
     *
     * 检测上次会话是否因崩溃异常退出。
     * 判断依据: LoadedSaveData->bRunInProgress == true
     * （正常退出流程必须在 GMS_RunEnd 时清除此标记）。
     *
     * @return true 上次会话在运行中途崩溃
     *
     * [AC-3] PostInit() 执行后此值有效
     */
    UFUNCTION(BlueprintCallable, Category = "SaveSystem|CrashRecovery")
    bool WasLastSessionCrash() const;

    /**
     * GetCrashRecoveryRunID
     *
     * 返回崩溃前的运行 ID（UUID 字符串），用于向玩家展示崩溃前的进度信息。
     * 若上次会话正常退出（WasLastSessionCrash() == false），返回空字符串。
     *
     * @return 崩溃前的运行 ID；或空字符串（无崩溃记录）
     *
     * TODO [E-002]: CrashRecoveryRunID 字段需在 E-002 时添加到 UObserverSaveGame
     */
    UFUNCTION(BlueprintCallable, Category = "SaveSystem|CrashRecovery")
    FString GetCrashRecoveryRunID() const;

    /**
     * ClearCrashFlag
     *
     * 清除 bRunInProgress 标记并立即刷盘。
     * 在玩家确认崩溃恢复提示后（或正常启动时）调用，
     * 防止下次启动误判为崩溃。
     *
     * TODO [E-002]: 决策：ClearCrashFlag 触发完整存档还是仅写单个字段
     */
    UFUNCTION(BlueprintCallable, Category = "SaveSystem|CrashRecovery")
    void ClearCrashFlag();

    // ==========================================================
    // 自动存档定时器
    // ==========================================================

    /**
     * StartAutoSaveTimer
     *
     * 启动周期性自动存档定时器，定时触发 SaveToSlot("slot_auto", 0)。
     * 若定时器已在运行，先停止再重新启动（bAutoSaveRunning 跟踪状态）。
     *
     * 定时间隔从 Config->AutoSaveIntervalSeconds 读取（数据驱动）。
     * Config 为空时回退到 CDO 默认值（30s）。
     *
     * 通常由 OnHandleRunStarted 内部调用；也可由外部直接触发（测试用）。
     */
    UFUNCTION(BlueprintCallable, Category = "SaveSystem|AutoSave")
    void StartAutoSaveTimer();

    /**
     * StopAutoSaveTimer
     *
     * 停止自动存档定时器，重置 bAutoSaveRunning = false。
     * 应在运行结束（OnHandleRunEnded）或返回主菜单时调用。
     */
    UFUNCTION(BlueprintCallable, Category = "SaveSystem|AutoSave")
    void StopAutoSaveTimer();

    // ==========================================================
    // 存档数据访问
    // ==========================================================

    /**
     * GetLoadedSaveData
     *
     * 返回当前内存中的存档数据对象（只读）。
     * 其他子系统通过此方法读取 FProgressSaveData / FNarrativeSaveData。
     *
     * [AC-1] PostInit() 执行完毕后保证非空
     *
     * @return 当前存档数据指针；PostInit() 前可能为 nullptr
     */
    UFUNCTION(BlueprintCallable, Category = "SaveSystem|Data")
    UObserverSaveGame* GetLoadedSaveData() const;

    // ==========================================================
    // 委托（事件广播）
    // ==========================================================

    /**
     * OnSaveCorrupted
     * 存档校验失败或版本迁移异常时广播。
     * Consumer: S08 显示存档损坏警告；S05 重置至默认初始状态。
     */
    UPROPERTY(BlueprintAssignable, Category = "SaveSystem|Events")
    FOnSaveCorrupted OnSaveCorrupted;

    /**
     * OnSaveComplete
     * SaveToSlot 写入操作成功后广播。
     * Consumer: S08 隐藏"存档中"indicator。
     */
    UPROPERTY(BlueprintAssignable, Category = "SaveSystem|Events")
    FOnSaveComplete OnSaveComplete;

    /**
     * OnLoadComplete
     * LoadFromSlot 读取操作成功后广播。
     * Consumer: S05 启动大厅界面初始化流程。
     */
    UPROPERTY(BlueprintAssignable, Category = "SaveSystem|Events")
    FOnLoadComplete OnLoadComplete;

private:

    // ----------------------------------------------------------
    // 内部状态
    // ----------------------------------------------------------

    /**
     * LoadedSaveData
     * 当前内存中的存档数据对象。
     * 由 PostInit() 或 LoadFromSlot() 赋值；Deinitialize() 时不手动置空（GC 负责）。
     * 标记 UPROPERTY 防止 GC 提前回收。
     */
    UPROPERTY()
    UObserverSaveGame* LoadedSaveData = nullptr;

    /**
     * Config
     * 存档系统调参 DataAsset。
     * 由 LoadConfigAsset() 在 PostInit() Step 1 按三级回退策略加载：
     *   1. 硬路径 /Game/Data/SaveSystem/DA_SaveSystem_Default
     *   2. 此 UPROPERTY 在编辑器中的赋值
     *   3. CDO 默认值（Config 为 nullptr 时，所有调用方回退到 CDO 默认值）
     * 标记 UPROPERTY 防止 GC 提前回收。
     */
    UPROPERTY()
    USaveSystemConfig* Config = nullptr;

    /** 自动存档定时器句柄 */
    FTimerHandle AutoSaveTimerHandle;

    /**
     * bAutoSaveRunning
     * 自动存档定时器是否正在运行。
     * StartAutoSaveTimer 设为 true，StopAutoSaveTimer 设为 false。
     * 外部可通过此值判断定时器状态，无需直接访问 TimerHandle。
     */
    bool bAutoSaveRunning = false;

    /** 默认存档槽名称 */
    static const FString DefaultSlotName;

    /** 备用手动存档槽名称（PostInit 中首选槽不存在时尝试） */
    static const FString FallbackSlotName;

    /** 默认玩家索引（单人游戏固定为 0） */
    static constexpr int32 DefaultUserIndex = 0;

    // ----------------------------------------------------------
    // FIFO 写入队列 [S-008]
    // ----------------------------------------------------------

    /**
     * FWriteRequest — 单次写入请求描述符。
     * 队列中的每个元素代表一次 SaveToSlot 异步任务。
     */
    struct FWriteRequest
    {
        FString SlotName;
        int32   UserIndex = 0;
    };

    /** 待处理写入请求队列（FIFO 顺序） */
    TArray<FWriteRequest> WriteQueue;

    /** 当前是否正在执行写入操作（防止并发） */
    bool bWriteInProgress = false;

    // ----------------------------------------------------------
    // 内部实现函数
    // ----------------------------------------------------------

    /**
     * InternalLoadFromSlot
     *
     * LoadFromSlot 的完整内部实现，执行:
     *   1. UGameplayStatics::LoadGameFromSlot
     *   2. 空指针 → ResetToNewGame 创建新档
     *   3. Cast<UObserverSaveGame> 类型验证
     *   4. ValidateChecksum 校验
     *   5. MigrateIfNeeded 版本迁移
     *   6. bRunInProgress 崩溃标记检测
     *   7. 缓存 LoadedSaveData
     *   8. 广播 OnLoadComplete
     *
     * @param SlotName   目标槽位名称
     * @param UserIndex  玩家索引
     * @return           成功返回加载后的指针；失败返回 nullptr（已处理损坏）
     */
    UObserverSaveGame* InternalLoadFromSlot(const FString& SlotName, int32 UserIndex);

    /**
     * HandleCorruptedSave
     *
     * 损坏存档处理流程 [S-008]:
     *   1. 重命名为 "[SlotID]_corrupted_[timestamp]"（最佳努力，失败不崩）
     *   2. 广播 OnSaveCorrupted
     *   3. 创建新 SaveGame（ResetToNewGame）并返回
     *
     * @param SlotName   损坏的槽位名称（用于重命名）
     * @param UserIndex  玩家索引
     * @return           新建的干净 SaveGame 对象
     */
    UObserverSaveGame* HandleCorruptedSave(const FString& SlotName, int32 UserIndex);

    /**
     * ProcessNextWrite
     *
     * 消费 WriteQueue 队首请求并执行实际磁盘写入。
     * 写入完成后（无论成功失败）：
     *   1. 清除 bWriteInProgress 锁
     *   2. 若队列还有待处理请求，递归调用自身
     *   3. 成功时广播 OnSaveComplete
     *
     * 仅由 SaveToSlot 和自身递归调用，不可从外部直接调用。
     */
    void ProcessNextWrite();

    /**
     * ExecuteSaveToSlotWithRetry
     *
     * 执行带重试的同步写入（重试次数和延迟从 Config 读取，回退到静态常量）。
     * 注意：延迟通过 FPlatformProcess::Sleep 实现同步等待；
     *       TODO [E-003]: 迁移到异步写入后移除 Sleep。
     *
     * @param SlotName   目标存档槽
     * @param UserIndex  玩家索引
     * @return           最终写入是否成功
     */
    bool ExecuteSaveToSlotWithRetry(const FString& SlotName, int32 UserIndex);

    // ----------------------------------------------------------
    // S-010: S05 RunLoop 事件回调
    // ----------------------------------------------------------

    /**
     * OnHandleRunStarted
     *
     * 订阅 URunLoopManagerSubsystem::OnRunStarted 的回调。
     * 由 PostInit() 绑定（S05 子系统存在时）。
     *
     * 行为:
     *   1. 设置 LoadedSaveData->bRunInProgress = true（崩溃标记写入）
     *   2. 立即 SaveToSlot("slot_auto") 持久化崩溃标记
     *   3. 调用 StartAutoSaveTimer() 启动周期存档
     *
     * [AC-3] 调用后 bRunInProgress == true，定时器已启动
     *
     * @param Config  RunLoop 广播的运行配置（保留参数，未来可用于记录运行 RunID）
     */
    UFUNCTION()
    void OnHandleRunStarted(FRunConfig InConfig);

    /**
     * OnHandleRunEnded
     *
     * 订阅 URunLoopManagerSubsystem::OnRunEnded 的回调。
     * 由 PostInit() 绑定（S05 子系统存在时）。
     *
     * 行为:
     *   1. StopAutoSaveTimer()
     *   2. 设置 LoadedSaveData->bRunInProgress = false（清除崩溃标记）
     *   3. SaveToSlot("slot_auto") 最终全量存档
     *
     * [AC-3] 调用后 bRunInProgress == false，定时器已停止
     *
     * @param Result  运行结果枚举（保留参数，未来可用于差异化存档策略）
     * @param Config  运行配置快照（保留参数）
     */
    UFUNCTION()
    void OnHandleRunEnded(ERunResult Result, FRunConfig InConfig);

    // ----------------------------------------------------------
    // S-010: Config 加载
    // ----------------------------------------------------------

    /**
     * LoadConfigAsset
     *
     * 按三级优先级加载 USaveSystemConfig DataAsset：
     *   1. 硬路径 /Game/Data/SaveSystem/DA_SaveSystem_Default
     *   2. Config UPROPERTY（编辑器赋值，此方法不使用该路径，仅留文档说明）
     *   3. CDO 默认值（Config 保持 nullptr，调用方使用 CDO 值）
     *
     * 加载成功后 Config 指针有效；失败则 Config = nullptr，
     * ExecuteSaveToSlotWithRetry / StartAutoSaveTimer 等调用方回退到静态常量。
     *
     * 由 PostInit() Step 1 调用，其余地方不应直接调用。
     */
    void LoadConfigAsset();

    // ----------------------------------------------------------
    // 重试参数静态常量（Config 为 nullptr 时的回退值）
    // ----------------------------------------------------------

    /** 写入失败时的最大重试次数（Config 为 nullptr 时回退） */
    static constexpr int32 SaveRetryCount = 3;

    /** 每次重试前的等待时间（秒）（Config 为 nullptr 时回退） */
    static constexpr float SaveRetryDelaySeconds = 2.0f;

    /** 自动存档间隔默认值（秒）（Config 为 nullptr 时回退） */
    static constexpr float DefaultAutoSaveIntervalSeconds = 30.0f;
};
