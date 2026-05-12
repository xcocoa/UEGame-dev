// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-029 — AIBehavior 模块骨架 + ATargetCharacter
//        S-030 — 行为树框架 (BT+Blackboard) — OnPossess 初始化 + NarrativeLock BB 写入
//        S-031 — AI 感知系统 (视觉+听觉+个人空间) — UpdatePerceptionConfig + PerceptionScore
// File:  AIBehavior/Private/TargetAIController.cpp

#include "TargetAIController.h"
#include "AIBehaviorConfig.h"
#include "BBKeys.h"
#include "PerceptionScoreCalculator.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISenseConfig_Hearing.h"
#include "BehaviorTree/BehaviorTree.h"
#include "GameFramework/Character.h"

ATargetAIController::ATargetAIController()
{
    // -----------------------------------------------------------------------
    // 组件创建（GDD §3.1 架构要求）
    // -----------------------------------------------------------------------

    // BehaviorTreeComponent — 行为树执行器
    BehaviorTreeComponent = CreateDefaultSubobject<UBehaviorTreeComponent>(
        TEXT("BehaviorTreeComponent"));

    // BlackboardComponent — BT 决策变量存储
    BlackboardComponent = CreateDefaultSubobject<UBlackboardComponent>(
        TEXT("BlackboardComponent"));

    // AIPerceptionComponent — Sight + Hearing 感知系统
    AIPerceptionComponent = CreateDefaultSubobject<UAIPerceptionComponent>(
        TEXT("AIPerceptionComponent"));
    SetPerceptionComponent(*AIPerceptionComponent);

    // -----------------------------------------------------------------------
    // Sight Sense 配置（S-031: ROUTINE 默认值对应 GDD §3.3.2）
    // OnPossess 后 UpdatePerceptionConfig(TAS_Routine) 从 UDA_AIParameters 覆盖
    // -----------------------------------------------------------------------
    SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(
        TEXT("SightConfig"));
    if (SightConfig)
    {
        // GDD §3.3.2 ROUTINE: VisualRange=1800cm，FOVHalfAngle=55°
        // LoseSightRadius = VisualRange + 10%（UE4 建议：稍大于 SightRadius 防止边界振荡）
        SightConfig->SightRadius                  = 1800.0f;
        SightConfig->LoseSightRadius              = 1980.0f;
        // UE4 PeripheralVisionAngleDegrees 对应主视野半角（不是周边视野半角）
        // 三区域判断在 FPerceptionScoreCalculator 内部实现，此处设为最大感知角（周边上限 80°）
        // 使 UAIPerceptionComponent 尽可能广播刺激，精确区域判断由得分计算器完成
        SightConfig->PeripheralVisionAngleDegrees = 80.0f;
        SightConfig->SetMaxAge(8.0f);
        SightConfig->DetectionByAffiliation.bDetectEnemies    = true;
        SightConfig->DetectionByAffiliation.bDetectNeutrals   = true;
        SightConfig->DetectionByAffiliation.bDetectFriendlies = false;
        AIPerceptionComponent->ConfigureSense(*SightConfig);
    }

    // -----------------------------------------------------------------------
    // Hearing Sense 配置（S-031: ROUTINE 默认值对应 GDD §3.3.3）
    // -----------------------------------------------------------------------
    HearingConfig = CreateDefaultSubobject<UAISenseConfig_Hearing>(
        TEXT("HearingConfig"));
    if (HearingConfig)
    {
        // GDD §3.3.3 ROUTINE: HearingRadius=800cm
        HearingConfig->HearingRange = 800.0f;
        HearingConfig->SetMaxAge(4.0f);
        HearingConfig->DetectionByAffiliation.bDetectEnemies    = true;
        HearingConfig->DetectionByAffiliation.bDetectNeutrals   = true;
        HearingConfig->DetectionByAffiliation.bDetectFriendlies = false;
        AIPerceptionComponent->ConfigureSense(*HearingConfig);
    }

    // 默认支配感知类型为 Sight
    AIPerceptionComponent->SetDominantSense(SightConfig->GetSenseImplementation());

    // 初始化缓存状态
    CachedAIState  = ETargetAIState::TAS_Routine;
    AIParameters   = nullptr;
    BehaviorTreeAsset = nullptr;
}

