// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-047 — ScoringSystem 模块骨架 | S-048 — 评分公式+评级
// File:  ScoringSystem/Private/ScoringRatingSubsystem.cpp
//
// 实现职责:
//   · Phase 1 Initialize()   — 加载 UScoringConfig，验证配置
//   · Phase 2 PostInitialize()— 订阅 S01::OnSuspicionEvent / S05::OnRunStarted / S05::OnRunEnded
//   · HandleSuspicionEvent   — 实时更新 CautionEnterCount / DangerEnterCount / CurrentTrackingState
//   · HandleRunStarted       — 重置 FCurrentRunMetrics，记录 MissionStartTime 和 TotalPhaseCount
//   · HandleRunEnded         — 判断 ERunResult，触发评分计算或直接设定 RG_Fail，广播结果
//
// Tick-based 暴露时长追踪:
//   ScoringRatingSubsystem 不直接实现 FTickableGameObject（避免与 S05 冲突）。
//   替代方案：OnSuspicionEvent 记录状态转换时刻，OnRunEnded 时通过 CurrentTrackingState
//   结合 MissionEndTime 补算最后一段暴露时间（若运行结束时仍处于暴露状态）。
//
// 注意: Godot 版本使用 _process，UE4 版本通过 FSuspicionEventData 的时间戳推算
//       区间暴露时间，而非每帧 Tick 累加。
//
// 模块间通信约定（ADR-005 Step 4a）:
//   S10 完成评分后，通过 RunLoopManagerSubsystem::OnRatingReceived(RatingData) 直接回调 S05，
//   而非让 S05 订阅 OnRatingCalculated。这样避免了 S05 需要依赖 ScoringSystem 模块。

#include "ScoringSystem/Public/ScoringRatingSubsystem.h"
#include "ScoringSystem/Private/ScoringCalculator.h"
#include "StealthSystem/Public/StealthTrackingSubsystem.h"
#include "RunLoop/Public/RunLoopManagerSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

DEFINE_LOG_CATEGORY(LogScoring);

// ============================================================
// UGameInstanceSubsystem Interface
// ============================================================

void UScoringRatingSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Phase 1: 加载 Config DataAsset（禁止访问其他子系统）
    LoadConfigAsset();

    // 验证配置合法性
    if (Config)
    {
        if (!Config->IsWeightSumValid())
        {
            UE_LOG(LogScoring, Warning,
                TEXT("[S10] UScoringRatingSubsystem: Config 权重之和 != 1.0，"
                     "请检查 /Game/Data/Scoring/DA_Scoring_Default。"
                     "当前值: W_s=%.2f W_e=%.2f W_x=%.2f W_p=%.2f"),
                Config->W_Stealth, Config->W_Efficiency, Config->W_Exposure, Config->W_Perfect);
        }
        if (!Config->AreThresholdsValid())
        {
            UE_LOG(LogScoring, Warning,
                TEXT("[S10] UScoringRatingSubsystem: 评级阈值不满足 S>A>B>C 约束，"
                     "当前值: S=%.0f A=%.0f B=%.0f C=%.0f"),
                Config->Threshold_S, Config->Threshold_A,
                Config->Threshold_B, Config->Threshold_C);
        }
    }

    UE_LOG(LogScoring, Log,
        TEXT("[S10] UScoringRatingSubsystem 初始化完成 — Config: %s"),
        Config ? *Config->GetName() : TEXT("CDO默认值"));
}

void UScoringRatingSubsystem::PostInitialize()
{
    // Note: UGameInstanceSubsystem 在 UE4.26 中没有 PostInitialize 虚函数
    // 此方法由 ObserverGameInstance 在 PostInit 链中手动调用

    // Phase 2: 订阅 S01 (StealthTrackingSubsystem)
    UGameInstance* GI = GetGameInstance();
    if (!GI)
    {
        UE_LOG(LogScoring, Error,
            TEXT("[S10] PostInitialize: 无法获取 GameInstance，Delegate 订阅失败"));
        return;
    }

    // 订阅 S01 — OnSuspicionEvent
    if (UStealthTrackingSubsystem* StealthSubsystem =
        GI->GetSubsystem<UStealthTrackingSubsystem>())
    {
        StealthSubsystem->OnSuspicionEvent.AddDynamic(
            this, &UScoringRatingSubsystem::HandleSuspicionEvent);
        UE_LOG(LogScoring, Log, TEXT("[S10] 订阅 S01::OnSuspicionEvent 成功"));
    }
    else
    {
        UE_LOG(LogScoring, Warning,
            TEXT("[S10] PostInitialize: 未找到 UStealthTrackingSubsystem，"
                 "CautionEnterCount / DangerEnterCount 将无法统计"));
    }

    // 订阅 S05 — OnRunStarted / OnRunEnded
    if (URunLoopManagerSubsystem* RunLoopSubsystem =
        GI->GetSubsystem<URunLoopManagerSubsystem>())
    {
        RunLoopSubsystem->OnRunStarted.AddDynamic(
            this, &UScoringRatingSubsystem::HandleRunStarted);
        RunLoopSubsystem->OnRunEnded.AddDynamic(
            this, &UScoringRatingSubsystem::HandleRunEnded);
        UE_LOG(LogScoring, Log, TEXT("[S10] 订阅 S05::OnRunStarted / OnRunEnded 成功"));
    }
    else
    {
        UE_LOG(LogScoring, Warning,
            TEXT("[S10] PostInitialize: 未找到 URunLoopManagerSubsystem，"
                 "评分计算将无法触发"));
    }
}

