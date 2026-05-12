// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-011 — RunLoop Module Skeleton | S-012 — RunLoop 全局状态机 | S-013 — FRunConfig 构建和 OnRunStarted 广播
//        S-014 — RUN_END 10 步结算序列 | S-015 — ObservationProgress 和 IntelBonus
//        S-016 — 章节解锁管理（ChapterState + BestRatings 权威副本 + CheckAndApplyUnlocks）
// File:  RunLoop/Private/RunLoopManagerSubsystem.cpp
//
// 实现说明:
//   · S-012 实现 4 态状态机核心：TransitionTo() 集中守卫，对外暴露语义化触发器。
//   · S-013 新增 BuildRunConfig：从 DT_ChapterDefinitions 查表构建 FRunConfig，
//     计算 IntelBonusModifier（ObservationProgress 阈值判断）和 RunAttemptNumber。
//   · S-014 实现 10 步异步结算序列：BeginSettlement 广播 OnRunEnded 后进入等待阶段，
//     Tick 监控 S10 评分回调 + S03 叙事回调，5s 超时后使用 C 级默认值推进。
//     ContinueSettlement（Step 5-8）更新进度/章节状态/解锁，
//     FinalizeSettlement（Step 9-10）触发存档并跳转 Result 界面。
//   · S-015 新增 OnNarrativeTriggerReached：跨运行累加 ObservationProgress（每触发点 +15，
//     同一运行去重）；RequestStartRun 检查阈值，满额时写入 IntelBonusModifier 并重置进度；
//     成功结算 Step 5c 额外奖励 ObservationSuccessBonus（默认 +25）。
//   · 所有状态转换必须经过 TransitionTo()，禁止直接写 CurrentMacroState。
//   · Delegate 广播由各触发器方法负责，TransitionTo() 本身不广播。
//   · Initialize / PostInit 输出结构化日志，便于调试与 CI 验证。
//   · DataAsset 加载使用三级回退策略，确保无资产时也能正常运行（使用 CDO 默认值）。

#include "RunLoopManagerSubsystem.h"
#include "Engine/AssetManager.h"
#include "Misc/CoreDelegates.h"

// DECLARE_LOG_CATEGORY_EXTERN 在 .h 中声明，此处提供定义
DEFINE_LOG_CATEGORY(LogRunLoop);

// 默认 DataAsset 硬路径（项目统一约定路径）
static const FString DefaultConfigAssetPath =
    TEXT("/Game/Data/RunLoop/DA_RunLoop_Default");

// DT_ChapterDefinitions DataTable 硬路径
static const FString DefaultChapterDefinitionsTablePath =
    TEXT("/Game/Data/RunLoop/DT_ChapterDefinitions");

// BuildRunConfig DataTable 未命中时的安全回退 AreaID
// 使用非 NAME_None 值，防止 RequestStartRun 旧 API 中 AreaID 守卫误拒绝
static const FName FallbackAreaID = FName(TEXT("DefaultArea"));

// =============================================================================
// UGameInstanceSubsystem Interface
// =============================================================================

void URunLoopManagerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop] URunLoopManagerSubsystem::Initialize — 模块初始化开始"));

    // Step 1: 加载 DataAsset（三级回退）
    LoadConfigAsset();

    // Step 2 (S-013): 加载章节定义 DataTable
    LoadChapterDefinitionsTable();

    // Step 3: 将初始宏观状态设置为 Lobby（PostInit 调用之前的安全状态）
    CurrentMacroState = EGameMacroState::GMS_Lobby;

    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop] Initialize 完成 — 等待 PostInit(SaveData) 调用 [ADR-005 Step 2]"));
}

void URunLoopManagerSubsystem::Deinitialize()
{
    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop] URunLoopManagerSubsystem::Deinitialize — 模块反初始化"));

    // TODO (S-012): 解绑所有外部委托监听（OnLoadComplete 等）。
    // TODO (S-012): 如果运行中途被强制销毁，广播 RR_Abandoned 以确保状态一致性。

    Super::Deinitialize();
}

// =============================================================================
// ADR-005 Step 2: 存档驱动初始化
// =============================================================================

void URunLoopManagerSubsystem::PostInit(const FProgressSaveData& SaveData)
{
    if (bPostInitCalled)
    {
        UE_LOG(LogRunLoop, Warning,
            TEXT("[RunLoop] PostInit 被重复调用，忽略（SaveVersion=%d）"),
            SaveData.SaveVersion);
        return;
    }

    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop] PostInit 开始 — SaveVersion=%d, TotalRuns=%d, TotalSuccess=%d"),
        SaveData.SaveVersion,
        SaveData.TotalRunCount,
        SaveData.TotalSuccessCount);

    // Step 1: 从存档数据重建大厅菜单快照
    RebuildLobbyMenuData(SaveData);

    // Step 2 (S-013): 初始化进度追踪状态
    ObservationProgress  = SaveData.ObservationProgress;
    CompletionCounts     = SaveData.CompletionCounts;
    ChapterStates        = SaveData.ChapterStates;
    TotalRunsAttempted   = SaveData.TotalRunCount;

    // Step 3: 确认宏观状态为 GMS_Lobby（S-012 验收标准：PostInit 末尾确认状态）
    //         使用直接赋值而非 TransitionTo，因为 TransitionTo 守卫需要从已知合法前驱状态跳转。
    //         PostInit 是从"未初始化"进入 GMS_Lobby 的唯一路径，不经过状态机守卫。
    CurrentMacroState = EGameMacroState::GMS_Lobby;
    bPostInitCalled = true;

    // 确认：PostInit 末尾状态必须为 GMS_Lobby（AC-1 验收条件）
    check(CurrentMacroState == EGameMacroState::GMS_Lobby);

    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop] PostInit 完成 — MacroState=GMS_Lobby [已确认], AvailableCharacters=%d, "
             "ObservationProgress=%.1f, TotalRunsAttempted=%d"),
        CachedLobbyMenuData.AvailableCharacters.Num(),
        ObservationProgress,
        TotalRunsAttempted);

    // TODO (S-013): 校验 SaveData.SaveVersion，若需要版本迁移则调用 S11 迁移接口。
}

