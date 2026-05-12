// CoverPointActor.cpp
// S-024: 隐蔽点系统 — ACoverPointActor 实现
// Story: S-024 | Epic: E-004 城市环境系统
// GDD §3.2 / §4.3 / §4.5

#include "CoverPointActor.h"
#include "UrbanLevelManager.h"
#include "UrbanEnvironmentConfig.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"
#include "Math/UnrealMathUtility.h"

#if WITH_EDITOR
#include "Components/ArrowComponent.h"
#include "Components/BillboardComponent.h"
#endif

// ============================================================
// 构造函数
// ============================================================

ACoverPointActor::ACoverPointActor()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = 0.0f;  // 每帧 Tick（Lerp 需要）

    // 默认单方向（朝向 Actor 前向）
    CoverDirections.Add(FVector::ForwardVector);
    DirectionHysteresisState.Add(false);

#if WITH_EDITORONLY_DATA
    // 编辑器 Billboard — 提供掩体图标方便关卡编辑
    EditorBillboard = CreateDefaultSubobject<UBillboardComponent>(TEXT("EditorBillboard"));
    EditorBillboard->SetupAttachment(RootComponent ? RootComponent : GetRootComponent());
    EditorBillboard->SetHiddenInGame(true);
#endif
}

// ============================================================
// BeginPlay — 初始化并注册到 AUrbanLevelManager
// ============================================================

void ACoverPointActor::BeginPlay()
{
    Super::BeginPlay();

    // 同步 CoverDirections 与滞后状态数组长度
    const int32 DirCount = CoverDirections.Num();
    DirectionHysteresisState.SetNumZeroed(DirCount);

    // 归一化所有方向
    for (FVector& Dir : CoverDirections)
    {
        if (!Dir.IsNearlyZero())
        {
            Dir.Normalize();
        }
        else
        {
            Dir = FVector::ForwardVector;
        }
    }

    // 初始化 FCoverPointData 基础字段
    CoverData.Location      = GetActorLocation();
    CoverData.CoverType     = CoverType;
    CoverData.ArcHalfAngle  = CoverArcHalfAngle;
    CoverData.CoverDirection = (CoverDirections.Num() > 0)
                               ? CoverDirections[0]
                               : FVector::ForwardVector;
    CoverData.EffectiveOcclusion = 0.0f;
    CoverData.bOccupied     = false;

    // CT_ShadowZone 在白天默认 INVALID
    // 注意：此处不知道当前 TimeOfDay，保守初始化为 IDLE，
    // AUrbanLevelManager::UpdateCoverStates 会在首帧纠正。
    CoverState = ECoverPointState::IDLE;

    // 初始遮蔽率
    CurrentEffectiveOcclusion = BaseOcclusionRating;
    TargetEffectiveOcclusion  = BaseOcclusionRating;

    // 向 AUrbanLevelManager 注册
    AUrbanLevelManager* LevelManager = Cast<AUrbanLevelManager>(
        UGameplayStatics::GetActorOfClass(GetWorld(), AUrbanLevelManager::StaticClass()));

    if (LevelManager)
    {
        LevelManager->RegisterCoverPoint(this);
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[CoverPointActor] BeginPlay: AUrbanLevelManager not found in level. "
                 "Cover point '%s' not registered."),
            *GetName());
    }
}

// ============================================================
// Tick — EffectiveOcclusion Lerp 平滑过渡 (GDD §4.3 E03)
// ============================================================

void ACoverPointActor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    // 遮蔽率平滑过渡 (OcclusionTransitionTime = 0.3s)
    if (!FMath::IsNearlyEqual(CurrentEffectiveOcclusion, TargetEffectiveOcclusion, 0.001f))
    {
        const float LerpSpeed = (OcclusionTransitionTime > SMALL_NUMBER)
                                ? DeltaTime / OcclusionTransitionTime
                                : 1.0f;

        CurrentEffectiveOcclusion = FMath::Lerp(
            CurrentEffectiveOcclusion,
            TargetEffectiveOcclusion,
            FMath::Clamp(LerpSpeed, 0.0f, 1.0f));

        // 写回共享数据包供 S01 消费
        CoverData.EffectiveOcclusion = CurrentEffectiveOcclusion;
    }
}

// ============================================================
// ComputeEffectiveOcclusion — GDD §4.3 核心公式
// ============================================================

