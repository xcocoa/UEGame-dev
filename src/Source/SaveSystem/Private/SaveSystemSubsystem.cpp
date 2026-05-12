// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-006 — SaveSystem 模块骨架
// Story: S-008 — SaveSystem 存档/读档核心流程
// Story: S-009 — CommitSeenNode 即时落盘
// Story: S-010 — 自动存档和崩溃恢复
// File:  SaveSystem/Private/SaveSystemSubsystem.cpp
//
// 实现内容 (S-008):
//   · SaveToSlot         — 带重试的写入 + FIFO 队列 + OnSaveComplete 广播
//   · LoadFromSlot       — Checksum 校验 + 版本迁移 + 崩溃检测 + OnLoadComplete 广播
//   · PostInit           — slot_auto → slot_manual_0 → 新游戏 三段回退加载策略
//   · FIFO 写入队列       — WriteQueue + bWriteInProgress + ProcessNextWrite
//   · HandleCorruptedSave — 重命名损坏槽 + OnSaveCorrupted 广播 + 新游戏创建
//   · WasLastSessionCrash — bRunInProgress 标记检测
//   · ClearCrashFlag     — 清除 bRunInProgress 并立即刷盘
//
// 实现内容 (S-009):
//   · CommitSeenNode     — 幂等检查 + CalculateChecksum + 同步阻塞落盘 (TR-S11-003)
//
// 实现内容 (S-010):
//   · LoadConfigAsset    — 三级回退加载 USaveSystemConfig DataAsset
//   · StartAutoSaveTimer — 无参版本，从 Config 读取间隔；绑定 slot_auto 回调
//   · OnHandleRunStarted — 设崩溃标记 → 立即存档 → 启动定时器
//   · OnHandleRunEnded   — 停止定时器 → 清崩溃标记 → 最终存档
//   · PostInit 新增:      Config 加载 + S05 RunLoop 事件绑定（降级兼容）
//   · ExecuteSaveToSlotWithRetry — 从 Config 读取重试参数（回退静态常量）
//
// 重试策略:
//   Config->MaxWriteRetries / RetryDelaySeconds（回退: SaveRetryCount=3, SaveRetryDelaySeconds=2.0s）。
//   TODO [E-003]: 迁移到 AsyncSaveGameToSlot 后移除 Sleep，改用回调链。

#include "SaveSystemSubsystem.h"
#include "ObserverSaveGame.h"
#include "SaveMigrator.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "HAL/PlatformProcess.h"
#include "Engine/GameInstance.h"
// S05 RunLoop — 可选依赖，PostInit 中防御性获取，不存在时降级
#include "RunLoopManagerSubsystem.h"

DEFINE_LOG_CATEGORY(LogSaveSystem);

// ============================================================
// 常量定义
// ============================================================

/** 默认自动存档槽 — PostInit 首选 */
const FString USaveSystemSubsystem::DefaultSlotName = TEXT("slot_auto");

/** 备用手动存档槽 — PostInit 备选 */
const FString USaveSystemSubsystem::FallbackSlotName = TEXT("slot_manual_0");

/** static constexpr out-of-line 定义（C++14 ODR-use 要求） */
constexpr float USaveSystemSubsystem::DefaultAutoSaveIntervalSeconds;

// ============================================================
// UGameInstanceSubsystem Interface
// ============================================================

void USaveSystemSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Phase 1 轻量初始化 — 只做安全的引擎层操作
    // 存档 IO 延迟到 PostInit()，确保 GameInstance 完全就绪后再访问磁盘
    UE_LOG(LogSaveSystem, Log,
        TEXT("USaveSystemSubsystem::Initialize — Phase 1 complete (PostInit pending)"));
}

void USaveSystemSubsystem::Deinitialize()
{
    // 停止自动存档定时器，防止在 GameInstance 销毁后触发回调
    StopAutoSaveTimer();

    // 清空写入队列（销毁时丢弃排队请求，防止悬空回调）
    WriteQueue.Empty();
    bWriteInProgress = false;

    UE_LOG(LogSaveSystem, Log,
        TEXT("USaveSystemSubsystem::Deinitialize — subsystem torn down"));

    Super::Deinitialize();
}