void ATargetAIController::BeginPlay()
{
    Super::BeginPlay();

    // 注册感知事件回调
    if (AIPerceptionComponent)
    {
        AIPerceptionComponent->OnTargetPerceptionUpdated.AddDynamic(
            this, &ATargetAIController::OnTargetPerceptionUpdated);
    }

    // S-031: 若 AIParameters 有效，以 ROUTINE 初始参数覆盖构造函数中的临时值
    if (AIParameters)
    {
        UpdatePerceptionConfig(ETargetAIState::TAS_Routine);
    }
}

void ATargetAIController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);

    // -----------------------------------------------------------------------
    // S-030: 初始化 Blackboard 并运行行为树 (GDD §3.5.1 / AC-1)
    // -----------------------------------------------------------------------
    if (!BehaviorTreeAsset)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("ATargetAIController::OnPossess — BehaviorTreeAsset 为空！"
                 "请在 Blueprint 子类或 GameMode 中为 %s 指定 BT_TargetCharacter 资产。"),
            *GetName());
        return;
    }

    if (!BehaviorTreeAsset->BlackboardAsset)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("ATargetAIController::OnPossess — BehaviorTree [%s] 没有绑定 BlackboardAsset！"),
            *BehaviorTreeAsset->GetName());
        return;
    }

    // 1. 初始化 Blackboard（必须先于 StartTree）
    if (BlackboardComponent && UseBlackboard(BehaviorTreeAsset->BlackboardAsset, BlackboardComponent))
    {
        // 写入 Blackboard Key 初始值
        BlackboardComponent->SetValueAsInt(FBBKeys::AIState,
            static_cast<int32>(ETargetAIState::TAS_Routine));
        BlackboardComponent->SetValueAsFloat(FBBKeys::AlertLevel, 0.0f);
        BlackboardComponent->SetValueAsInt(FBBKeys::CurrentWaypointIndex, 0);
        BlackboardComponent->SetValueAsBool(FBBKeys::HasActiveStimulus, false);
        BlackboardComponent->SetValueAsBool(FBBKeys::IsNarrativeLocked, false);
        BlackboardComponent->SetValueAsInt(FBBKeys::SearchRotationIndex, 0);
        // LastStimulusLocation / TargetActor 保持 zero/null 默认值

        UE_LOG(LogTemp, Log,
            TEXT("ATargetAIController::OnPossess — Blackboard [%s] 初始化完成。"),
            *BehaviorTreeAsset->BlackboardAsset->GetName());
    }
    else
    {
        UE_LOG(LogTemp, Error,
            TEXT("ATargetAIController::OnPossess — UseBlackboard 失败！控制器: %s"),
            *GetName());
        return;
    }

    // 2. 启动行为树（5 优先级块：NarrativeLock > Suspicious > Searching > Alert > Routine）
    if (BehaviorTreeComponent)
    {
        RunBehaviorTree(BehaviorTreeAsset);
        UE_LOG(LogTemp, Log,
            TEXT("ATargetAIController::OnPossess — BehaviorTree [%s] 已启动。"),
            *BehaviorTreeAsset->GetName());
    }
}

void ATargetAIController::OnUnPossess()
{
    Super::OnUnPossess();

    // TODO(S-030): 停止行为树
    // BehaviorTreeComponent->StopTree(EBTStopMode::Safe);

    // 注销感知回调
    if (AIPerceptionComponent)
    {
        AIPerceptionComponent->OnTargetPerceptionUpdated.RemoveDynamic(
            this, &ATargetAIController::OnTargetPerceptionUpdated);
    }
}