float ACoverPointActor::ComputeEffectiveOcclusion(
    const FVector& TargetPos,
    EMovementState  PlayerState,
    ETimeOfDay      TimeOfDay)
{
    // INVALID / BLOCKED 状态直接返回 0
    if (CoverState == ECoverPointState::INVALID ||
        CoverState == ECoverPointState::BLOCKED)
    {
        TargetEffectiveOcclusion     = 0.0f;
        CurrentEffectiveOcclusion    = 0.0f;
        CoverData.EffectiveOcclusion = 0.0f;
        return 0.0f;
    }

    // CT_ShadowZone 白天强制 INVALID (GDD §3.2.1)
    if (CoverType == ECoverType::CT_ShadowZone)
    {
        if (TimeOfDay == ETimeOfDay::TOD_Day)
        {
            CoverState                   = ECoverPointState::INVALID;
            TargetEffectiveOcclusion     = 0.0f;
            CurrentEffectiveOcclusion    = 0.0f;
            CoverData.EffectiveOcclusion = 0.0f;
            return 0.0f;
        }
        // 夜晚不需方向检测，直接返回固定值 (ShadowZone 不做 Lerp)
        CoverState                   = ECoverPointState::IDLE;
        TargetEffectiveOcclusion     = SHADOW_ZONE_NIGHT_OCCLUSION;
        CurrentEffectiveOcclusion    = SHADOW_ZONE_NIGHT_OCCLUSION;
        CoverData.EffectiveOcclusion = SHADOW_ZONE_NIGHT_OCCLUSION;
        return SHADOW_ZONE_NIGHT_OCCLUSION;
    }

    // 无方向定义时退化为全向遮蔽
    if (CoverDirections.Num() == 0)
    {
        TargetEffectiveOcclusion = BaseOcclusionRating;
        return CurrentEffectiveOcclusion;
    }

    // 保证滞后状态数组与方向数组等长
    if (DirectionHysteresisState.Num() != CoverDirections.Num())
    {
        DirectionHysteresisState.SetNumZeroed(CoverDirections.Num());
    }

    // 计算从掩体到目标的方向向量
    const FVector CoverPos        = GetActorLocation();
    const FVector DirToTarget     = (TargetPos - CoverPos).GetSafeNormal();

    // 遍历所有方向，取最大遮蔽值 (GDD §4.3)
    bool bInsideAnyArc = false;

    for (int32 i = 0; i < CoverDirections.Num(); ++i)
    {
        const FVector& CoverNormal = CoverDirections[i];
        const bool bPrevInside = DirectionHysteresisState[i];

        const bool bCurrentlyInside = IsInsideCoverArc(CoverNormal, DirToTarget, bPrevInside);
        DirectionHysteresisState[i] = bCurrentlyInside;

        if (bCurrentlyInside)
        {
            bInsideAnyArc = true;
            break;  // 只需一个方向命中即可
        }
    }

    // 根据命中结果计算原始遮蔽值
    const float RawOcclusion = ComputeRawOcclusion(bInsideAnyArc, PlayerState, TimeOfDay);

    // 更新 Lerp 目标（Tick 中平滑）
    TargetEffectiveOcclusion = RawOcclusion;

    // OcclusionTransitionTime == 0 时立即到达（无 Lerp，测试友好）
    if (OcclusionTransitionTime <= SMALL_NUMBER)
    {
        CurrentEffectiveOcclusion    = RawOcclusion;
        CoverData.EffectiveOcclusion = RawOcclusion;
    }

    // 更新共享数据包主方向（取首个或最佳方向）
    CoverData.Location       = CoverPos;
    CoverData.CoverDirection = CoverDirections[0];

    return CurrentEffectiveOcclusion;
}

// ============================================================
// IsInsideCoverArc — 带 5° 滞后的扇区判定 (GDD §4.3)
// ============================================================

bool ACoverPointActor::IsInsideCoverArc(
    const FVector& CoverNormal,
    const FVector& DirCoverToTarget,
    bool           bWasPreviouslyInside) const
{
    // CoverAngle = Degrees(Acos(Dot(CoverNormal, DirCoverToTarget)))
    const float DotVal    = FVector::DotProduct(CoverNormal, DirCoverToTarget);
    const float ClampedDot = FMath::Clamp(DotVal, -1.0f, 1.0f);
    const float CoverAngle = FMath::RadiansToDegrees(FMath::Acos(ClampedDot));

    // 滞后判定:
    //   进入: CoverAngle < ArcHalfAngle          （严格入阈）
    //   推出: CoverAngle > ArcHalfAngle + Hysteresis （宽松出阈）
    const float EntryThreshold = CoverArcHalfAngle;
    const float ExitThreshold  = CoverArcHalfAngle + DirectionHysteresisDeg;

    if (bWasPreviouslyInside)
    {
        // 上帧在扇区内：只有超过推出阈值才算离开
        return CoverAngle <= ExitThreshold;
    }
    else
    {
        // 上帧在扇区外：必须进入入阈
        return CoverAngle < EntryThreshold;
    }
}