// =============================================================================
// 状态查询 API
// =============================================================================

EGameMacroState URunLoopManagerSubsystem::GetCurrentMacroState() const
{
    return CurrentMacroState;
}

const FRunConfig& URunLoopManagerSubsystem::GetCurrentRunConfig() const
{
    return CurrentRunConfig;
}

bool URunLoopManagerSubsystem::IsRunActive() const
{
    return CurrentMacroState == EGameMacroState::GMS_RunActive;
}

FLobbyMenuData URunLoopManagerSubsystem::GetLobbyMenuData() const
{
    return CachedLobbyMenuData;
}

// =============================================================================
// S-013: BuildRunConfig — DataTable 查表构建 FRunConfig
// =============================================================================

FRunConfig URunLoopManagerSubsystem::BuildRunConfig(FName InCharacterID, int32 InChapterIdx) const
{
    FRunConfig Result;
    Result.CharacterID  = InCharacterID;
    Result.ChapterIndex = InChapterIdx;

    // -------------------------------------------------------------------
    // 1. DataTable 查表：行键格式 "[CharacterID]_[ChapterIdx]"
    // -------------------------------------------------------------------
    const FString RowKeyStr = FString::Printf(TEXT("%s_%d"),
        *InCharacterID.ToString(), InChapterIdx);
    const FName RowKey(*RowKeyStr);

    bool bTableHit = false;

    if (ChapterDefinitionsTable != nullptr)
    {
        static const FString ContextString(TEXT("BuildRunConfig"));
        const FChapterDefinitionRow* Row =
            ChapterDefinitionsTable->FindRow<FChapterDefinitionRow>(RowKey, ContextString, /*bWarnIfRowMissing=*/false);

        if (Row != nullptr)
        {
            bTableHit = true;
            Result.TimeOfDay             = Row->TimeOfDay;
            Result.TargetDurationSeconds = Row->TargetDurationSeconds;
            Result.PhaseDefinitions      = Row->PhaseDefinitions;
            Result.AreaID                = Row->AreaID;

            UE_LOG(LogRunLoop, Log,
                TEXT("[RunLoop] BuildRunConfig — DataTable 命中，行键=%s, "
                     "TimeOfDay=%d, Duration=%.1f, PhaseCount=%d, AreaID=%s"),
                *RowKeyStr,
                static_cast<int32>(Row->TimeOfDay),
                Row->TargetDurationSeconds,
                Row->PhaseDefinitions.Num(),
                *Row->AreaID.ToString());
        }
        else
        {
            UE_LOG(LogRunLoop, Error,
                TEXT("[RunLoop] BuildRunConfig — DataTable 行未命中！"
                     "行键=%s (CharacterID=%s, ChapterIdx=%d)。"
                     "使用安全默认值，AreaID 回退为 DefaultArea。"
                     "请检查 DT_ChapterDefinitions 是否包含此行。"),
                *RowKeyStr,
                *InCharacterID.ToString(),
                InChapterIdx);
        }
    }
    else
    {
        UE_LOG(LogRunLoop, Error,
            TEXT("[RunLoop] BuildRunConfig — ChapterDefinitionsTable 为空！"
                 "CharacterID=%s, ChapterIdx=%d。"
                 "使用安全默认值，AreaID 回退为 DefaultArea。"
                 "请在编辑器中为 ChapterDefinitionsTable 赋值，或确保 DT_ChapterDefinitions 存在于 /Game/Data/RunLoop/。"),
            *InCharacterID.ToString(),
            InChapterIdx);
    }

    // DataTable 未命中或表为空时，AreaID 回退为 FallbackAreaID（防止 NAME_None 守卫误拒）
    if (!bTableHit)
    {
        Result.AreaID = FallbackAreaID;
    }

    // -------------------------------------------------------------------
    // 2. IntelBonusModifier 计算
    //    ObservationProgress >= Config->ObservationProgressThreshold → IntelBonusModifier
    //    否则 → 0.0f
    // -------------------------------------------------------------------
    {
        const URunLoopConfig* Cfg = (Config != nullptr)
            ? Config
            : GetDefault<URunLoopConfig>();

        Result.IntelBonusModifier = (ObservationProgress >= Cfg->ObservationProgressThreshold)
            ? Cfg->IntelBonusModifier
            : 0.0f;

        UE_LOG(LogRunLoop, Log,
            TEXT("[RunLoop] BuildRunConfig — IntelBonusModifier=%.3f "
                 "(ObservationProgress=%.1f, Threshold=%.1f)"),
            Result.IntelBonusModifier,
            ObservationProgress,
            Cfg->ObservationProgressThreshold);
    }

    // -------------------------------------------------------------------
    // 3. RunAttemptNumber（1-based）= TotalRunsAttempted + 1
    // -------------------------------------------------------------------
    Result.RunAttemptNumber = TotalRunsAttempted + 1;

    // -------------------------------------------------------------------
    // 4. ObservationProgressSnapshot — 快照当前进度值
    // -------------------------------------------------------------------
    Result.ObservationProgressSnapshot = ObservationProgress;

    return Result;
}

