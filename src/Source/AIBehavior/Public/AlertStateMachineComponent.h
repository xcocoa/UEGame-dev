// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-032 — AlertLevel 4 态状态机
// File:  AIBehavior/Public/AlertStateMachineComponent.h
//
// UAlertStateMachineComponent — 管理 ATargetCharacter 的 4 态 AlertLevel 状态机
//
// 状态枚举 (GDD §3.4.1):
//   ROUTINE    [0.00, ThreshToAlert)      — 日常巡逻，正常感知
//   ALERT      [ThreshToAlert, ThreshToSearching)  — 警觉状态，加速感知
//   SEARCHING  [ThreshToSearching, ThreshToSuspicious) — 搜索模式，主动寻找
//   SUSPICIOUS [ThreshToSuspicious, 1.0)  — 高度怀疑，极高感知
//
// DETECTED 事件: AlertLevel ≥ 1.0 时广播 OnTargetDetectedPlayer（非常规状态，单次触发）
//
// AlertLevel 累积公式 (GDD §4.2，有感知输入):
//   ΔL = min(PS, 1.0) × S(state) × R_acc × Δt
//   PS = PerceptionScore (来自 S-031 FPerceptionScoreCalculator)
//   S  = 状态灵敏度乘数（ROUTINE=1.0 / ALERT=1.5 / SEARCHING=2.0 / SUSPICIOUS=3.0）
//   R_acc = BaseAccumulationRate（CDO: 0.15/s，GDD §7.2）
//
// AlertLevel 衰减公式 (GDD §4.2，无感知输入):
//   ΔL = R_dec × D_mult(state) × Δt
//   D_mult = 状态衰减乘数（ROUTINE=1.0 / ALERT=0.5 / SEARCHING=0.3 / SUSPICIOUS=0.1）
//   R_dec = BaseDecayRate（CDO: 0.08/s，GDD §7.2）
//
// 状态转换规则 (GDD §4.3):
//   升级：AlertLevel ≥ 对应阈值时立即升级（允许跳级，无最小驻留时间限制）
//   降级：AlertLevel < (升级阈值 - Hysteresis) 且驻留时间 >= MinStateDuration 时降级
//
// [ADR-006] 状态变化时广播 ATargetCharacter::OnTargetAlertStateChanged → S01 更新 DetectionFloor
// [ADR-007] IsNarrativeLocked=true 时 AlertLevel 完全冻结（不累积不衰减）
// [ADR-003] 参数由 UDA_AIParameters 驱动，三级回退：注入资产 → Owner 资产 → CDO 默认值
// [ADR-004] 不依赖 StealthSystem 模块头文件

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Types/ObserverEnums.h"
#include "AlertStateMachineComponent.generated.h"

class UDA_AIParameters;
class ATargetCharacter;
class ATargetAIController;

// ============================================================
// OnTargetDetectedPlayer — AlertLevel 达到 1.0 时广播（单次）
// Owner:    UAlertStateMachineComponent
// Consumer: S01 StealthTracking — 触发 MissionFailed 或 DetectionFloor=1.0
// ============================================================
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnAlertDetected);

/**
 * UAlertStateMachineComponent
 *
 * ATargetCharacter 的 AlertLevel 4 态状态机组件。
 * 由 BTService_UpdatePerception（tick=0.05s）每帧驱动 UpdateAlertLevel()。
 *
 * 外部接口:
 *   UpdateAlertLevel(PerceptionScore, DeltaTime) — 核心驱动函数
 *   ResetToRoutine()                              — 运行开始/结束时重置
 *   GetAlertLevel() / GetCurrentAIState()         — 状态查询
 *   EvaluateAlertState(...)                       — 纯函数（单元测试直接调用）
 *
 * 副作用（每次状态跃迁时执行）:
 *   1. 广播 ATargetCharacter::OnTargetAlertStateChanged [ADR-006]
 *   2. 更新 Blackboard Key "AIState" + "AlertLevel"
 *   3. 调用 ATargetAIController::UpdatePerceptionConfig(NewState)
 */
UCLASS(BlueprintType, Blueprintable,
    meta = (BlueprintSpawnableComponent,
            DisplayName = "Alert State Machine Component"))
