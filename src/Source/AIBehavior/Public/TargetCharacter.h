// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-029 — AIBehavior 模块骨架 + ATargetCharacter
// File:  AIBehavior/Public/TargetCharacter.h
//
// ATargetCharacter — 目标 NPC 角色基类
//
// 架构层次 (GDD §3.1):
//   ATargetCharacter (ACharacter 子类)
//   ├── ATargetAIController (AutoPossessAI = PlacedInWorldOrSpawned)
//   │   ├── UBehaviorTreeComponent
//   │   ├── UBlackboardComponent
//   │   └── UAIPerceptionComponent (Sight + Hearing)
//   ├── UScheduleComponent          ← 占位，S-032 实现
//   └── UAlertStateMachineComponent ← 占位，S-033 实现
//
// 接口说明:
//   · GetTargetWorldPosition / GetTargetWorldRotation / GetTargetEyePosition
//     供 S01 / S08 每帧查询目标空间数据 (GDD §3.8.3)
//   · GetCurrentPerceptionParams  供 S01 轮询 AI 感知参数 (GDD §3.8.3)
//   · GetCurrentAIState           供 S01 查询 AlertLevel 修正因子依据
//   · IsNarrativeLocked / SetNarrativeLocked  供 S03 锁定叙事状态 [ADR-007]
//
// [ADR-004] 不重复定义 ETargetAIState / FTargetPerceptionParams — 来自 ObserverCore
// [ADR-002] FOnTargetAlertStateChanged / FOnNarrativeTriggerReached 来自 ObserverCore
// [ADR-003] UDA_AIParameters / UDA_TargetSchedule 驱动全部可调参数
// [ADR-005] OnRunStarted 回调中等待 S06 OnEnvironmentReady 后才完成初始化
// Control Manifest: 本文件不得 include 任何 StealthSystem 模块头文件

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Types/ObserverEnums.h"
#include "Types/ObserverStructs.h"
#include "Types/ObserverDelegates.h"
#include "TargetCharacter.generated.h"

class ATargetAIController;
class UDA_AIParameters;
class UDA_TargetSchedule;

// ============================================================
// 占位组件前向声明（S-032 / S-033 将实现这两个组件）
// ============================================================
class UScheduleComponent;
class UAlertStateMachineComponent;

/**
 * ATargetCharacter
 *
 * 可跟踪目标 NPC 的基类 Actor。持有 AI 控制器、日程组件和警觉状态机组件占位，
 * 暴露 S01 / S08 所需的空间数据查询接口与状态委托。
 *
 * 重要说明 (S-029 骨架阶段):
 *   · UScheduleComponent / UAlertStateMachineComponent 为占位声明，
 *     BeginPlay 中 CreateDefaultSubobject 会创建实例，但组件逻辑留白。
 *   · GetCurrentPerceptionParams() 暂返回硬编码 ROUTINE 默认值 [AC-5]。
 *   · OnRunStarted 绑定骨架 — 注册回调但不执行实际初始化 [ADR-005]。
 */
UCLASS(BlueprintType, Blueprintable)
class AIBEHAVIOR_API ATargetCharacter : public ACharacter
{
    GENERATED_BODY()

public:

    ATargetCharacter();

    // -----------------------------------------------------------------------
    // 组件引用（占位声明）
    // -----------------------------------------------------------------------

