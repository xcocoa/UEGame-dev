// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-017 — InputCamera 模块骨架 + 输入映射
//        S-019 — SpringArm 相机系统和 FOV 动态
//        S-020 — Cover 附着 + Dodge 系统
// File:  InputCamera/Public/InputCameraConfig.h
//
// 负责人:   InputCamera 模块
// Consumers: AObserverPlayerCharacter (速度/相机), AObserverPlayerController (灵敏度/冷却)
//
// 使用方式:
//   在 Project Settings → Game → Input Camera Config 或 Blueprint 中创建
//   UInputCameraConfig 资产，并在 GameMode / Character 的 BeginPlay 引用。
//
// 规则 [G-Tuning]: 所有数值均通过此 DataAsset 暴露，禁止在代码中硬编码。

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "InputCameraConfig.generated.h"

/**
 * UInputCameraConfig
 *
 * InputCamera 模块的全局参数数据资产（约 30 个参数）。
 * 所有调试与平衡调整均在此处进行，代码层不得出现魔法数字。
 *
 * 分组:
 *   1. 移动参数
 *   2. 相机参数
 *   3. FOV 参数
 *   4. 闪躲参数
 *   5. Cover 参数
 *   6. 其他参数
 */
UCLASS(BlueprintType, Blueprintable)
class INPUTCAMERA_API UInputCameraConfig : public UDataAsset
{
    GENERATED_BODY()

public:

    UInputCameraConfig();

    // =======================================================================
    // 1. 移动参数 (Movement)
    // =======================================================================

