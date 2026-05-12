// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-024 — 隐蔽点系统 (6 种类型 + 方向性遮蔽)
// File:  tests/unit/urban-environment/cover_point_test.cpp
//
// 覆盖验收标准 (S-024 AC-1 ~ AC-10):
//   AC-1 — CT_FullWall (WALL_CORNER) 在弧内遮蔽 ≥ 0.85
//   AC-2 — CT_FullWall 在弧外 (>65°) 遮蔽 = 0.0
//   AC-3 — CT_HalfWall 站立遮蔽 ≤ 0.15
//   AC-4 — CT_HalfWall 蹲伏遮蔽 ≥ 0.70
//   AC-5 — CT_ShadowZone 白天遮蔽 = 0.0，状态 = INVALID
//   AC-6 — CT_ShadowZone 夜晚遮蔽 ≥ 0.50，状态 = IDLE
//   AC-7 — 5° 滞后去抖：边界处连续帧不出现状态跳变
//   AC-8 — QueryBestCoverPoint 查询时间 < 0.5ms（100 个掩体点压力测试）
//   AC-9 — QueryBestCoverPoint 无候选时返回 nullptr（不崩溃）
//   AC-10 — GetNearestCandidateCoverPoint 在指定半径外返回 nullptr
//
// 数学验证基准:
//   CT_FullWall 弧内基准:
//     CoverDir = (1,0,0), TargetDir = (1,0,0), Angle = 0° < 60° → Occlusion = 0.85 ✓
//   CT_FullWall 弧外基准:
//     CoverDir = (1,0,0), TargetDir = (-1,0,0), Angle = 180° > 65° → Occlusion = 0.0 ✓
//   CT_HalfWall 站立基准:
//     CoverDir = (1,0,0), 站立，弧内 → Occlusion = 0.10 (≤ 0.15) ✓
//   CT_HalfWall 蹲伏基准:
//     CoverDir = (1,0,0), 蹲伏，弧内 → Occlusion = 0.75 (≥ 0.70) ✓
//
// 滞后验证逻辑:
//   Angle = ArcHalfAngle + 2° (刚出弧，但在 Hysteresis 范围内)
//   上帧在弧内 → 本帧仍在弧内（推出阈值 = 60° + 5° = 65°）
//   Angle = ArcHalfAngle + 6° (超过 Hysteresis，真正推出)
//   上帧在弧内 → 本帧在弧外 ✓
//
// 测试框架: UE4 Automation Test (IMPLEMENT_SIMPLE_AUTOMATION_TEST)
// 运行命令 (headless):
//   UE4Editor-Cmd.exe [ProjectName]
//     -ExecCmds="Automation RunTests ObserverProtocol.UrbanEnvironment.CoverPoint"
//     -Unattended -NullRHI

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "CoverPointActor.h"
#include "UrbanLevelManager.h"
#include "ObserverEnums.h"

// =============================================================================
// 测试辅助工具
// =============================================================================