// ============================================================
// Phase 2 初始化 [ADR-005 Step 1]
// ============================================================

void USaveSystemSubsystem::PostInit()
{
    const double StepStart = FPlatformTime::Seconds();

    UE_LOG(LogSaveSystem, Log, TEXT("=== S11 SaveSystem PostInit begin ==="));

    // ---- Step 1: 加载 USaveSystemConfig DataAsset ------------------
    LoadConfigAsset();

    // ---- Step 2: 三段回退加载策略 --------------------------------
    //   优先级: slot_auto → slot_manual_0 → 新游戏
    //
    //   InternalLoadFromSlot 在槽位不存在时返回 nullptr（不创建新档）。
    //   新游戏创建在第三段 fallback 中统一处理，确保日志清晰。

    UObserverSaveGame* Loaded = nullptr;

    if (SlotExists(DefaultSlotName, DefaultUserIndex))
    {
        UE_LOG(LogSaveSystem, Log,
            TEXT("  [Step 1] Default slot '%s' found — loading"), *DefaultSlotName);

        Loaded = InternalLoadFromSlot(DefaultSlotName, DefaultUserIndex);

        if (Loaded != nullptr)
        {
            UE_LOG(LogSaveSystem, Log,
                TEXT("  [Step 1] Loaded from '%s' successfully"), *DefaultSlotName);
        }
        else
        {
            UE_LOG(LogSaveSystem, Warning,
                TEXT("  [Step 1] '%s' load failed (corrupt?) — trying fallback"),
                *DefaultSlotName);
        }
    }
    else
    {
        UE_LOG(LogSaveSystem, Log,
            TEXT("  [Step 1] Default slot '%s' not found — skipping"), *DefaultSlotName);
    }

    if (Loaded == nullptr && SlotExists(FallbackSlotName, DefaultUserIndex))
    {
        UE_LOG(LogSaveSystem, Log,
            TEXT("  [Step 2] Fallback slot '%s' found — loading"), *FallbackSlotName);

        Loaded = InternalLoadFromSlot(FallbackSlotName, DefaultUserIndex);

        if (Loaded != nullptr)
        {
            UE_LOG(LogSaveSystem, Log,
                TEXT("  [Step 2] Loaded from '%s' successfully"), *FallbackSlotName);
        }
        else
        {
            UE_LOG(LogSaveSystem, Warning,
                TEXT("  [Step 2] '%s' load failed (corrupt?) — falling back to new game"),
                *FallbackSlotName);
        }
    }

    if (Loaded == nullptr)
    {
        UE_LOG(LogSaveSystem, Log,
            TEXT("  [Step 3] No valid save found — creating fresh UObserverSaveGame (new game)"));

        Loaded = NewObject<UObserverSaveGame>(GetTransientPackage());
        if (Loaded != nullptr)
        {
            Loaded->ResetToNewGame();
        }
        else
        {
            UE_LOG(LogSaveSystem, Fatal,
                TEXT("  [Step 3] Failed to allocate UObserverSaveGame — critical error"));
            return;
        }
    }

    // ---- Step 2: 缓存 LoadedSaveData [AC-1] ----------------------
    LoadedSaveData = Loaded;
    OnLoadComplete.Broadcast();

    // ---- Step 3: 崩溃恢复检测 ------------------------------------
    //   bRunInProgress == true 表示上次会话未正常退出。
    //   仅打 Warning 日志；UI 提示由 S05 在收到 PostInit 完成通知后判断。
    if (WasLastSessionCrash())
    {
        UE_LOG(LogSaveSystem, Warning,
            TEXT("  [Step 3] Crash recovery detected — bRunInProgress was true (RunID: '%s')"),
            *GetCrashRecoveryRunID());
    }
    else
    {
        UE_LOG(LogSaveSystem, Log,
            TEXT("  [Step 3] No crash detected — clean startup"));
    }

    // ---- Step N: 绑定 S05 RunLoop 事件（可选依赖，降级兼容）----------
    //   RunLoopManagerSubsystem 由 S05 实现；若 S05 未加载则以 Warning 日志降级，
    //   不影响存档基础功能（SaveToSlot / LoadFromSlot / CommitSeenNode 等照常运行）。
    UGameInstance* GI = GetGameInstance();
    URunLoopManagerSubsystem* RunLoop = GI
        ? GI->GetSubsystem<URunLoopManagerSubsystem>()
        : nullptr;

    if (RunLoop != nullptr)
    {
        RunLoop->OnRunStarted.AddDynamic(this, &USaveSystemSubsystem::OnHandleRunStarted);
        RunLoop->OnRunEnded.AddDynamic(this, &USaveSystemSubsystem::OnHandleRunEnded);
        UE_LOG(LogSaveSystem, Log, TEXT("PostInit: S05 RunLoop events bound"));
    }
    else
    {
        UE_LOG(LogSaveSystem, Warning,
            TEXT("PostInit: S05 RunLoop not found — running in degraded mode (no auto-save timer)"));
    }

    const double ElapsedMs = (FPlatformTime::Seconds() - StepStart) * 1000.0;
    UE_LOG(LogSaveSystem, Log,
        TEXT("=== S11 SaveSystem PostInit complete (%.3f ms) — LoadedSaveData valid: %s ==="),
        ElapsedMs,
        LoadedSaveData != nullptr ? TEXT("YES") : TEXT("NO"));
}