// =============================================================================
// 运行控制 API — S-013 新主 API：RequestStartRun(FName, int32)
// =============================================================================

bool URunLoopManagerSubsystem::RequestStartRun(FName CharacterID, int32 ChapterIdx)
{
    // --- 守卫 1: 当前状态必须是 GMS_Lobby ---
    if (CurrentMacroState != EGameMacroState::GMS_Lobby)
    {
        UE_LOG(LogRunLoop, Warning,
            TEXT("[RunLoop] RequestStartRun(FName,int32) 被拒绝 — 当前状态不是 GMS_Lobby (当前: %d)。"
                 "只有在大厅状态下才能开始新运行。"),
            static_cast<int32>(CurrentMacroState));
        return false;
    }

    // --- 守卫 2: CharacterID 必须有效 ---
    if (CharacterID == NAME_None)
    {
        UE_LOG(LogRunLoop, Warning,
            TEXT("[RunLoop] RequestStartRun(FName,int32) 被拒绝 — CharacterID 为 NAME_None。"
                 "大厅选择界面必须传入有效角色 ID。"));
        return false;
    }

    // --- 守卫 3: 章节状态必须 >= CS_Available（软检查——章节状态未初始化时视为可用）---
    {
        const TArray<EChapterState>* StateArray = ChapterStates.Find(CharacterID);
        if (StateArray != nullptr && StateArray->IsValidIndex(ChapterIdx))
        {
            const EChapterState CState = (*StateArray)[ChapterIdx];
            if (CState < EChapterState::CS_Available)
            {
                UE_LOG(LogRunLoop, Warning,
                    TEXT("[RunLoop] RequestStartRun(FName,int32) 被拒绝 — "
                         "章节未解锁 (CharacterID=%s, ChapterIdx=%d, State=%d < CS_Available)。"
                         "请先完成前置章节解锁条件。"),
                    *CharacterID.ToString(),
                    ChapterIdx,
                    static_cast<int32>(CState));
                return false;
            }
        }
        // 章节状态未初始化（PostInit 尚未调用或首次游玩）时放行，允许继续
    }

    // --- 构建 RunConfig ---
    FRunConfig RunConfig = BuildRunConfig(CharacterID, ChapterIdx);

    // --- S-015 AC-5/AC-6: 情报加成检查与消耗 ---
    //     BuildRunConfig 已快照了 ObservationProgress，此处通过 ConsumeIntelBonus
    //     写入最终的 IntelBonusModifier 并在满额时重置进度
    ConsumeIntelBonus(RunConfig);

    // --- S-015 AC-2: 清空本次运行的触发记录 ---
    ResetRunTriggers();

    // --- 执行状态转换 ---
    CurrentRunConfig = RunConfig;

    if (!TransitionTo(EGameMacroState::GMS_RunActive))
    {
        CurrentRunConfig = FRunConfig{};
        return false;
    }

    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop] 运行开始 (S-013 API) — CharacterID=%s, AreaID=%s, "
             "Chapter=%d, TimeOfDay=%d, AttemptNo=%d, IntelBonus=%.3f"),
        *RunConfig.CharacterID.ToString(),
        *RunConfig.AreaID.ToString(),
        RunConfig.ChapterIndex,
        static_cast<int32>(RunConfig.TimeOfDay),
        RunConfig.RunAttemptNumber,
        RunConfig.IntelBonusModifier);

    // --- 广播运行开始事件 ---
    OnRunStarted.Broadcast(CurrentRunConfig);

    return true;
}


bool URunLoopManagerSubsystem::RequestStartRun(const FRunConfig& InConfig)
{
    // --- 守卫 1: 当前状态必须是 GMS_Lobby ---
    if (CurrentMacroState != EGameMacroState::GMS_Lobby)
    {
        UE_LOG(LogRunLoop, Warning,
            TEXT("[RunLoop] RequestStartRun 被拒绝 — 当前状态不是 GMS_Lobby (当前: %d)。"
                 "只有在大厅状态下才能开始新运行。"),
            static_cast<int32>(CurrentMacroState));
        return false;
    }

    // --- 守卫 2: InConfig.CharacterID 必须有效 ---
    if (InConfig.CharacterID == NAME_None)
    {
        UE_LOG(LogRunLoop, Warning,
            TEXT("[RunLoop] RequestStartRun 被拒绝 — InConfig.CharacterID 为 NAME_None。"
                 "大厅选择界面必须传入有效角色 ID。"));
        return false;
    }

    // --- 守卫 3: InConfig.AreaID 必须有效 ---
    if (InConfig.AreaID == NAME_None)
    {
        UE_LOG(LogRunLoop, Warning,
            TEXT("[RunLoop] RequestStartRun 被拒绝 — InConfig.AreaID 为 NAME_None。"
                 "大厅选择界面必须传入有效区域 ID。"));
        return false;
    }

    // --- 执行状态转换 ---
    CurrentRunConfig = InConfig;

    if (!TransitionTo(EGameMacroState::GMS_RunActive))
    {
        // TransitionTo 内部已输出 Warning，此处仅重置快照并返回
        CurrentRunConfig = FRunConfig{};
        return false;
    }

    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop] 运行开始 — CharacterID=%s, AreaID=%s, Chapter=%d, TimeOfDay=%d, AttemptNo=%d"),
        *InConfig.CharacterID.ToString(),
        *InConfig.AreaID.ToString(),
        InConfig.ChapterIndex,
        static_cast<int32>(InConfig.TimeOfDay),
        InConfig.RunAttemptNumber);

    // --- 广播运行开始事件 ---
    OnRunStarted.Broadcast(CurrentRunConfig);

    return true;
}