namespace CoverPointTestHelpers
{
    /**
     * 创建一个位于世界原点的 ACoverPointActor 测试实例。
     * 注意：UE4 Automation Test 不运行完整 BeginPlay 生命周期，
     * 因此我们直接操作 UPROPERTY 字段而非调用 BeginPlay。
     */
    static ACoverPointActor* MakeCoverActor(ECoverType Type)
    {
        ACoverPointActor* Actor = NewObject<ACoverPointActor>(GetTransientPackage());
        Actor->CoverType = Type;

        // 设置默认值（模拟 ApplyCoverTypeDefaults + OnConstruction 效果）
        switch (Type)
        {
        case ECoverType::CT_FullWall:
            Actor->BaseOcclusionRating   = 0.85f;
            Actor->CrouchOcclusionRating = 0.85f;
            Actor->bRequiresCrouch       = false;
            Actor->bIsNightOnly          = false;
            break;

        case ECoverType::CT_HalfWall:
            Actor->BaseOcclusionRating   = 0.10f;
            Actor->CrouchOcclusionRating = 0.75f;
            Actor->bRequiresCrouch       = true;
            Actor->bIsNightOnly          = false;
            break;

        case ECoverType::CT_Pillar:
            Actor->BaseOcclusionRating   = 0.65f;
            Actor->CrouchOcclusionRating = 0.65f;
            Actor->bRequiresCrouch       = false;
            Actor->bIsNightOnly          = false;
            break;

        case ECoverType::CT_Corner:
            Actor->BaseOcclusionRating   = 0.85f;
            Actor->CrouchOcclusionRating = 0.85f;
            Actor->bRequiresCrouch       = false;
            Actor->bIsNightOnly          = false;
            break;

        case ECoverType::CT_Vehicle:
            Actor->BaseOcclusionRating   = 0.65f;
            Actor->CrouchOcclusionRating = 0.65f;
            Actor->bRequiresCrouch       = false;
            Actor->bIsNightOnly          = false;
            break;

        case ECoverType::CT_ShadowZone:
            Actor->BaseOcclusionRating   = 0.0f;
            Actor->CrouchOcclusionRating = 0.55f;
            Actor->bRequiresCrouch       = false;
            Actor->bIsNightOnly          = true;
            break;

        default:
            break;
        }

        // 初始化单方向 (1,0,0)，ArcHalfAngle = 60°，Hysteresis = 5°
        Actor->CoverDirections.Empty();
        Actor->CoverDirections.Add(FVector(1.0f, 0.0f, 0.0f));
        Actor->CoverArcHalfAngle     = 60.0f;
        Actor->DirectionHysteresisDeg = 5.0f;
        Actor->OcclusionTransitionTime = 0.0f;  // 测试中禁用 Lerp（立即到达目标值）

        // 手动初始化滞后状态数组（BeginPlay 正常情况下会做这件事）
        // 使用反射访问私有数组需要友元或 getter，这里通过辅助方法重置
        // 由于 DirectionHysteresisState 是 protected，我们使用
        // 一个 hack：调用第一次 ComputeEffectiveOcclusion 来初始化状态
        // 实际测试中直接调用 ComputeEffectiveOcclusion

        return Actor;
    }

    /**
     * 生成位于 CoverActor 正前方 InFrontDist cm 处的目标坐标。
     * CoverDir = (1,0,0)，所以目标在 (+InFrontDist, 0, 0) 处（弧内）。
     */
    static FVector MakeTargetInArc(const ACoverPointActor* Actor, float InFrontDist = 500.0f)
    {
        return Actor->GetActorLocation() + FVector(InFrontDist, 0.0f, 0.0f);
    }

    /**
     * 生成位于 CoverActor 背后的目标坐标（与 CoverDir 成 180° 角，弧外）。
     */
    static FVector MakeTargetOutOfArc(const ACoverPointActor* Actor, float BehindDist = 500.0f)
    {
        return Actor->GetActorLocation() + FVector(-BehindDist, 0.0f, 0.0f);
    }

    /**
     * 生成与 CoverDir 成指定角度的目标坐标。
     * @param AngleDeg  与 CoverDir(1,0,0) 的夹角（度）
     */
    static FVector MakeTargetAtAngle(const ACoverPointActor* Actor,
                                     float AngleDeg, float Dist = 500.0f)
    {
        const float Rad = FMath::DegreesToRadians(AngleDeg);
        return Actor->GetActorLocation()
               + FVector(FMath::Cos(Rad) * Dist, FMath::Sin(Rad) * Dist, 0.0f);
    }
}

// =============================================================================
// AC-1: CT_FullWall 弧内遮蔽 ≥ 0.85
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCoverPoint_FullWall_InArc_OcclusionAboveThreshold,
    "ObserverProtocol.UrbanEnvironment.CoverPoint.AC1_FullWall_InArc_OcclusionAboveThreshold",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCoverPoint_FullWall_InArc_OcclusionAboveThreshold::RunTest(const FString& Parameters)
{
    using namespace CoverPointTestHelpers;

    // Arrange — CT_FullWall，目标在 CoverDir 正前方（Angle = 0° << 60°）
    ACoverPointActor* Actor = MakeCoverActor(ECoverType::CT_FullWall);
    const FVector TargetInArc = MakeTargetInArc(Actor);

    // Act
    const float Occlusion = Actor->ComputeEffectiveOcclusion(
        TargetInArc,
        EMovementState::MS_Walk,
        ETimeOfDay::TOD_DAY);

    // Assert — 应 ≥ 0.85 (AC-1)
    TestTrue(TEXT("CT_FullWall 弧内 Occlusion 应 ≥ 0.85"),
             Occlusion >= 0.85f - KINDA_SMALL_NUMBER);

    return true;
}

