// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-005 — UObserverGameInstance 和 PostInitSystems()
// File:  ObserverCore/Private/ObserverGameInstance.cpp
//
// [ADR-005] Phase 2 有序初始化实现

#include "ObserverGameInstance.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY(LogObserverInit);

// ============================================================
// UGameInstance Override
// ============================================================

void UObserverGameInstance::Init()
{
    // Phase 1: UE4 引擎初始化 — Super 负责创建所有 UGameInstanceSubsystem
    Super::Init();

    UE_LOG(LogObserverInit, Log, TEXT("=== Observer Protocol — Game Instance Init ==="));

    // Phase 2: 有序业务初始化
    if (ValidateSubsystemsCreated())
    {
        PostInitSystems();
    }
    else
    {
        UE_LOG(LogObserverInit, Error,
            TEXT("Subsystem validation failed! One or more required subsystems are missing. "
                 "Some game systems may not function correctly."));
    }

    UE_LOG(LogObserverInit, Log, TEXT("=== Observer Protocol — Init Complete ==="));
}

// ============================================================
// Protected: Subsystem Validation
// ============================================================

bool UObserverGameInstance::ValidateSubsystemsCreated() const
{
    // [AC-3] 验证 5 个必需子系统是否已由 UE4 自动创建
    //
    // Sprint 1 状态: 各子系统类尚未实现，使用占位日志。
    // 后续 Epic 实现子系统后，按以下注释替换为实际类型检查:
    //
    //   bool bSaveOK     = (GetSubsystem<USaveSystemSubsystem>()    != nullptr); // E-002
    //   bool bRunLoopOK  = (GetSubsystem<URunLoopSubsystem>()       != nullptr); // E-003
    //   bool bNarrOK     = (GetSubsystem<UNarrativeSubsystem>()     != nullptr); // E-007
    //   bool bScoringOK  = (GetSubsystem<UScoringRatingSubsystem>() != nullptr); // E-008
    //   bool bStealthOK  = (GetSubsystem<UStealthTrackingSubsystem>() != nullptr); // E-006
    //   // S08 使用 Widget，不通过 Subsystem 验证 [AC-3]
    //
    //   if (!bSaveOK)    UE_LOG(LogObserverInit, Error, TEXT("S11 SaveSystem subsystem not found!"));
    //   if (!bRunLoopOK) UE_LOG(LogObserverInit, Error, TEXT("S05 RunLoop subsystem not found!"));
    //   if (!bNarrOK)    UE_LOG(LogObserverInit, Error, TEXT("S03 Narrative subsystem not found!"));
    //   if (!bScoringOK) UE_LOG(LogObserverInit, Error, TEXT("S10 Scoring subsystem not found!"));
    //   if (!bStealthOK) UE_LOG(LogObserverInit, Error, TEXT("S01 Stealth subsystem not found!"));
    //
    //   return bSaveOK && bRunLoopOK && bNarrOK && bScoringOK && bStealthOK;

    bool bAllPresent = true;

    UE_LOG(LogObserverInit, Log, TEXT("Validating required subsystems..."));
    UE_LOG(LogObserverInit, Log,
        TEXT("  [ ] S11 SaveSystem        (TODO: E-002)"));
    UE_LOG(LogObserverInit, Log,
        TEXT("  [ ] S05 RunLoop           (TODO: E-003)"));
    UE_LOG(LogObserverInit, Log,
        TEXT("  [ ] S03 Narrative         (TODO: E-007)"));
    UE_LOG(LogObserverInit, Log,
        TEXT("  [ ] S10 Scoring/Rating    (TODO: E-008)"));
    UE_LOG(LogObserverInit, Log,
        TEXT("  [ ] S01 StealthTracking   (TODO: E-006)"));
    UE_LOG(LogObserverInit, Log,
        TEXT("  [—] S08 UI/HUD            (Widget-based, validation deferred to E-010)"));

    UE_LOG(LogObserverInit, Log,
        TEXT("Subsystem validation: %s (skeleton — actual checks added per-Epic)"),
        bAllPresent ? TEXT("PASS") : TEXT("FAIL"));

    return bAllPresent;
}

// ============================================================
// Protected: Phase 2 Ordered Initialization
// ============================================================

