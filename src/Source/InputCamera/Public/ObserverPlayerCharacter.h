// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-018 — 5 态移动状态机
//        S-019 — SpringArm 相机系统和 FOV 动态
//        S-020 — Cover 附着 + Dodge 系统
//        S-021 — S01 接口输出 (PlayerPosition + MovementState)
// File:  InputCamera/Public/ObserverPlayerCharacter.h
//
// 负责人:   InputCamera 模块
// Consumers: S01 (StealthTracking — F_move 修正 / 位置查询), S09 (Audio — 脚步音效)
//
// 依赖说明:
//   · EMovementState  — ObserverCore/Types/ObserverEnums.h
//   · FOnMovementStateChanged, FOnDodgeTriggered — ObserverCore/Types/ObserverDelegates.h
//   · UInputCameraConfig — InputCamera/Public/InputCameraConfig.h

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Types/ObserverEnums.h"
#include "Types/ObserverDelegates.h"
#include "ObserverPlayerCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputCameraConfig;

/**
 * AObserverPlayerCharacter
 *
 * 玩家角色基类。持有 SpringArm + Camera 层级，实现 5 态移动状态机
 * (Idle / Walk / Run / Crouch / Cover)，暴露状态查询接口与状态变化委托，
 * 供 S01/S09 等系统订阅。
 *
 * 状态机转换规则 (GDD §3.2):
 *   IDLE  → WALK  : 有方向输入
 *   WALK  → IDLE  : 输入归零 >= IdleInputDelay (0.1 s)
 *   WALK  → RUN   : Sprint 按下 + 方向输入
 *   RUN   → WALK  : Sprint 松开
 *   WALK ↔ CROUCH : Toggle（0.15 s 防抖）
 *   CROUCH + Sprint : 忽略（保持 Crouch）
 *   COVER  + Sprint : 忽略（保持 Cover）
 *   RUN   + CoverAttach : 忽略（附着逻辑在 S-020 实现）
 *
 * 实现原则:
 *   · 本类不处理输入绑定（由 AObserverPlayerController 负责）
 *   · 移动状态通过 SetMovementState() 内部更新并广播委托
 *   · 骨骼插槽名称作为常量维护，避免硬编码字符串散落各处
 */
UCLASS(BlueprintType, Blueprintable)
class INPUTCAMERA_API AObserverPlayerCharacter : public ACharacter
{
    GENERATED_BODY()

public:

    AObserverPlayerCharacter();

    // -----------------------------------------------------------------------
    // 相机组件
    // -----------------------------------------------------------------------