// =============================================================================
// AC-2: CT_FullWall 弧外遮蔽 = 0.0（目标在 180° 方向，远超 65° 出阈）
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCoverPoint_FullWall_OutOfArc_OcclusionZero,
    "ObserverProtocol.UrbanEnvironment.CoverPoint.AC2_FullWall_OutOfArc_OcclusionZero",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCoverPoint_FullWall_OutOfArc_OcclusionZero::RunTest(const FString& Parameters)
{
    using namespace CoverPointTestHelpers;

    // Arrange — 目标在 CoverDir 背后（Angle = 180° >> 65°，出阈 = 60° + 5°）
    ACoverPointActor* Actor = MakeCoverActor(ECoverType::CT_FullWall);
    const FVector TargetBehind = MakeTargetOutOfArc(Actor);

    // Act — 初始状态（上帧在弧外）
    const float Occlusion = Actor->ComputeEffectiveOcclusion(
        TargetBehind,
        EMovementState::MS_Walk,
        ETimeOfDay::TOD_DAY);

    // Assert — 弧外遮蔽应 = 0.0 (AC-2: > 65°)
    TestTrue(TEXT("CT_FullWall 弧外 (180°) Occlusion 应 = 0.0"),
             FMath::IsNearlyZero(Occlusion, 0.001f));

    return true;
}

// =============================================================================
// AC-3: CT_HalfWall 站立遮蔽 ≤ 0.15
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCoverPoint_HalfWall_Stand_OcclusionBelowThreshold,
    "ObserverProtocol.UrbanEnvironment.CoverPoint.AC3_HalfWall_Stand_OcclusionBelowThreshold",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCoverPoint_HalfWall_Stand_OcclusionBelowThreshold::RunTest(const FString& Parameters)
{
    using namespace CoverPointTestHelpers;

    // Arrange — CT_HalfWall，目标在弧内，玩家站立
    ACoverPointActor* Actor = MakeCoverActor(ECoverType::CT_HalfWall);
    const FVector TargetInArc = MakeTargetInArc(Actor);

    // Act — MS_Walk = 站立行走
    const float Occlusion = Actor->ComputeEffectiveOcclusion(
        TargetInArc,
        EMovementState::MS_Walk,
        ETimeOfDay::TOD_DAY);

    // Assert — 站立遮蔽应 ≤ 0.15 (AC-3: GDD LOW_WALL 站立 = 0.10)
    TestTrue(TEXT("CT_HalfWall 站立 Occlusion 应 ≤ 0.15"),
             Occlusion <= 0.15f + KINDA_SMALL_NUMBER);

    return true;
}

// =============================================================================
// AC-4: CT_HalfWall 蹲伏遮蔽 ≥ 0.70
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCoverPoint_HalfWall_Crouch_OcclusionAboveThreshold,
    "ObserverProtocol.UrbanEnvironment.CoverPoint.AC4_HalfWall_Crouch_OcclusionAboveThreshold",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCoverPoint_HalfWall_Crouch_OcclusionAboveThreshold::RunTest(const FString& Parameters)
{
    using namespace CoverPointTestHelpers;

    // Arrange — CT_HalfWall，目标在弧内，玩家蹲伏
    ACoverPointActor* Actor = MakeCoverActor(ECoverType::CT_HalfWall);
    const FVector TargetInArc = MakeTargetInArc(Actor);

    // Act — MS_Crouch = 蹲伏
    const float Occlusion = Actor->ComputeEffectiveOcclusion(
        TargetInArc,
        EMovementState::MS_Crouch,
        ETimeOfDay::TOD_DAY);

    // Assert — 蹲伏遮蔽应 ≥ 0.70 (AC-4: GDD LOW_WALL 蹲伏 = 0.75)
    TestTrue(TEXT("CT_HalfWall 蹲伏 Occlusion 应 ≥ 0.70"),
             Occlusion >= 0.70f - KINDA_SMALL_NUMBER);

    return true;
}