class AIBEHAVIOR_API UAlertStateMachineComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    UAlertStateMachineComponent();

    // -----------------------------------------------------------------------
    // DataAsset 配置 [ADR-003]
    // -----------------------------------------------------------------------

    /**
     * AI 参数配置资产。
     * [ADR-003] 优先级：此字段赋值 > Owner ATargetCharacter.AIParameters > CDO 默认值。
     * BeginPlay 中若为空则自动从 Owner 拷贝引用。
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Config",
        meta = (ToolTip = "AI 参数配置资产；空时从 Owner ATargetCharacter 继承，再空则用 CDO 默认值 [ADR-003]"))
    UDA_AIParameters* AIParameters;

    // -----------------------------------------------------------------------
    // 主驱动接口
    // -----------------------------------------------------------------------

    /**
     * 每帧由 BTService_UpdatePerception（0.05s 间隔）调用。
     * 根据 PerceptionScore 决定累积或衰减 AlertLevel，然后评估状态转换。
     *
     * [ADR-007] IsNarrativeLocked=true 时直接返回，AlertLevel 完全冻结。
     *
     * @param PerceptionScore  S-031 PerceptionScoreCalculator 计算的综合感知得分 [0, ∞)。
     *                         0.0 = 无感知刺激（触发衰减）；>0.0 = 有感知刺激（触发累积）。
     * @param DeltaTime        帧时间间隔（秒，通常 = 0.05s）
     */
    UFUNCTION(BlueprintCallable, Category = "AI|AlertStateMachine")
    void UpdateAlertLevel(float PerceptionScore, float DeltaTime);

    /**
     * 重置状态机：AlertLevel=0，CurrentState=ROUTINE，TimeInCurrentState=0，bIsDetected=false。
     * ATargetCharacter::HandleEnvironmentReady() 和运行结束时调用。
     * 重置后广播一次 OnTargetAlertStateChanged(TAS_Routine) 通知 S01 同步 DetectionFloor。
     */
    UFUNCTION(BlueprintCallable, Category = "AI|AlertStateMachine")
    void ResetToRoutine();

    // -----------------------------------------------------------------------
    // 查询接口
    // -----------------------------------------------------------------------

    /**
     * 返回当前 AlertLevel [0.0, 1.0]。
     * Consumer: S01 每帧轮询以更新 DetectionLevel 公式中的 F_alert 修正因子。
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "AI|AlertStateMachine")
    float GetAlertLevel() const { return AlertLevel; }

    /**
     * 返回当前 AI 行为状态枚举。
     * Consumer: ATargetCharacter::GetCurrentAIState()、S08 HUD 目标状态图标。
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "AI|AlertStateMachine")
    ETargetAIState GetCurrentAIState() const { return CurrentState; }

    /**
     * 返回在当前状态的驻留时间（秒）。
     * Consumer: 行为树 Decorator（最小驻留时间防抖检查）。
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "AI|AlertStateMachine")
    float GetTimeInCurrentState() const { return TimeInCurrentState; }

    /**
     * 返回当前是否处于 DETECTED 状态（AlertLevel ≥ 1.0 曾触发）。
     * DETECTED 标志在 AlertLevel 降回 0.95 以下后重置，允许再次触发。
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "AI|AlertStateMachine")
    bool IsDetected() const { return bIsDetected; }

    // -----------------------------------------------------------------------
    // 纯函数（单元测试直接调用，无副作用）
    // -----------------------------------------------------------------------

    /**
     * 根据输入参数评估下一状态（不修改任何成员变量）。
     * 升级规则：AlertLevel ≥ 对应升级阈值时立即升级（允许跳级）。
     * 降级规则：AlertLevel < (升级阈值 - Hysteresis) 且 TimeInState ≥ MinDuration 时降级（逐级降）。
     *
     * @param Level         当前 AlertLevel [0, 1]
     * @param InCurrentState 当前状态
     * @param TimeInState    在当前状态的驻留时间（秒）
     * @param Params         参数资产指针（nullptr 时使用 GDD §3.4.1 / §4.3 基准值）
     * @return 评估后应处于的状态（等于 InCurrentState 表示无变化）
     */
    ETargetAIState EvaluateAlertState(
        float Level,
        ETargetAIState InCurrentState,
        float TimeInState,
        const UDA_AIParameters* Params) const;

    // -----------------------------------------------------------------------
    // Delegate 实例
    // -----------------------------------------------------------------------

    /**
     * AlertLevel 达到 1.0 时广播（仅广播一次，直到 AlertLevel 回落后重置）。
     * Consumer: S01 订阅以触发 MissionFailed(MFR_Detected) 或设置 DetectionFloor=1.0 [ADR-006]。
     */
    UPROPERTY(BlueprintAssignable, Category = "AI|Events",
        meta = (ToolTip = "AlertLevel ≥ 1.0 时广播（单次触发，直到 AlertLevel < 0.95 重置）；S01 订阅 [ADR-006]"))
    FOnAlertDetected OnTargetDetectedPlayer;