    /**
     * 日程跟随组件（占位）。
     * 由 UDA_TargetSchedule 驱动路径点跟随逻辑；S-032 实现。
     * 骨架阶段：CreateDefaultSubobject 创建实例，所有方法为空 TODO。
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI|Components",
        meta = (AllowPrivateAccess = "true",
                ToolTip = "日程跟随组件（占位）；由 UDA_TargetSchedule 驱动；S-032 实现"))
    UScheduleComponent* ScheduleComponent;

    /**
     * 警觉状态机组件（占位）。
     * 管理 4 状态 AlertStateMachine（ROUTINE/ALERT/SEARCHING/SUSPICIOUS）；S-033 实现。
     * 状态变化时广播 OnTargetAlertStateChanged Delegate。
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI|Components",
        meta = (AllowPrivateAccess = "true",
                ToolTip = "警觉状态机组件（占位）；4 状态 FSM，状态变化广播 OnTargetAlertStateChanged；S-033 实现"))
    UAlertStateMachineComponent* AlertStateMachineComponent;

    // -----------------------------------------------------------------------
    // DataAsset 配置引用
    // -----------------------------------------------------------------------

    /**
     * AI 全量参数配置资产。
     * [ADR-003] 三级回退：此字段指定 → 默认路径资产 → CDO 默认值。
     * BeginPlay 时注入到 ATargetAIController。
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Config",
        meta = (ToolTip = "AI 全量参数配置资产 UDA_AIParameters；空时使用 CDO 默认值 [ADR-003]"))
    UDA_AIParameters* AIParameters;

    /**
     * 角色日程配置资产。
     * [ADR-003] 每角色每章节一份资产。OnRunStarted 中由 RunConfig 索引正确资产。
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Config",
        meta = (ToolTip = "目标角色日程配置资产 UDA_TargetSchedule；OnRunStarted 中由 RunConfig 索引"))
    UDA_TargetSchedule* TargetSchedule;

    // -----------------------------------------------------------------------
    // 运行时状态（只读）
    // -----------------------------------------------------------------------

    /**
     * 当前 AI 行为状态（同步自 UAlertStateMachineComponent）。
     * 外部通过 GetCurrentAIState() 查询；不允许直接写入。
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI|State",
        meta = (ToolTip = "当前 AI 行为状态；由 UAlertStateMachineComponent 驱动，S01 据此调整 F_alert 修正"))
    ETargetAIState CurrentAIState;

    // -----------------------------------------------------------------------
    // Delegate 实例（S02 Delegate 在 ObserverDelegates.h 声明，此处持有实例）
    // -----------------------------------------------------------------------

    /**
     * AI 行为状态变化委托。
     * 广播时机: UAlertStateMachineComponent 发生状态跃迁时。
     * Consumer: S01 订阅以更新 F_alert 修正因子 [ADR-002, ADR-006]。
     */
    UPROPERTY(BlueprintAssignable, Category = "AI|Events",
        meta = (ToolTip = "AI 状态变化委托；S01 订阅以更新 F_alert 修正；ADR-002 / ADR-006"))
    FOnTargetAlertStateChanged OnTargetAlertStateChanged;

    /**
     * 叙事触发点到达委托。
     * 广播时机: UScheduleComponent 检测到当前路径点 NarrativeTriggerID 非空时。
     * Consumer: S03 NarrativeSubsystem 激活对应叙事节点 [ADR-002]。
     */
    UPROPERTY(BlueprintAssignable, Category = "AI|Events",
        meta = (ToolTip = "叙事触发委托；UScheduleComponent 到达叙事路径点时广播；S03 订阅 [ADR-002]"))
    FOnNarrativeTriggerReached OnNarrativeTriggerReached;

    // -----------------------------------------------------------------------
    // S01 / S08 空间数据查询接口 (GDD §3.8.3)
    // -----------------------------------------------------------------------

