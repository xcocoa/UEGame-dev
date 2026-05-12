// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-011 — RunLoop 模块骨架 | S-012 — RunLoop 全局状态机 | S-013 — FRunConfig 构建和 OnRunStarted 广播
//        S-014 — RUN_END 10 步结算序列 | S-015 — ObservationProgress 和 IntelBonus
//        S-016 — 章节解锁管理（ChapterState + BestRatings 权威副本 + CheckAndApplyUnlocks）
// File:  RunLoop/Public/RunLoopManagerSubsystem.h
//
// URunLoopManagerSubsystem — S05 GameFlowSystem 的 UGameInstanceSubsystem 实现。
// 宏观状态机所有者：LOBBY → RUN_ACTIVE → RUN_END → RESULT → LOBBY
//
// 职责:
//   · 维护宏观游戏状态 (EGameMacroState)
//   · 管理当前运行配置 (FRunConfig)
//   · 广播运行开始/结束/解锁事件
//   · 提供大厅菜单数据快照 (FLobbyMenuData)
//   · ADR-005 Step 2: 通过 PostInit(SaveData) 接收存档数据完成初始化
//   · S-014: RUN_END 10 步结算序列（异步等待 S10 评分 + S03 叙事，5s 超时保护）
//
// 设计约束:
//   · 对外 API 均为只读查询 + 明确意图的 Request 方法，不允许外部直接修改状态
//   · 所有 Tuning Knobs 通过 URunLoopConfig DataAsset 注入，禁止硬编码
//   · 委托使用 ObserverCore 中定义的 FOnRunStarted / FOnRunEnded / FOnUnlockTriggered
//   · [ADR-005] Phase 1 Initialize() 禁止访问其他子系统 / 触发 Delegate / 读写文件
//   · Tick 通过 FTickableGameObject 实现，仅在 bSettlementInProgress 为 true 时执行逻辑

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Engine/DataTable.h"
#include "Tickable.h"
#include "Types/ObserverEnums.h"
#include "Types/ObserverStructs.h"
#include "Types/ObserverDelegates.h"
#include "RunLoopConfig.h"
#include "RunLoopManagerSubsystem.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogRunLoop, Log, All);

// ============================================================
// S-013: 章节定义 DataTable 行结构
// ============================================================

/**
 * FChapterDefinitionRow
 *
 * DataTable DT_ChapterDefinitions 的行结构，每行描述一个章节的完整运行参数。
 * BuildRunConfig 通过 (CharacterID, ChapterIndex) 组合键查表，填充 FRunConfig。
 *
 * DataTable 路径: /Game/Data/RunLoop/DT_ChapterDefinitions
 * Owner: S05 (GameFlowSystem)
 */
USTRUCT(BlueprintType)
struct RUNLOOP_API FChapterDefinitionRow : public FTableRowBase
{
    GENERATED_BODY()

    /** 该行对应的角色 ID，与 FRunConfig.CharacterID 对应 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chapter",
        meta = (ToolTip = "该行所属角色的数据表主键"))
    FName CharacterID;

    /** 章节索引 (0-based)，与 FRunConfig.ChapterIndex 对应 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chapter",
        meta = (ClampMin = "0", ToolTip = "章节索引（0-based）"))
    int32 ChapterIndex = 0;

    /** 该章节的时间段，影响光照与 AI 巡逻路线 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chapter",
        meta = (ToolTip = "关卡时间段，S06/S09 据此切换配置"))
    ETimeOfDay TimeOfDay = ETimeOfDay::TOD_Day;

    /** S10 效率评分基准时长（秒），实际时长 <= 此值时满分 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chapter",
        meta = (ClampMin = "30.0", ClampMax = "1800.0",
                ToolTip = "效率评分目标时长（秒），与 FRunConfig.TargetDurationSeconds 对应"))
    float TargetDurationSeconds = 300.0f;

    /** 该章节的有序阶段定义数组 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chapter",
        meta = (ToolTip = "按触发顺序排列的阶段定义数组"))
    TArray<FPhaseDefinition> PhaseDefinitions;

    /** 该章节使用的关卡区域 ID */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chapter",
        meta = (ToolTip = "区域数据表主键，S06 据此加载掩体与路径点"))
    FName AreaID;
};

// ============================================================
// S-016: 解锁定义 DataTable 行结构
// ============================================================

/**
 * FUnlockDefinitionRow
 *
 * DataTable DT_UnlockDefinitions 的行结构，每行描述一个内容解锁的触发条件。
 * CheckAndApplyUnlocks 通过此表判断每次 RUN_END 后是否满足解锁条件。
 *
 * DataTable 路径: /Game/Data/RunLoop/DT_UnlockDefinitions
 * Owner: S05 (GameFlowSystem) / S04 (EquipmentUnlock)
 */