void ATargetAIController::UpdatePerceptionConfig(ETargetAIState NewState)
{
    // S-031: [ADR-003] 三级回退机制 — 指定资产 → 运行时缓存 CDO 默认值
    // 没有 AIParameters 时使用 GDD §3.3.2 硬编码默认值（ROUTINE）

    // 先更新缓存状态，GetCurrentPerceptionParams() 依赖此值
    CachedAIState = NewState;

    if (!SightConfig || !HearingConfig || !AIPerceptionComponent)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("ATargetAIController::UpdatePerceptionConfig — 感知组件未初始化（Controller: %s）"),
            *GetName());
        return;
    }

    // -----------------------------------------------------------------------
    // 读取各 AIState 对应参数（无 AIParameters 时回退到 GDD 基准值）
    // GDD §3.3.2 / §3.3.3
    // -----------------------------------------------------------------------
    float NewVisualRange   = 1800.0f;  // ROUTINE 基准
    float NewFOVHalfAngle  = 55.0f;   // ROUTINE 基准（GDD 实际值，不同于 CDO 45°）
    float NewPeripheralHalf= 80.0f;   // ROUTINE 基准
    float NewHearingRadius = 800.0f;  // ROUTINE 基准

    if (AIParameters)
    {
        switch (NewState)
        {
            case ETargetAIState::TAS_Routine:
                NewVisualRange    = AIParameters->VisualRange_Routine;
                NewFOVHalfAngle   = AIParameters->FOVHalfAngle_Routine;
                NewPeripheralHalf = AIParameters->FOVHalfAngle_Routine
                                    * AIParameters->PeripheralZoneFactor;
                NewHearingRadius  = AIParameters->HearingRadius_Routine;
                break;

            case ETargetAIState::TAS_Alert:
                NewVisualRange    = AIParameters->VisualRange_Alert;
                NewFOVHalfAngle   = AIParameters->FOVHalfAngle_Alert;
                NewPeripheralHalf = AIParameters->FOVHalfAngle_Alert
                                    * AIParameters->PeripheralZoneFactor;
                NewHearingRadius  = AIParameters->HearingRadius_Alert;
                break;

            case ETargetAIState::TAS_Searching:
                NewVisualRange    = AIParameters->VisualRange_Searching;
                NewFOVHalfAngle   = AIParameters->FOVHalfAngle_Searching;
                NewPeripheralHalf = AIParameters->FOVHalfAngle_Searching
                                    * AIParameters->PeripheralZoneFactor;
                NewHearingRadius  = AIParameters->HearingRadius_Searching;
                break;

            case ETargetAIState::TAS_Suspicious:
                NewVisualRange    = AIParameters->VisualRange_Suspicious;
                NewFOVHalfAngle   = AIParameters->FOVHalfAngle_Suspicious;
                NewPeripheralHalf = AIParameters->FOVHalfAngle_Suspicious
                                    * AIParameters->PeripheralZoneFactor;
                NewHearingRadius  = AIParameters->HearingRadius_Suspicious;
                break;

            default:
                UE_LOG(LogTemp, Warning,
                    TEXT("ATargetAIController::UpdatePerceptionConfig — 未知 AIState=%d，保持当前参数"),
                    static_cast<int32>(NewState));
                return;
        }
    }
    else
    {
        // 无 DataAsset：使用 GDD §3.3.2/3.3.3 硬编码基准值
        switch (NewState)
        {
            case ETargetAIState::TAS_Alert:
                NewVisualRange    = 2200.0f;
                NewFOVHalfAngle   = 70.0f;
                NewPeripheralHalf = 85.0f;
                NewHearingRadius  = 1200.0f;
                break;
            case ETargetAIState::TAS_Searching:
                NewVisualRange    = 2500.0f;
                NewFOVHalfAngle   = 80.0f;
                NewPeripheralHalf = 88.0f;
                NewHearingRadius  = 1600.0f;
                break;
            case ETargetAIState::TAS_Suspicious:
                NewVisualRange    = 2800.0f;
                NewFOVHalfAngle   = 90.0f;
                NewPeripheralHalf = 90.0f;
                NewHearingRadius  = 2000.0f;
                break;
            default: // TAS_Routine — 已用上方初始化值
                break;
        }
    }

    // -----------------------------------------------------------------------
    // 写入 UAISenseConfig_Sight
    // UE4 PeripheralVisionAngleDegrees 设为周边视觉上限，
    // 精确三区域判断由 FPerceptionScoreCalculator 完成
    // -----------------------------------------------------------------------
    SightConfig->SightRadius                  = NewVisualRange;
    SightConfig->LoseSightRadius              = NewVisualRange * 1.1f;  // 10% 缓冲防边界振荡
    SightConfig->PeripheralVisionAngleDegrees = FMath::Min(NewPeripheralHalf, 90.0f);

    // -----------------------------------------------------------------------
    // 写入 UAISenseConfig_Hearing
    // -----------------------------------------------------------------------
    HearingConfig->HearingRange = NewHearingRadius;

    // -----------------------------------------------------------------------
    // 通知 UE4 感知系统重新注册（参数变更必须调用，否则不生效）
    // -----------------------------------------------------------------------
    AIPerceptionComponent->RequestStimuliListenerUpdate();

    UE_LOG(LogTemp, Log,
        TEXT("ATargetAIController::UpdatePerceptionConfig — State=%d "
             "VisualRange=%.0f FOV=%.1f° PeripheralHalf=%.1f° HearingRadius=%.0f (Controller: %s)"),
        static_cast<int32>(NewState),
        NewVisualRange, NewFOVHalfAngle, NewPeripheralHalf, NewHearingRadius,
        *GetName());
}