void URunLoopManagerSubsystem::HandleMissionSuccess(FName TriggerID, float DetectionLevel)
{
    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop] HandleMissionSuccess — TriggerID=%s, DetectionLevel=%.3f"),
        *TriggerID.ToString(),
        DetectionLevel);

    EndRunWithResult(ERunResult::RR_Success);
}

void URunLoopManagerSubsystem::HandleMissionFailed(EMissionFailReason Reason)
{
    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop] HandleMissionFailed — Reason=%d"),
        static_cast<int32>(Reason));

    EndRunWithResult(ERunResult::RR_Fail);
}

void URunLoopManagerSubsystem::HandleRunAbandoned()
{
    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop] HandleRunAbandoned — 玩家主动放弃运行"));

    EndRunWithResult(ERunResult::RR_Abandoned);
}

void URunLoopManagerSubsystem::HandleResultDismissed()
{
    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop] HandleResultDismissed — 玩家关闭结果界面，准备返回大厅"));

    if (!TransitionTo(EGameMacroState::GMS_Lobby))
    {
        // TransitionTo 内部已输出 Warning
        return;
    }

    // 重置运行配置快照（返回大厅后不再持有上一次的运行数据）
    CurrentRunConfig = FRunConfig{};

    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop] 已返回大厅 — MacroState=GMS_Lobby, RunConfig 已重置"));
}

void URunLoopManagerSubsystem::RequestEndRun(ERunResult Result)
{
    // 向后兼容：转发到对应的语义化触发器
    switch (Result)
    {
    case ERunResult::RR_Success:
        HandleMissionSuccess(NAME_None, 0.0f);
        break;
    case ERunResult::RR_Fail:
        HandleMissionFailed(EMissionFailReason::MFR_Detected);
        break;
    case ERunResult::RR_Abandoned:
        HandleRunAbandoned();
        break;
    default:
        UE_LOG(LogRunLoop, Warning,
            TEXT("[RunLoop] RequestEndRun: 未知 ERunResult 值 %d，已忽略"),
            static_cast<int32>(Result));
        break;
    }
}

// =============================================================================
// 私有工具方法
// =============================================================================

bool URunLoopManagerSubsystem::TransitionTo(EGameMacroState NewState)
{
    const EGameMacroState OldState = CurrentMacroState;

    // ------------------------------------------------------------------
    // 守卫矩阵 — 只允许以下 4 条合法边：
    //   GMS_Lobby      → GMS_RunActive
    //   GMS_RunActive  → GMS_RunEnd
    //   GMS_RunEnd     → GMS_Result
    //   GMS_Result     → GMS_Lobby
    // ------------------------------------------------------------------
    bool bTransitionAllowed = false;

    switch (OldState)
    {
    case EGameMacroState::GMS_Lobby:
        bTransitionAllowed = (NewState == EGameMacroState::GMS_RunActive);
        break;
    case EGameMacroState::GMS_RunActive:
        bTransitionAllowed = (NewState == EGameMacroState::GMS_RunEnd);
        break;
    case EGameMacroState::GMS_RunEnd:
        bTransitionAllowed = (NewState == EGameMacroState::GMS_Result);
        break;
    case EGameMacroState::GMS_Result:
        bTransitionAllowed = (NewState == EGameMacroState::GMS_Lobby);
        break;
    default:
        bTransitionAllowed = false;
        break;
    }

    if (!bTransitionAllowed)
    {
        UE_LOG(LogRunLoop, Warning,
            TEXT("[RunLoop] TransitionTo: 非法状态转换被拒绝 — %d → %d。"
                 "合法路径: Lobby→RunActive→RunEnd→Result→Lobby。"),
            static_cast<int32>(OldState),
            static_cast<int32>(NewState));
        return false;
    }

    CurrentMacroState = NewState;

    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop] 状态转换成功 — %d → %d"),
        static_cast<int32>(OldState),
        static_cast<int32>(NewState));

    return true;
}

void URunLoopManagerSubsystem::TransitionToResult()
{
    if (!TransitionTo(EGameMacroState::GMS_Result))
    {
        // TransitionTo 内部已输出 Warning
        return;
    }

    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop] TransitionToResult — 进入结果展示阶段，等待玩家确认"));

    // TODO (S-013): 通知 S08 UISystem 可以安全显示结果界面。
}

void URunLoopManagerSubsystem::EndRunWithResult(ERunResult Result)
{
    // 守卫：仅从 GMS_RunActive 允许结束运行
    if (CurrentMacroState != EGameMacroState::GMS_RunActive)
    {
        UE_LOG(LogRunLoop, Warning,
            TEXT("[RunLoop] EndRunWithResult 被拒绝 — 当前状态不是 GMS_RunActive (当前: %d)。"
                 "只有在运行激活状态下才能结束运行。"),
            static_cast<int32>(CurrentMacroState));
        return;
    }

    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop] 运行结束 — Result=%d, CharacterID=%s, Chapter=%d"),
        static_cast<int32>(Result),
        *CurrentRunConfig.CharacterID.ToString(),
        CurrentRunConfig.ChapterIndex);

    // 执行 RUN_ACTIVE → RUN_END 转换
    if (!TransitionTo(EGameMacroState::GMS_RunEnd))
    {
        // 理论上不会走到这里（上方已检查 GMS_RunActive），但防御性保留
        return;
    }

    // 广播运行结束事件（S03 叙事结算，S10 评分计算触发）
    // S-014: BeginSettlement 内部负责广播 OnRunEnded 并启动结算序列
    BeginSettlement(Result);
}

// =============================================================================
// S-014: Tick — 结算超时检查
// =============================================================================