// ============================================================
// 存档槽操作
// ============================================================

bool USaveSystemSubsystem::SaveToSlot(const FString& SlotName, int32 UserIndex)
{
    if (LoadedSaveData == nullptr)
    {
        UE_LOG(LogSaveSystem, Error,
            TEXT("SaveToSlot('%s'): LoadedSaveData is null — nothing to save"),
            *SlotName);
        return false;
    }

    // --- 更新元数据 -----------------------------------------------
    LoadedSaveData->SaveTimestamp = FDateTime::UtcNow();
    LoadedSaveData->ProgressData.TotalPlayTimeSeconds += 0.0f; // 调用方负责更新 TotalPlayTime

    // --- 重新计算 Checksum ----------------------------------------
    LoadedSaveData->CalculateChecksum();

    // --- 加入 FIFO 写入队列 ---------------------------------------
    FWriteRequest Req;
    Req.SlotName  = SlotName;
    Req.UserIndex = UserIndex;
    WriteQueue.Add(Req);

    UE_LOG(LogSaveSystem, Log,
        TEXT("SaveToSlot('%s', %d) — enqueued (queue depth: %d)"),
        *SlotName, UserIndex, WriteQueue.Num());

    // 若当前无写入操作进行，立即启动处理
    if (!bWriteInProgress)
    {
        ProcessNextWrite();
    }

    // 当前为同步写入：ProcessNextWrite 在本调用栈内阻塞直到完成，
    // 因此执行到这里时队列已清空、bWriteInProgress 已重置为 false。
    // 若调用时已有写入在进行中（bWriteInProgress==true），请求被正确入队，
    // 待前一次写入完成后由 ProcessNextWrite 递归消费——此情况同样返回 true。
    // TODO [E-003]: AsyncSaveGameToSlot 迁移后此返回值变为"成功入队"语义。
    return true;
}

bool USaveSystemSubsystem::LoadFromSlot(const FString& SlotName, int32 UserIndex)
{
    UObserverSaveGame* NewData = InternalLoadFromSlot(SlotName, UserIndex);

    if (NewData == nullptr)
    {
        // InternalLoadFromSlot 内部已处理损坏场景（HandleCorruptedSave）。
        // 此处 nullptr 表示槽位不存在（非损坏），保留当前 LoadedSaveData 不变。
        if (!SlotExists(SlotName, UserIndex))
        {
            UE_LOG(LogSaveSystem, Warning,
                TEXT("LoadFromSlot('%s', %d) — slot does not exist"), *SlotName, UserIndex);
        }
        return false;
    }

    LoadedSaveData = NewData;
    OnLoadComplete.Broadcast();
    return true;
}

bool USaveSystemSubsystem::SlotExists(const FString& SlotName, int32 UserIndex) const
{
    return UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex);
}