    /** 弹簧臂：控制相机与角色的距离和遮挡收缩 */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera",
        meta = (AllowPrivateAccess = "true"))
    USpringArmComponent* CameraBoom;

    /** 跟随相机 */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera",
        meta = (AllowPrivateAccess = "true"))
    UCameraComponent* FollowCamera;

    // -----------------------------------------------------------------------
    // 移动状态
    // -----------------------------------------------------------------------

    /**
     * 当前移动状态（Idle / Walk / Run / Crouch / Cover）。
     * 不直接暴露为 BlueprintReadWrite；外部通过 SetMovementState() 修改，
     * 保证委托广播的一致性。
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Movement")
    EMovementState CurrentMovementState;

    /**
     * 查询当前移动状态（只读）。
     * Consumer: S01 每帧调用以获取 F_move 修正因子。
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Movement")
    EMovementState GetMovementState() const;

    /**
     * 设置移动状态并广播 OnMovementStateChanged。
     * 仅供内部状态机逻辑调用；外部系统通过 ProcessMovementInput 等接口驱动状态。
     */
    UFUNCTION(BlueprintCallable, Category = "Movement")
    void SetMovementState(EMovementState NewState);

    // -----------------------------------------------------------------------
    // 状态机驱动接口（由 AObserverPlayerController 调用）
    // -----------------------------------------------------------------------

    /**
     * 每帧接收方向输入值 (∈ [-1, 1])。
     * Controller 在 HandleMoveForward / HandleMoveRight 中调用，
     * 同时向角色施加移动向量并缓存输入幅度供状态机使用。
     *
     * @param ForwardValue  前向轴值 (W/S)
     * @param RightValue    右向轴值 (A/D)
     */
    void ProcessMovementInput(float ForwardValue, float RightValue);

    /**
     * Sprint 键按下。
     * WALK  → RUN（若有方向输入）；IDLE 时记录待激活，待输入到来后切换。
     * CROUCH/COVER 状态下忽略（GDD §3.2）。
     */
    void OnSprintPressed();

    /**
     * Sprint 键松开。
     * RUN → WALK（若有方向输入）或 RUN → IDLE（无输入）。
     */
    void OnSprintReleased();

    /**
     * Crouch Toggle 切换。
     * WALK → CROUCH 或 CROUCH → WALK，有 CrouchDebounceDelay 防抖。
     * RUN / COVER 状态下忽略（GDD §3.2）。
     */
    void OnCrouchToggle();

    /**
     * 请求贴墙附着（Cover Attach）。
     * 仅作为状态入口，附着逻辑在 S-020 实现。
     * RUN 状态下忽略（GDD §3.2）。
     */
    void RequestCoverAttach();

    /**
     * 退出 Cover 状态。
     * COVER → WALK（若有输入）或 COVER → IDLE（无输入）。
     */
    void ExitCover();

    /**
     * 查询当前帧是否有有效 Cover 候选点（UI 提示用）[AC-12]。
     * Consumer: S08 读取此标志决定是否显示 CoverAttach 提示图标。
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Cover")
    bool HasCandidateCoverPoint() const { return bHasCandidateCoverPoint; }

    /**
     * 请求闪躲 [S-020 AC-6~AC-11]。
     * WALK/CROUCH 状态且冷却结束时执行位移；其余状态忽略。
     */
    void RequestDodge();

    /**
     * 查询闪躲剩余冷却时间（UI 进度条用）。
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Dodge")
    float GetDodgeCooldownRemaining() const { return DodgeCooldownRemaining; }

    // -----------------------------------------------------------------------
    // S-019: 回望（LookBehind）驱动接口（由 AObserverPlayerController 调用）
    // -----------------------------------------------------------------------

    /**
     * 回望键按下：激活 LookBehind，插值到 180° 偏转。
     * 激活期间阻断手柄旋转输入（鼠标不阻断，以支持边回望边扫视）。
     */
    void OnLookBehindPressed();

    /**
     * 回望键松开：停止 LookBehind，插值回 0° 偏转。
     */
    void OnLookBehindReleased();

    // -----------------------------------------------------------------------
    // 位置查询
    // -----------------------------------------------------------------------

    /**
     * 返回角色骨骼根部的世界坐标。
     * Consumer: S01 噪声扩散原点计算。
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Position")
    FVector GetPlayerRootPosition() const;

    /**
     * 返回角色胸部骨骼的世界坐标（用于视线检测射线起点）。
     * Consumer: S01 可见度检测射线的发射原点。
     *
     * 实现说明: 优先使用 "chest" 骨骼插槽；若不存在则根据移动状态回退:
     *   · 站立系 (Idle / Walk / Run)   → ChestHeightFallback_Stand  (120 cm)
     *   · 蹲伏系 (Crouch / Cover)      → ChestHeightFallback_Crouch  (80 cm)
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Position")
    FVector GetPlayerChestPosition() const;

    // -----------------------------------------------------------------------
    // S-021: F_move 移动修正因子（GDD §4.5 查表，供 S01 StealthTracking 消费）
    // -----------------------------------------------------------------------

    /** S01 GDD §4.5 — 静止时检测速率修正因子 */
    static constexpr float FMOVE_IDLE   = 0.7f;
    /** S01 GDD §4.5 — 步行时检测速率修正因子（基准值）*/
    static constexpr float FMOVE_WALK   = 1.0f;
    /** S01 GDD §4.5 — 奔跑时检测速率修正因子（最高噪声）*/
    static constexpr float FMOVE_RUN    = 1.8f;
    /** S01 GDD §4.5 — 蹲伏时检测速率修正因子 */
    static constexpr float FMOVE_CROUCH = 0.5f;
    /** S01 GDD §4.5 — 掩体时检测速率修正因子（最低噪声）*/
    static constexpr float FMOVE_COVER  = 0.2f;

    // -----------------------------------------------------------------------
    // 委托 (S07 — 供 S01 / S09 订阅)
    // -----------------------------------------------------------------------

    /**
     * 移动状态变化委托。
     * 广播时机: SetMovementState() 检测到状态实际改变时。
     * Consumer: S01 更新 F_move 检测修正；S09 切换脚步音效层。
     */
    UPROPERTY(BlueprintAssignable, Category = "Events")
    FOnMovementStateChanged OnMovementStateChanged;

    /**
     * 闪躲触发委托。
     * 广播时机: AObserverPlayerController::HandleDodgePressed() 调用后，
     *           角色完成闪躲位移启动帧时广播。
     * Consumer: S09 触发闪躲动作音效。
     */
    UPROPERTY(BlueprintAssignable, Category = "Events")
    FOnDodgeTriggered OnDodgeTriggered;

    // -----------------------------------------------------------------------
    // DataAsset 引用（供 BeginPlay 注入参数）
    // -----------------------------------------------------------------------

    /**
     * 输入/相机全局配置资产。
     * 在 GameMode 或 Blueprint 子类中赋值；BeginPlay 中读取速度等参数。
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Config")
    UInputCameraConfig* MovementConfig;

    // -----------------------------------------------------------------------
    // S-021: UI 输入阻断接口（供 S08 UISystem 调用）
    // -----------------------------------------------------------------------

    /**
     * UI 界面开关通知。
     * S08 在对话框 / 结果屏幕打开 / 关闭时调用。
     *
     * · bIsOpen = true  : 立即停止移动；阻断后续 ProcessMovementInput 和
     *                     EvaluateMovementState 的执行。
     *                     不修改 CurrentMovementState — COVER 等状态保持 [AC-7]。
     * · bIsOpen = false : 恢复输入响应；状态机在下一 Tick 重新评估。
     *
     * Consumer: S08 UISystem（通过 Controller 或 HUD 层调用）。
     */
    UFUNCTION(BlueprintCallable, Category = "UI")
    void OnUIStateChanged(bool bIsOpen);

    /**
     * 查询当前是否处于 UI 输入阻断状态（bUIInputBlocked）。
     * Consumer: S08 查询确认阻断生效、测试代码验证。
     */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UI")
    bool IsUIInputBlocked() const { return bUIInputBlocked; }

    // -----------------------------------------------------------------------
    // 输入轴缓存（供 AObserverPlayerController 读取，外部只读）
    // -----------------------------------------------------------------------

    /**
     * 本帧最新前向轴输入值 (∈ [-1, 1])。
     * 由 ProcessMovementInput() 写入；AObserverPlayerController 在 HandleMoveRight()
     * 中读取，以便同帧同步传入双轴值。外部不应直接写入此字段。
     */
    float CachedForwardValue;

    /**
     * 本帧最新右向轴输入值 (∈ [-1, 1])。
     * 由 ProcessMovementInput() 写入；AObserverPlayerController 在 HandleMoveForward()
     * 中读取，以便同帧同步传入双轴值。外部不应直接写入此字段。
     */
    float CachedRightValue;

    /**
     * 判断当前帧是否有方向输入（基于缓存值，已过死区）
     * 声明为 public 以供测试访问（不建议生产代码直接调用）。
     */
    bool HasDirectionalInput() const;

    // -----------------------------------------------------------------------
    // S-019: LookBehind 状态查询（供 Controller 决定是否阻断旋转输入）
    // -----------------------------------------------------------------------

    /**
     * 返回 LookBehind 当前 Alpha（0=正常朝向, 1=180° 偏转）。
     * Controller 根据此值决定是否阻断手柄旋转输入。
     */
    float GetLookBehindAlpha() const { return LookBehindAlpha; }

    /**
     * 返回 LookBehind 是否正在激活（按键持续按住）。
     */
    bool IsLookBehindActive() const { return bLookBehindActive; }

    // -----------------------------------------------------------------------
    // 测试辅助接口（Test-only — 仅供自动化测试调用，生产代码不应使用）
    // -----------------------------------------------------------------------

    /**
     * 直接驱动一帧状态机评估，供单元测试跳过 Tick 调用。
     * @param DeltaTime  模拟帧时长
     */
    void EvaluateMovementState_ForTest(float DeltaTime) { EvaluateMovementState(DeltaTime); }

    /**
     * 覆写 LastCrouchToggleTime，供测试模拟时间流逝后的防抖解除场景。
     * @param Time  游戏时间戳（单位: s）
     */
    void SetLastCrouchToggleTime_ForTest(float Time) { LastCrouchToggleTime = Time; }

    /**
     * 直接驱动一帧 Dodge 更新，供单元测试跳过 Tick 调用。
     * @param DeltaTime  模拟帧时长
     */
    void UpdateDodge_ForTest(float DeltaTime) { UpdateDodge(DeltaTime); }

    /**
     * 直接设置 DodgeCooldownRemaining，供测试注入冷却状态。
     * @param Cooldown  剩余冷却秒数
     */
    void SetDodgeCooldown_ForTest(float Cooldown) { DodgeCooldownRemaining = Cooldown; }

    /**
     * 直接设置 UI 输入阻断标志，供测试注入 UI 阻断状态。
     * @param bBlocked  true = 阻断输入，false = 恢复输入
     */
    void SetUIInputBlocked_ForTest(bool bBlocked) { bUIInputBlocked = bBlocked; }