void URunLoopManagerSubsystem::Tick(float DeltaTime)
{
    // 结算未进行时提前退出，避免每帧无效开销
    if (!bSettlementInProgress)
    {
        return;
    }

    SettlementTimeoutTimer += DeltaTime;

    // ------------------------------------------------------------------
    // 超时路径：5s 后若任意回调仍未到达，使用安全默认值强制推进
    // ------------------------------------------------------------------
    if (SettlementTimeoutTimer >= SETTLEMENT_TIMEOUT)
    {
        UE_LOG(LogRunLoop, Warning,
            TEXT("[RunLoop][Settlement] 超时（%.1fs）！"
                 "bRatingReceived=%d, bNarrativeSettlementComplete=%d。"
                 "使用默认值（RG_C 评级）继续结算。"),
            SettlementTimeoutTimer,
            static_cast<int32>(bRatingReceived),
            static_cast<int32>(bNarrativeSettlementComplete));

        if (!bRatingReceived)
        {
            // 超时默认：C 级评级
            PendingRatingData = FRatingData{};
            PendingRatingData.Grade = ERatingGrade::RG_C;
            bRatingReceived = true;
        }

        if (!bNarrativeSettlementComplete)
        {
            bNarrativeSettlementComplete = true;
        }

        ContinueSettlement();
        return;
    }

    // ------------------------------------------------------------------
    // 正常路径：两个前置条件均满足 → 推进结算
    // ------------------------------------------------------------------
    if (bRatingReceived && bNarrativeSettlementComplete)
    {
        UE_LOG(LogRunLoop, Log,
            TEXT("[RunLoop][Settlement] 两路回调均已到达（耗时 %.2fs），继续结算。"),
            SettlementTimeoutTimer);

        ContinueSettlement();
    }
}

// =============================================================================
// S-014: 结算序列实现
// =============================================================================

void URunLoopManagerSubsystem::BeginSettlement(ERunResult Result)
{
    // ----------------------------------------------------------------
    // Step 1: 记录 PendingRunResult
    // ----------------------------------------------------------------
    PendingRunResult = Result;

    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop][Settlement] Step 1 — PendingRunResult=%d (0=Success,1=Fail,2=Abandoned)"),
        static_cast<int32>(PendingRunResult));

    // ----------------------------------------------------------------
    // Step 2: TotalRunsAttempted++
    //   · 所有结果（Success / Fail / Abandoned）均计入总尝试次数
    // ----------------------------------------------------------------
    ++TotalRunsAttempted;

    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop][Settlement] Step 2 — TotalRunsAttempted=%d"),
        TotalRunsAttempted);

    // ----------------------------------------------------------------
    // Step 3: 广播 OnRunEnded → 触发 S03 叙事结算 + S10 评分计算
    //   · 广播后立刻设置结算标志与计时器，进入 Tick 等待阶段
    // ----------------------------------------------------------------
    bRatingReceived            = false;
    bNarrativeSettlementComplete = false;
    SettlementTimeoutTimer     = 0.0f;
    PendingUnlockQueue.Empty();

    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop][Settlement] Step 3 — 广播 OnRunEnded，等待 S10 + S03 回调..."));

    OnRunEnded.Broadcast(PendingRunResult, CurrentRunConfig);

    // 标志位在广播之后设置，确保 OnRunEnded 监听器同帧触发不提前进入 ContinueSettlement
    bSettlementInProgress = true;

    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop][Settlement] Step 3 完成 — bSettlementInProgress=true，超时保护 %.1fs"),
        SETTLEMENT_TIMEOUT);
}

void URunLoopManagerSubsystem::OnRatingReceived(FRatingData RatingData)
{
    if (!bSettlementInProgress)
    {
        UE_LOG(LogRunLoop, Warning,
            TEXT("[RunLoop][Settlement] OnRatingReceived 在结算未进行时被调用，已忽略。"));
        return;
    }

    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop][Settlement] Step 4a — S10 评分回调到达，Grade=%d"),
        static_cast<int32>(RatingData.Grade));

    PendingRatingData = RatingData;
    bRatingReceived   = true;
    // Tick 在下一帧检测到双条件满足后推进
}

void URunLoopManagerSubsystem::OnNarrativeSettlementComplete()
{
    if (!bSettlementInProgress)
    {
        UE_LOG(LogRunLoop, Warning,
            TEXT("[RunLoop][Settlement] OnNarrativeSettlementComplete 在结算未进行时被调用，已忽略。"));
        return;
    }

    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop][Settlement] Step 4b — S03 叙事结算回调到达"));

    bNarrativeSettlementComplete = true;
    // Tick 在下一帧检测到双条件满足后推进
}

