// InterestPointActor.cpp
// S-027: AInterestPointActor 实现
// Story: S-027 | Epic: E-004 城市环境系统
// GDD §6.2 GetInterestPointsInRadius 接口契约

#include "InterestPointActor.h"
#include "Kismet/GameplayStatics.h"

#if WITH_EDITOR
#include "Components/BillboardComponent.h"
#endif

// ============================================================
// 构造函数
// ============================================================

AInterestPointActor::AInterestPointActor()
    : bOccupied(false)
{
    // 兴趣点不需要每帧 Tick
    PrimaryActorTick.bCanEverTick = false;

#if WITH_EDITORONLY_DATA
    // 编辑器 Billboard（不占用运行时资源）
    EditorBillboard = CreateDefaultSubobject<UBillboardComponent>(TEXT("EditorBillboard"));
    RootComponent = EditorBillboard;
#else
    // 运行时：使用默认根组件（SceneComponent）
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("DefaultSceneRoot"));
#endif
}

// ============================================================
// AActor Lifecycle
// ============================================================

void AInterestPointActor::BeginPlay()
{
    Super::BeginPlay();

    // ---------------------------------------------------------
    // PointID 保护：若未设置则使用 Actor Name
    // ---------------------------------------------------------
    if (PointID == NAME_None)
    {
        PointID = FName(*GetName());
        UE_LOG(LogTemp, Warning,
            TEXT("AInterestPointActor::BeginPlay — [%s] PointID 为 NAME_None，已自动使用 Actor Name '%s' 填充。"
                 "建议在 Details 面板中手动设置 PointID。"),
            *GetName(), *PointID.ToString());
    }

    // ---------------------------------------------------------
    // S-027: 注册到 AUrbanLevelManager::InterestPointRegistry
    // ---------------------------------------------------------
    AActor* ManagerActor = UGameplayStatics::GetActorOfClass(
        this, AUrbanLevelManager::StaticClass());

    AUrbanLevelManager* Manager = Cast<AUrbanLevelManager>(ManagerActor);
    if (Manager)
    {
        Manager->RegisterInterestPoint(this);
        CachedManager = Manager;

        UE_LOG(LogTemp, Verbose,
            TEXT("AInterestPointActor::BeginPlay — [%s] 已注册到 UrbanLevelManager，Type=%d"),
            *GetName(), static_cast<int32>(PointType));
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AInterestPointActor::BeginPlay — [%s] 未找到 AUrbanLevelManager，兴趣点不会被查询到！"),
            *GetName());
    }
}

void AInterestPointActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // ---------------------------------------------------------
    // S-027: 从 AUrbanLevelManager 注销
    // ---------------------------------------------------------
    AUrbanLevelManager* Manager = CachedManager.Get();
    if (Manager)
    {
        Manager->UnregisterInterestPoint(this);

        UE_LOG(LogTemp, Verbose,
            TEXT("AInterestPointActor::EndPlay — [%s] 已从 UrbanLevelManager 注销"),
            *GetName());
    }

    Super::EndPlay(EndPlayReason);
}

// ============================================================
// 查询接口
// ============================================================

FInterestPointData AInterestPointActor::BuildInterestPointData() const
{
    FInterestPointData Data;
    Data.Location            = GetActorLocation();
    Data.PointID             = PointID;
    Data.SuggestedStayDuration = SuggestedStayDuration;
    Data.Priority            = Priority;
    Data.bOccupied           = bOccupied;
    return Data;
}

void AInterestPointActor::SetOccupied(bool bNewOccupied)
{
    bOccupied = bNewOccupied;

    UE_LOG(LogTemp, Verbose,
        TEXT("AInterestPointActor::SetOccupied — [%s] PointID=%s, Occupied=%s"),
        *GetName(), *PointID.ToString(),
        bOccupied ? TEXT("true") : TEXT("false"));
}
