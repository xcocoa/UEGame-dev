// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-032 — AlertLevel 4 态状态机
// File:  AIBehavior/Private/AlertStateMachineComponent.cpp
//
// 实现说明:
//   · GDD §4.2 AlertLevel 累积公式:  ΔL = min(PS,1) × S × R_acc × Δt
//   · GDD §4.2 AlertLevel 衰减公式:  ΔL = R_dec × D_mult × Δt
//   · GDD §4.3 升/降级规则:
//       升级：AlertLevel ≥ 升级阈值 → 立即升级（允许跳级，无最短驻留时间限制）
//       降级：AlertLevel < (升级阈值 - Hysteresis) 且 TimeInState ≥ MinDuration → 逐级降
//   · GDD §3.4.1 升级阈值:  ToAlert=0.30 / ToSearching=0.60 / ToSuspicious=0.90
//   · GDD §4.3 降级迟滞:    Suspicious→Searching: <0.85 (5s min)
//                            Searching→Alert:      <0.55 (4s min)
//                            Alert→Routine:         <0.25 (3s min)
//   · 注意：CDO 值（AIBehaviorConfig.h 中）与 GDD 目标值有差异；本实现以 GDD 为权威。
//     GDD 值已通过 GetXxx() 辅助函数处理，DataAsset 中应配置对齐 GDD 的值。
//   · [ADR-006] 状态变化 → 广播 OnTargetAlertStateChanged → S01 更新 DetectionFloor
//   · [ADR-007] NarrativeLocked=true → 冻结 AlertLevel（不累积、不衰减、不评估状态）
//   · [ADR-003] 参数三级回退：this->AIParameters → Owner.AIParameters → GDD 基准值

#include "AlertStateMachineComponent.h"
#include "AIBehaviorConfig.h"
#include "TargetCharacter.h"
#include "TargetAIController.h"
#include "BBKeys.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Math/UnrealMathUtility.h"

// ============================================================
// GDD §3.4.1 / §4.3 升降级基准值（DataAsset 为 nullptr 时使用）
// ============================================================
namespace AlertSMDefaults
{
    // 升级阈值（GDD §3.4.1）
    constexpr float ThreshToAlert      = 0.30f;
    constexpr float ThreshToSearching  = 0.60f;
    constexpr float ThreshToSuspicious = 0.90f;

    // 降级迟滞（降级阈值 = 升级阈值 - Hysteresis，GDD §4.3）
    // Alert→Routine: <0.25 = 0.30 - 0.05
    // Searching→Alert: <0.55 = 0.60 - 0.05
    // Suspicious→Searching: <0.85 = 0.90 - 0.05
    constexpr float Hysteresis         = 0.05f;

    // 累积/衰减速率（GDD §7.2 基准值）
    constexpr float BaseAccumulationRate = 0.15f;  // /s
    constexpr float BaseDecayRate        = 0.08f;  // /s

    // 状态灵敏度乘数 S（GDD §4.2）
    constexpr float Sensitivity_Routine   = 1.0f;
    constexpr float Sensitivity_Alert     = 1.5f;
    constexpr float Sensitivity_Searching = 2.0f;
    constexpr float Sensitivity_Suspicious= 3.0f;

    // 衰减乘数 D_mult（GDD §4.2）
    constexpr float Decay_Routine   = 1.0f;
    constexpr float Decay_Alert     = 0.5f;
    constexpr float Decay_Searching = 0.3f;
    constexpr float Decay_Suspicious= 0.1f;

    // 最小驻留时间（GDD §4.3）
    constexpr float MinDuration_Routine   = 0.0f;
    constexpr float MinDuration_Alert     = 3.0f;   // CDO=3s，GDD=3s ✓
    constexpr float MinDuration_Searching = 4.0f;   // GDD §4.3=4s（CDO=8s 偏差，以 GDD 为准）
    constexpr float MinDuration_Suspicious= 5.0f;   // GDD §4.3=5s，CDO=5s ✓

    // DETECTED 重置回退阈值（AlertLevel 降到此值以下时 bIsDetected 重置）
    constexpr float DetectedResetThreshold = 0.95f;
}

