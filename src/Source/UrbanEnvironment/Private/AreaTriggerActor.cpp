// AreaTriggerActor.cpp
// S-027: AAreaTriggerActor 实现
// Story: S-027 | Epic: E-004 城市环境系统
// GDD §5.3 任务边界系统
//
// MISSION_BOUNDARY 状态机:
//   [玩家在内] --离开--> OnPlayerExitMissionBoundary广播
//            --BoundaryFailDelay到期--> OnMissionBoundaryFailed广播
//   [玩家在外] --返回--> ClearTimer(取消倒计时)
//
// EC-10: BoundaryInitGracePeriod 宽限期内不触发失败
// EC-11: 多个边界触发器同时激活 → 首个处理，其余跳过 (bBoundaryFailPending)

#include "AreaTriggerActor.h"
#include "UrbanLevelManager.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#if WITH_EDITOR
#include "Components/BillboardComponent.h"
#endif

// ============================================================
// 构造函数
// ============================================================

AAreaTriggerActor::AAreaTriggerActor()
    : bPlayerInside(true)
    , bInGracePeriod(true)
    , bBoundaryFailPending(false)
{
    PrimaryActorTick.bCanEverTick = false;

    // 触发碰撞盒（UBoxComponent）
    TriggerBox = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerBox"));
    TriggerBox->SetCollisionProfileName(TEXT("OverlapOnlyPawn"));
    TriggerBox->SetBoxExtent(FVector(500.0f, 500.0f, 200.0f));  // 默认 10m × 10m × 4m
    TriggerBox->SetGenerateOverlapEvents(true);
    RootComponent = TriggerBox;

#if WITH_EDITORONLY_DATA
    EditorBillboard = CreateDefaultSubobject<UBillboardComponent>(TEXT("EditorBillboard"));
    EditorBillboard->SetupAttachment(RootComponent);
#endif
}

// ============================================================
// AActor Lifecycle
// ============================================================

void AAreaTriggerActor::BeginPlay()
{
    Super::BeginPlay();

    // ---------------------------------------------------------
    // 绑定碰撞事件
    // ---------------------------------------------------------
    TriggerBox->OnComponentBeginOverlap.AddDynamic(
        this, &AAreaTriggerActor::OnTriggerBeginOverlap);
    TriggerBox->OnComponentEndOverlap.AddDynamic(
        this, &AAreaTriggerActor::OnTriggerEndOverlap);

    // ---------------------------------------------------------
    // S-027: 注册到 AUrbanLevelManager::AreaTriggerRegistry
    // ---------------------------------------------------------
    AActor* ManagerActor = UGameplayStatics::GetActorOfClass(
        this, AUrbanLevelManager::StaticClass());

    AUrbanLevelManager* Manager = Cast<AUrbanLevelManager>(ManagerActor);
    if (Manager)
    {
        Manager->RegisterAreaTrigger(this);
        CachedManager = Manager;

        UE_LOG(LogTemp, Verbose,
            TEXT("AAreaTriggerActor::BeginPlay — [%s] 已注册到 UrbanLevelManager，Type=%d"),
            *GetName(), static_cast<int32>(TriggerType));
    }
    else
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AAreaTriggerActor::BeginPlay — [%s] 未找到 AUrbanLevelManager，边界触发器无效！"),
            *GetName());
    }

    // ---------------------------------------------------------
    // EC-10: 启动初始宽限期
    // BoundaryInitGracePeriod 期间不触发边界失败
    // ---------------------------------------------------------
    if (TriggerType == EAreaTriggerType::ATT_MissionBoundary)
    {
        // 从 Manager 的 TimeOfDayConfig 读取 BoundaryInitGracePeriod，默认 3s
        float GracePeriod = 3.0f;
        if (Manager && Manager->TimeOfDayConfig)
        {
            GracePeriod = Manager->TimeOfDayConfig->BoundaryInitGracePeriod;
        }

        GetWorldTimerManager().SetTimer(
            GracePeriodTimerHandle,
            this,
            &AAreaTriggerActor::OnGracePeriodExpired,
            GracePeriod,
            false  // 不循环
        );

        UE_LOG(LogTemp, Log,
            TEXT("AAreaTriggerActor::BeginPlay — [%s] 任务边界宽限期已启动，持续 %.1f 秒"),
            *GetName(), GracePeriod);
    }
    else
    {
        // 非 MISSION_BOUNDARY 类型不需要宽限期逻辑
        bInGracePeriod = false;
    }
}

void AAreaTriggerActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // 清理所有定时器
    GetWorldTimerManager().ClearTimer(BoundaryFailTimerHandle);
    GetWorldTimerManager().ClearTimer(GracePeriodTimerHandle);

    // 从 Manager 注销
    AUrbanLevelManager* Manager = CachedManager.Get();
    if (Manager)
    {
        Manager->UnregisterAreaTrigger(this);

        UE_LOG(LogTemp, Verbose,
            TEXT("AAreaTriggerActor::EndPlay — [%s] 已从 UrbanLevelManager 注销"),
            *GetName());
    }

    Super::EndPlay(EndPlayReason);
}

// ============================================================
// 碰撞事件：玩家进入边界
// ============================================================

void AAreaTriggerActor::OnTriggerBeginOverlap(
    UPrimitiveComponent* OverlappedComponent,
    AActor*              OtherActor,
    UPrimitiveComponent* OtherComp,
    int32                OtherBodyIndex,
    bool                 bFromSweep,
    const FHitResult&    SweepResult)
{
    // 只处理玩家 Pawn
    if (!IsPlayerPawn(OtherActor))
    {
        return;
    }

    bPlayerInside = true;

    // 仅 MISSION_BOUNDARY 类型需要响应玩家返回
    if (TriggerType != EAreaTriggerType::ATT_MissionBoundary)
    {
        return;
    }

    // 玩家返回边界：取消倒计时
    if (bBoundaryFailPending)
    {
        GetWorldTimerManager().ClearTimer(BoundaryFailTimerHandle);
        bBoundaryFailPending = false;

        UE_LOG(LogTemp, Log,
            TEXT("AAreaTriggerActor::OnTriggerBeginOverlap — [%s] 玩家返回边界，倒计时已取消"),
            *GetName());
    }
}

// ============================================================
// 碰撞事件：玩家离开边界
// ============================================================

void AAreaTriggerActor::OnTriggerEndOverlap(
    UPrimitiveComponent* OverlappedComponent,
    AActor*              OtherActor,
    UPrimitiveComponent* OtherComp,
    int32                OtherBodyIndex)
{
    // 只处理玩家 Pawn
    if (!IsPlayerPawn(OtherActor))
    {
        return;
    }

    bPlayerInside = false;

    // 仅 MISSION_BOUNDARY 类型启用倒计时逻辑
    if (TriggerType != EAreaTriggerType::ATT_MissionBoundary)
    {
        return;
    }

    // EC-10: 宽限期内不触发失败
    if (bInGracePeriod)
    {
        UE_LOG(LogTemp, Log,
            TEXT("AAreaTriggerActor::OnTriggerEndOverlap — [%s] 玩家越界但仍在宽限期内，不触发失败"),
            *GetName());
        return;
    }

    // EC-11: 避免重复触发（已有倒计时进行中）
    if (bBoundaryFailPending)
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("AAreaTriggerActor::OnTriggerEndOverlap — [%s] 边界失败倒计时已在进行中，忽略重复触发"),
            *GetName());
        return;
    }

    // ---------------------------------------------------------
    // 广播 OnPlayerExitMissionBoundary
    // ---------------------------------------------------------
    AUrbanLevelManager* Manager = CachedManager.Get();
    if (!Manager)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AAreaTriggerActor::OnTriggerEndOverlap — [%s] CachedManager 已失效，无法广播事件"),
            *GetName());
        return;
    }

    Manager->OnPlayerExitMissionBoundary.Broadcast();

    UE_LOG(LogTemp, Log,
        TEXT("AAreaTriggerActor::OnTriggerEndOverlap — [%s] 玩家越界，OnPlayerExitMissionBoundary 已广播"),
        *GetName());

    // ---------------------------------------------------------
    // 启动 BoundaryFailDelay 倒计时
    // ---------------------------------------------------------
    float FailDelay = 3.0f;
    if (Manager->TimeOfDayConfig)
    {
        FailDelay = Manager->TimeOfDayConfig->BoundaryFailDelay;
    }

    bBoundaryFailPending = true;
    GetWorldTimerManager().SetTimer(
        BoundaryFailTimerHandle,
        this,
        &AAreaTriggerActor::OnBoundaryFailTimerExpired,
        FailDelay,
        false  // 不循环，一次性触发
    );

    UE_LOG(LogTemp, Log,
        TEXT("AAreaTriggerActor::OnTriggerEndOverlap — [%s] 边界失败倒计时已启动，%.1f 秒后触发失败"),
        *GetName(), FailDelay);
}