protected:

    virtual void BeginPlay() override;

private:

    // -----------------------------------------------------------------------
    // 运行时状态
    // -----------------------------------------------------------------------

    /**
     * 当前 AlertLevel [0.0, 1.0]。
     * 有感知输入时累积，无感知输入时衰减。达到 1.0 触发 DETECTED 事件。
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI|State",
        meta = (AllowPrivateAccess = "true",
                ClampMin = "0.0", ClampMax = "1.0",
                ToolTip = "当前 AlertLevel [0,1]；1.0 触发 DETECTED 事件"))
    float AlertLevel;

    /**
     * 当前 AI 行为状态（4 态 FSM）。
     * 与 ATargetCharacter::CurrentAIState 同步（由 OnStateTransition 写入）。
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI|State",
        meta = (AllowPrivateAccess = "true",
                ToolTip = "当前 AI 行为状态（ROUTINE/ALERT/SEARCHING/SUSPICIOUS）"))
    ETargetAIState CurrentState;

    /**
     * 在当前状态的累积驻留时间（秒）。
     * 每次状态跃迁时归零；用于降级迟滞防振荡判断。
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI|State",
        meta = (AllowPrivateAccess = "true",
                ClampMin = "0.0",
                ToolTip = "在当前状态的驻留时间（秒）；降级需满足 MinStateDuration"))
    float TimeInCurrentState;

    /**
     * DETECTED 事件已触发标志（防止重复广播）。
     * true 后，AlertLevel 降回 < 0.95 时重置为 false，允许下一次再触发。
     */
    bool bIsDetected;

    // -----------------------------------------------------------------------
    // 内部辅助函数
    // -----------------------------------------------------------------------

    /**
     * 根据状态返回 AlertLevel 累积灵敏度乘数 S (GDD §4.2)。
     * ROUTINE=1.0 / ALERT=1.5 / SEARCHING=2.0 / SUSPICIOUS=3.0（CDO 值）
     */
    float GetSensitivityForState(ETargetAIState State, const UDA_AIParameters* Params) const;

    /**
     * 根据状态返回 AlertLevel 衰减乘数 D_mult (GDD §4.2)。
     * ROUTINE=1.0 / ALERT=0.5 / SEARCHING=0.3 / SUSPICIOUS=0.1（CDO 值）
     */
    float GetDecayMultiplierForState(ETargetAIState State, const UDA_AIParameters* Params) const;

    /**
     * 根据状态返回最小驻留时间 (GDD §4.3)。
     * ROUTINE=0 / ALERT=3s / SEARCHING=8s / SUSPICIOUS=5s（CDO 值）
     */
    float GetMinStateDuration(ETargetAIState State, const UDA_AIParameters* Params) const;

    /**
     * 状态跃迁时执行的副作用（不修改 CurrentState，仅通知外部）:
     *   1. 广播 ATargetCharacter::OnTargetAlertStateChanged(NewState) [ADR-006]
     *   2. 更新 Blackboard "AIState" + "AlertLevel"
     *   3. 调用 ATargetAIController::UpdatePerceptionConfig(NewState)
     *   4. 更新 ATargetCharacter::CurrentAIState 镜像字段
     */
    void OnStateTransition(ETargetAIState OldState, ETargetAIState NewState);

    /**
     * 获取有效参数（[ADR-003] 三级回退）。
     * 优先级：this->AIParameters → Owner AIParameters → nullptr（调用方用基准值）
     */
    const UDA_AIParameters* GetEffectiveParams() const;
};