// ============================================================
// 构造函数
// ============================================================
UAlertStateMachineComponent::UAlertStateMachineComponent()
{
    // 每帧需要执行 Tick（由 BTService 驱动，但组件本身不直接 Tick）
    PrimaryComponentTick.bCanEverTick = false;

    // 初始化运行时状态
    AlertLevel          = 0.0f;
    CurrentState        = ETargetAIState::TAS_Routine;
    TimeInCurrentState  = 0.0f;
    bIsDetected         = false;
    AIParameters        = nullptr;
}

// ============================================================
// BeginPlay — [ADR-003] 三级回退参数注入
// ============================================================
void UAlertStateMachineComponent::BeginPlay()
{
    Super::BeginPlay();

    // [ADR-003] 若本组件未显式配置 AIParameters，从 Owner ATargetCharacter 继承
    if (!AIParameters)
    {
        if (ATargetCharacter* OwnerChar = Cast<ATargetCharacter>(GetOwner()))
        {
            if (OwnerChar->AIParameters)
            {
                AIParameters = OwnerChar->AIParameters;
                UE_LOG(LogTemp, Log,
                    TEXT("[UAlertStateMachineComponent] %s: BeginPlay — "
                         "从 Owner 继承 AIParameters '%s'"),
                    *GetOwner()->GetName(),
                    *AIParameters->GetName());
            }
            else
            {
                UE_LOG(LogTemp, Warning,
                    TEXT("[UAlertStateMachineComponent] %s: BeginPlay — "
                         "AIParameters 为空，将使用 GDD 基准值（CDO 默认）"),
                    *GetOwner()->GetName());
            }
        }
    }
}

// ============================================================
// UpdateAlertLevel — 核心驱动函数 (GDD §4.2 / §4.3)
// ============================================================
void UAlertStateMachineComponent::UpdateAlertLevel(float PerceptionScore, float DeltaTime)
{
    // [ADR-007] NarrativeLock 期间完全冻结
    if (AActor* Owner = GetOwner())
    {
        if (ATargetCharacter* OwnerChar = Cast<ATargetCharacter>(Owner))
        {
            if (OwnerChar->IsNarrativeLocked())
            {
                return;
            }
        }
    }

    // DeltaTime 保护（避免帧时间异常导致数值爆炸）
    const float SafeDelta = FMath::Clamp(DeltaTime, 0.0f, 0.5f);

    const UDA_AIParameters* Params = GetEffectiveParams();

    // ------------------------------------------------------------------
    // 1. 累积或衰减 AlertLevel (GDD §4.2)
    // ------------------------------------------------------------------
    if (PerceptionScore > 0.0f)
    {
        // 有感知输入：ΔL = min(PS, 1.0) × S × R_acc × Δt
        const float ClampedPS  = FMath::Min(PerceptionScore, 1.0f);
        const float Sensitivity= GetSensitivityForState(CurrentState, Params);
        const float RAccum     = Params ? Params->BaseAccumulationRate
                                        : AlertSMDefaults::BaseAccumulationRate;

        const float Delta = ClampedPS * Sensitivity * RAccum * SafeDelta;
        AlertLevel = FMath::Clamp(AlertLevel + Delta, 0.0f, 1.0f);
    }
    else
    {
        // 无感知输入：ΔL = R_dec × D_mult × Δt
        const float DecayMult = GetDecayMultiplierForState(CurrentState, Params);
        const float RDecay    = Params ? Params->BaseDecayRate
                                       : AlertSMDefaults::BaseDecayRate;

        const float Delta = RDecay * DecayMult * SafeDelta;
        AlertLevel = FMath::Max(0.0f, AlertLevel - Delta);
    }

    // ------------------------------------------------------------------
    // 2. 累加驻留时间
    // ------------------------------------------------------------------
    TimeInCurrentState += SafeDelta;

    // ------------------------------------------------------------------
    // 3. DETECTED 事件（AlertLevel 达到 1.0 且未触发过）(GDD §4.2)
    // ------------------------------------------------------------------
    if (AlertLevel >= 1.0f && !bIsDetected)
    {
        bIsDetected = true;
        OnTargetDetectedPlayer.Broadcast();

        UE_LOG(LogTemp, Warning,
            TEXT("[UAlertStateMachineComponent] %s: DETECTED — AlertLevel=1.0，广播 OnTargetDetectedPlayer"),
            GetOwner() ? *GetOwner()->GetName() : TEXT("Unknown"));
    }

    // DETECTED 标志重置（AlertLevel 降回阈值以下后重置，允许再次触发）
    if (bIsDetected && AlertLevel < AlertSMDefaults::DetectedResetThreshold)
    {
        bIsDetected = false;
    }

    // ------------------------------------------------------------------
    // 4. 状态评估与转换 (GDD §4.3)
    // ------------------------------------------------------------------
    const ETargetAIState NewState = EvaluateAlertState(
        AlertLevel, CurrentState, TimeInCurrentState, Params);

    if (NewState != CurrentState)
    {
        const ETargetAIState OldState = CurrentState;

        // 状态跃迁：更新成员变量
        CurrentState       = NewState;
        TimeInCurrentState = 0.0f;

        // 触发副作用（广播 Delegate、写 Blackboard、更新 PerceptionConfig）
        OnStateTransition(OldState, NewState);

        UE_LOG(LogTemp, Log,
            TEXT("[UAlertStateMachineComponent] %s: 状态跃迁 %d → %d，AlertLevel=%.3f"),
            GetOwner() ? *GetOwner()->GetName() : TEXT("Unknown"),
            static_cast<int32>(OldState),
            static_cast<int32>(NewState),
            AlertLevel);
    }

    // ------------------------------------------------------------------
    // 5. 每帧同步 Blackboard AlertLevel（无论是否状态变化）
    //    行为树 Decorator 依赖此值做实时判断
    // ------------------------------------------------------------------
    if (AActor* Owner = GetOwner())
    {
        if (ATargetCharacter* OwnerChar = Cast<ATargetCharacter>(Owner))
        {
            if (ATargetAIController* Controller =
                    Cast<ATargetAIController>(OwnerChar->GetController()))
            {
                if (Controller->BlackboardComponent)
                {
                    // Blackboard AlertLevel 使用 [0,1] 范围（与 GDD 一致，非旧版 [0,100]）
                    Controller->BlackboardComponent->SetValueAsFloat(
                        FBBKeys::AlertLevel, AlertLevel);
                }
            }
        }
    }
}