    /** 步行速度（单位: cm/s）。普通行走时 CharacterMovement->MaxWalkSpeed。*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement",
        meta = (ClampMin = "0.0", ClampMax = "2000.0", UIMin = "0.0", UIMax = "2000.0"))
    float WalkSpeed;

    /** 奔跑速度（单位: cm/s）。按住 Sprint 时 CharacterMovement->MaxWalkSpeed。*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement",
        meta = (ClampMin = "0.0", ClampMax = "2000.0"))
    float RunSpeed;

    /** 蹲伏速度（单位: cm/s）。蹲伏状态下 CharacterMovement->MaxWalkSpeed。*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement",
        meta = (ClampMin = "0.0", ClampMax = "1000.0"))
    float CrouchSpeed;

    /** 掩体移动速度（单位: cm/s）。贴墙时横向滑动的最大速度。*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement",
        meta = (ClampMin = "0.0", ClampMax = "1000.0"))
    float CoverSpeed;

    /**
     * Idle 过渡延迟（单位: s）。
     * 方向输入归零后，维持此时长才切换到 MS_Idle，防止微输入导致频繁 Idle 切换。
     * 对应 GDD §3.2: WALK → IDLE 转换条件。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement",
        meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float IdleInputDelay;

    /**
     * Crouch Toggle 防抖延迟（单位: s）。
     * 两次 Crouch 切换之间的最短间隔，防止误操作连续切换。
     * 对应 GDD §3.2: WALK ↔ CROUCH toggle 防抖。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement",
        meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float CrouchDebounceDelay;

    // =======================================================================
    // 2. 相机参数 (Camera)
    // =======================================================================

    /** 弹簧臂默认长度（单位: cm）。站立/行走时的相机距离。*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera",
        meta = (ClampMin = "50.0", ClampMax = "800.0"))
    float SpringArmLength;

    /** 弹簧臂最小长度（单位: cm）。碰撞收缩时的最短距离下限。*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera",
        meta = (ClampMin = "10.0", ClampMax = "200.0"))
    float SpringArmMinLength;

    /** 弹簧臂收缩速度（单位: cm/s）。检测到障碍物时快速缩短的速率。*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera",
        meta = (ClampMin = "0.0", ClampMax = "2000.0"))
    float RetractSpeed;

    /** 弹簧臂延伸速度（单位: cm/s）。障碍物消失后缓慢恢复的速率。*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera",
        meta = (ClampMin = "0.0", ClampMax = "2000.0"))
    float ExtendSpeed;

    /**
     * 站立时相机高度偏移（单位: cm）。
     * 对应 SpringArm->SocketOffset.Z（普通/冲刺状态）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera",
        meta = (ClampMin = "0.0", ClampMax = "200.0"))
    float CameraHeight_Idle;

    /**
     * 蹲伏时相机高度偏移（单位: cm）。
     * 蹲伏状态下 SpringArm->SocketOffset.Z 目标值，通过 Lerp 过渡。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera",
        meta = (ClampMin = "0.0", ClampMax = "200.0"))
    float CameraHeight_Crouch;

    /**
     * 掩体时相机高度偏移（单位: cm）。
     * Cover 状态下 SpringArm->SocketOffset.Z 目标值。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera",
        meta = (ClampMin = "0.0", ClampMax = "200.0"))
    float CameraHeight_Cover;

    /**
     * 相机高度插值速度（FInterpTo 的 InterpSpeed 参数）。
     * 值越大过渡越快；建议范围 3.0 ~ 10.0。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera",
        meta = (ClampMin = "0.1", ClampMax = "20.0"))
    float CameraHeightLerpSpeed;

    /**
     * 站立时弹簧臂臂长（单位: cm）。
     * 站立/行走/奔跑状态下 SpringArm->TargetArmLength 目标值。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera",
        meta = (ClampMin = "50.0", ClampMax = "800.0"))
    float SpringArmLength_Stand;

    /**
     * 蹲伏时弹簧臂臂长（单位: cm）。
     * 蹲伏状态下 SpringArm->TargetArmLength 目标值。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera",
        meta = (ClampMin = "50.0", ClampMax = "800.0"))
    float SpringArmLength_Crouch;

    /**
     * 掩体时弹簧臂臂长（单位: cm）。
     * Cover 状态下 SpringArm->TargetArmLength 目标值。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera",
        meta = (ClampMin = "50.0", ClampMax = "800.0"))
    float SpringArmLength_Cover;

    /**
     * 相机最小弹簧臂长度（单位: cm）。
     * 碰撞收缩下限，防止相机穿入角色模型。
     * 注意: 此字段替代原 SpringArmMinLength，与 CameraMinArmLength 统一命名。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera",
        meta = (ClampMin = "10.0", ClampMax = "200.0"))
    float CameraMinArmLength;

    /**
     * 右肩偏移量 Y（单位: cm）。
     * SpringArm->SocketOffset.Y 的目标值，使相机偏向玩家右肩。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera",
        meta = (ClampMin = "-200.0", ClampMax = "200.0"))
    float CameraShoulderOffsetY;

    // -----------------------------------------------------------------------
    // 相机旋转参数 (Camera Rotation)
    // -----------------------------------------------------------------------

    /**
     * 手柄右摇杆水平旋转速率（单位: 度/秒）。
     * 鼠标输入直接调用 AddYawInput，不乘此系数；摇杆输入需乘此速率。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera",
        meta = (ClampMin = "0.0", ClampMax = "720.0"))
    float GamepadYawRate;

    /**
     * 手柄右摇杆垂直旋转速率（单位: 度/秒）。
     * 摇杆俯仰旋转速率；鼠标直接传入。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera",
        meta = (ClampMin = "0.0", ClampMax = "360.0"))
    float GamepadPitchRate;

    /** Pitch 最小钳位角（单位: 度，负值向上看）。*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera",
        meta = (ClampMin = "-89.0", ClampMax = "0.0"))
    float PitchMin;

    /** Pitch 最大钳位角（单位: 度，正值向下看）。*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera",
        meta = (ClampMin = "0.0", ClampMax = "89.0"))
    float PitchMax;

    // =======================================================================
    // 3. FOV 参数
    // =======================================================================

    /** 普通 FOV（单位: 度）。站立/步行状态下的视野角。*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FOV",
        meta = (ClampMin = "40.0", ClampMax = "140.0"))
    float FOV_Normal;

    /** 奔跑 FOV（单位: 度）。冲刺时视野角略微扩大以增强速度感。*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FOV",
        meta = (ClampMin = "40.0", ClampMax = "140.0"))
    float FOV_Run;

    /**
     * FOV 插值速度（单位: 度/帧，用于 FInterpTo）。
     * 值越大过渡越快；建议范围 2.0 ~ 10.0。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FOV",
        meta = (ClampMin = "0.1", ClampMax = "20.0"))
    float FOV_LerpSpeed;

    // =======================================================================
    // 4. 闪躲参数 (Dodge)
    // =======================================================================

    /** 闪躲位移距离（单位: cm）。每次闪躲沿方向移动的总距离。*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dodge",
        meta = (ClampMin = "0.0", ClampMax = "500.0"))
    float DodgeDistance;

    /** 闪躲持续时间（单位: s）。位移动画/时间轴的总时长。*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dodge",
        meta = (ClampMin = "0.05", ClampMax = "2.0"))
    float DodgeDuration;

    /** 闪躲冷却时间（单位: s）。两次闪躲之间的最短间隔。*/
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dodge",
        meta = (ClampMin = "0.0", ClampMax = "10.0"))
    float DodgeCooldown;

    // =======================================================================
    // 5. Cover 参数
    // =======================================================================

    /**
     * 掩体吸附速度（单位: cm/s）。
     * 贴墙时角色向掩体目标点移动的速度（SetActorLocation 插值速率）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cover",
        meta = (ClampMin = "0.0", ClampMax = "2000.0"))
    float CoverSnapSpeed;

    /**
     * 掩体搜索半径（单位: cm）。
     * CoverAttach 按下时 SphereOverlap 扫描范围。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cover",
        meta = (ClampMin = "0.0", ClampMax = "1000.0"))
    float CoverSearchRadius;

    /**
     * Cover 过渡动画时长（单位: s）。
     * BeginCoverTransition 时 Lerp 从当前位置到 CoverSnapTarget 所需时间。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cover",
        meta = (ClampMin = "0.05", ClampMax = "2.0"))
    float CoverTransitionDuration;

    // =======================================================================
    // 6. 其他参数 (Misc)
    // =======================================================================

    /**
     * 回头看持续时间（单位: s）。
     * LookBehind 键按下后相机旋转 180° 所需的插值时间。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Misc",
        meta = (ClampMin = "0.05", ClampMax = "2.0"))
    float LookBehindDuration;

    /**
     * 自动回正延迟（单位: s）。
     * 玩家停止手动旋转相机后，自动对齐到角色朝向的等待时间。
     * 设为 0 表示禁用自动回正。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Misc",
        meta = (ClampMin = "0.0", ClampMax = "10.0"))
    float AutoRecenterDelay;

    /**
     * 输入死区半径（无量纲，∈ [0, 1]）。
     * 摇杆输入绝对值低于此值时视为零输入，防止摇杆漂移。
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Misc",
        meta = (ClampMin = "0.0", ClampMax = "0.5"))
    float DeadZoneRadius;
};