// ============================================================
// ComputeRawOcclusion — 类型特定遮蔽值 (GDD §4.3)
// ============================================================

float ACoverPointActor::ComputeRawOcclusion(
    bool          bInsideAnyArc,
    EMovementState PlayerState,
    ETimeOfDay     TimeOfDay) const
{
    // 扇区外 → 遮蔽率 0（无保护）
    if (!bInsideAnyArc)
    {
        return 0.0f;
    }

    // CT_ShadowZone 单独处理（已在 ComputeEffectiveOcclusion 提前返回，此处不会到达）
    // CT_HalfWall: 站立/蹲伏区分 (GDD §3.2.1 LOW_WALL)
    if (CoverType == ECoverType::CT_HalfWall)
    {
        const bool bCrouching = (PlayerState == EMovementState::MS_Crouch ||
                                 PlayerState == EMovementState::MS_Cover);
        return bCrouching ? CrouchOcclusionRating : BaseOcclusionRating;
    }

    // 所有其他类型：直接使用 BaseOcclusionRating
    return BaseOcclusionRating;
}

// ============================================================
// OccupyCoverPoint
// ============================================================

bool ACoverPointActor::OccupyCoverPoint(AActor* Occupant)
{
    if (!Occupant)
    {
        return false;
    }

    if (CoverState != ECoverPointState::IDLE &&
        CoverState != ECoverPointState::CANDIDATE)
    {
        return false;
    }

    CoverState              = ECoverPointState::OCCUPIED;
    OccupyingActor          = Occupant;
    CoverData.bOccupied     = true;

    return true;
}

// ============================================================
// ReleaseCoverPoint
// ============================================================

bool ACoverPointActor::ReleaseCoverPoint(AActor* Occupant)
{
    if (!OccupyingActor.IsValid())
    {
        // 无占用者，宽松释放（允许清空）
        CoverState          = ECoverPointState::IDLE;
        CoverData.bOccupied = false;
        OccupyingActor      = nullptr;
        return true;
    }

    if (OccupyingActor.Get() != Occupant)
    {
        return false;  // 非占用者不能释放
    }

    CoverState          = ECoverPointState::IDLE;
    CoverData.bOccupied = false;
    OccupyingActor      = nullptr;
    return true;
}

// ============================================================
// ForceSetCoverState
// ============================================================

void ACoverPointActor::ForceSetCoverState(ECoverPointState NewState)
{
    CoverState = NewState;

    // 同步 bOccupied 标志
    CoverData.bOccupied = (NewState == ECoverPointState::OCCUPIED);

    // INVALID/BLOCKED 时遮蔽率清零
    if (NewState == ECoverPointState::INVALID ||
        NewState == ECoverPointState::BLOCKED)
    {
        TargetEffectiveOcclusion = 0.0f;
    }
}

// ============================================================
// ApplyCoverTypeDefaults — CoverType 改变时重置默认值
// ============================================================

void ACoverPointActor::ApplyCoverTypeDefaults()
{
    switch (CoverType)
    {
    case ECoverType::CT_FullWall:
        BaseOcclusionRating   = OCCLUSION_FULL_WALL;
        CrouchOcclusionRating = OCCLUSION_FULL_WALL;
        bRequiresCrouch       = false;
        bIsNightOnly          = false;
        break;

    case ECoverType::CT_HalfWall:
        BaseOcclusionRating   = OCCLUSION_HALF_WALL_STAND;
        CrouchOcclusionRating = OCCLUSION_HALF_WALL_CROUCH;
        bRequiresCrouch       = true;
        bIsNightOnly          = false;
        break;

    case ECoverType::CT_Pillar:
        BaseOcclusionRating   = OCCLUSION_PILLAR;
        CrouchOcclusionRating = OCCLUSION_PILLAR;
        bRequiresCrouch       = false;
        bIsNightOnly          = false;
        break;

    case ECoverType::CT_Corner:
        BaseOcclusionRating   = OCCLUSION_CORNER;
        CrouchOcclusionRating = OCCLUSION_CORNER;
        bRequiresCrouch       = false;
        bIsNightOnly          = false;
        break;

    case ECoverType::CT_Vehicle:
        BaseOcclusionRating   = OCCLUSION_VEHICLE;
        CrouchOcclusionRating = OCCLUSION_VEHICLE;
        bRequiresCrouch       = false;
        bIsNightOnly          = false;
        break;

    case ECoverType::CT_ShadowZone:
        BaseOcclusionRating   = 0.0f;
        CrouchOcclusionRating = SHADOW_ZONE_NIGHT_OCCLUSION;
        bRequiresCrouch       = false;
        bIsNightOnly          = true;
        break;

    default:
        break;
    }
}