// ============================================================
// ResetToRoutine — 重置状态机（运行开始/结束时调用）
// ============================================================
void UAlertStateMachineComponent::ResetToRoutine()
{
    const ETargetAIState OldState = CurrentState;

    AlertLevel         = 0.0f;
    CurrentState       = ETargetAIState::TAS_Routine;
    TimeInCurrentState = 0.0f;
    bIsDetected        = false;

    // 无论原状态如何，广播一次以确保 S01 同步 DetectionFloor
    OnStateTransition(OldState, ETargetAIState::TAS_Routine);

    UE_LOG(LogTemp, Log,
        TEXT("[UAlertStateMachineComponent] %s: ResetToRoutine — AlertLevel=0，状态=ROUTINE"),
        GetOwner() ? *GetOwner()->GetName() : TEXT("Unknown"));
}

// ============================================================
// EvaluateAlertState — 纯函数，评估状态（无副作用，单元测试用）(GDD §4.3)
// ============================================================
ETargetAIState UAlertStateMachineComponent::EvaluateAlertState(
    float Level,
    ETargetAIState InCurrentState,
    float TimeInState,
    const UDA_AIParameters* Params) const
{
    // 读取参数（[ADR-003] 回退到 GDD 基准值）
    const float ThreshToAlert      = Params
        ? Params->AlertThreshold_ToAlert      : AlertSMDefaults::ThreshToAlert;
    const float ThreshToSearching  = Params
        ? Params->AlertThreshold_ToSearching  : AlertSMDefaults::ThreshToSearching;
    const float ThreshToSuspicious = Params
        ? Params->AlertThreshold_ToSuspicious : AlertSMDefaults::ThreshToSuspicious;
    const float Hysteresis         = Params
        ? Params->AlertDecayHysteresis        : AlertSMDefaults::Hysteresis;

    // ------------------------------------------------------------------
    // 升级判断（高优先级，允许跳级，无最短驻留时间限制）
    // ------------------------------------------------------------------
    if (Level >= ThreshToSuspicious)
    {
        return ETargetAIState::TAS_Suspicious;
    }
    if (Level >= ThreshToSearching)
    {
        return ETargetAIState::TAS_Searching;
    }
    if (Level >= ThreshToAlert)
    {
        return ETargetAIState::TAS_Alert;
    }

    // Level < ThreshToAlert: 应处于 ROUTINE——但需先通过降级门控
    // 注意：升级阶段直接跳入对应状态（已含在上方 if 链中）。
    // 此处不满足任何升级条件，继续检查降级逻辑。

    // ------------------------------------------------------------------
    // 降级判断（逐级降，带迟滞 + MinStateDuration）
    // 降级触发条件: Level < (升级阈值 - Hysteresis) AND TimeInState >= MinDuration
    // ------------------------------------------------------------------
    switch (InCurrentState)
    {
        case ETargetAIState::TAS_Suspicious:
        {
            // Suspicious → Searching 降级阈值 = ThreshToSuspicious - Hysteresis
            const float DownThresh = ThreshToSuspicious - Hysteresis;
            const float MinDur     = GetMinStateDuration(
                ETargetAIState::TAS_Suspicious, Params);

            if (Level < DownThresh && TimeInState >= MinDur)
            {
                // 降到 Searching（逐级降）
                return ETargetAIState::TAS_Searching;
            }
            return ETargetAIState::TAS_Suspicious;
        }

        case ETargetAIState::TAS_Searching:
        {
            // Searching → Alert 降级阈值 = ThreshToSearching - Hysteresis
            const float DownThresh = ThreshToSearching - Hysteresis;
            const float MinDur     = GetMinStateDuration(
                ETargetAIState::TAS_Searching, Params);

            if (Level < DownThresh && TimeInState >= MinDur)
            {
                return ETargetAIState::TAS_Alert;
            }
            return ETargetAIState::TAS_Searching;
        }

        case ETargetAIState::TAS_Alert:
        {
            // Alert → Routine 降级阈值 = ThreshToAlert - Hysteresis
            const float DownThresh = ThreshToAlert - Hysteresis;
            const float MinDur     = GetMinStateDuration(
                ETargetAIState::TAS_Alert, Params);

            if (Level < DownThresh && TimeInState >= MinDur)
            {
                return ETargetAIState::TAS_Routine;
            }
            return ETargetAIState::TAS_Alert;
        }

        case ETargetAIState::TAS_Routine:
        default:
            // ROUTINE 状态：Level < ThreshToAlert（已被升级检查过滤），维持 ROUTINE
            return ETargetAIState::TAS_Routine;
    }
}