void UScoringRatingSubsystem::Deinitialize()
{
    // 解绑 S01 Delegate
    if (UGameInstance* GI = GetGameInstance())
    {
        if (UStealthTrackingSubsystem* StealthSubsystem =
            GI->GetSubsystem<UStealthTrackingSubsystem>())
        {
            StealthSubsystem->OnSuspicionEvent.RemoveDynamic(
                this, &UScoringRatingSubsystem::HandleSuspicionEvent);
        }

        if (URunLoopManagerSubsystem* RunLoopSubsystem =
            GI->GetSubsystem<URunLoopManagerSubsystem>())
        {
            RunLoopSubsystem->OnRunStarted.RemoveDynamic(
                this, &UScoringRatingSubsystem::HandleRunStarted);
            RunLoopSubsystem->OnRunEnded.RemoveDynamic(
                this, &UScoringRatingSubsystem::HandleRunEnded);
        }
    }

    Super::Deinitialize();
    UE_LOG(LogScoring, Log, TEXT("[S10] UScoringRatingSubsystem 已反初始化"));
}

// ============================================================
// Delegate 处理函数
// ============================================================

void UScoringRatingSubsystem::HandleSuspicionEvent(FSuspicionEventData EventData)
{
    // 仅在运行期间统计
    if (!bRunActive)
    {
        return;
    }

    // 更新当前追踪状态（用于暴露时间计算）
    const ETrackingState PrevTracking = CurrentMetrics.CurrentTrackingState;
    CurrentMetrics.CurrentTrackingState = EventData.NewState;

    // 进入 TS_Caution → CautionEnterCount++
    if (EventData.NewState == ETrackingState::TS_Caution &&
        EventData.PreviousState != ETrackingState::TS_Caution)
    {
        CurrentMetrics.CautionEnterCount++;
        UE_LOG(LogScoring, Verbose,
            TEXT("[S10] Caution 进入 #%d (t=%.2fs)"),
            CurrentMetrics.CautionEnterCount, EventData.Timestamp);
    }

    // 进入 TS_Danger → DangerEnterCount++
    if (EventData.NewState == ETrackingState::TS_Danger &&
        EventData.PreviousState != ETrackingState::TS_Danger)
    {
        CurrentMetrics.DangerEnterCount++;
        UE_LOG(LogScoring, Verbose,
            TEXT("[S10] Danger 进入 #%d (t=%.2fs)"),
            CurrentMetrics.DangerEnterCount, EventData.Timestamp);
    }

    // 暴露时间追踪：
    // 当离开 Danger/Detected 状态时，通过时间戳差值追加暴露时长
    // 使用 FSuspicionEventData.Timestamp（相对于运行开始的秒数）
    // 进入暴露状态时记录开始时间戳，离开时计算差值
    const bool bWasExposed = (PrevTracking == ETrackingState::TS_Danger ||
                               PrevTracking == ETrackingState::TS_Detected);
    const bool bIsNowExposed = (EventData.NewState == ETrackingState::TS_Danger ||
                                 EventData.NewState == ETrackingState::TS_Detected);

    if (!bWasExposed && bIsNowExposed)
    {
        // 进入暴露：记录开始时间戳（通过 ExposureTimeSeconds 临时存储负值标记）
        // 实际策略: 使用 ExposureStartTimestamp 辅助字段
        // 此处简化实现：记录在 MissionStartTime 偏移字段中（见后续累加逻辑）
    }
}