USTRUCT(BlueprintType)
struct RUNLOOP_API FUnlockDefinitionRow : public FTableRowBase
{
    GENERATED_BODY()

    /** 要解锁的内容 ID（全局唯一，用于 UnlockRegistry 去重与 FUnlockData.ContentID） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unlock",
        meta = (ToolTip = "要解锁的内容 ID，全局唯一，用于去重校验"))
    FName ContentID;

    /** 解锁类型（如 "Chapter"、"Equipment"、"Cosmetic"），供广播消费者分发 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unlock",
        meta = (ToolTip = "解锁类型标签，供 S04/S08 分类处理"))
    FName UnlockType;

    /** 触发此解锁的角色 ID（NAME_None 表示任意角色） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unlock",
        meta = (ToolTip = "触发解锁的目标角色 ID；NAME_None 时对所有角色有效"))
    FName CharacterID;

    /** 需要满足通关条件的章节索引（0-based） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unlock",
        meta = (ClampMin = "0", ToolTip = "需要完成通关的章节索引（0-based）"))
    int32 RequiredChapterIndex = 0;

    /** 触发解锁所需的最低通关次数（默认 1 次，来自 URunLoopConfig::MinChapterCompletion） */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unlock",
        meta = (ClampMin = "1", ToolTip = "触发解锁所需的最低通关次数"))
    int32 MinChapterCompletion = 1;
};

/**
 * URunLoopManagerSubsystem
 *
 * GameInstance 级子系统，作为 GameFlowSystem (S05) 的核心实现。
 * 生命周期由 UGameInstance 管理，随游戏实例创建/销毁。
 *
 * 初始化流程 (ADR-005 Step 2):
 *   1. UGameInstanceSubsystem::Initialize() — 模块注册、DataAsset 加载
 *   2. PostInit(SaveData)                   — 由 SaveSystem (S11) 存档读取完成后调用
 *      · 从 SaveData 重建 FLobbyMenuData
 *      · 将宏观状态设置为 GMS_Lobby
 *
 * Owner:     S05 (GameFlowSystem)
 * Consumers: S01~S10 所有系统通过委托监听运行事件
 */
UCLASS()
class RUNLOOP_API URunLoopManagerSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
    GENERATED_BODY()

