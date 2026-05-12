// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-017 — InputCamera 模块骨架 + 输入映射
//        S-019 — SpringArm 相机系统和 FOV 动态
//        S-020 — Cover 附着 + Dodge 系统
// File:  InputCamera/Private/InputCameraConfig.cpp

#include "InputCameraConfig.h"

UInputCameraConfig::UInputCameraConfig()
{
    // =======================================================================
    // 1. 移动参数默认值
    // =======================================================================
    WalkSpeed           = 300.0f;
    RunSpeed            = 600.0f;
    CrouchSpeed         = 150.0f;
    CoverSpeed          = 100.0f;
    IdleInputDelay      = 0.1f;
    CrouchDebounceDelay = 0.15f;

    // =======================================================================
    // 2. 相机参数默认值
    // =======================================================================

    // 旧字段保留兼容（BeginPlay 中仍读取 SpringArmLength / CameraHeight_Idle）
    SpringArmLength    = 300.0f;   // 兼容旧引用，等同于 SpringArmLength_Stand
    SpringArmMinLength = 50.0f;    // 兼容旧引用，等同于 CameraMinArmLength

    RetractSpeed       = 600.0f;
    ExtendSpeed        = 200.0f;
    CameraHeight_Idle  = 80.0f;    // Stand 高度 (S-019: 80 cm)
    CameraHeight_Crouch = 50.0f;   // Crouch 高度 (S-019: 50 cm)

    // S-019 新增: 分状态臂长
    SpringArmLength_Stand  = 300.0f;
    SpringArmLength_Crouch = 260.0f;
    SpringArmLength_Cover  = 220.0f;

    // S-019 新增: Cover 相机高度
    CameraHeight_Cover = 40.0f;    // Cover 高度 (S-019: 40 cm)

    // S-019 新增: 相机高度插值速度
    CameraHeightLerpSpeed = 6.0f;

    // S-019 新增: 最小臂长（替代 SpringArmMinLength）
    CameraMinArmLength = 50.0f;

    // S-019 新增: 右肩偏移
    CameraShoulderOffsetY = 40.0f;

    // S-019 新增: 手柄旋转速率
    GamepadYawRate   = 120.0f;
    GamepadPitchRate = 60.0f;

    // S-019 新增: Pitch 钳位
    PitchMin = -30.0f;   // 向上看最大 30°
    PitchMax =  45.0f;   // 向下看最大 45°

    // =======================================================================
    // 3. FOV 默认值
    // =======================================================================
    FOV_Normal    = 80.0f;
    FOV_Run       = 90.0f;
    FOV_LerpSpeed = 4.0f;

    // =======================================================================
    // 4. 闪躲参数默认值
    // =======================================================================
    DodgeDistance = 150.0f;
    DodgeDuration = 0.4f;
    DodgeCooldown = 1.5f;

    // =======================================================================
    // 5. Cover 参数默认值
    // =======================================================================
    CoverSnapSpeed    = 500.0f;
    CoverSearchRadius = 200.0f;
    CoverTransitionDuration = 0.3f;  // S-020: 过渡 Lerp 时长

    // =======================================================================
    // 6. 其他参数默认值
    // =======================================================================
    LookBehindDuration = 0.2f;
    AutoRecenterDelay  = 3.0f;
    DeadZoneRadius     = 0.15f;
}