FTargetPerceptionParams ATargetAIController::GetCurrentPerceptionParams() const
{
    // S-031: 根据 CachedAIState 从 AIParameters 构建实际参数快照。
    // [ADR-003] 三级回退：AIParameters → GDD 基准值 → CDO 默认值

    FTargetPerceptionParams Params;

    // PersonalSpaceRadius 不随 AIState 变化（GDD §3.3.4）
    Params.PersonalSpaceRadius = AIParameters
        ? AIParameters->PersonalSpaceRadius
        : 250.0f;

    if (AIParameters)
    {
        switch (CachedAIState)
        {
            case ETargetAIState::TAS_Routine:
                Params.FOVHalfAngle       = AIParameters->FOVHalfAngle_Routine;
                Params.PeripheralHalfAngle= AIParameters->FOVHalfAngle_Routine
                                            * AIParameters->PeripheralZoneFactor;
                Params.VisualRange        = AIParameters->VisualRange_Routine;
                Params.HearingRadius      = AIParameters->HearingRadius_Routine;
                break;

            case ETargetAIState::TAS_Alert:
                Params.FOVHalfAngle       = AIParameters->FOVHalfAngle_Alert;
                Params.PeripheralHalfAngle= AIParameters->FOVHalfAngle_Alert
                                            * AIParameters->PeripheralZoneFactor;
                Params.VisualRange        = AIParameters->VisualRange_Alert;
                Params.HearingRadius      = AIParameters->HearingRadius_Alert;
                break;

            case ETargetAIState::TAS_Searching:
                Params.FOVHalfAngle       = AIParameters->FOVHalfAngle_Searching;
                Params.PeripheralHalfAngle= AIParameters->FOVHalfAngle_Searching
                                            * AIParameters->PeripheralZoneFactor;
                Params.VisualRange        = AIParameters->VisualRange_Searching;
                Params.HearingRadius      = AIParameters->HearingRadius_Searching;
                break;

            case ETargetAIState::TAS_Suspicious:
                Params.FOVHalfAngle       = AIParameters->FOVHalfAngle_Suspicious;
                Params.PeripheralHalfAngle= AIParameters->FOVHalfAngle_Suspicious
                                            * AIParameters->PeripheralZoneFactor;
                Params.VisualRange        = AIParameters->VisualRange_Suspicious;
                Params.HearingRadius      = AIParameters->HearingRadius_Suspicious;
                break;

            default:
                // 未知状态：保持 CDO 默认值
                break;
        }
    }
    else
    {
        // 无 DataAsset：GDD §3.3.2/3.3.3 硬编码基准值（与 UpdatePerceptionConfig 对称）
        switch (CachedAIState)
        {
            case ETargetAIState::TAS_Routine:
                Params.FOVHalfAngle        = 55.0f;
                Params.PeripheralHalfAngle = 80.0f;
                Params.VisualRange         = 1800.0f;
                Params.HearingRadius       = 800.0f;
                break;
            case ETargetAIState::TAS_Alert:
                Params.FOVHalfAngle        = 70.0f;
                Params.PeripheralHalfAngle = 85.0f;
                Params.VisualRange         = 2200.0f;
                Params.HearingRadius       = 1200.0f;
                break;
            case ETargetAIState::TAS_Searching:
                Params.FOVHalfAngle        = 80.0f;
                Params.PeripheralHalfAngle = 88.0f;
                Params.VisualRange         = 2500.0f;
                Params.HearingRadius       = 1600.0f;
                break;
            case ETargetAIState::TAS_Suspicious:
                Params.FOVHalfAngle        = 90.0f;
                Params.PeripheralHalfAngle = 90.0f;
                Params.VisualRange         = 2800.0f;
                Params.HearingRadius       = 2000.0f;
                break;
            default:
                break;
        }
    }

    return Params;
}