public:

    // ------------------------------------------------------------------
    // UGameInstanceSubsystem Interface
    // ------------------------------------------------------------------

    /** 模块初始化入口：注册模块、加载 DataAsset，输出启动日志。 */
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /** 模块反初始化：清理委托绑定、重置运行状态。 */
    virtual void Deinitialize() override;

    // ------------------------------------------------------------------
    // FTickableGameObject Interface (S-014: 结算超时检查)
    // ------------------------------------------------------------------

    /**
     * 每帧推进结算超时计时器；仅 bSettlementInProgress == true 时执行逻辑。
     * 使用 FTickableGameObject 而非 AActor::Tick，使子系统能够独立 Tick。
     */
    virtual void Tick(float DeltaTime) override;

    /** 返回 Tick 统计句柄（FTickableGameObject 必须实现）。 */
    virtual TStatId GetStatId() const override
    {
        RETURN_QUICK_DECLARE_CYCLE_STAT(URunLoopManagerSubsystem, STATGROUP_Tickables);
    }

    /**
     * 仅在游戏世界有效时允许 Tick，避免编辑器 PIE 之外的意外调用。
     * FTickableGameObject 默认返回 true；此处仅当子系统已初始化时激活。
     */
    virtual bool IsTickable() const override { return bPostInitCalled; }

    // ------------------------------------------------------------------
    // S-014: 结算回调入口（供 S03/S10 及集成测试直接调用）
    // ------------------------------------------------------------------

    /**
     * S03 叙事结算完成后的回调入口（Step 4b）。
     *
     * 由 S03 在其叙事结算处理完毕后直接调用（无 Delegate，避免循环依赖）。
     * 设置 bNarrativeSettlementComplete = true；Tick 检测双条件满足后推进结算。
     *
     * 防御性保护：若结算未进行（bSettlementInProgress == false），调用为 no-op。
     */
    void OnNarrativeSettlementComplete();

    /**
     * S10 评分计算完成后的回调入口（Step 4a）。
     *
     * 通过 S10 的 OnRatingCalculated 委托绑定触发，也可由集成测试直接调用模拟回调。
     * 写入 PendingRatingData，设置 bRatingReceived = true。
     *
     * @param RatingData  S10 计算得出的评级数据
     */
    void OnRatingReceived(FRatingData RatingData);

    // ------------------------------------------------------------------
    // S-015: S03 叙事触发点回调（ObservationProgress 累加入口）
    // ------------------------------------------------------------------

    /**
     * 玩家到达叙事触发点时由 S03 调用，累加 ObservationProgress。
     *
     * 职责（S-015 AC-1 / AC-2 / AC-4）:
     *   · AC-2: 同一次运行内同一 TriggerID 只计一次（VisitedTriggersThisRun 去重）
     *   · AC-1: 每次有效触发累加 Config->ObservationProgressPerTrigger（默认 15.0）
     *   · AC-4: ObservationProgress 不超过 Config->ObservationProgressThreshold（100.0）
     *
     * 防御性保护：仅在 IsRunActive() == true 时生效；非运行期间调用为 no-op。
     *
     * @param TriggerID  本次触发的叙事节点 ID（非 NAME_None）
     */
    void OnNarrativeTriggerReached(FName TriggerID);

    // ------------------------------------------------------------------
    // ADR-005 Step 2: 存档驱动初始化
    // ------------------------------------------------------------------

    /**
     * PostInit — 存档数据加载完成后由 SaveSystem (S11) 调用。
     *
     * 职责:
     *   · 从 SaveData 重建 FLobbyMenuData（章节状态、最佳评级、可用角色）
     *   · 将宏观状态推进到 GMS_Lobby
     *   · 输出初始化完成日志（包含存档版本、总运行次数等关键指标）
     *
     * @param SaveData  S11 从存档文件中反序列化的完整进度数据
     */
    UFUNCTION(BlueprintCallable, Category = "RunLoop|Init")
    void PostInit(const FProgressSaveData& SaveData);

    // ------------------------------------------------------------------
    // S-013: 运行配置构建 API
    // ------------------------------------------------------------------

    /**
     * BuildRunConfig — 根据角色 ID 和章节索引从 DT_ChapterDefinitions 构建 FRunConfig。
     *
     * 查表行键格式: "[CharacterID]_[ChapterIdx]"（例如 "Alice_0"、"Alice_1"）
     *
     * 填充逻辑:
     *   · CharacterID, ChapterIndex      — 直接来自入参
     *   · TimeOfDay, TargetDurationSeconds,
     *     PhaseDefinitions, AreaID       — 来自 DataTable 行
     *   · IntelBonusModifier             — ObservationProgress >=
     *                                      Config->ObservationProgressThreshold
     *                                      时 = Config->IntelBonusModifier，否则 0.0f
     *   · RunAttemptNumber               — TotalRunsAttempted + 1（1-based）
     *   · ObservationProgressSnapshot    — 当前 ObservationProgress 快照
     *
     * DataTable 或行缺失时:
     *   · 输出 Error 日志（包含 CharacterID 和 ChapterIdx）
     *   · AreaID 回退为 FName("DefaultArea") 防止 NAME_None 导致后续守卫失败
     *   · 其余字段使用 FRunConfig 结构体 C++ 默认值
     *
     * @param InCharacterID  目标角色 ID（非 NAME_None）
     * @param InChapterIdx   章节索引（0-based）
     * @return               填充完毕的 FRunConfig
     */
    UFUNCTION(BlueprintCallable, Category = "RunLoop|Config")
    FRunConfig BuildRunConfig(FName InCharacterID, int32 InChapterIdx) const;

    // ------------------------------------------------------------------
    // 状态查询 API（只读，线程安全假设：仅 Game Thread 调用）
    // ------------------------------------------------------------------

    /**
     * 获取当前宏观游戏状态。
     * 消费者（S01, S08 等）应通过委托监听状态变化，而非轮询此方法。
     */
    UFUNCTION(BlueprintPure, Category = "RunLoop|State")
    EGameMacroState GetCurrentMacroState() const;

    /**
     * 获取当前运行配置的只读引用。
     * 仅在 IsRunActive() == true 时有效；非运行期间返回默认构造的 FRunConfig。
     */
    UFUNCTION(BlueprintPure, Category = "RunLoop|State")
    const FRunConfig& GetCurrentRunConfig() const;

    /**
     * 当前是否处于活跃运行状态（GMS_RunActive）。
     * 快捷方法，等价于 GetCurrentMacroState() == EGameMacroState::GMS_RunActive。
     */
    UFUNCTION(BlueprintPure, Category = "RunLoop|State")
    bool IsRunActive() const;

    /**
     * 获取大厅菜单数据快照（章节状态、角色列表、最佳评级）。
     * 由 PostInit 初始化，由 RequestEndRun 在每次运行结束后更新。
     */
    UFUNCTION(BlueprintPure, Category = "RunLoop|Lobby")
    FLobbyMenuData GetLobbyMenuData() const;

    // ------------------------------------------------------------------
    // S-016: 章节进度查询 API（只读，权威副本）
    // ------------------------------------------------------------------

    /**
     * 获取指定角色指定章节的当前状态。
     *
     * @param CharacterID  目标角色 ID
     * @param ChapterIndex 章节索引（0-based）
     * @return             对应的 EChapterState；索引越界时返回 CS_Locked
     */
    UFUNCTION(BlueprintPure, Category = "RunLoop|Chapter")
    EChapterState GetChapterState(FName CharacterID, int32 ChapterIndex) const;

    /**
     * 获取指定角色指定章节的历史通关次数。
     *
     * @param CharacterID  目标角色 ID
     * @param ChapterIndex 章节索引（0-based）
     * @return             通关次数；未初始化或索引越界时返回 0
     */
    UFUNCTION(BlueprintPure, Category = "RunLoop|Chapter")
    int32 GetCompletionCount(FName CharacterID, int32 ChapterIndex) const;

    /**
     * 获取指定角色指定章节的历史最佳评级（权威副本，来自 BestRatings TMap）。
     *
     * @param CharacterID  目标角色 ID
     * @param ChapterIndex 章节索引（0-based）
     * @return             最佳评级枚举；未完成过时返回 RG_Fail
     */
    UFUNCTION(BlueprintPure, Category = "RunLoop|Chapter")
    ERatingGrade GetBestRating(FName CharacterID, int32 ChapterIndex) const;

    /**
     * 查询指定内容 ID 是否已解锁（通过 UnlockRegistry 去重集合判断）。
     *
     * @param ContentID  要查询的内容 ID
     * @return           true = 已在 UnlockRegistry 中登记（已解锁）
     */
    UFUNCTION(BlueprintPure, Category = "RunLoop|Unlock")
    bool IsContentUnlocked(FName ContentID) const;

    /**
     * 将当前进度数据序列化为可持久化的存档结构体（供 S11 存档系统调用）。
     *
     * 收集: CompletionCounts / ChapterStates / BestRatings / ObservationProgress / TotalRunsAttempted
     *
     * @return  填充完整的 FProgressSaveData 快照
     */
    UFUNCTION(BlueprintCallable, Category = "RunLoop|Save")
    FProgressSaveData GetProgressDataForSave() const;

    /**
     * 从存档结构体恢复进度数据（PostInit 从 SaveData 还原时调用的核心路径）。
     *
     * 覆写: CompletionCounts / ChapterStates / BestRatings / ObservationProgress / TotalRunsAttempted
     * 若 ChapterStates 恢复后为空（首次游玩），自动调用 InitializeDefaultChapterStates。
     *
     * @param SaveData  从 S11 加载的进度存档
     */
    UFUNCTION(BlueprintCallable, Category = "RunLoop|Save")
    void RestoreProgressData(const FProgressSaveData& SaveData);

    // ------------------------------------------------------------------
    // S-015: ObservationProgress 查询 API（只读）
    // ------------------------------------------------------------------

    /**
     * 获取当前观察进度值 [0, 100]。
     * 由 OnNarrativeTriggerReached（触发点击中）和 ContinueSettlement Step 5c（成功奖励）累加，
     * RequestStartRun 在情报加成激活时重置为 0.0f。
     */
    UFUNCTION(BlueprintPure, Category = "RunLoop|Observation")
    float GetObservationProgress() const { return ObservationProgress; }

    /**
     * 情报加成是否已就绪（ObservationProgress >= Config->ObservationProgressThreshold）。
     * 下次 RequestStartRun 时将应用 IntelBonusModifier 加成并重置进度。
     */
    UFUNCTION(BlueprintPure, Category = "RunLoop|Observation")
    bool IsIntelBonusReady() const;

    // ------------------------------------------------------------------
    // 运行控制 API（意图驱动，状态机守卫）
    // ------------------------------------------------------------------

    /**
     * 请求开始一次新运行（S-013 正式 API）。
     *
     * 内部调用 BuildRunConfig(CharacterID, ChapterIdx) 从 DataTable 构建 FRunConfig，
     * 再执行 TransitionTo(GMS_RunActive) 并广播 OnRunStarted。
     *
     * 前置条件 (守卫):
     *   · 当前状态必须为 GMS_Lobby
     *   · CharacterID 必须有效（非 NAME_None）
     *   · 对应章节状态必须 >= EChapterState::CS_Available
     *
     * 成功时:
     *   · 调用 BuildRunConfig 构建 FRunConfig（DataTable 缺失则使用安全默认值）
     *   · 调用 TransitionTo(GMS_RunActive)
     *   · 广播 OnRunStarted(Config)
     *   · 返回 true
     *
     * 失败时:
     *   · 输出 Warning 日志，不修改状态，返回 false
     *
     * @param CharacterID  本次运行的角色 ID（非 NAME_None）
     * @param ChapterIdx   目标章节索引（0-based）
     * @return             转换是否成功
     */
    UFUNCTION(BlueprintCallable, Category = "RunLoop|Control")
    bool RequestStartRun(FName CharacterID, int32 ChapterIdx);

    /**
     * @deprecated S-013 之前的旧 API，请使用 RequestStartRun(FName, int32)。
     *             保留此 C++ 重载以兼容 S-012 已有测试与调用方；
     *             不暴露为 UFUNCTION（避免 BlueprintCallable 命名冲突）。
     *
     * 请求开始一次新运行（直接传入预构建的 FRunConfig）。
     *
     * 前置条件 (守卫):
     *   · 当前状态必须为 GMS_Lobby
     *   · Config.CharacterID 和 Config.AreaID 必须有效（非 NAME_None）
     *
     * @param Config  本次运行的完整配置
     * @return        转换是否成功
     */
    bool RequestStartRun(const FRunConfig& Config);

    /**
     * 处理任务成功事件（RUN_ACTIVE → RUN_END）。
     *
     * 由 S01 在目标触发点到达且未暴露时调用。
     * 内部构建 ERunResult::RR_Success 并调用 TransitionTo(GMS_RunEnd)。
     *
     * @param TriggerID       触发成功的叙事/任务节点 ID
     * @param DetectionLevel  结束时的暴露值 [0, 1]
     */
    UFUNCTION(BlueprintCallable, Category = "RunLoop|Control")
    void HandleMissionSuccess(FName TriggerID, float DetectionLevel);

    /**
     * 处理任务失败事件（RUN_ACTIVE → RUN_END）。
     *
     * 由 S01 在检测值达到 1.0 或边界超时时调用。
     * 内部构建 ERunResult::RR_Fail 并调用 TransitionTo(GMS_RunEnd)。
     *
     * @param Reason  失败原因枚举
     */
    UFUNCTION(BlueprintCallable, Category = "RunLoop|Control")
    void HandleMissionFailed(EMissionFailReason Reason);

    /**
     * 处理玩家主动放弃事件（RUN_ACTIVE → RUN_END）。
     *
     * 由 S07 在 AbandonConfirmTimeSeconds 计时完成后调用。
     * 内部构建 ERunResult::RR_Abandoned 并调用 TransitionTo(GMS_RunEnd)。
     */
    UFUNCTION(BlueprintCallable, Category = "RunLoop|Control")
    void HandleRunAbandoned();

    /**
     * 处理结果界面被玩家关闭（RESULT → LOBBY）。
     *
     * 由 S08 在玩家确认结果后调用。
     * 内部调用 TransitionTo(GMS_Lobby) 并重置运行配置快照。
     */
    UFUNCTION(BlueprintCallable, Category = "RunLoop|Control")
    void HandleResultDismissed();

    /**
     * @deprecated S-011 骨架 API，S-012 已拆分为语义化触发器。
     *             请使用 HandleMissionSuccess / HandleMissionFailed / HandleRunAbandoned。
     *             保留此方法以避免破坏已有调用方；内部将根据 Result 转发到对应触发器。
     *
     * 请求结束当前运行。
     * @param Result  运行结果（Success / Fail / Abandoned）
     */
    UFUNCTION(BlueprintCallable, Category = "RunLoop|Control",
        meta = (DeprecatedFunction,
                DeprecationMessage = "请使用 HandleMissionSuccess/HandleMissionFailed/HandleRunAbandoned"))
    void RequestEndRun(ERunResult Result);

    // ------------------------------------------------------------------
    // 委托成员（供外部系统绑定）
    // ------------------------------------------------------------------

    /**
     * 新运行周期开始时广播（携带完整 FRunConfig）。
     * 消费者：所有系统在此委托中完成本次运行的参数初始化。
     */
    UPROPERTY(BlueprintAssignable, Category = "RunLoop|Delegates")
    FOnRunStarted OnRunStarted;

    /**
     * 运行周期结束时广播（携带 ERunResult 和最终 FRunConfig）。
     * 消费者：S03 叙事结算，S10 评分计算，S11 存档写入。
     */
    UPROPERTY(BlueprintAssignable, Category = "RunLoop|Delegates")
    FOnRunEnded OnRunEnded;

    /**
     * 解锁条件满足时广播（携带 FUnlockData）。
     * 消费者：S04 装备解锁，S08 解锁提示 UI。
     */
    UPROPERTY(BlueprintAssignable, Category = "RunLoop|Delegates")
    FOnUnlockTriggered OnUnlockTriggered;

    // ------------------------------------------------------------------
    // DataAsset（运行时调参配置）
    // ------------------------------------------------------------------

    /**
     * RunLoop Tuning Knobs DataAsset。
     * 三级回退加载（见 Initialize 实现）:
     *   1. /Game/Data/RunLoop/DA_RunLoop_Default（硬路径）
     *   2. 此 UPROPERTY 在编辑器中的赋值
     *   3. CDO 默认值（URunLoopConfig C++ 默认）
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RunLoop|Config",
        meta = (ToolTip = "RunLoop 调参 DataAsset；留空则自动回退至默认路径或 CDO 默认值"))
    URunLoopConfig* Config = nullptr;

    /**
     * 章节定义 DataTable（DT_ChapterDefinitions）。
     * BuildRunConfig 通过此 DataTable 查询章节参数（TimeOfDay, Duration, PhaseDefinitions, AreaID）。
     * 留空时 BuildRunConfig 使用安全默认值并输出 Error 日志。
     *
     * DataTable 行结构: FChapterDefinitionRow
     * 默认路径: /Game/Data/RunLoop/DT_ChapterDefinitions
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RunLoop|Config",
        meta = (ToolTip = "章节定义DataTable,行结构为FChapterDefinitionRow; BuildRunConfig通过此表填充FRunConfig章节参数"))
    UDataTable* ChapterDefinitionsTable = nullptr;

private:

    // ------------------------------------------------------------------
    // 私有状态（仅通过公有 API 修改）
    // ------------------------------------------------------------------

    /** 当前宏观游戏状态，初始为 GMS_Lobby（PostInit 之前无效）。 */
    EGameMacroState CurrentMacroState = EGameMacroState::GMS_Lobby;

    /** 当前活跃运行的配置快照；非运行期间为默认构造值。 */
    FRunConfig CurrentRunConfig;

    /** 大厅菜单数据缓存；由 PostInit 和 RequestEndRun 后更新。 */
    FLobbyMenuData CachedLobbyMenuData;

    /** PostInit 是否已调用（防止重复初始化）。 */
    bool bPostInitCalled = false;

    // ------------------------------------------------------------------
    // S-013: 进度追踪状态（由 PostInit 从存档数据初始化）
    // ------------------------------------------------------------------

    /**
     * 全局观察进度 [0, 100]，累计玩家跨运行的侦察收集量。
     * BuildRunConfig 通过此值计算 IntelBonusModifier：
     *   ObservationProgress >= Config->ObservationProgressThreshold → IntelBonusModifier = Config->IntelBonusModifier
     *   否则 → IntelBonusModifier = 0.0f
     * 由 PostInit 从 SaveData.ObservationProgress 初始化。
     */
    float ObservationProgress = 0.0f;

    /**
     * 当前运行内已触发过的叙事触发点 ID 集合（S-015 AC-2 去重机制）。
     * · RequestStartRun 时通过 ResetRunTriggers() 清空（每次运行独立去重）
     * · OnNarrativeTriggerReached 在写入前检查此集合，防止同触发点重复计分
     * · 不持久化到存档（仅运行内有效）
     */
    TSet<FName> VisitedTriggersThisRun;

    /**
     * 各角色每章节的通关次数。
     * Key: CharacterID | Value: per-chapter 完成次数数组（下标 = 章节索引）
     * 由 PostInit 从 SaveData.CompletionCounts 初始化；
     * BuildRunConfig 从此处计算 RunAttemptNumber。
     */
    TMap<FName, TArray<int32>> CompletionCounts;

    /**
     * 各角色每章节的章节状态。
     * Key: CharacterID | Value: per-chapter EChapterState 数组（下标 = 章节索引）
     * 由 PostInit 从 SaveData.ChapterStates 初始化；
     * RequestStartRun 用此校验目标章节是否 >= CS_Available。
     */
    TMap<FName, TArray<EChapterState>> ChapterStates;

    /**
     * 历史总运行尝试次数（含失败与放弃，跨所有角色与章节）。
     * 由 PostInit 从 SaveData.TotalRunCount 初始化。
     */
    int32 TotalRunsAttempted = 0;

    // ------------------------------------------------------------------
    // S-014: 结算状态追踪
    // ------------------------------------------------------------------

    /**
     * 标记 10 步结算序列正在进行。
     * Tick 仅在此为 true 时推进超时计时器与完成检测。
     */
    bool bSettlementInProgress = false;

    /**
     * 本次结算的运行结果（由 BeginSettlement 写入，ContinueSettlement 读取）。
     */
    ERunResult PendingRunResult = ERunResult::RR_Fail;

    /**
     * S10 评分系统回调后写入的评级数据。
     * Step 5/6 使用此数据更新章节状态与最佳评级。
     */
    FRatingData PendingRatingData;

    /**
     * S10 是否已回调 OnRatingReceived（结算完成的两个前置条件之一）。
     */
    bool bRatingReceived = false;

    /**
     * S03 叙事系统是否已完成结算回调（结算完成的两个前置条件之二）。
     */
    bool bNarrativeSettlementComplete = false;

    /**
     * 结算超时计时器（秒）。
     * Tick 每帧累加；达到 SETTLEMENT_TIMEOUT 时强制使用默认值推进结算。
     */
    float SettlementTimeoutTimer = 0.0f;

    /**
     * 结算超时阈值（秒）。
     * 超时后若 S10/S03 尚未回调，使用安全默认值（RG_C 评级）继续结算。
     */
    static constexpr float SETTLEMENT_TIMEOUT = 5.0f;

    /**
     * 待广播的解锁数据队列（由 CheckAndApplyUnlocks 填充，ContinueSettlement Step 8 消费）。
     */
    TArray<FUnlockData> PendingUnlockQueue;

    // ------------------------------------------------------------------
    // S-016: 章节解锁权威数据（独立于 CachedLobbyMenuData 快照）
    // ------------------------------------------------------------------

    /**
     * 各角色每章节的历史最佳评级（权威副本）。
     * Key: CharacterID | Value: per-chapter ERatingGrade 数组（下标 = 章节索引）
     *
     * · 此副本是 GetBestRating / GetProgressDataForSave 的权威数据源
     * · CachedLobbyMenuData.BestRatings 是只读快照，由 RebuildLobbyMenuData 从此副本构建
     * · ContinueSettlement Step 5b 写入此副本而非直接写快照
     * · 由 PostInit → RestoreProgressData 从存档初始化
     */
    TMap<FName, TArray<ERatingGrade>> BestRatings;

    /**
     * 已解锁内容 ID 集合（去重注册表）。
     * · CheckAndApplyUnlocks 在广播 OnUnlockTriggered 前检查此集合，防止重复解锁
     * · IsContentUnlocked 直接查询此集合
     * · 由 PostInit → RestoreProgressData 从存档中的 UnlockedContentIDs 恢复
     */
    TSet<FName> UnlockRegistry;

    /**
     * 解锁定义 DataTable（DT_UnlockDefinitions）。
     * CheckAndApplyUnlocks 通过此表查询需要满足的解锁条件。
     * 留空时 CheckAndApplyUnlocks 跳过 DataTable 遍历（章节链式解锁仍正常执行）。
     *
     * DataTable 行结构: FUnlockDefinitionRow
     * 默认路径: /Game/Data/RunLoop/DT_UnlockDefinitions
     */
    UPROPERTY()
    UDataTable* UnlockDefinitionsTable = nullptr;

    // ------------------------------------------------------------------
    // S-014: 结算步骤方法
    // ------------------------------------------------------------------

    /**
     * 启动 10 步结算序列（Step 1-3）。
     *
     * Step 1: 记录 PendingRunResult
     * Step 2: TotalRunsAttempted++
     * Step 3: 广播 OnRunEnded(Result, CurrentRunConfig) → S03 + S10 开始各自处理
     *         → 设置 bSettlementInProgress=true, 重置超时计时器
     *
     * @param Result  本次运行结果
     */
    void BeginSettlement(ERunResult Result);

    /**
     * 双前置条件（bRatingReceived && bNarrativeSettlementComplete）满足后推进后续步骤（Step 5-8）。
     *
     * Step 5: if SUCCESS → CompletionCount++, 更新 BestRating
     *         if SUCCESS → ObservationProgress += Config->ObservationProgressPerTrigger
     * Step 6: 更新 ChapterState (Available→Completed, Completed→Mastered if S评级)
     * Step 7: CheckUnlockDefinitions() → 填充 PendingUnlockQueue
     * Step 8: 对每个 Unlock 广播 OnUnlockTriggered
     *         → 调用 FinalizeSettlement()
     *
     * 此方法保证只执行一次（由 bSettlementInProgress 守卫）。
     */
    void ContinueSettlement();

    /**
     * 结算最终阶段（Step 9-10）。
     *
     * Step 9: 调用 S11 存档
     *         a. GetLoadedSaveData()->bRunInProgress = false（崩溃恢复标记清除）
     *         b. 将运行时进度数据同步写入 SaveGame.ProgressData
     *         c. StopAutoSaveTimer()
     *         d. SaveToSlot("AutoSave", 0)
     * Step 10: TransitionToResult()
     */
    void FinalizeSettlement();

    /**
     * 遍历解锁定义数据源，检查本次运行后满足条件的解锁项，填充 PendingUnlockQueue。
     *
     * S-016 正式实现（替换骨架）：
     *   1. 调用 UnlockNextChapter 执行章节链式解锁
     *   2. 遍历 UnlockDefinitionsTable（为空时安全跳过）
     *   3. 对未在 UnlockRegistry 中的条目进行条件判断
     *   4. 满足条件时加入 PendingUnlockQueue 并注册到 UnlockRegistry
     */
    void CheckAndApplyUnlocks();

    // ------------------------------------------------------------------
    // S-016: 章节状态管理私有方法
    // ------------------------------------------------------------------

    /**
     * 首次游玩时初始化默认章节状态（MVP: 角色 Target_A，3 章节）。
     *
     * 初始状态:
     *   · Chapter 0 = CS_Available（默认可玩）
     *   · Chapter 1, 2 = CS_Locked（需通关前置章节解锁）
     *
     * BestRatings 同步初始化为 RG_Fail（所有章节尚未完成）。
     * 已有存档数据时不覆盖（幂等保护）。
     */
    void InitializeDefaultChapterStates();

    /**
     * 运行结束后更新指定章节的状态（不可逆升级）。
     *
     * 升级规则（EChapterState 值越大越高，不可逆）:
     *   · Available / Locked → Completed（任意通过即标记为已完成）
     *   · Completed + S 评级 → Mastered
     *   · Mastered 不降级（即使再次 S 评级仍保持 Mastered）
     *
     * @param CharacterID  目标角色 ID
     * @param ChapterIndex 已完成的章节索引（0-based）
     * @param Rating       本次运行的评级
     */
    void UpdateChapterStateAfterRun(FName CharacterID, int32 ChapterIndex, ERatingGrade Rating);

    /**
     * 解锁指定章节的下一章（CS_Locked → CS_Available）。
     *
     * 条件:
     *   · CompletedChapterIndex + 1 为有效索引
     *   · 下一章当前状态恰好为 CS_Locked（不操作已解锁的章节）
     *
     * @param CharacterID           目标角色 ID
     * @param CompletedChapterIndex 刚完成的章节索引
     */
    void UnlockNextChapter(FName CharacterID, int32 CompletedChapterIndex);

    // ------------------------------------------------------------------
    // 私有工具方法
    // ------------------------------------------------------------------

    /**
     * 尝试按三级优先级加载 URunLoopConfig DataAsset。
     * 优先级: 硬路径资产 → Config UPROPERTY → CDO 默认值（返回 nullptr 时使用 CDO）
     */
    void LoadConfigAsset();

    /**
     * 尝试从硬路径 /Game/Data/RunLoop/DT_ChapterDefinitions 加载章节定义 DataTable。
     * 加载失败时输出 Warning 日志；BuildRunConfig 在表为空时走安全回退路径。
     */
    void LoadChapterDefinitionsTable();

    /**
     * 尝试从硬路径 /Game/Data/RunLoop/DT_UnlockDefinitions 加载解锁定义 DataTable。
     * 加载失败时输出 Warning 日志；CheckAndApplyUnlocks 在表为空时安全跳过 DT 遍历。
     */
    void LoadUnlockDefinitionsTable();

    /**
     * 从存档数据重建大厅菜单快照。
     * 在 PostInit 和每次运行结束后调用。
     */
    void RebuildLobbyMenuData(const FProgressSaveData& SaveData);

    /**
     * 核心状态转换方法 — 所有状态变化必须经过此入口。
     *
     * 守卫规则（违反时输出 Warning 日志并返回 false）:
     *   · GMS_Lobby    → GMS_RunActive: 允许（由 RequestStartRun 在验证 Config 后调用）
     *   · GMS_RunActive→ GMS_RunEnd:    允许（仅从 GMS_RunActive 跳转）
     *   · GMS_RunEnd   → GMS_Result:    允许（仅从 GMS_RunEnd 跳转）
     *   · GMS_Result   → GMS_Lobby:     允许（仅从 GMS_Result 跳转）
     *   · 其余任何组合:                  拒绝，输出 Warning 日志
     *
     * 注意: 此方法不负责广播 Delegate，由调用方在 TransitionTo 成功后负责。
     *
     * @param NewState  目标状态
     * @return          转换是否成功
     */
    bool TransitionTo(EGameMacroState NewState);

    /**
     * 将宏观状态从 GMS_RunEnd 推进到 GMS_Result（内部调用）。
     * 在运行结束结算完成（S10 评分完毕）后由内部逻辑触发。
     * S-014: 由 FinalizeSettlement Step 10 调用。
     */
    void TransitionToResult();

    /**
     * 构建运行结果并执行 RUN_ACTIVE → RUN_END 转换的共用内部实现。
     * HandleMissionSuccess / HandleMissionFailed / HandleRunAbandoned 均委托此方法。
     * S-014: 内部调用 BeginSettlement(Result) 启动结算序列。
     *
     * @param Result  要广播的运行结果
     */
    void EndRunWithResult(ERunResult Result);

    // ------------------------------------------------------------------
    // S-015: ObservationProgress 辅助方法
    // ------------------------------------------------------------------

    /**
     * 清空本次运行内的触发点访问记录（RequestStartRun 时调用）。
     * 确保每次新运行的去重集合从零开始，不受上一次运行残留数据影响。
     */
    void ResetRunTriggers();

    /**
     * 结算 Step 5c 的成功加成实现（ContinueSettlement 内调用）。
     * 仅 RR_Success 路径调用；累加 Config->ObservationSuccessBonus，截断至 100.0f。
     */
    void ApplySuccessBonus();

    /**
     * 消费情报加成：写入 RunConfig.IntelBonusModifier 并重置 ObservationProgress。
     * RequestStartRun 在 ObservationProgress >= Threshold 时调用。
     * 对传入的 RunConfig（出参）写入修正值。
     *
     * @param OutRunConfig  待写入 IntelBonusModifier 的运行配置（引用修改）
     */
    void ConsumeIntelBonus(FRunConfig& OutRunConfig);
};