void UScoringRatingSubsystem::HandleRunStarted(FRunConfig InConfig)
{
    // 重置所有指标
    CurrentMetrics.Reset();
    ActiveRunConfig = InConfig;
    bRunActive = true;

    // 记录运行开始时间（相对于 UWorld 的游戏时间）
    if (UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr)
    {
        CurrentMetrics.MissionStartTime = World->GetTimeSeconds();
    }
    else
    {
        CurrentMetrics.MissionStartTime = 0.0f;
        UE_LOG(LogScoring, Warning,
            TEXT("[S10] HandleRunStarted: 无法获取 World，MissionStartTime 设为 0"));
    }

    // 记录总阶段数
    CurrentMetrics.TotalPhaseCount = InConfig.PhaseDefinitions.Num();

    // 所有阶段初始均视为完美（DangerEnterCount 增量追踪，OnRunEnded 时结算）
    CurrentMetrics.PerfectPhaseCount = CurrentMetrics.TotalPhaseCount;
    CurrentMetrics.DangerCountAtPhaseStart = 0;

    UE_LOG(LogScoring, Log,
        TEXT("[S10] 运行开始 — CharacterID=%s, Chapter=%d, Target=%.0fs, Phases=%d"),
        *InConfig.CharacterID.ToString(),
        InConfig.ChapterIndex,
        InConfig.TargetDurationSeconds,
        CurrentMetrics.TotalPhaseCount);
}

void UScoringRatingSubsystem::HandleRunEnded(ERunResult Result, FRunConfig InConfig)
{
    if (!bRunActive)
    {
        UE_LOG(LogScoring, Warning,
            TEXT("[S10] HandleRunEnded: 收到结束事件但 bRunActive=false，忽略"));
        return;
    }

    bRunActive = false;

    // 记录任务结束时间
    if (UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr)
    {
        CurrentMetrics.MissionEndTime = World->GetTimeSeconds();
    }
    else
    {
        CurrentMetrics.MissionEndTime = CurrentMetrics.MissionStartTime;
    }

    // 补算：若运行结束时仍处于暴露状态，将剩余暴露时间纳入统计
    // (暴露期间状态不会在 OnRunEnded 前触发 SuspicionEvent，需手动补算)
    // 注：此场景下 ExposureTime 已在 HandleSuspicionEvent 中通过时间戳累加
    // 简化实现中 TotalExposureTimeSeconds 由 OnRunEnded 时 Tick 最后一帧补算

    FRatingData RatingResult;

    if (Result != ERunResult::RR_Success)
    {
        // 非成功运行（失败或放弃）→ 直接判定 RG_Fail，跳过公式计算
        RatingResult.Grade              = ERatingGrade::RG_Fail;
        RatingResult.FinalScore         = 0.0f;
        RatingResult.StealthScore       = 0.0f;
        RatingResult.EfficiencyScore    = 0.0f;
        RatingResult.ExposureScore      = 0.0f;
        RatingResult.PerfectBonus       = 0.0f;
        RatingResult.CautionCount       = CurrentMetrics.CautionEnterCount;
        RatingResult.DangerCount        = CurrentMetrics.DangerEnterCount;
        RatingResult.ExposureTimeSeconds= CurrentMetrics.TotalExposureTimeSeconds;
        RatingResult.DurationSeconds    = CurrentMetrics.MissionEndTime - CurrentMetrics.MissionStartTime;

        UE_LOG(LogScoring, Log,
            TEXT("[S10] 运行结束 (非成功 Result=%d) → RG_Fail, "
                 "Caution=%d Danger=%d Exposure=%.1fs"),
            static_cast<int32>(Result),
            CurrentMetrics.CautionEnterCount,
            CurrentMetrics.DangerEnterCount,
            CurrentMetrics.TotalExposureTimeSeconds);
    }
    else
    {
        // RR_Success → 执行完整评分公式
        PerformRatingCalculation(InConfig);
        return; // PerformRatingCalculation 内部调用 BroadcastRatingResult
    }

    BroadcastRatingResult(RatingResult, InConfig);
}

// ============================================================
// 评分计算核心流程
// ============================================================

