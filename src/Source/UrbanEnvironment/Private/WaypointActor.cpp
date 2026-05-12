// WaypointActor.cpp
// S-023: AWaypointActor 实现
// Story: S-023 | Epic: E-004 城市环境系统

#include "WaypointActor.h"

// ============================================================
// 构造函数
// ============================================================

AWaypointActor::AWaypointActor()
{
    // 路点不需要每帧 Tick — 静态数据，BeginPlay 一次性同步
    PrimaryActorTick.bCanEverTick = false;

    // 路点是纯数据 Actor，不需要碰撞或物理
    // 根组件为默认 USceneComponent（由 AActor 自动创建）
}

// ============================================================
// AActor Lifecycle
// ============================================================

void AWaypointActor::BeginPlay()
{
    Super::BeginPlay();

    // ---------------------------------------------------------
    // 步骤 1: 将 Actor 世界坐标同步到 WaypointData.Location
    // 关卡设计师通过移动 Actor 来设置路点位置，无需手动填写 Location 字段
    // ---------------------------------------------------------
    SyncLocationFromActorTransform();

    // ---------------------------------------------------------
    // 步骤 2: 若 WaypointID 为 NAME_None，使用 Actor Name 作为默认 ID
    // 保证每个路点都有唯一可识别的标识符（关卡内 Actor Name 唯一）
    // ---------------------------------------------------------
    if (WaypointData.WaypointID == NAME_None)
    {
        WaypointData.WaypointID = FName(*GetName());
    }

    // ---------------------------------------------------------
    // 步骤 3: 日志记录（便于关卡调试）
    // 若 ScheduleID 为 NAME_None，记录警告（该路点不会被 Manager 收集）
    // ---------------------------------------------------------
    if (ScheduleID == NAME_None)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AWaypointActor [%s]: ScheduleID 为 NAME_None — 此路点将不被 CollectWaypoints 收集。"
                 "如需启用，请在 Details 面板中设置 ScheduleID。"),
            *GetName());
    }
    else
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("AWaypointActor [%s]: 已初始化 — ScheduleID=%s, OrderIndex=%d, Location=%s"),
            *GetName(),
            *ScheduleID.ToString(),
            OrderIndex,
            *WaypointData.Location.ToString());
    }
}

#if WITH_EDITOR
void AWaypointActor::PostEditMove(bool bFinished)
{
    Super::PostEditMove(bFinished);

    // 编辑器中移动路点时实时更新 WaypointData.Location 预览值
    // 仅在移动结束时同步（bFinished == true），避免拖动时频繁更新
    if (bFinished)
    {
        SyncLocationFromActorTransform();
    }
}
#endif // WITH_EDITOR

// ============================================================
// 私有辅助函数
// ============================================================

void AWaypointActor::SyncLocationFromActorTransform()
{
    WaypointData.Location = GetActorLocation();
}