bool USaveSystemSubsystem::DeleteSlot(const FString& SlotName, int32 UserIndex)
{
    if (!SlotExists(SlotName, UserIndex))
    {
        UE_LOG(LogSaveSystem, Log,
            TEXT("DeleteSlot('%s', %d) — slot does not exist, nothing to delete"),
            *SlotName, UserIndex);
        return true; // 不存在即"删除成功"
    }

    const bool bResult = UGameplayStatics::DeleteGameInSlot(SlotName, UserIndex);

    if (bResult)
    {
        UE_LOG(LogSaveSystem, Log,
            TEXT("DeleteSlot('%s', %d) — deleted successfully"), *SlotName, UserIndex);
    }
    else
    {
        UE_LOG(LogSaveSystem, Error,
            TEXT("DeleteSlot('%s', %d) — failed (permissions or IO error?)"),
            *SlotName, UserIndex);
    }

    return bResult;
}

// ============================================================
// 叙事标记
// ============================================================

void USaveSystemSubsystem::CommitSeenNode(FName CharacterID, FName NodeID)
{
    // AC-3: 幂等前置检查 — LoadedSaveData 为空时直接返回
    if (LoadedSaveData == nullptr)
    {
        UE_LOG(LogSaveSystem, Error,
            TEXT("CommitSeenNode: LoadedSaveData is null — cannot commit node '%s'"),
            *NodeID.ToString());
        return;
    }

    // AC-3: 幂等检查 — NodeID 已存在则 no-op，不重复写盘
    if (LoadedSaveData->NarrativeData.SeenNodeIDs.Contains(NodeID))
    {
        UE_LOG(LogSaveSystem, Verbose,
            TEXT("CommitSeenNode — NodeID='%s' already seen, skipping (no-op)"),
            *NodeID.ToString());
        return;
    }

    // AC-5: 等待 FIFO 队列完成（防与 SaveToSlot 路径产生并发冲突）
    // ProcessNextWrite 在同一调用栈内同步执行，bWriteInProgress 为真
    // 意味着上层 SaveToSlot 正处于重试循环中；spin-wait 直到其完成。
    // NOTE: 此路径为防御性保护；正常 GameThread 调用序列不应触发此分支。
    while (bWriteInProgress)
    {
        FPlatformProcess::Sleep(0.001f); // 1 ms spin wait
    }

    // AC-1: 追加 NodeID 到 SeenNodeIDs 集合（TSet 自动去重）
    LoadedSaveData->NarrativeData.SeenNodeIDs.Add(NodeID);

    // AC-4: 重新计算 CRC32（数据变更后必须更新，保证落盘数据通过 ValidateChecksum）
    LoadedSaveData->CalculateChecksum();

    // TR-S11-003: 同步阻塞落盘 — same-frame persistence
    // 直接调用底层写入，绕过 FIFO 队列（CommitSeenNode 语义要求本帧内落盘）。
    // 不走 SaveToSlot/ProcessNextWrite 路径，避免额外 Checksum 覆算与队列延迟。
    bWriteInProgress = true;
    const bool bSuccess = UGameplayStatics::SaveGameToSlot(
        LoadedSaveData, DefaultSlotName, DefaultUserIndex);
    bWriteInProgress = false;

    if (!bSuccess)
    {
        UE_LOG(LogSaveSystem, Error,
            TEXT("CommitSeenNode FAILED: CharacterID='%s' NodeID='%s'"),
            *CharacterID.ToString(), *NodeID.ToString());
    }
    else
    {
        UE_LOG(LogSaveSystem, Verbose,
            TEXT("CommitSeenNode OK: CharacterID='%s' NodeID='%s' (SeenNodes: %d)"),
            *CharacterID.ToString(),
            *NodeID.ToString(),
            LoadedSaveData->NarrativeData.SeenNodeIDs.Num());
    }
}

// ============================================================
// 崩溃恢复
// ============================================================

bool USaveSystemSubsystem::WasLastSessionCrash() const
{
    return (LoadedSaveData != nullptr && LoadedSaveData->bRunInProgress);
}