protected:

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;

private:

    // -----------------------------------------------------------------------
    // 状态机内部字段
    // -----------------------------------------------------------------------

    /** Sprint 键当前是否被按住 */
    bool bSprintHeld = false;

    /** Crouch 是否处于切换激活状态（toggle 已按下） */
    bool bCrouchToggled = false;

    /**
     * 上次 Crouch Toggle 发生的游戏时间（用于防抖）。
     * 初始化为 -1.0f，确保游戏启动时第一次 Toggle 不被防抖拦截。
     */
    float LastCrouchToggleTime = -1.0f;

    /**
     * 方向输入归零后的累积时间（秒）。
     * 超过 IdleInputDelay 才切入 MS_Idle，防止短暂松手误触。
     */
    float IdleInputTimer = 0.0f;

    // -----------------------------------------------------------------------
    // S-020: Cover 内部字段
    // -----------------------------------------------------------------------

    /** 当前帧是否检测到有效 Cover 候选点（供 UI 读取 [AC-12]） */
    bool bHasCandidateCoverPoint = false;

    /** Cover 过渡动画是否正在进行（Lerp 锁定输入期间为 true） */
    bool bCoverTransitionActive = false;

    /** Cover Snap 目标世界坐标（由 UpdateCoverCandidate 写入） */
    FVector CoverSnapTarget = FVector::ZeroVector;

    /** Cover 墙面法线（决定 Cover 状态下横向移动切线方向 [AC-5]） */
    FVector CoverNormal = FVector::ForwardVector;

    /** Cover 过渡 Lerp 进度 [0, 1] */
    float CoverTransitionAlpha = 0.0f;

    /** Cover 过渡起始位置（BeginCoverTransition 时记录） */
    FVector CoverTransitionStartPos = FVector::ZeroVector;

    // -----------------------------------------------------------------------
    // S-020: Dodge 内部字段
    // -----------------------------------------------------------------------

    /** 闪躲位移是否正在进行 */
    bool bDodgeActive = false;

    /** 闪躲冷却剩余秒数；> 0 时拒绝新闪躲请求 [AC-7] */
    float DodgeCooldownRemaining = 0.0f;

    /** 闪躲活跃剩余时间；归零时解除输入锁定 */
    float DodgeActiveTimer = 0.0f;

    // -----------------------------------------------------------------------
    // S-019: LookBehind 内部字段
    // -----------------------------------------------------------------------

    /** LookBehind 键当前是否被按住 */
    bool bLookBehindActive = false;

    /**
     * LookBehind 插值进度（0=正常朝向, 1=180° 偏转）。
     * 按键按下时向 1 插值，松开时向 0 插值。
     * 速率 = 1.0 / Config->LookBehindDuration (单位: 1/s)。
     */
    float LookBehindAlpha = 0.0f;

    // -----------------------------------------------------------------------
    // S-021: UI 输入阻断
    // -----------------------------------------------------------------------

    /**
     * UI 界面打开时为 true；阻断 ProcessMovementInput 和 EvaluateMovementState [AC-6]。
     * 不影响 CurrentMovementState — COVER 等状态在 UI 打开期间保持不变 [AC-7]。
     */
    bool bUIInputBlocked = false;

    // -----------------------------------------------------------------------
    // S-020: Cover 私有函数
    // -----------------------------------------------------------------------

    /**
     * 每 Tick 轮询角色周围是否存在可附着掩体。
     * 结果写入 bHasCandidateCoverPoint / CoverSnapTarget / CoverNormal。
     * 使用 SphereOverlapActors + CoverSearchRadius 扫描。
     */
    void UpdateCoverCandidate();

    /**
     * 启动 Cover 附着过渡动画。
     * 锁定移动输入，记录起始位置，重置 Alpha。
     * @param Target  目标吸附世界坐标
     * @param Normal  墙面法线（决定横移切线方向）
     */
    void BeginCoverTransition(FVector Target, FVector Normal);

    /**
     * 每帧推进 Cover 过渡 Alpha（Lerp）。
     * Alpha >= 1 时调用 CompleteCoverTransition()。
     * @param DeltaTime  本帧时长（秒）
     */
    void UpdateCoverTransition(float DeltaTime);

    /**
     * Cover 过渡完成：将角色精确放置到 CoverSnapTarget，
     * 解锁输入，调用 SetMovementState(MS_Cover)。
     */
    void CompleteCoverTransition();

    // -----------------------------------------------------------------------
    // S-020: Dodge 私有函数
    // -----------------------------------------------------------------------

    /**
     * 执行实际闪躲位移。
     * LaunchCharacter(Dir * DodgeSpeed)，启动冷却计时，广播 OnDodgeTriggered。
     * @param Direction  归一化闪躲方向向量
     */
    void ExecuteDodge(FVector Direction);

    /**
     * 每帧更新闪躲冷却与活跃计时器。
     * @param DeltaTime  本帧时长（秒）
     */
    void UpdateDodge(float DeltaTime);

    // -----------------------------------------------------------------------
    // 状态机核心函数
    // -----------------------------------------------------------------------

    /**
     * 每 Tick 调用，综合当前输入与标志位决定下一状态。
     * 唯一允许调用 SetMovementState() 的路径（RequestCoverAttach/ExitCover 除外）。
     *
     * @param DeltaTime  本帧 DeltaTime，用于 IdleInputTimer 累加
     */
    void EvaluateMovementState(float DeltaTime);

    /**
     * 根据 CurrentMovementState 将对应速度写入 CharacterMovement->MaxWalkSpeed。
     * 仅在 SetMovementState() 确认状态变化后调用，避免每帧重复写入。
     */
    void ApplyMovementStatePhysics();

    // -----------------------------------------------------------------------
    // S-019: 相机更新函数（每 Tick 调用）
    // -----------------------------------------------------------------------

    /**
     * 根据 CurrentMovementState 计算目标弹簧臂长度（Stand/Crouch/Cover）。
     * 优先读取 Config 中的分状态值；Config 为 nullptr 时使用硬编码基准值。
     */
    float GetTargetArmLength() const;

    /**
     * 根据 CurrentMovementState 计算目标相机高度（SocketOffset.Z）。
     * 优先读取 Config；Config 为 nullptr 时使用 GDD §4.1 规定的基准值。
     */
    float GetTargetCameraHeight() const;

    /**
     * 非对称弹簧臂长度更新：
     *   · 收缩（遇障碍 / 状态切换缩短）: FInterpConstantTo，速率 RetractSpeed
     *   · 伸展（障碍消失 / 状态切换拉远）: FInterpConstantTo，速率 ExtendSpeed
     * 最终结果钳位在 [CameraMinArmLength, +INF]。
     * @param DeltaTime  本帧时长（秒）
     */
    void UpdateSpringArmLength(float DeltaTime);

    /**
     * 相机高度平滑（FInterpTo）。
     * SocketOffset.Z 从当前值向目标高度插值，速率 CameraHeightLerpSpeed。
     * @param DeltaTime  本帧时长（秒）
     */
    void UpdateCameraHeight(float DeltaTime);

    /**
     * FOV 动态更新（FInterpTo）。
     * Run 状态下向 FOV_Run 插值，其余状态向 FOV_Normal 插值。
     * @param DeltaTime  本帧时长（秒）
     */
    void UpdateFOV(float DeltaTime);

    /**
     * LookBehind 插值更新。
     * 按键激活时 Alpha → 1（180°），松开时 Alpha → 0（正常朝向）。
     * 速率 = 1.0 / LookBehindDuration（FInterpConstantTo 匀速插值）。
     * Alpha 变化量通过 AddControllerYawInput 偏置到 Controller 旋转上。
     * @param DeltaTime  本帧时长（秒）
     */
    void UpdateLookBehind(float DeltaTime);

    // -----------------------------------------------------------------------
    // 常量
    // -----------------------------------------------------------------------

    /**
     * 胸部骨骼回退高度偏移 — 站立姿态（Idle / Walk / Run）（单位: cm）。
     * 骨骼插槽 "chest" 不存在时，在非蹲伏状态下使用此值。
     */
    static constexpr float ChestHeightFallback_Stand  = 120.0f;

    /**
     * 胸部骨骼回退高度偏移 — 蹲伏/掩体姿态（Crouch / Cover）（单位: cm）。
     * 骨骼插槽 "chest" 不存在时，在蹲伏/掩体状态下使用此值。
     */
    static constexpr float ChestHeightFallback_Crouch = 80.0f;

    /** 胸部骨骼插槽名称 */
    static const FName ChestSocketName;
};