    /**
     * 返回目标角色当前世界坐标（根骨骼位置）。
     * Consumer: S01 噪声扩散计算原点；S08 HUD 目标指示器距离计算。
     * 实现: 返回 GetActorLocation()（骨架阶段）。
     *
     * @return 目标角色当前世界坐标（cm）
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "AI|Interface")
    FVector GetTargetWorldPosition() const;

    /**
     * 返回目标角色当前世界旋转（Actor Yaw）。
     * Consumer: S08 目标指示器方向箭头；S01 视线锥计算。
     * 实现: 返回 GetActorRotation()（骨架阶段）。
     *
     * @return 目标角色当前世界旋转
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "AI|Interface")
    FRotator GetTargetWorldRotation() const;

    /**
     * 返回目标角色眼部位置（头部骨骼插槽 "head"，无则回退到 Z+160 cm）。
     * Consumer: S01 视线射线的发射原点（目标视角）；覆盖检测射线终点。
     * 实现: 优先 GetMesh()->GetSocketLocation("head")，无骨骼时 GetActorLocation() + (0,0,160)。
     *
     * @return 目标眼部世界坐标（cm）
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "AI|Interface")
    FVector GetTargetEyePosition() const;

    // -----------------------------------------------------------------------
    // AI 感知参数查询接口 (GDD §3.8.3 / AC-5)
    // -----------------------------------------------------------------------

    /**
     * 返回当前 AI 状态对应的感知参数快照。
     * 骨架阶段（AC-5）：暂返回硬编码 ROUTINE 默认值（与 FTargetPerceptionParams CDO 一致）。
     * S-031 实现后：委托给 ATargetAIController::GetCurrentPerceptionParams()。
     * Consumer: S01 每帧轮询此接口以获取 FOV/VisualRange/HearingRadius 等参数。
     *
     * @return 当前 AI 感知参数快照
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "AI|Interface")
    FTargetPerceptionParams GetCurrentPerceptionParams() const;

    // -----------------------------------------------------------------------
    // AI 状态查询接口
    // -----------------------------------------------------------------------

    /**
     * 返回当前 AI 行为状态（枚举值）。
     * Consumer: S01 计算 F_alert 修正因子；S08 HUD 目标状态图标显示。
     *
     * @return 当前 ETargetAIState
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "AI|Interface")
    ETargetAIState GetCurrentAIState() const;

    // -----------------------------------------------------------------------
    // NarrativeLock 接口 (GDD Epic E-005 Scope / ADR-007)
    // -----------------------------------------------------------------------

    /**
     * 设置叙事锁定状态。
     * true 时 BT NarrativeLock 块获得最高优先级，AI 感知暂停。
     * 由 S03 NarrativeSubsystem 在叙事触发时调用。
     *
     * @param bLocked  true = 进入叙事锁定，false = 解除叙事锁定
     */
    UFUNCTION(BlueprintCallable, Category = "AI|NarrativeLock")
    void SetNarrativeLocked(bool bLocked);

    /**
     * 查询当前是否处于叙事锁定状态。
     * Consumer: S03 确认锁定生效后再推进叙事节点。
     *
     * @return true = 正在叙事锁定中
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "AI|NarrativeLock")
    bool IsNarrativeLocked() const;

    // -----------------------------------------------------------------------
    // GetTargetIndicatorData 接口（S08 HUD 轮询，GDD Epic E-005 Scope）
    // -----------------------------------------------------------------------

    /**
     * 返回 HUD 目标指示器数据快照（供 S08 每帧轮询）。
     * 骨架阶段：返回 CDO 默认值（bTargetVisible=false, Distance=0）。
     * S-035 实现后：填充真实位置/可见性/屏幕坐标数据。
     *
     * @return HUD 目标指示器数据
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "AI|Interface")
    FTargetIndicatorData GetTargetIndicatorData() const;

protected:

    virtual void BeginPlay() override;

private:

    // -----------------------------------------------------------------------
    // NarrativeLock 内部状态
    // -----------------------------------------------------------------------

    /** 当前叙事锁定状态标志；由 SetNarrativeLocked() 写入，IsNarrativeLocked() 读取 */
    bool bNarrativeLocked = false;

    // -----------------------------------------------------------------------
    // OnRunStarted 绑定骨架 (ADR-005)
    // -----------------------------------------------------------------------

    /**
     * FOnRunStarted 回调骨架。
     * BeginPlay 中订阅 RunLoopSubsystem.OnRunStarted；
     * 实际初始化逻辑在收到 S06 OnEnvironmentReady 信号后执行 [ADR-005]。
     * 骨架阶段：TODO — 缓存 RunConfig，等待 OnEnvironmentReady。
     *
     * @param Config  本次运行配置
     */
    UFUNCTION()
    void HandleRunStarted(FRunConfig Config);

    /**
     * S06 UrbanEnvironment OnEnvironmentReady 回调骨架（占位）。
     * [ADR-005] NavMesh 和路径点就绪后才初始化 UScheduleComponent 和 UAIPerceptionComponent。
     * 骨架阶段：TODO — 触发 UScheduleComponent::InitializeSchedule() 等。
     */
    UFUNCTION()
    void HandleEnvironmentReady();

    /** 缓存的 RunConfig（HandleRunStarted 中暂存，等待 OnEnvironmentReady 后使用）*/
    FRunConfig CachedRunConfig;
};