FString USaveSystemSubsystem::GetCrashRecoveryRunID() const
{
    // TODO [E-002]: UObserverSaveGame 添加 CrashRecoveryRunID 字段后从此处读取
    if (!WasLastSessionCrash())
    {
        return FString();
    }
    // 暂时返回占位字符串；E-002 补充 CrashRecoveryRunID 字段后替换
    return TEXT("(run-id-pending-E-002)");
}

void USaveSystemSubsystem::ClearCrashFlag()
{
    if (LoadedSaveData == nullptr)
    {
        UE_LOG(LogSaveSystem, Warning,
            TEXT("ClearCrashFlag: LoadedSaveData is null — cannot clear crash flag"));
        return;
    }

    LoadedSaveData->bRunInProgress = false;

    UE_LOG(LogSaveSystem, Log,
        TEXT("ClearCrashFlag: bRunInProgress cleared — flushing to '%s'"),
        *DefaultSlotName);

    // 立即刷盘确保标记清除持久化，防止下次启动误判崩溃
    SaveToSlot(DefaultSlotName, DefaultUserIndex);
}

// ============================================================
// 自动存档定时器
// ============================================================

void USaveSystemSubsystem::StartAutoSaveTimer()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        UE_LOG(LogSaveSystem, Warning,
            TEXT("StartAutoSaveTimer: no valid World — timer not started"));
        return;
    }

    // 从 Config 读取间隔，Config 为 nullptr 时回退到 CDO 默认值
    const float Interval = (Config != nullptr)
        ? Config->AutoSaveIntervalSeconds
        : DefaultAutoSaveIntervalSeconds;

    // 若定时器已在运行，先清除再重新设置（防止双重触发）
    if (AutoSaveTimerHandle.IsValid())
    {
        World->GetTimerManager().ClearTimer(AutoSaveTimerHandle);
    }

    World->GetTimerManager().SetTimer(
        AutoSaveTimerHandle,
        FTimerDelegate::CreateLambda([this]()
        {
            SaveToSlot(DefaultSlotName, DefaultUserIndex);
        }),
        Interval,
        /*bLoop=*/true);

    bAutoSaveRunning = true;

    UE_LOG(LogSaveSystem, Log,
        TEXT("StartAutoSaveTimer: interval=%.1fs — timer started"), Interval);
}

void USaveSystemSubsystem::StopAutoSaveTimer()
{
    UWorld* World = GetWorld();
    if (World && AutoSaveTimerHandle.IsValid())
    {
        World->GetTimerManager().ClearTimer(AutoSaveTimerHandle);
        UE_LOG(LogSaveSystem, Log, TEXT("StopAutoSaveTimer: timer stopped"));
    }
    bAutoSaveRunning = false;
}

// ============================================================
// S-010: Config 加载
// ============================================================

void USaveSystemSubsystem::LoadConfigAsset()
{
    // ---- 优先级 1: 硬路径 Asset -----------------------------------
    //   LoadObject<> 在 Editor 和 Packaged 模式下均有效；
    //   路径约定来自 DataAsset 位置规范（USaveSystemConfig 头文件注释）。
    const TCHAR* HardPath = TEXT("/Game/Data/SaveSystem/DA_SaveSystem_Default");
    Config = LoadObject<USaveSystemConfig>(nullptr, HardPath);

    if (Config != nullptr)
    {
        UE_LOG(LogSaveSystem, Log,
            TEXT("LoadConfigAsset: loaded from hard path '%s'"), HardPath);
        return;
    }

    // ---- 优先级 2/3: Config UPROPERTY 已在编辑器赋值，或 CDO 回退 ----
    //   若此时 Config 仍为 nullptr（UPROPERTY 未赋值），
    //   所有调用方将通过三元判断回退到 CDO 静态常量。
    UE_LOG(LogSaveSystem, Warning,
        TEXT("LoadConfigAsset: '%s' not found — falling back to CDO defaults "
             "(AutoSaveInterval=%.0fs, MaxRetries=%d, RetryDelay=%.1fs)"),
        HardPath,
        DefaultAutoSaveIntervalSeconds,
        SaveRetryCount,
        SaveRetryDelaySeconds);
}