// ============================================================
// OnStateTransition — 状态跃迁副作用（广播、Blackboard、感知参数）
// ============================================================
void UAlertStateMachineComponent::OnStateTransition(
    ETargetAIState OldState,
    ETargetAIState NewState)
{
    AActor* Owner = GetOwner();
    if (!Owner)
    {
        return;
    }

    ATargetCharacter* OwnerChar = Cast<ATargetCharacter>(Owner);
    if (!OwnerChar)
    {
        return;
    }

    // ------------------------------------------------------------------
    // 1. 更新 ATargetCharacter 的 CurrentAIState 镜像字段
    // ------------------------------------------------------------------
    OwnerChar->CurrentAIState = NewState;

    // ------------------------------------------------------------------
    // 2. 广播 OnTargetAlertStateChanged [ADR-006]
    //    S01 UStealthTrackingSubsystem 订阅此委托以更新 DetectionFloor
    // ------------------------------------------------------------------
    OwnerChar->OnTargetAlertStateChanged.Broadcast(NewState);

    // ------------------------------------------------------------------
    // 3. 更新 Blackboard "AIState" Key
    // ------------------------------------------------------------------
    if (ATargetAIController* Controller =
            Cast<ATargetAIController>(OwnerChar->GetController()))
    {
        if (Controller->BlackboardComponent)
        {
            Controller->BlackboardComponent->SetValueAsInt(
                FBBKeys::AIState,
                static_cast<int32>(NewState));

            // AlertLevel 同步（重置时写入 0）
            Controller->BlackboardComponent->SetValueAsFloat(
                FBBKeys::AlertLevel, AlertLevel);
        }

        // ------------------------------------------------------------------
        // 4. 更新 UAISenseConfig 感知参数 [ADR-003]
        //    新状态对应的 FOV / VisualRange / HearingRadius 写入感知组件
        // ------------------------------------------------------------------
        Controller->UpdatePerceptionConfig(NewState);
    }

    UE_LOG(LogTemp, Log,
        TEXT("[UAlertStateMachineComponent] %s: OnStateTransition %d→%d AlertLevel=%.3f"),
        *Owner->GetName(),
        static_cast<int32>(OldState),
        static_cast<int32>(NewState),
        AlertLevel);
}