void URunLoopManagerSubsystem::ContinueSettlement()
{
    // 防止重复调用（超时路径与正常路径竞争时的防御）
    if (!bSettlementInProgress)
    {
        return;
    }

    // 立刻清除标志，防止 Tick 在同帧再次进入
    bSettlementInProgress = false;

    const URunLoopConfig* Cfg = (Config != nullptr) ? Config : GetDefault<URunLoopConfig>();

    const FName CharID   = CurrentRunConfig.CharacterID;
    const int32 ChapIdx  = CurrentRunConfig.ChapterIndex;

    // ----------------------------------------------------------------
    // Step 5: 成功时更新通关次数、最佳评级、观察进度
    // ----------------------------------------------------------------
    if (PendingRunResult == ERunResult::RR_Success)
    {
        // 5a — CompletionCount++
        TArray<int32>& Counts = CompletionCounts.FindOrAdd(CharID);
        if (!Counts.IsValidIndex(ChapIdx))
        {
            Counts.SetNumZeroed(ChapIdx + 1);
        }
        ++Counts[ChapIdx];

        UE_LOG(LogRunLoop, Log,
            TEXT("[RunLoop][Settlement] Step 5a — CompletionCount[%s][%d]=%d"),
            *CharID.ToString(), ChapIdx, Counts[ChapIdx]);

        // 5b — 更新最佳评级（仅升级，不降级）
        //   ERatingGrade 值越小等级越高（RG_S=0 > RG_A=1 > ... > RG_Fail=4）
        //   因此新评级优于当前最佳的条件为 newGrade < currentBest
        TArray<ERatingGrade>& LocalBestRatings = CachedLobbyMenuData.BestRatings.FindOrAdd(CharID);
        if (!LocalBestRatings.IsValidIndex(ChapIdx))
        {
            LocalBestRatings.SetNum(ChapIdx + 1, false);
            LocalBestRatings[ChapIdx] = ERatingGrade::RG_Fail;  // 初始最差，任何完成都可更新
        }
        if (PendingRatingData.Grade < LocalBestRatings[ChapIdx])
        {
            LocalBestRatings[ChapIdx] = PendingRatingData.Grade;
            UE_LOG(LogRunLoop, Log,
                TEXT("[RunLoop][Settlement] Step 5b — BestRating 更新为 Grade=%d"),
                static_cast<int32>(PendingRatingData.Grade));
        }

        // 5c — ObservationProgress 成功加成（S-015 AC-7: 失败/放弃时不调用此分支）
        ApplySuccessBonus();
    }
    else
    {
        // FAIL / ABANDONED：TotalRunsAttempted 已在 Step 2 递增，此处仅记录日志
        UE_LOG(LogRunLoop, Log,
            TEXT("[RunLoop][Settlement] Step 5 — 非成功结果（Result=%d），跳过通关计数与进度累积"),
            static_cast<int32>(PendingRunResult));
    }

    // ----------------------------------------------------------------
    // Step 6: 更新 ChapterState
    //   · SUCCESS + 任意评级   → Available → Completed
    //   · SUCCESS + S 评级    → Completed → Mastered
    // ----------------------------------------------------------------
    if (PendingRunResult == ERunResult::RR_Success)
    {
        TArray<EChapterState>& States = ChapterStates.FindOrAdd(CharID);
        if (!States.IsValidIndex(ChapIdx))
        {
            States.SetNum(ChapIdx + 1, false);
            States[ChapIdx] = EChapterState::CS_Available;
        }

        const EChapterState OldState = States[ChapIdx];

        if (States[ChapIdx] == EChapterState::CS_Available)
        {
            States[ChapIdx] = EChapterState::CS_Completed;
        }

        // S 评级额外晋升到 Mastered
        if (PendingRatingData.Grade == ERatingGrade::RG_S
            && States[ChapIdx] == EChapterState::CS_Completed)
        {
            States[ChapIdx] = EChapterState::CS_Mastered;
        }

        // 同步更新大厅快照
        TArray<EChapterState>& LobbStates = CachedLobbyMenuData.ChapterStates.FindOrAdd(CharID);
        if (!LobbStates.IsValidIndex(ChapIdx))
        {
            LobbStates.SetNum(ChapIdx + 1, false);
        }
        LobbStates[ChapIdx] = States[ChapIdx];

        UE_LOG(LogRunLoop, Log,
            TEXT("[RunLoop][Settlement] Step 6 — ChapterState[%s][%d]: %d → %d"),
            *CharID.ToString(), ChapIdx,
            static_cast<int32>(OldState),
            static_cast<int32>(States[ChapIdx]));
    }

    // ----------------------------------------------------------------
    // Step 7: 检查解锁条件 → 填充 PendingUnlockQueue
    // ----------------------------------------------------------------
    CheckAndApplyUnlocks();

    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop][Settlement] Step 7 — 检查解锁完成，待广播解锁数: %d"),
        PendingUnlockQueue.Num());

    // ----------------------------------------------------------------
    // Step 8: 广播每个解锁项
    // ----------------------------------------------------------------
    for (const FUnlockData& Unlock : PendingUnlockQueue)
    {
        UE_LOG(LogRunLoop, Log,
            TEXT("[RunLoop][Settlement] Step 8 — 广播 OnUnlockTriggered: %s"),
            *Unlock.UnlockID.ToString());
        OnUnlockTriggered.Broadcast(Unlock);
    }

    FinalizeSettlement();
}

void URunLoopManagerSubsystem::FinalizeSettlement()
{
    // ----------------------------------------------------------------
    // Step 9: 触发 S11 存档
    //   · S11 集成前为占位实现，仅输出日志
    //   · TODO (S-014→S11): GetGameInstance()->GetSubsystem<US11SaveSubsystem>()->SaveToSlot(0)
    // ----------------------------------------------------------------
    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop][Settlement] Step 9 — 触发 S11 存档（TODO: S11 集成后实现）"));

    // TODO (S-014): 调用 S11 子系统执行实际存档。
    // TODO (S-014): 调用 StopAutoSaveTimer（S11 集成后实现）。

    // ----------------------------------------------------------------
    // Step 10: 跳转 Result 界面，重置结算守卫
    // ----------------------------------------------------------------
    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop][Settlement] Step 10 — 结算完成，调用 TransitionToResult()"));

    TransitionToResult();

    // bSettlementInProgress 已在 ContinueSettlement 入口清除，此处无需重置
}

// S-016: CheckAndApplyUnlocks 正式实现见文件末尾

// =============================================================================
// 私有工具方法
// =============================================================================