// ============================================================
// S-010: RunLoop 事件回调
// ============================================================

void USaveSystemSubsystem::OnHandleRunStarted(FRunConfig RunConfig)
{
    UE_LOG(LogSaveSystem, Log, TEXT("OnHandleRunStarted — setting crash sentinel + starting auto-save"));

    if (LoadedSaveData == nullptr)
    {
        UE_LOG(LogSaveSystem, Error,
            TEXT("OnHandleRunStarted: LoadedSaveData is null — cannot set bRunInProgress"));
        return;
    }

    // 1. 写入崩溃标记：若本次运行结束前进程被杀，下次启动可检测到崩溃
    LoadedSaveData->bRunInProgress = true;

    // 2. 立即刷盘持久化崩溃标记（AC-3: bRunInProgress 必须在本帧内落盘）
    SaveToSlot(DefaultSlotName, DefaultUserIndex);

    // 3. 启动周期性自动存档定时器
    StartAutoSaveTimer();

    UE_LOG(LogSaveSystem, Log,
        TEXT("OnHandleRunStarted: bRunInProgress=true, auto-save timer started (interval=%.1fs)"),
        (Config != nullptr) ? Config->AutoSaveIntervalSeconds : DefaultAutoSaveIntervalSeconds);
}

void USaveSystemSubsystem::OnHandleRunEnded(ERunResult Result, FRunConfig RunConfig)
{
    UE_LOG(LogSaveSystem, Log, TEXT("OnHandleRunEnded — stopping timer + clearing crash sentinel"));

    // 1. 停止自动存档定时器（防止运行结束后继续触发）
    StopAutoSaveTimer();

    if (LoadedSaveData == nullptr)
    {
        UE_LOG(LogSaveSystem, Error,
            TEXT("OnHandleRunEnded: LoadedSaveData is null — cannot clear bRunInProgress"));
        return;
    }

    // 2. 清除崩溃标记：本次运行正常结束
    LoadedSaveData->bRunInProgress = false;

    // 3. 最终全量存档（含 bRunInProgress=false，确保下次启动不误判崩溃）
    SaveToSlot(DefaultSlotName, DefaultUserIndex);

    UE_LOG(LogSaveSystem, Log,
        TEXT("OnHandleRunEnded: timer stopped, bRunInProgress cleared, final save enqueued"));
}

// ============================================================
// 存档数据访问
// ============================================================

UObserverSaveGame* USaveSystemSubsystem::GetLoadedSaveData() const
{
    // [AC-1] PostInit() 完成后 LoadedSaveData 保证非空
    return LoadedSaveData;
}

// ============================================================
// 内部实现 — InternalLoadFromSlot
// ============================================================