// =============================================================================
// AC-5: CT_ShadowZone 白天 Occlusion = 0.0，状态 = INVALID
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCoverPoint_ShadowZone_Day_OcclusionZeroAndStateInvalid,
    "ObserverProtocol.UrbanEnvironment.CoverPoint.AC5_ShadowZone_Day_OcclusionZeroAndInvalid",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCoverPoint_ShadowZone_Day_OcclusionZeroAndStateInvalid::RunTest(const FString& Parameters)
{
    using namespace CoverPointTestHelpers;

    // Arrange — CT_ShadowZone，白天
    ACoverPointActor* Actor = MakeCoverActor(ECoverType::CT_ShadowZone);
    const FVector AnyTarget = MakeTargetInArc(Actor);

    // Act
    const float Occlusion = Actor->ComputeEffectiveOcclusion(
        AnyTarget,
        EMovementState::MS_Walk,
        ETimeOfDay::TOD_DAY);

    // Assert — 白天遮蔽 = 0.0 (AC-5)
    TestTrue(TEXT("CT_ShadowZone 白天 Occlusion 应 = 0.0"),
             FMath::IsNearlyZero(Occlusion, 0.001f));

    // Assert — 状态应变为 INVALID (AC-5)
    TestEqual(TEXT("CT_ShadowZone 白天 CoverState 应 = INVALID"),
              Actor->GetCoverState(), ECoverPointState::INVALID);

    return true;
}

// =============================================================================
// AC-6: CT_ShadowZone 夜晚 Occlusion ≥ 0.50，状态 = IDLE
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCoverPoint_ShadowZone_Night_OcclusionAboveThresholdAndStateIdle,
    "ObserverProtocol.UrbanEnvironment.CoverPoint.AC6_ShadowZone_Night_OcclusionAboveThresholdAndIdle",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCoverPoint_ShadowZone_Night_OcclusionAboveThresholdAndStateIdle::RunTest(const FString& Parameters)
{
    using namespace CoverPointTestHelpers;

    // Arrange — CT_ShadowZone，夜晚
    ACoverPointActor* Actor = MakeCoverActor(ECoverType::CT_ShadowZone);
    const FVector AnyTarget = MakeTargetInArc(Actor);

    // Act
    const float Occlusion = Actor->ComputeEffectiveOcclusion(
        AnyTarget,
        EMovementState::MS_Walk,
        ETimeOfDay::TOD_NIGHT);

    // Assert — 夜晚遮蔽 ≥ 0.50 (AC-6: GDD SHADOW_ZONE 夜晚 = 0.55)
    TestTrue(TEXT("CT_ShadowZone 夜晚 Occlusion 应 ≥ 0.50"),
             Occlusion >= 0.50f - KINDA_SMALL_NUMBER);

    // Assert — 状态应为 IDLE（夜晚 ShadowZone 可用）(AC-6)
    TestEqual(TEXT("CT_ShadowZone 夜晚 CoverState 应 = IDLE"),
              Actor->GetCoverState(), ECoverPointState::IDLE);

    return true;
}

// =============================================================================
// AC-7a: 5° 滞后去抖 — 角度在 ArcHalfAngle 和 ArcHalfAngle+Hysteresis 之间
//         上帧在弧内 → 本帧仍在弧内（不应跳出）
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCoverPoint_Hysteresis_BoundaryInsidePrev_StaysInside,
    "ObserverProtocol.UrbanEnvironment.CoverPoint.AC7a_Hysteresis_BoundaryInside_StaysInside",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCoverPoint_Hysteresis_BoundaryInsidePrev_StaysInside::RunTest(const FString& Parameters)
{
    using namespace CoverPointTestHelpers;

    // Arrange
    // ArcHalfAngle = 60°，Hysteresis = 5°
    // 上帧在弧内（先调用一次 62° 位置初始化状态）
    // 然后调用 ArcHalfAngle + 2° = 62° 位置（介于 60° ~ 65° 之间）
    ACoverPointActor* Actor = MakeCoverActor(ECoverType::CT_FullWall);

    // Step 1: 先在弧内（45° < 60°），让滞后状态初始化为 true
    const FVector TargetClearlyInside = MakeTargetAtAngle(Actor, 45.0f);
    Actor->ComputeEffectiveOcclusion(
        TargetClearlyInside, EMovementState::MS_Walk, ETimeOfDay::TOD_DAY);

    // Step 2: 移动到 62°（在 60°~65° 之间，上帧在弧内 → 本帧应仍在弧内）
    const FVector TargetAt62 = MakeTargetAtAngle(Actor, 62.0f);
    const float Occlusion62 = Actor->ComputeEffectiveOcclusion(
        TargetAt62, EMovementState::MS_Walk, ETimeOfDay::TOD_DAY);

    // Assert — 62° 在滞后缓冲区内，上帧在弧内 → 应仍有遮蔽（不为 0）
    TestTrue(TEXT("Hysteresis: 62° (在 60°~65° 之间，上帧在弧内) Occlusion 应 > 0"),
             Occlusion62 > KINDA_SMALL_NUMBER);

    return true;
}