void URunLoopManagerSubsystem::LoadConfigAsset()
{
    // 三级回退策略:
    //   优先级 1: 硬路径资产 /Game/Data/RunLoop/DA_RunLoop_Default
    //   优先级 2: 编辑器中通过 UPROPERTY 赋值的 Config 引用
    //   优先级 3: CDO 默认值（Config == nullptr 时使用 GetDefault<URunLoopConfig>()）

    // 尝试优先级 1: 硬路径加载
    if (Config == nullptr)
    {
        Config = Cast<URunLoopConfig>(
            StaticLoadObject(URunLoopConfig::StaticClass(), nullptr, *DefaultConfigAssetPath));

        if (Config != nullptr)
        {
            UE_LOG(LogRunLoop, Log,
                TEXT("[RunLoop] DataAsset 加载成功（优先级1 硬路径）: %s"),
                *DefaultConfigAssetPath);
            return;
        }

        UE_LOG(LogRunLoop, Warning,
            TEXT("[RunLoop] 优先级1 硬路径加载失败，路径不存在: %s"),
            *DefaultConfigAssetPath);
    }
    else
    {
        // Config 已由编辑器 UPROPERTY 赋值（优先级 2）
        UE_LOG(LogRunLoop, Log,
            TEXT("[RunLoop] DataAsset 使用编辑器赋值（优先级2 UPROPERTY）: %s"),
            *Config->GetName());
        return;
    }

    // 优先级 3: 回退到 CDO 默认值
    // Config 保持 nullptr，调用方通过 GetDefault<URunLoopConfig>() 获取默认值。
    // 在实际使用时，应始终通过辅助方法访问 Config（检查 nullptr 并回退到 CDO）。
    UE_LOG(LogRunLoop, Warning,
        TEXT("[RunLoop] 回退至 CDO 默认值（优先级3）— 建议在编辑器中创建并指定 DataAsset"));

    // TODO (S-012): 将此警告提升为 Editor 通知，提示设计师配置 DataAsset。
}

void URunLoopManagerSubsystem::LoadChapterDefinitionsTable()
{
    // 仅在表尚未由编辑器 UPROPERTY 赋值时尝试硬路径加载
    if (ChapterDefinitionsTable == nullptr)
    {
        ChapterDefinitionsTable = Cast<UDataTable>(
            StaticLoadObject(UDataTable::StaticClass(), nullptr, *DefaultChapterDefinitionsTablePath));

        if (ChapterDefinitionsTable != nullptr)
        {
            UE_LOG(LogRunLoop, Log,
                TEXT("[RunLoop] DT_ChapterDefinitions 加载成功（硬路径）: %s"),
                *DefaultChapterDefinitionsTablePath);
        }
        else
        {
            UE_LOG(LogRunLoop, Warning,
                TEXT("[RunLoop] DT_ChapterDefinitions 加载失败，路径不存在: %s。"
                     "BuildRunConfig 将使用安全默认值回退（AreaID=DefaultArea）。"
                     "请在编辑器中创建并指定 DataTable，或将资产放至约定路径。"),
                *DefaultChapterDefinitionsTablePath);
        }
    }
    else
    {
        UE_LOG(LogRunLoop, Log,
            TEXT("[RunLoop] DT_ChapterDefinitions 使用编辑器赋值（UPROPERTY）: %s"),
            *ChapterDefinitionsTable->GetName());
    }
}

void URunLoopManagerSubsystem::RebuildLobbyMenuData(const FProgressSaveData& SaveData)
{
    // TODO (S-012): 从 SaveData.ChapterStates 重建 CachedLobbyMenuData.ChapterStates。
    // TODO (S-012): 从 SaveData.BestRatings 重建 CachedLobbyMenuData.BestRatings。
    // TODO (S-012): 遍历所有 CharacterID，将已解锁的角色填入 AvailableCharacters。
    //              解锁条件: CompletionCounts[PrevCharID].Last() >= MinChapterCompletion。

    // 骨架实现: 将所有出现在存档中的角色视为已解锁（正式逻辑见 TODO）
    CachedLobbyMenuData = FLobbyMenuData{};

    for (const auto& Pair : SaveData.ChapterStates)
    {
        CachedLobbyMenuData.AvailableCharacters.AddUnique(Pair.Key);
        CachedLobbyMenuData.ChapterStates.Add(Pair.Key, Pair.Value);
    }

    for (const auto& Pair : SaveData.BestRatings)
    {
        CachedLobbyMenuData.BestRatings.Add(Pair.Key, Pair.Value);
    }

    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop] RebuildLobbyMenuData 完成（骨架逻辑）— 角色数: %d"),
        CachedLobbyMenuData.AvailableCharacters.Num());
}

// =============================================================================
// S-015: ObservationProgress 查询 & 辅助方法实现
// =============================================================================

bool URunLoopManagerSubsystem::IsIntelBonusReady() const
{
    const URunLoopConfig* Cfg = (Config != nullptr) ? Config : GetDefault<URunLoopConfig>();
    return ObservationProgress >= Cfg->ObservationProgressThreshold;
}