// ============================================================
// 编辑器支持
// ============================================================

#if WITH_EDITOR

void ACoverPointActor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ApplyCoverTypeDefaults();
    DrawDebugCoverGizmo();
}

void ACoverPointActor::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
    Super::PostEditChangeProperty(PropertyChangedEvent);

    const FName PropName = (PropertyChangedEvent.Property != nullptr)
                           ? PropertyChangedEvent.Property->GetFName()
                           : NAME_None;

    // CoverType 变更 → 重置默认遮蔽率
    if (PropName == GET_MEMBER_NAME_CHECKED(ACoverPointActor, CoverType))
    {
        ApplyCoverTypeDefaults();
    }

    // 归一化方向向量
    if (PropName == GET_MEMBER_NAME_CHECKED(ACoverPointActor, CoverDirections))
    {
        for (FVector& Dir : CoverDirections)
        {
            if (!Dir.IsNearlyZero())
            {
                Dir.Normalize();
            }
            else
            {
                Dir = FVector::ForwardVector;
            }
        }
    }

    DrawDebugCoverGizmo();
}

void ACoverPointActor::DrawDebugCoverGizmo() const
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const FVector Origin = GetActorLocation();
    const float   Duration = -1.0f;  // 持续显示直到下次刷新

    // ---- 内圈半径（绿色球壳轮廓）----
    DrawDebugCircle(World, Origin, InteriorRadius,
                    32,
                    FColor::Green,
                    false, Duration, 0,
                    2.0f,
                    FVector(1, 0, 0), FVector(0, 1, 0));

    // ---- 状态颜色编码球体 ----
    FColor StateColor = FColor::White;
    switch (CoverState)
    {
    case ECoverPointState::IDLE:      StateColor = FColor::Cyan;    break;
    case ECoverPointState::CANDIDATE: StateColor = FColor::Yellow;  break;
    case ECoverPointState::OCCUPIED:  StateColor = FColor::Orange;  break;
    case ECoverPointState::BLOCKED:   StateColor = FColor::Red;     break;
    case ECoverPointState::INVALID:   StateColor = FColor::Black;   break;
    }
    DrawDebugSphere(World, Origin, 15.0f, 8, StateColor, false, Duration);

    // ---- 每个 CoverDirection 的箭头 + 扇区弧 ----
    for (const FVector& CoverNormal : CoverDirections)
    {
        if (CoverNormal.IsNearlyZero())
        {
            continue;
        }

        const FVector NormDir = CoverNormal.GetSafeNormal();

        // 主方向箭头（蓝色）
        DrawDebugDirectionalArrow(
            World,
            Origin,
            Origin + NormDir * InteriorRadius * 1.5f,
            25.0f,
            FColor::Blue,
            false, Duration, 0, 3.0f);

        // 扇区两侧边线（黄色）
        const FVector UpVec    = FVector::UpVector;
        const FQuat   LeftRot  = FQuat(UpVec,  FMath::DegreesToRadians(CoverArcHalfAngle));
        const FQuat   RightRot = FQuat(UpVec, -FMath::DegreesToRadians(CoverArcHalfAngle));

        const FVector LeftEdge  = LeftRot.RotateVector(NormDir)  * InteriorRadius;
        const FVector RightEdge = RightRot.RotateVector(NormDir) * InteriorRadius;

        DrawDebugLine(World, Origin, Origin + LeftEdge,
                      FColor::Yellow, false, Duration, 0, 2.0f);
        DrawDebugLine(World, Origin, Origin + RightEdge,
                      FColor::Yellow, false, Duration, 0, 2.0f);

        // 扇区弧线（黄色，近似 16 段）
        constexpr int32 ArcSegments = 16;
        const float AngleStep = (CoverArcHalfAngle * 2.0f) / ArcSegments;
        FVector PrevPoint = Origin + LeftEdge;
        for (int32 Seg = 1; Seg <= ArcSegments; ++Seg)
        {
            const float Angle = -CoverArcHalfAngle + AngleStep * Seg;
            const FQuat SegRot(UpVec, FMath::DegreesToRadians(Angle));
            const FVector SegDir  = SegRot.RotateVector(NormDir) * InteriorRadius;
            const FVector CurPoint = Origin + SegDir;
            DrawDebugLine(World, PrevPoint, CurPoint,
                          FColor::Yellow, false, Duration, 0, 2.0f);
            PrevPoint = CurPoint;
        }
    }
}

#endif  // WITH_EDITOR