// =============================================================================
// AC-7b: 5° 滞后去抖 — 角度超过 ArcHalfAngle+Hysteresis（66°）
//         上帧在弧内 → 本帧推出（应变为 0）
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCoverPoint_Hysteresis_BeyondExitThreshold_ExitsArc,
    "ObserverProtocol.UrbanEnvironment.CoverPoint.AC7b_Hysteresis_BeyondExit_ExitsArc",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCoverPoint_Hysteresis_BeyondExitThreshold_ExitsArc::RunTest(const FString& Parameters)
{
    using namespace CoverPointTestHelpers;

    // Arrange
    // ArcHalfAngle = 60°，ExitThreshold = 65°
    ACoverPointActor* Actor = MakeCoverActor(ECoverType::CT_FullWall);

    // Step 1: 在弧内（45°）初始化滞后状态为 true
    const FVector TargetClearlyInside = MakeTargetAtAngle(Actor, 45.0f);
    Actor->ComputeEffectiveOcclusion(
        TargetClearlyInside, EMovementState::MS_Walk, ETimeOfDay::TOD_DAY);

    // Step 2: 移动到 66°（超过 ExitThreshold=65°，应推出扇区）
    const FVector TargetAt66 = MakeTargetAtAngle(Actor, 66.0f);
    const float Occlusion66 = Actor->ComputeEffectiveOcclusion(
        TargetAt66, EMovementState::MS_Walk, ETimeOfDay::TOD_DAY);

    // Assert — 66° > ExitThreshold(65°)，应推出扇区，遮蔽 = 0
    TestTrue(TEXT("Hysteresis: 66° (超过 ExitThreshold=65°) Occlusion 应 = 0.0"),
             FMath::IsNearlyZero(Occlusion66, 0.001f));

    return true;
}

// =============================================================================
// AC-7c: 5° 滞后 — 从弧外尝试以 62° 进入（上帧在弧外，不满足严格入阈 60°）
//         应保持弧外
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCoverPoint_Hysteresis_EntryFromOutside_NotEntry,
    "ObserverProtocol.UrbanEnvironment.CoverPoint.AC7c_Hysteresis_EntryFromOutside_NoEntry",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCoverPoint_Hysteresis_EntryFromOutside_NotEntry::RunTest(const FString& Parameters)
{
    using namespace CoverPointTestHelpers;

    // Arrange — 新建 Actor，初始状态在弧外（滞后初始 = false）
    ACoverPointActor* Actor = MakeCoverActor(ECoverType::CT_FullWall);

    // 直接以 62° 进入（入阈 = 60° 严格小于，62° 不满足）
    // 先调用一次 180°（弧外），让滞后状态初始化为 false
    const FVector TargetBehind = MakeTargetOutOfArc(Actor);
    Actor->ComputeEffectiveOcclusion(
        TargetBehind, EMovementState::MS_Walk, ETimeOfDay::TOD_DAY);

    // Step 2: 以 62° 尝试进入（62° > EntryThreshold=60°，上帧在弧外 → 不能进入）
    const FVector TargetAt62 = MakeTargetAtAngle(Actor, 62.0f);
    const float Occlusion62 = Actor->ComputeEffectiveOcclusion(
        TargetAt62, EMovementState::MS_Walk, ETimeOfDay::TOD_DAY);

    // Assert — 62° 从弧外进入不满足入阈（< 60°），应保持弧外 = 0
    TestTrue(TEXT("Hysteresis: 从弧外以 62° 进入 EntryThreshold=60°，应保持弧外 Occlusion = 0"),
             FMath::IsNearlyZero(Occlusion62, 0.001f));

    return true;
}