// ============================================================
// 边界失败倒计时到期
// ============================================================

void AAreaTriggerActor::OnBoundaryFailTimerExpired()
{
    // 若玩家在倒计时到期前已返回，bBoundaryFailPending 应已被清除，此回调不会触发
    // 但作为防御性检查：
    if (!bBoundaryFailPending)
    {
        return;
    }

    bBoundaryFailPending = false;

    AUrbanLevelManager* Manager = CachedManager.Get();
    if (!Manager)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("AAreaTriggerActor::OnBoundaryFailTimerExpired — [%s] CachedManager 已失效，无法广播 OnMissionBoundaryFailed"),
            *GetName());
        return;
    }

    Manager->OnMissionBoundaryFailed.Broadcast();

    UE_LOG(LogTemp, Log,
        TEXT("AAreaTriggerActor::OnBoundaryFailTimerExpired — [%s] 边界超时，OnMissionBoundaryFailed 已广播"),
        *GetName());
}

// ============================================================
// 宽限期结束
// ============================================================

void AAreaTriggerActor::OnGracePeriodExpired()
{
    bInGracePeriod = false;

    UE_LOG(LogTemp, Log,
        TEXT("AAreaTriggerActor::OnGracePeriodExpired — [%s] 任务边界宽限期结束，边界检测正式激活"),
        *GetName());

    // 宽限期结束时若玩家已在边界外，立即触发越界逻辑
    if (!bPlayerInside && !bBoundaryFailPending)
    {
        // 模拟一次 EndOverlap 流程（玩家出生在边界外时的延迟处理，EC-10 最终兜底）
        AUrbanLevelManager* Manager = CachedManager.Get();
        if (Manager)
        {
            Manager->OnPlayerExitMissionBoundary.Broadcast();

            float FailDelay = 3.0f;
            if (Manager->TimeOfDayConfig)
            {
                FailDelay = Manager->TimeOfDayConfig->BoundaryFailDelay;
            }

            bBoundaryFailPending = true;
            GetWorldTimerManager().SetTimer(
                BoundaryFailTimerHandle,
                this,
                &AAreaTriggerActor::OnBoundaryFailTimerExpired,
                FailDelay,
                false
            );

            UE_LOG(LogTemp, Log,
                TEXT("AAreaTriggerActor::OnGracePeriodExpired — [%s] 宽限期结束时玩家在边界外，"
                     "启动 %.1f 秒失败倒计时 (EC-10 延迟处理)"),
                *GetName(), FailDelay);
        }
    }
}

// ============================================================
// 查询接口
// ============================================================

bool AAreaTriggerActor::ContainsPoint(const FVector& WorldPos) const
{
    if (!TriggerBox)
    {
        return false;
    }

    // 将世界坐标转换为 TriggerBox 的局部坐标系进行 AABB 检测
    const FTransform BoxTransform = TriggerBox->GetComponentTransform();
    const FVector LocalPos = BoxTransform.InverseTransformPosition(WorldPos);
    const FVector BoxExtent = TriggerBox->GetScaledBoxExtent();

    return FMath::Abs(LocalPos.X) <= BoxExtent.X
        && FMath::Abs(LocalPos.Y) <= BoxExtent.Y
        && FMath::Abs(LocalPos.Z) <= BoxExtent.Z;
}

// ============================================================
// 辅助函数
// ============================================================

bool AAreaTriggerActor::IsPlayerPawn(AActor* Actor) const
{
    if (!Actor)
    {
        return false;
    }

    APawn* Pawn = Cast<APawn>(Actor);
    if (!Pawn)
    {
        return false;
    }

    return Pawn->IsPlayerControlled();
}