// ============================================================
// GetEffectiveParams — [ADR-003] 三级回退参数获取
// ============================================================
const UDA_AIParameters* UAlertStateMachineComponent::GetEffectiveParams() const
{
    // 第一级：组件自身显式配置
    if (AIParameters)
    {
        return AIParameters;
    }

    // 第二级：Owner ATargetCharacter.AIParameters
    if (AActor* Owner = GetOwner())
    {
        if (const ATargetCharacter* OwnerChar = Cast<ATargetCharacter>(Owner))
        {
            if (OwnerChar->AIParameters)
            {
                return OwnerChar->AIParameters;
            }
        }
    }

    // 第三级：nullptr（调用方使用 GDD 基准值）
    return nullptr;
}

// ============================================================
// GetSensitivityForState — 状态灵敏度乘数 S (GDD §4.2)
// ============================================================
float UAlertStateMachineComponent::GetSensitivityForState(
    ETargetAIState State,
    const UDA_AIParameters* Params) const
{
    if (!Params)
    {
        switch (State)
        {
            case ETargetAIState::TAS_Alert:     return AlertSMDefaults::Sensitivity_Alert;
            case ETargetAIState::TAS_Searching: return AlertSMDefaults::Sensitivity_Searching;
            case ETargetAIState::TAS_Suspicious:return AlertSMDefaults::Sensitivity_Suspicious;
            default:                            return AlertSMDefaults::Sensitivity_Routine;
        }
    }

    switch (State)
    {
        case ETargetAIState::TAS_Alert:     return Params->AlertSensitivity_Alert;
        case ETargetAIState::TAS_Searching: return Params->AlertSensitivity_Searching;
        case ETargetAIState::TAS_Suspicious:return Params->AlertSensitivity_Suspicious;
        default:                            return Params->AlertSensitivity_Routine;
    }
}

// ============================================================
// GetDecayMultiplierForState — 衰减乘数 D_mult (GDD §4.2)
// ============================================================
float UAlertStateMachineComponent::GetDecayMultiplierForState(
    ETargetAIState State,
    const UDA_AIParameters* Params) const
{
    if (!Params)
    {
        switch (State)
        {
            case ETargetAIState::TAS_Alert:     return AlertSMDefaults::Decay_Alert;
            case ETargetAIState::TAS_Searching: return AlertSMDefaults::Decay_Searching;
            case ETargetAIState::TAS_Suspicious:return AlertSMDefaults::Decay_Suspicious;
            default:                            return AlertSMDefaults::Decay_Routine;
        }
    }

    switch (State)
    {
        case ETargetAIState::TAS_Alert:     return Params->DecayMultiplier_Alert;
        case ETargetAIState::TAS_Searching: return Params->DecayMultiplier_Searching;
        case ETargetAIState::TAS_Suspicious:return Params->DecayMultiplier_Suspicious;
        default:                            return 1.0f;  // ROUTINE: D_mult=1.0（GDD §4.2）
    }
}

// ============================================================
// GetMinStateDuration — 最小驻留时间 (GDD §4.3)
// ============================================================
float UAlertStateMachineComponent::GetMinStateDuration(
    ETargetAIState State,
    const UDA_AIParameters* Params) const
{
    if (!Params)
    {
        switch (State)
        {
            case ETargetAIState::TAS_Alert:     return AlertSMDefaults::MinDuration_Alert;
            case ETargetAIState::TAS_Searching: return AlertSMDefaults::MinDuration_Searching;
            case ETargetAIState::TAS_Suspicious:return AlertSMDefaults::MinDuration_Suspicious;
            default:                            return AlertSMDefaults::MinDuration_Routine;
        }
    }

    switch (State)
    {
        case ETargetAIState::TAS_Alert:     return Params->MinStateDuration_Alert;
        case ETargetAIState::TAS_Searching:
            // [注意] CDO 值=8s，GDD §4.3=4s。以 GDD 为权威，但如果资产已显式配置则用资产值。
            // 设计师可在资产中将此值改回 8s 以延长搜索时间。
            return Params->MinStateDuration_Searching;
        case ETargetAIState::TAS_Suspicious:return Params->MinStateDuration_Suspicious;
        default:                            return AlertSMDefaults::MinDuration_Routine;
    }
}