void URunLoopManagerSubsystem::OnNarrativeTriggerReached(FName TriggerID)
{
    // 防御性保护：仅运行激活期间响应
    if (!IsRunActive())
    {
        UE_LOG(LogRunLoop, Verbose,
            TEXT("[RunLoop][S-015] OnNarrativeTriggerReached 在非运行期间被调用（TriggerID=%s），已忽略。"),
            *TriggerID.ToString());
        return;
    }

    // AC-2: 同一次运行内同一触发点不重复计分
    if (VisitedTriggersThisRun.Contains(TriggerID))
    {
        UE_LOG(LogRunLoop, Verbose,
            TEXT("[RunLoop][S-015] TriggerID=%s 本次运行已计分，跳过重复触发。"),
            *TriggerID.ToString());
        return;
    }
    VisitedTriggersThisRun.Add(TriggerID);

    const URunLoopConfig* Cfg = (Config != nullptr) ? Config : GetDefault<URunLoopConfig>();

    // AC-1: 累加进度；AC-4: 不超过阈值上限
    const float Delta       = Cfg->ObservationProgressPerTrigger;
    const float OldProgress = ObservationProgress;
    ObservationProgress     = FMath::Min(Cfg->ObservationProgressThreshold,
                                         ObservationProgress + Delta);

    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop][S-015] OnNarrativeTriggerReached — TriggerID=%s, "
             "ObservationProgress %.1f + %.1f → %.1f (Threshold=%.1f)"),
        *TriggerID.ToString(),
        OldProgress, Delta, ObservationProgress,
        Cfg->ObservationProgressThreshold);
}

void URunLoopManagerSubsystem::ResetRunTriggers()
{
    VisitedTriggersThisRun.Empty();

    UE_LOG(LogRunLoop, Verbose,
        TEXT("[RunLoop][S-015] ResetRunTriggers — VisitedTriggersThisRun 已清空。"));
}

void URunLoopManagerSubsystem::ApplySuccessBonus()
{
    const URunLoopConfig* Cfg = (Config != nullptr) ? Config : GetDefault<URunLoopConfig>();

    const float Bonus       = Cfg->ObservationSuccessBonus;
    const float OldProgress = ObservationProgress;
    ObservationProgress     = FMath::Min(100.0f, ObservationProgress + Bonus);

    UE_LOG(LogRunLoop, Log,
        TEXT("[RunLoop][Settlement][S-015] Step 5c — ApplySuccessBonus: "
             "ObservationProgress %.1f + %.1f → %.1f"),
        OldProgress, Bonus, ObservationProgress);
}

void URunLoopManagerSubsystem::ConsumeIntelBonus(FRunConfig& OutRunConfig)
{
    const URunLoopConfig* Cfg = (Config != nullptr) ? Config : GetDefault<URunLoopConfig>();

    // AC-5: 满足阈值时应用加成，AC-6: 消耗后重置进度
    if (ObservationProgress >= Cfg->ObservationProgressThreshold)
    {
        OutRunConfig.IntelBonusModifier = Cfg->IntelBonusModifier;
        ObservationProgress             = 0.0f;

        UE_LOG(LogRunLoop, Log,
            TEXT("[RunLoop][S-015] ConsumeIntelBonus — 情报加成激活！"
                 "IntelBonusModifier=%.3f，ObservationProgress 已重置为 0。"),
            Cfg->IntelBonusModifier);
    }
    else
    {
        OutRunConfig.IntelBonusModifier = 0.0f;

        UE_LOG(LogRunLoop, Log,
            TEXT("[RunLoop][S-015] ConsumeIntelBonus — 进度不足（%.1f / %.1f），无情报加成。"),
            ObservationProgress, Cfg->ObservationProgressThreshold);
    }
}

// ============================================================
// S-016: 章节进度查询 API（STUB 实现 — 待数据结构完善后填充）
// ============================================================

EChapterState URunLoopManagerSubsystem::GetChapterState(FName CharacterID, int32 ChapterIndex) const
{
    // TODO(S-016): 从 ChapterStates TMap 查询
    return EChapterState::CS_Locked;
}

int32 URunLoopManagerSubsystem::GetCompletionCount(FName CharacterID, int32 ChapterIndex) const
{
    // TODO(S-016): 从 CompletionCounts TMap 查询
    return 0;
}

ERatingGrade URunLoopManagerSubsystem::GetBestRating(FName CharacterID, int32 ChapterIndex) const
{
    // TODO(S-016): 从 BestRatings TMap 查询
    return ERatingGrade::RG_Fail;
}

bool URunLoopManagerSubsystem::IsContentUnlocked(FName ContentID) const
{
    // TODO(S-016): 查询 UnlockRegistry 集合
    return false;
}

FProgressSaveData URunLoopManagerSubsystem::GetProgressDataForSave() const
{
    // TODO(S-016): 序列化当前进度快照
    return FProgressSaveData();
}

void URunLoopManagerSubsystem::RestoreProgressData(const FProgressSaveData& SaveData)
{
    // TODO(S-016): 从存档恢复进度数据
    // 若 ChapterStates 为空，调用 InitializeDefaultChapterStates
    InitializeDefaultChapterStates();
}

// ============================================================
// S-016: 章节状态管理私有方法
// ============================================================

void URunLoopManagerSubsystem::CheckAndApplyUnlocks()
{
    // TODO(S-016): 遍历解锁定义，检查条件，填充 PendingUnlockQueue
}

void URunLoopManagerSubsystem::InitializeDefaultChapterStates()
{
    // TODO(S-016): MVP 默认初始化 — Target_A, 3 章节
    // Chapter 0 = CS_Available, Chapter 1,2 = CS_Locked
}

void URunLoopManagerSubsystem::UpdateChapterStateAfterRun(FName CharacterID, int32 ChapterIndex, ERatingGrade Rating)
{
    // TODO(S-016): 不可逆升级章节状态
}

void URunLoopManagerSubsystem::UnlockNextChapter(FName CharacterID, int32 CompletedChapterIndex)
{
    // TODO(S-016): CS_Locked → CS_Available 链式解锁
}

void URunLoopManagerSubsystem::LoadUnlockDefinitionsTable()
{
    // TODO(S-016): 加载 DT_UnlockDefinitions DataTable
}