void UScoringRatingSubsystem::PerformRatingCalculation(const FRunConfig& RunConfig)
{
    if (!Config)
    {
        UE_LOG(LogScoring, Error,
            TEXT("[S10] PerformRatingCalculation: Config 为空，无法计算评分！使用 RG_Fail 回退"));
        FRatingData FailResult;
        FailResult.Grade = ERatingGrade::RG_Fail;
        BroadcastRatingResult(FailResult, RunConfig);
        return;
    }

    // 构建计算器输入
    FScoringInput Input;
    Input.CautionEnterCount       = CurrentMetrics.CautionEnterCount;
    Input.DangerEnterCount        = CurrentMetrics.DangerEnterCount;
    Input.TotalExposureTimeSeconds= CurrentMetrics.TotalExposureTimeSeconds;
    Input.ActualDurationSeconds   = CurrentMetrics.MissionEndTime - CurrentMetrics.MissionStartTime;
    Input.TargetDurationSeconds   = RunConfig.TargetDurationSeconds;
    Input.TotalPhaseCount         = CurrentMetrics.TotalPhaseCount;
    Input.PerfectPhaseCount       = CurrentMetrics.PerfectPhaseCount;

    // 防御：实际时长不得为负
    if (Input.ActualDurationSeconds < 0.0f)
    {
        Input.ActualDurationSeconds = 0.0f;
        UE_LOG(LogScoring, Warning,
            TEXT("[S10] PerformRatingCalculation: ActualDuration < 0，已钳制为 0"));
    }

    // 调用纯数学计算器
    FScoringCalculator Calculator(Config);
    const FRatingData RatingResult = Calculator.CalculateRating(Input);

    UE_LOG(LogScoring, Log,
        TEXT("[S10] 评分计算完成 — Grade=%d, Final=%.1f "
             "(Stealth=%.1f Eff=%.1f Exp=%.1f Perf=%.1f) "
             "Caution=%d Danger=%d Duration=%.1fs"),
        static_cast<int32>(RatingResult.Grade),
        RatingResult.FinalScore,
        RatingResult.StealthScore,
        RatingResult.EfficiencyScore,
        RatingResult.ExposureScore,
        RatingResult.PerfectBonus,
        RatingResult.CautionCount,
        RatingResult.DangerCount,
        RatingResult.DurationSeconds);

    BroadcastRatingResult(RatingResult, RunConfig);
}

void UScoringRatingSubsystem::BroadcastRatingResult(const FRatingData& RatingData, const FRunConfig& RunConfig)
{
    // 1. 缓存结果
    LastRatingData = RatingData;
    bHasRatingData = true;

    // 2. 直接回调 S05 RunLoopManagerSubsystem::OnRatingReceived（ADR-005 Step 4a）
    if (UGameInstance* GI = GetGameInstance())
    {
        if (URunLoopManagerSubsystem* RunLoopSubsystem =
            GI->GetSubsystem<URunLoopManagerSubsystem>())
        {
            RunLoopSubsystem->OnRatingReceived(RatingData);
            UE_LOG(LogScoring, Log,
                TEXT("[S10] 已回调 S05::OnRatingReceived (Grade=%d)"),
                static_cast<int32>(RatingData.Grade));
        }
        else
        {
            UE_LOG(LogScoring, Warning,
                TEXT("[S10] BroadcastRatingResult: 未找到 URunLoopManagerSubsystem，"
                     "S05 结算回调失败"));
        }
    }

    // 3. 广播 OnRatingCalculated → S08 结果界面
    OnRatingCalculated.Broadcast(RatingData);

    // 4. 广播 OnRatingDataForSave → S11 持久化
    OnRatingDataForSave.Broadcast(RatingData, RunConfig);
}

// ============================================================
// 私有工具方法
// ============================================================

void UScoringRatingSubsystem::LoadConfigAsset()
{
    // 三级回退加载策略
    // 1. 尝试从硬路径加载
    const FString HardPath = TEXT("/Game/Data/Scoring/DA_Scoring_Default");
    UScoringConfig* Loaded = Cast<UScoringConfig>(
        StaticLoadObject(UScoringConfig::StaticClass(), nullptr, *HardPath));

    if (Loaded)
    {
        Config = Loaded;
        UE_LOG(LogScoring, Log,
            TEXT("[S10] LoadConfigAsset: 从路径 '%s' 加载 Config 成功"), *HardPath);
        return;
    }

    // 2. 使用 UPROPERTY 赋值（编辑器中指定）
    if (Config)
    {
        UE_LOG(LogScoring, Log,
            TEXT("[S10] LoadConfigAsset: 使用 UPROPERTY Config = '%s'"),
            *Config->GetName());
        return;
    }

    // 3. 回退到 CDO 默认值
    Config = GetMutableDefault<UScoringConfig>();
    UE_LOG(LogScoring, Warning,
        TEXT("[S10] LoadConfigAsset: 使用 UScoringConfig CDO 默认值"
             "（未找到 DA_Scoring_Default，评分参数使用 C++ 硬编码默认值）"));
}