UObserverSaveGame* USaveSystemSubsystem::InternalLoadFromSlot(
    const FString& SlotName, int32 UserIndex)
{
    // ---- Step 1: 磁盘加载 ----------------------------------------
    USaveGame* RawSave = UGameplayStatics::LoadGameFromSlot(SlotName, UserIndex);

    // ---- Step 2: nullptr → 槽位不存在，返回 nullptr（由调用方决策）
    if (RawSave == nullptr)
    {
        // 不视为"损坏"，只是不存在；调用方（PostInit/LoadFromSlot）自行处理
        return nullptr;
    }

    // ---- Step 3: 类型转换验证 ------------------------------------
    UObserverSaveGame* SaveGame = Cast<UObserverSaveGame>(RawSave);
    if (SaveGame == nullptr)
    {
        UE_LOG(LogSaveSystem, Error,
            TEXT("InternalLoadFromSlot('%s'): Cast<UObserverSaveGame> failed — "
                 "unexpected save class '%s'. Treating as corrupted."),
            *SlotName,
            *RawSave->GetClass()->GetName());

        return HandleCorruptedSave(SlotName, UserIndex);
    }

    // ---- Step 4: Checksum 校验 ------------------------------------
    if (!SaveGame->ValidateChecksum())
    {
        UE_LOG(LogSaveSystem, Error,
            TEXT("InternalLoadFromSlot('%s'): Checksum mismatch — save is corrupted"),
            *SlotName);

        return HandleCorruptedSave(SlotName, UserIndex);
    }

    UE_LOG(LogSaveSystem, Log,
        TEXT("InternalLoadFromSlot('%s'): Checksum OK (0x%08X)"),
        *SlotName, SaveGame->Checksum);

    // ---- Step 5: 版本迁移 ----------------------------------------
    FSaveMigrator Migrator;
    if (!Migrator.MigrateIfNeeded(SaveGame))
    {
        UE_LOG(LogSaveSystem, Error,
            TEXT("InternalLoadFromSlot('%s'): MigrateIfNeeded failed "
                 "(v%d > current v%d, or migration chain broken). Treating as corrupted."),
            *SlotName,
            SaveGame->SaveVersion,
            UObserverSaveGame::CURRENT_SAVE_VERSION);

        return HandleCorruptedSave(SlotName, UserIndex);
    }

    // ---- Step 6: 崩溃标记检测 (仅日志，不自动清除) ----------------
    if (SaveGame->bRunInProgress)
    {
        UE_LOG(LogSaveSystem, Warning,
            TEXT("InternalLoadFromSlot('%s'): bRunInProgress == true — "
                 "last session may have crashed"),
            *SlotName);
        // 不在此处清除：ClearCrashFlag() 需在玩家确认崩溃恢复提示后调用
    }

    // ---- Step 7: 成功 — 缓存留给调用方，广播由调用方在缓存后执行 ---
    UE_LOG(LogSaveSystem, Log,
        TEXT("InternalLoadFromSlot('%s'): load complete "
             "(SaveVersion=%d, bRunInProgress=%s)"),
        *SlotName,
        SaveGame->SaveVersion,
        SaveGame->bRunInProgress ? TEXT("true") : TEXT("false"));

    return SaveGame;
}

// ============================================================
// 内部实现 — HandleCorruptedSave
// ============================================================

UObserverSaveGame* USaveSystemSubsystem::HandleCorruptedSave(
    const FString& SlotName, int32 UserIndex)
{
    // ---- 1. 尝试重命名损坏槽位（最佳努力，失败不 crash） ----------
    //   UE4 没有原生重命名 slot 的 API；
    //   策略: 加载原始字节 → 写入新名 → 删除原始槽
    //   若此过程任一步骤失败，记录日志后继续（不影响新游戏创建）

    const FString Timestamp    = FString::FromInt(static_cast<int32>(FDateTime::UtcNow().ToUnixTimestamp()));
    const FString CorruptedSlotName = FString::Printf(TEXT("%s_corrupted_%s"), *SlotName, *Timestamp);

    UE_LOG(LogSaveSystem, Warning,
        TEXT("HandleCorruptedSave: renaming '%s' → '%s'"),
        *SlotName, *CorruptedSlotName);

    // 尝试加载原始数据对象并写入损坏槽（保留现场用于调试）
    USaveGame* RawSave = UGameplayStatics::LoadGameFromSlot(SlotName, UserIndex);
    if (RawSave != nullptr)
    {
        if (UGameplayStatics::SaveGameToSlot(RawSave, CorruptedSlotName, UserIndex))
        {
            UE_LOG(LogSaveSystem, Log,
                TEXT("HandleCorruptedSave: backup saved to '%s'"), *CorruptedSlotName);

            // 删除损坏的原始槽
            UGameplayStatics::DeleteGameInSlot(SlotName, UserIndex);
        }
        else
        {
            UE_LOG(LogSaveSystem, Warning,
                TEXT("HandleCorruptedSave: failed to write backup '%s' — "
                     "original slot NOT deleted"),
                *CorruptedSlotName);
        }
    }
    else
    {
        UE_LOG(LogSaveSystem, Warning,
            TEXT("HandleCorruptedSave: could not reload '%s' for backup — skipping rename"),
            *SlotName);
    }

    // ---- 2. 广播 OnSaveCorrupted -----------------------------------
    OnSaveCorrupted.Broadcast();

    UE_LOG(LogSaveSystem, Warning,
        TEXT("HandleCorruptedSave: OnSaveCorrupted broadcast — creating fresh save"));

    // ---- 3. 创建干净的新存档并返回 ---------------------------------
    UObserverSaveGame* NewSave = NewObject<UObserverSaveGame>(GetTransientPackage());
    if (NewSave != nullptr)
    {
        NewSave->ResetToNewGame();
    }
    else
    {
        UE_LOG(LogSaveSystem, Fatal,
            TEXT("HandleCorruptedSave: NewObject<UObserverSaveGame> returned null — "
                 "critical allocation failure"));
    }

    return NewSave;
}

