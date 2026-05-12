// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-049 — UIHUD 模块骨架 + 屏幕状态机
// File:  UIHUD/Public/Components/UResultScreenWidget.h
//
// UResultScreenWidget — 任务结算界面 Widget（RESULT 状态显示）
// [GDD S08 Section 3.8] 任务评分界面显示规则
// 数据源: S05 推送 FMissionResultData（含 S10 评分数据）+ OnUnlockTriggered
// 回调: UIHUDManager.OnResultDismissed() → S05
//       UIHUDManager.OnResultScreenReady  → S05（触发解锁队列推送）
//
// 实现留白: 本文件为 S-049 骨架，完整实现在 S-052 中完成

#pragma once

#include "CoreMinimal.h"
#include "ObserverHUDWidget.h"
#include "Types/ObserverEnums.h"
#include "Types/ObserverStructs.h"
#include "UResultScreenWidget.generated.h"

/**
 * 任务结算数据（S05 在进入 RESULT 宏状态时推送）。
 * 对应 GDD S08 Section 3.8 中的 FMissionResultData。
 */
USTRUCT(BlueprintType)
struct UIHUD_API FMissionResultDisplayData
{
    GENERATED_BODY()

    /** 综合评级 */
    UPROPERTY(BlueprintReadOnly, Category = "Result")
    ERatingGrade Grade = ERatingGrade::RG_C;

    /** 基础分 */
    UPROPERTY(BlueprintReadOnly, Category = "Result")
    int32 BaseScore = 0;

    /** 被发现惩罚（负值）*/
    UPROPERTY(BlueprintReadOnly, Category = "Result")
    int32 DetectionPenalty = 0;

    /** 时间奖励 */
    UPROPERTY(BlueprintReadOnly, Category = "Result")
    int32 TimeBonus = 0;

    /** 情报奖励 */
    UPROPERTY(BlueprintReadOnly, Category = "Result")
    int32 IntelBonus = 0;

    /** 最终分数 */
    UPROPERTY(BlueprintReadOnly, Category = "Result")
    int32 FinalScore = 0;

    /** 是否创下最佳纪录 */
    UPROPERTY(BlueprintReadOnly, Category = "Result")
    bool bIsNewBestRating = false;

    /** 角色 ID（用于大厅跳转）*/
    UPROPERTY(BlueprintReadOnly, Category = "Result")
    FName CharacterID;

    /** 章节索引 */
    UPROPERTY(BlueprintReadOnly, Category = "Result")
    int32 ChapterIndex = 0;
};

/**
 * UResultScreenWidget
 *
 * 任务结算全屏界面，覆盖整个屏幕。
 *
 * 激活条件: 屏幕状态 RESULT。
 *
 * 展示序列 [GDD 3.8]:
 *   1. 全屏黑色背景淡入（0.5s）
 *   2. 评级字母弹性缩放动画（0.4s）
 *   3. 最佳纪录标记（如适用，0.2s 淡入）
 *   4. 分数明细逐行淡入（每行间隔 0.1s）
 *   5. 广播 OnResultScreenReady → S05 开始推送解锁通知
 *   6. 解锁通知卡片从右侧逐一滑入
 *   7. "继续"按钮淡入 + AutoSkip 倒计时进度条
 *
 * EC-04 防御: AutoSkip 倒计时中途收到新解锁 → 重置倒计时。
 * EC-06 防御: UnlockedItems 为空 → 跳过步骤 6，直接进入步骤 7。
 *
 * 设计约束 [TR-S08-002]: 不持有分数计算逻辑，所有数据来自 S05 推送。
 */
UCLASS(BlueprintType, Blueprintable)
class UIHUD_API UResultScreenWidget : public UObserverHUDWidget
{
    GENERATED_BODY()

public:
    UResultScreenWidget(const FObjectInitializer& ObjectInitializer);

    // =========================================================
    // 外部数据推送接口（由 UIHUDManager 调用）
    // =========================================================

    /**
     * 设置并开始展示任务结算数据。
     * 由 UIHUDManager 在收到 S05 RESULT 宏状态时调用。
     *
     * @param ResultData  来自 S05 的结算数据
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Result")
    void BeginResultPresentation(const FMissionResultDisplayData& ResultData);

    /**
     * 接收单条解锁通知（由 UIHUDManager 转发 S05 OnUnlockTriggered）。
     * 加入待展示队列，若 AutoSkip 正在倒计时则重置倒计时 [GDD EC-04]。
     *
     * @param Data  来自 S05 的解锁数据
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Result")
    void AddUnlockNotification(const FUnlockData& Data);

    /**
     * 玩家手动点击"继续"按钮。
     * 触发 BroadcastResultDismissed() 并切换至 LOBBY。
     */
    UFUNCTION(BlueprintCallable, Category = "UI|Result")
    void OnContinueButtonClicked();

    // =========================================================
    // 状态查询
    // =========================================================

    /** AutoSkip 倒计时是否正在进行 */
    UFUNCTION(BlueprintCallable, Category = "UI|Result")
    bool IsAutoSkipRunning() const { return bAutoSkipRunning; }

    /** 剩余 AutoSkip 时间（秒）*/
    UFUNCTION(BlueprintCallable, Category = "UI|Result")
    float GetAutoSkipRemaining() const { return AutoSkipRemaining; }

protected:
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual void OnScreenStateEnter_Implementation(EScreenState NewState, EScreenState PrevState) override;
    virtual void OnScreenStateExit_Implementation(EScreenState OldState, EScreenState NextState) override;

private:
    // =========================================================
    // 运行时状态
    // =========================================================

    /** 当前结算数据 */
    FMissionResultDisplayData CurrentResultData;

    /** 是否已完成所有解锁通知展示（触发"继续"按钮显示）*/
    bool bAllUnlocksPresented;

    /** AutoSkip 倒计时是否激活 */
    bool bAutoSkipRunning;

    /** AutoSkip 剩余时间（秒）*/
    float AutoSkipRemaining;

    /** 待展示解锁通知队列 */
    TArray<FUnlockData> PendingUnlockNotifications;

    /** 展示阶段计数器（用于控制动画序列进度）*/
    int32 PresentationPhase;
};