void ATargetAIController::SetNarrativeLock(bool bLocked)
{
    // -----------------------------------------------------------------------
    // S-030: 写入 BB IsNarrativeLocked Key；控制感知暂停 [ADR-007]
    // -----------------------------------------------------------------------

    // 1. 写入 Blackboard Key（BT NarrativeLock 块 Decorator 读取此 Key）
    if (BlackboardComponent)
    {
        BlackboardComponent->SetValueAsBool(FBBKeys::IsNarrativeLocked, bLocked);
    }

    // 2. 感知系统同步（bLocked=true 时暂停所有感知，防止叙事期间 AlertLevel 变化）
    // [ADR-007] EC-01: 叙事锁定期间 SVC_PerceptionUpdate 不累积 AlertLevel
    if (AIPerceptionComponent)
    {
        AIPerceptionComponent->SetSenseEnabled(
            UAISenseConfig_Sight::StaticClass(), !bLocked);
        AIPerceptionComponent->SetSenseEnabled(
            UAISenseConfig_Hearing::StaticClass(), !bLocked);
    }

    // 3. 同步到 Pawn（ATargetCharacter::SetNarrativeLocked 内部 flag）
    APawn* ControlledPawn = GetPawn();
    if (ControlledPawn)
    {
        // 动态转型：避免 include TargetCharacter.h（[ADR-004] 控制头文件依赖）
        // 接口约定: ATargetCharacter 实现了 ITargetCharacterInterface（S-034 若提取接口）
        // 骨架阶段: 直接调用 ATargetCharacter::SetNarrativeLocked（需前向声明）
        // TODO(S-034): 改为通过接口调用以解除头文件耦合
        if (auto* TargetChar = Cast<ACharacter>(ControlledPawn))
        {
            // 通过反射调用，避免包含具体头文件
            UFunction* SetLockFunc = TargetChar->FindFunction(TEXT("SetNarrativeLocked"));
            if (SetLockFunc)
            {
                struct { bool bLockArg; } Params{ bLocked };
                TargetChar->ProcessEvent(SetLockFunc, &Params);
            }
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("ATargetAIController::SetNarrativeLock — %s (Controller: %s)"),
        bLocked ? TEXT("LOCKED") : TEXT("UNLOCKED"),
        *GetName());
}

bool ATargetAIController::IsNarrativeLocked() const
{
    // S-030: 从 Blackboard 读取 IsNarrativeLocked Key
    if (BlackboardComponent)
    {
        return BlackboardComponent->GetValueAsBool(FBBKeys::IsNarrativeLocked);
    }
    return false;
}

void ATargetAIController::OnTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus)
{
    // TODO(S-031): 解析 Stimulus 类型（Sight / Hearing / PersonalSpace）
    // 并通知 UAlertStateMachineComponent 更新 AlertLevel
    // 骨架阶段：空实现，等待 S-031 AlertStateMachine 集成
}