// =============================================================================
// AC-8: QueryBestCoverPoint 查询性能 < 0.5ms（100 个掩体点）
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCoverPoint_QueryBestCover_PerformanceUnder0_5ms,
    "ObserverProtocol.UrbanEnvironment.CoverPoint.AC8_QueryBestCover_PerformanceUnder0_5ms",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCoverPoint_QueryBestCover_PerformanceUnder0_5ms::RunTest(const FString& Parameters)
{
    using namespace CoverPointTestHelpers;

    // Arrange — 构建 AUrbanLevelManager + 注册 100 个 ACoverPointActor
    AUrbanLevelManager* Manager = NewObject<AUrbanLevelManager>(GetTransientPackage());

    const int32 CoverCount = 100;
    TArray<ACoverPointActor*> CoverActors;
    CoverActors.Reserve(CoverCount);

    for (int32 i = 0; i < CoverCount; ++i)
    {
        ACoverPointActor* Actor = MakeCoverActor(ECoverType::CT_FullWall);
        // 位置随机分布在 (-5000, 5000) 范围内
        // 使用确定性偏移而非随机（保证测试确定性）
        const float X = static_cast<float>(i % 10) * 1000.0f - 5000.0f;
        const float Y = static_cast<float>(i / 10) * 1000.0f - 5000.0f;

        // 直接写入 CoverData.Location（没有 GetActorLocation 支持）
        // 由于是 NewObject 不是 SpawnActor，Actor 不在 World 中，
        // 通过 RegisterCoverPoint 手动设置状态
        Actor->ForceSetCoverState(ECoverPointState::IDLE);

        // 设置 EffectiveOcclusion 供评分使用
        // 通过内部 CoverData 字段（protected，测试中通过 ComputeEffectiveOcclusion 初始化）
        Actor->ComputeEffectiveOcclusion(
            FVector(X + 500.0f, Y, 0.0f),
            EMovementState::MS_Walk,
            ETimeOfDay::TOD_DAY);

        Manager->RegisterCoverPoint(Actor);
        CoverActors.Add(Actor);
    }

    // Act — 计时 QueryBestCoverPoint
    const FVector QueryPos   = FVector(0.0f, 0.0f, 0.0f);
    const FVector ThreatDir  = FVector(1.0f, 0.0f, 0.0f);
    const float   MaxDist    = 10000.0f;

    const double StartTime = FPlatformTime::Seconds();
    const FCoverPointData* Result = Manager->QueryBestCoverPoint(QueryPos, ThreatDir, MaxDist);
    const double EndTime   = FPlatformTime::Seconds();

    const double ElapsedMs = (EndTime - StartTime) * 1000.0;

    // Assert — 查询时间 < 0.5ms (AC-8)
    TestTrue(TEXT("QueryBestCoverPoint 100 个掩体点查询时间应 < 0.5ms"),
             ElapsedMs < 0.5);

    // Result 可以是 nullptr（只要不崩溃即可）
    // 此处不断言结果值，性能测试仅关注时间

    AddInfo(FString::Printf(TEXT("QueryBestCoverPoint 耗时: %.4f ms"), ElapsedMs));

    return true;
}

// =============================================================================
// AC-9: QueryBestCoverPoint 无候选时返回 nullptr（不崩溃）
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCoverPoint_QueryBestCover_EmptyRegistry_ReturnsNullptr,
    "ObserverProtocol.UrbanEnvironment.CoverPoint.AC9_QueryBestCover_EmptyRegistry_ReturnsNullptr",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCoverPoint_QueryBestCover_EmptyRegistry_ReturnsNullptr::RunTest(const FString& Parameters)
{
    // Arrange — 空注册表
    AUrbanLevelManager* Manager = NewObject<AUrbanLevelManager>(GetTransientPackage());

    // Act — 对空注册表查询
    const FCoverPointData* Result = Manager->QueryBestCoverPoint(
        FVector::ZeroVector,
        FVector::ForwardVector,
        400.0f);

    // Assert — 应返回 nullptr（不崩溃）(AC-9)
    TestNull(TEXT("QueryBestCoverPoint 空注册表应返回 nullptr"), Result);

    return true;
}

