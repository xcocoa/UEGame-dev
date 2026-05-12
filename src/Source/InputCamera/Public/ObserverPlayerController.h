// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-017 — InputCamera 模块骨架 + 输入映射
// File:  InputCamera/Public/ObserverPlayerController.h
//
// 负责人:   InputCamera 模块
// Consumers: AObserverPlayerCharacter (调用移动/状态接口)
//
// 输入映射概览（与 DefaultInput.ini 保持同步）:
//   Axis Actions:
//     MoveForward  — 前后移动 (W/S 或 左摇杆 Y)
//     MoveRight    — 左右移动 (A/D 或 左摇杆 X)
//     CameraYaw    — 相机水平旋转 (鼠标 X 或 右摇杆 X)
//     CameraPitch  — 相机垂直旋转 (鼠标 Y 或 右摇杆 Y)
//   Action Bindings:
//     Sprint       — 冲刺 (Shift / LB)
//     Crouch       — 蹲伏 (Ctrl / RS)
//     CoverAttach  — 贴墙 (Q / LB长按)
//     Dodge        — 闪躲 (Space / A/B)
//     LookBehind   — 回头看 (V / 右摇杆按下)
//     Interact     — 交互 (E / X)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "ObserverPlayerController.generated.h"

/**
 * AObserverPlayerController
 *
 * 输入分派层，负责绑定所有 Axis 和 Action 输入事件，
 * 并将实际逻辑委托给 AObserverPlayerCharacter 或后续子系统。
 *
 * 设计原则:
 *   · Controller 只负责"接收输入 → 路由到角色/子系统"，不包含移动算法
 *   · 每个回调均有独立函数，便于单独测试与后期替换
 *   · 所有回调当前为骨架空实现 + 日志输出（TODO 标注待实现功能）
 */
UCLASS(BlueprintType, Blueprintable)
class INPUTCAMERA_API AObserverPlayerController : public APlayerController
{
    GENERATED_BODY()

public:

    AObserverPlayerController();

protected:

    // -----------------------------------------------------------------------
    // APlayerController override
    // -----------------------------------------------------------------------

    /** 绑定所有 Axis 和 Action 输入事件 */
    virtual void SetupInputComponent() override;

    virtual void BeginPlay() override;

    virtual void PlayerTick(float DeltaTime) override;

    // -----------------------------------------------------------------------
    // Axis 回调 — 每帧持续触发
    // -----------------------------------------------------------------------

    /**
     * 前后移动输入 (W/S，Value ∈ [-1, 1])。
     * TODO [S-017]: 向 AObserverPlayerCharacter 施加前向移动向量。
     */
    UFUNCTION()
    void HandleMoveForward(float Value);

    /**
     * 左右移动输入 (A/D，Value ∈ [-1, 1])。
     * TODO [S-017]: 向 AObserverPlayerCharacter 施加右向移动向量。
     */
    UFUNCTION()
    void HandleMoveRight(float Value);

    /**
     * 相机水平旋转 (鼠标 X / 右摇杆 X，Value ∈ [-1, 1])。
     * TODO [S-017]: 调用 AddYawInput() 并应用灵敏度系数。
     */
    UFUNCTION()
    void HandleCameraYaw(float Value);

    /**
     * 相机垂直旋转 (鼠标 Y / 右摇杆 Y，Value ∈ [-1, 1])。
     * TODO [S-017]: 调用 AddPitchInput() 并应用灵敏度系数及俯仰角钳位。
     */
    UFUNCTION()
    void HandleCameraPitch(float Value);

    // -----------------------------------------------------------------------
    // Action 回调 — 按下 (Pressed) / 松开 (Released)
    // -----------------------------------------------------------------------

    /**
     * 冲刺按下 (Shift / LB)。
     * TODO [S-017]: 调用 Character->SetMovementState(MS_Run)，更新 CharacterMovement 速度。
     */
    UFUNCTION()
    void HandleSprintPressed();

    /**
     * 冲刺松开。
     * TODO [S-017]: 调用 Character->SetMovementState(MS_Walk)，恢复步行速度。
     */
    UFUNCTION()
    void HandleSprintReleased();

    /**
     * 蹲伏按下 (Ctrl / RS)。
     * TODO [S-017]: 切换蹲伏状态；调用 Character->Crouch() 或 Character->UnCrouch()。
     */
    UFUNCTION()
    void HandleCrouchPressed();

    /**
     * 贴墙按下 (Q / LB)。
     * TODO [S-017]: 触发 CoverSystem 搜索最近掩体，调用 Character->SetMovementState(MS_Cover)。
     */
    UFUNCTION()
    void HandleCoverAttachPressed();

    /**
     * 贴墙松开。
     * TODO [S-017]: 退出掩体状态，恢复默认移动状态。
     */
    UFUNCTION()
    void HandleCoverAttachReleased();

    /**
     * 闪躲按下 (Space / A/B)。
     * TODO [S-017]: 检查冷却时间，触发位移并广播 Character->OnDodgeTriggered。
     */
    UFUNCTION()
    void HandleDodgePressed();

    /**
     * 回头看按下 (V / RS 按下)。
     * TODO [S-017]: 启动 LookBehind 相机插值（持续 LookBehindDuration 秒）。
     */
    UFUNCTION()
    void HandleLookBehindPressed();

    /**
     * 回头看松开。
     * TODO [S-017]: 取消 LookBehind，触发 AutoRecenter 或立即回正。
     */
    UFUNCTION()
    void HandleLookBehindReleased();

    /**
     * 交互按下 (E / X)。
     * TODO [S-017]: 向前发射射线，检测可交互物体并触发交互事件。
     */
    UFUNCTION()
    void HandleInteractPressed();

private:

    /** 快速获取受控角色的辅助函数（可能返回 nullptr） */
    class AObserverPlayerCharacter* GetObserverCharacter() const;
};