void UObserverGameInstance::PostInitSystems()
{
    // [ADR-005] Phase 2: 有序初始化
    // [AC-2] 每步记录带毫秒耗时的日志
    // [AC-4] 各 TODO 标注对应实现 Epic，届时替换为实际调用

    const double TotalStartTime = FPlatformTime::Seconds();

    UE_LOG(LogObserverInit, Log, TEXT("--- PostInitSystems Phase 2 Begin ---"));

    // ----------------------------------------------------------
    // Step 1: S11 SaveSystem
    // 最先初始化 — 负责从磁盘加载 FProgressSaveData / FNarrativeSaveData
    // 后续步骤依赖其加载结果
    // ----------------------------------------------------------
    {
        const double StepStart = FPlatformTime::Seconds();

        // TODO [E-002]: USaveSystemSubsystem* Save = GetSubsystem<USaveSystemSubsystem>();
        //               if (Save) { Save->PostInit(); }

        UE_LOG(LogObserverInit, Log,
            TEXT("  Step 1/6: S11 SaveSystem PostInit        [TODO: E-002] (%.3f ms)"),
            (FPlatformTime::Seconds() - StepStart) * 1000.0);
    }

    // ----------------------------------------------------------
    // Step 2: S05 RunLoop
    // 依赖 S11 已加载的存档数据，构建 FRunConfig 并确定章节状态
    // ----------------------------------------------------------
    {
        const double StepStart = FPlatformTime::Seconds();

        // TODO [E-003]: URunLoopSubsystem* RunLoop = GetSubsystem<URunLoopSubsystem>();
        //               if (RunLoop) { RunLoop->PostInit(SaveSystem->GetProgressSaveData()); }

        UE_LOG(LogObserverInit, Log,
            TEXT("  Step 2/6: S05 RunLoop PostInit           [TODO: E-003] (%.3f ms)"),
            (FPlatformTime::Seconds() - StepStart) * 1000.0);
    }

    // ----------------------------------------------------------
    // Step 3: S03 Narrative
    // 依赖 S05 章节状态，恢复叙事标记与已见节点集合
    // ----------------------------------------------------------
    {
        const double StepStart = FPlatformTime::Seconds();

        // TODO [E-007]: UNarrativeSubsystem* Narr = GetSubsystem<UNarrativeSubsystem>();
        //               if (Narr) { Narr->PostInit(SaveSystem->GetNarrativeSaveData()); }

        UE_LOG(LogObserverInit, Log,
            TEXT("  Step 3/6: S03 Narrative PostInit         [TODO: E-007] (%.3f ms)"),
            (FPlatformTime::Seconds() - StepStart) * 1000.0);
    }

    // ----------------------------------------------------------
    // Step 4: S10 Scoring/Rating
    // 依赖 S05 运行配置（TargetDurationSeconds 等评分基准）
    // ----------------------------------------------------------
    {
        const double StepStart = FPlatformTime::Seconds();

        // TODO [E-008]: UScoringRatingSubsystem* Scoring = GetSubsystem<UScoringRatingSubsystem>();
        //               if (Scoring) { Scoring->PostInit(SaveSystem->GetProgressSaveData()); }

        UE_LOG(LogObserverInit, Log,
            TEXT("  Step 4/6: S10 Scoring/Rating PostInit    [TODO: E-008] (%.3f ms)"),
            (FPlatformTime::Seconds() - StepStart) * 1000.0);
    }

    // ----------------------------------------------------------
    // Step 5: S01 StealthTracking
    // 依赖 S05 运行配置（IntelBonusModifier 等检测公式参数）
    // ----------------------------------------------------------
    {
        const double StepStart = FPlatformTime::Seconds();

        // TODO [E-006]: UStealthTrackingSubsystem* Stealth = GetSubsystem<UStealthTrackingSubsystem>();
        //               if (Stealth) { Stealth->PostInit(); }

        UE_LOG(LogObserverInit, Log,
            TEXT("  Step 5/6: S01 StealthTracking PostInit   [TODO: E-006] (%.3f ms)"),
            (FPlatformTime::Seconds() - StepStart) * 1000.0);
    }

    // ----------------------------------------------------------
    // Step 6: S08 UI/HUD
    // 最后初始化 — Widget 体系，依赖所有子系统数据就绪后创建根 Widget
    // ----------------------------------------------------------
    {
        const double StepStart = FPlatformTime::Seconds();

        // TODO [E-010]: 创建并添加根 HUD Widget 到 Viewport
        //               S08 不是 Subsystem，在此处通过 CreateWidget<> 实例化

        UE_LOG(LogObserverInit, Log,
            TEXT("  Step 6/6: S08 UI/HUD PostInit            [TODO: E-010] (%.3f ms)"),
            (FPlatformTime::Seconds() - StepStart) * 1000.0);
    }

    const double TotalTime = (FPlatformTime::Seconds() - TotalStartTime) * 1000.0;
    UE_LOG(LogObserverInit, Log,
        TEXT("--- PostInitSystems Phase 2 Complete (%.3f ms total) ---"),
        TotalTime);
}