// =============================================================================
// AC-10: GetNearestCandidateCoverPoint 距离超出半径时返回 nullptr
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCoverPoint_GetNearest_OutOfRadius_ReturnsNullptr,
    "ObserverProtocol.UrbanEnvironment.CoverPoint.AC10_GetNearest_OutOfRadius_ReturnsNullptr",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCoverPoint_GetNearest_OutOfRadius_ReturnsNullptr::RunTest(const FString& Parameters)
{
    using namespace CoverPointTestHelpers;

    // Arrange — 注册一个掩体点，位于 (500, 0, 0)
    AUrbanLevelManager* Manager = NewObject<AUrbanLevelManager>(GetTransientPackage());

    ACoverPointActor* Actor = MakeCoverActor(ECoverType::CT_FullWall);
    Actor->ForceSetCoverState(ECoverPointState::IDLE);

    // 初始化 CoverData.Location（通过 ComputeEffectiveOcclusion 触发更新）
    const FVector CoverPos = FVector(500.0f, 0.0f, 0.0f);
    // 因为 NewObject Actor 没有 Transform，用弧外目标计算（结果=0，但会更新 Location）
    // 直接调用即可，CoverData.Location = GetActorLocation() = (0,0,0)
    // 注意：此测试中 Actor 的位置是 (0,0,0)（NewObject 无 World）
    // 为了让 Location 有意义，直接通过 ComputeEffectiveOcclusion 测一个正向场景
    Actor->ComputeEffectiveOcclusion(
        FVector(1000.0f, 0.0f, 0.0f), EMovementState::MS_Walk, ETimeOfDay::TOD_DAY);

    Manager->RegisterCoverPoint(Actor);

    // Act — 玩家在 (1000, 0, 0)，查询半径 50cm（掩体在 (0,0,0)，距离 = 1000cm >> 50cm）
    const FVector PlayerPos = FVector(1000.0f, 0.0f, 0.0f);
    const float   SearchRadius = 50.0f;

    const FCoverPointData* Result = Manager->GetNearestCandidateCoverPoint(
        PlayerPos, SearchRadius);

    // Assert — 掩体距离 > 50cm，应返回 nullptr (AC-10)
    TestNull(TEXT("GetNearestCandidateCoverPoint 距离 > 搜索半径时应返回 nullptr"), Result);

    return true;
}

// =============================================================================
// 补充测试: CT_HalfWall MS_Cover 状态也应使用蹲伏遮蔽率
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCoverPoint_HalfWall_CoverState_UsesCrouchOcclusion,
    "ObserverProtocol.UrbanEnvironment.CoverPoint.Extra_HalfWall_CoverState_UsesCrouchOcclusion",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCoverPoint_HalfWall_CoverState_UsesCrouchOcclusion::RunTest(const FString& Parameters)
{
    using namespace CoverPointTestHelpers;

    // Arrange — CT_HalfWall，MS_Cover（掩体状态应等同蹲伏）
    ACoverPointActor* Actor = MakeCoverActor(ECoverType::CT_HalfWall);
    const FVector TargetInArc = MakeTargetInArc(Actor);

    // Act
    const float Occlusion = Actor->ComputeEffectiveOcclusion(
        TargetInArc,
        EMovementState::MS_Cover,
        ETimeOfDay::TOD_DAY);

    // Assert — MS_Cover 视为蹲伏，遮蔽应 ≥ 0.70
    TestTrue(TEXT("CT_HalfWall + MS_Cover Occlusion 应 ≥ 0.70"),
             Occlusion >= 0.70f - KINDA_SMALL_NUMBER);

    return true;
}

// =============================================================================
// 补充测试: CT_ShadowZone 白天→夜晚状态切换
// =============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FCoverPoint_ShadowZone_DayToNight_StateTransition,
    "ObserverProtocol.UrbanEnvironment.CoverPoint.Extra_ShadowZone_DayToNight_StateTransition",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FCoverPoint_ShadowZone_DayToNight_StateTransition::RunTest(const FString& Parameters)
{
    using namespace CoverPointTestHelpers;

    // Arrange
    ACoverPointActor* Actor = MakeCoverActor(ECoverType::CT_ShadowZone);
    const FVector AnyTarget = MakeTargetInArc(Actor);

    // Act Step 1: 白天
    Actor->ComputeEffectiveOcclusion(AnyTarget, EMovementState::MS_Walk, ETimeOfDay::TOD_DAY);
    TestEqual(TEXT("ShadowZone 白天应为 INVALID"),
              Actor->GetCoverState(), ECoverPointState::INVALID);

    // Act Step 2: 夜晚（同一 Actor 切换）
    const float NightOcclusion = Actor->ComputeEffectiveOcclusion(
        AnyTarget, EMovementState::MS_Walk, ETimeOfDay::TOD_NIGHT);

    // Assert
    TestEqual(TEXT("ShadowZone 夜晚应恢复 IDLE"),
              Actor->GetCoverState(), ECoverPointState::IDLE);
    TestTrue(TEXT("ShadowZone 夜晚 Occlusion 应 ≥ 0.50"),
             NightOcclusion >= 0.50f - KINDA_SMALL_NUMBER);

    return true;
}