// ============================================================
// 内部实现 — ProcessNextWrite (FIFO 队列消费)
// ============================================================

void USaveSystemSubsystem::ProcessNextWrite()
{
    if (WriteQueue.Num() == 0)
    {
        bWriteInProgress = false;
        return;
    }

    bWriteInProgress = true;

    // 取出队首请求（FIFO）
    const FWriteRequest Req = WriteQueue[0];
    WriteQueue.RemoveAt(0);

    UE_LOG(LogSaveSystem, Log,
        TEXT("ProcessNextWrite: processing '%s' (remaining in queue: %d)"),
        *Req.SlotName, WriteQueue.Num());

    // ---- 执行带重试的写入 ----------------------------------------
    const bool bSuccess = ExecuteSaveToSlotWithRetry(Req.SlotName, Req.UserIndex);

    if (bSuccess)
    {
        UE_LOG(LogSaveSystem, Log,
            TEXT("ProcessNextWrite: '%s' written successfully"), *Req.SlotName);

        OnSaveComplete.Broadcast();
    }
    else
    {
        UE_LOG(LogSaveSystem, Error,
            TEXT("ProcessNextWrite: '%s' FAILED after %d retries — data NOT persisted"),
            *Req.SlotName, SaveRetryCount);
    }

    // ---- 处理队列中的下一个请求 ----------------------------------
    bWriteInProgress = false;

    if (WriteQueue.Num() > 0)
    {
        ProcessNextWrite();
    }
}

// ============================================================
// 内部实现 — ExecuteSaveToSlotWithRetry
// ============================================================

bool USaveSystemSubsystem::ExecuteSaveToSlotWithRetry(
    const FString& SlotName, int32 UserIndex)
{
    if (LoadedSaveData == nullptr)
    {
        UE_LOG(LogSaveSystem, Error,
            TEXT("ExecuteSaveToSlotWithRetry('%s'): LoadedSaveData is null"),
            *SlotName);
        return false;
    }

    // 从 Config 读取重试参数；Config 为 nullptr 时回退到静态常量
    const int32 MaxRetries  = (Config != nullptr) ? Config->MaxWriteRetries  : SaveRetryCount;
    const float RetryDelay  = (Config != nullptr) ? Config->RetryDelaySeconds : SaveRetryDelaySeconds;

    for (int32 Attempt = 1; Attempt <= MaxRetries; ++Attempt)
    {
        // 每次重试前重算 Checksum（元数据在第一次 SaveToSlot 中已更新）
        if (Attempt > 1)
        {
            LoadedSaveData->CalculateChecksum();

            UE_LOG(LogSaveSystem, Log,
                TEXT("ExecuteSaveToSlotWithRetry('%s'): retry %d/%d (sleeping %.1fs)"),
                *SlotName, Attempt, MaxRetries, RetryDelay);

            // TODO [E-003]: 迁移到异步写入后移除 Sleep
            FPlatformProcess::Sleep(RetryDelay);
        }

        const bool bOk = UGameplayStatics::SaveGameToSlot(
            LoadedSaveData, SlotName, UserIndex);

        if (bOk)
        {
            if (Attempt > 1)
            {
                UE_LOG(LogSaveSystem, Log,
                    TEXT("ExecuteSaveToSlotWithRetry('%s'): succeeded on attempt %d"),
                    *SlotName, Attempt);
            }
            return true;
        }

        UE_LOG(LogSaveSystem, Warning,
            TEXT("ExecuteSaveToSlotWithRetry('%s'): attempt %d/%d failed"),
            *SlotName, Attempt, MaxRetries);
    }

    return false;
}
