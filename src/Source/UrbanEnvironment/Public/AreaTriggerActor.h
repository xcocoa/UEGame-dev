// AreaTriggerActor.h
// S-027: 区域触发器 Actor — 含任务边界、人群优先区、叙事触发等
// Story: S-027 | Epic: E-004 城市环境系统
// GDD §5.3 任务边界系统 + §6.1 区域类型
//
// 功能:
//   - EAreaTriggerType 枚举 (4 种类型)
//   - MISSION_BOUNDARY: 玩家离开 → FOnPlayerExitMissionBoundary → 倒计时 → FOnMissionBoundaryFailed
//   - 玩家返回边界内 → 取消倒计时
//   - 关卡初始宽限期 (BoundaryInitGracePeriod) 防止加载瞬间误触发
//   - EC-10: 玩家出生在边界外 → GracePeriod 内不触发失败
//   - EC-11: 两个边界同时触发 → 只处理首个
//   - BeginPlay 自动注册到 AUrbanLevelManager::AreaTriggerRegistry
//
// 触发碰撞:
//   UBoxComponent + OnComponentBeginOverlap/EndOverlap
//   仅对 PlayerController Pawn 响应 (ECC_Pawn)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/BoxComponent.h"
#include "AreaTriggerActor.generated.h"

class AUrbanLevelManager;
class UBillboardComponent;

// ============================================================
// EAreaTriggerType — 区域触发器类型
// GDD §6.1
// ============================================================

/**
 * 区域触发器的功能类型。
 * 决定玩家进出时的系统响应逻辑。
 * GDD §6.1
 */
UENUM(BlueprintType)
enum class EAreaTriggerType : uint8
{
    /**
     * 任务边界（唯一强制性约束）。
     * 玩家离开 → 广播 FOnPlayerExitMissionBoundary → BoundaryFailDelay 秒后
     * 广播 FOnMissionBoundaryFailed（玩家返回取消）。
     * GDD §5.3
     */
    ATT_MissionBoundary     UMETA(DisplayName = "Mission Boundary"),

    /**
     * 叙事空间触发区域（进入特定区域触发对话或叙事事件）。
     * 关卡设计师通过绑定 OnActorBeginOverlap 自定义响应。
     */
    ATT_NarrativeSpatial    UMETA(DisplayName = "Narrative Spatial"),

    /**
     * 人群优先区（增强该区域人群密度权重）。
     * ACrowdZoneActor 使用此类型的触发器进行边界检测。
     */
    ATT_CrowdPriority       UMETA(DisplayName = "Crowd Priority"),

    /**
     * 区域过渡触发器（玩家跨越不同逻辑区块时通知各系统）。
     * 常用于音效区域切换、光照主题切换等。
     */
    ATT_ZoneTransition      UMETA(DisplayName = "Zone Transition"),
};

// ============================================================
// AAreaTriggerActor
// ============================================================

/**
 * AAreaTriggerActor
 * 编辑器可放置的区域触发器 Actor（含任务边界逻辑）。
 *
 * 核心行为（MISSION_BOUNDARY 类型）:
 *   玩家离开边界:
 *     1. 广播 AUrbanLevelManager::OnPlayerExitMissionBoundary
 *     2. 启动 BoundaryFailDelay（默认 3 秒）倒计时
 *     3. 倒计时到零 → 广播 AUrbanLevelManager::OnMissionBoundaryFailed
 *   玩家返回边界:
 *     4. 取消倒计时（ClearTimer）
 *
 * 边界情况 (GDD §5.3):
 *   EC-10: BoundaryInitGracePeriod 宽限期内不触发任何边界失败逻辑
 *   EC-11: 同时有两个 ATT_MissionBoundary 触发器越界 → 只处理首个
 *          (由 AUrbanLevelManager::bBoundaryFailPending 标志控制)
 *
 * 注册:
 *   BeginPlay 自动注册到 AUrbanLevelManager::AreaTriggerRegistry
 *   EndPlay 自动注销
 */
UCLASS(BlueprintType, Blueprintable,
       meta = (DisplayName = "Area Trigger Actor"))
class URBANENVIRONMENT_API AAreaTriggerActor : public AActor
{
    GENERATED_BODY()

public:

    AAreaTriggerActor();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // ----------------------------------------------------------
    // 触发器碰撞体（Box）
    // ----------------------------------------------------------

    /**
     * 触发碰撞盒。
     * 仅对 ECC_Pawn 通道响应（玩家 Pawn）。
     * 大小在 Details 面板中调整（通过 BoxExtent 属性）。
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AreaTrigger")
    UBoxComponent* TriggerBox;

    // ----------------------------------------------------------
    // 编辑器可配置属性
    // ----------------------------------------------------------

    /**
     * 区域触发器的功能类型。
     * MISSION_BOUNDARY 类型将自动接入边界失败倒计时逻辑。
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AreaTrigger",
        meta = (ToolTip = "区域触发类型。MISSION_BOUNDARY 启用边界倒计时逻辑"))
    EAreaTriggerType TriggerType = EAreaTriggerType::ATT_MissionBoundary;

    /**
     * 区域唯一标识符（供叙事/脚本系统查询）。
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AreaTrigger",
        meta = (ToolTip = "区域唯一标识符，供叙事/脚本系统查询"))
    FName TriggerID = NAME_None;

    // ----------------------------------------------------------
    // 边界状态查询接口
    // ----------------------------------------------------------

    /** 返回触发器功能类型 */
    UFUNCTION(BlueprintPure, Category = "AreaTrigger")
    EAreaTriggerType GetTriggerType() const { return TriggerType; }

    /**
     * 检查世界坐标是否在触发盒内。
     * 供 AUrbanLevelManager::IsWithinMissionBoundary 使用。
     * @param WorldPos  要检测的世界位置
     */
    UFUNCTION(BlueprintPure, Category = "AreaTrigger")
    bool ContainsPoint(const FVector& WorldPos) const;

    /** 当前是否有玩家在边界内 */
    UFUNCTION(BlueprintPure, Category = "AreaTrigger")
    bool IsPlayerInside() const { return bPlayerInside; }

protected:

    // ----------------------------------------------------------
    // 碰撞事件回调
    // ----------------------------------------------------------

    /**
     * 玩家 Pawn 进入触发盒。
     * MISSION_BOUNDARY: 取消边界失败倒计时（玩家返回）。
     */
    UFUNCTION()
    void OnTriggerBeginOverlap(
        UPrimitiveComponent* OverlappedComponent,
        AActor*              OtherActor,
        UPrimitiveComponent* OtherComp,
        int32                OtherBodyIndex,
        bool                 bFromSweep,
        const FHitResult&    SweepResult);

    /**
     * 玩家 Pawn 离开触发盒。
     * MISSION_BOUNDARY: 广播越界事件，启动倒计时。
     */
    UFUNCTION()
    void OnTriggerEndOverlap(
        UPrimitiveComponent* OverlappedComponent,
        AActor*              OtherActor,
        UPrimitiveComponent* OtherComp,
        int32                OtherBodyIndex);

    // ----------------------------------------------------------
    // 边界失败倒计时回调
    // ----------------------------------------------------------

    /**
     * BoundaryFailDelay 到期后由 FTimerHandle 调用。
     * 广播 AUrbanLevelManager::OnMissionBoundaryFailed。
     */
    UFUNCTION()
    void OnBoundaryFailTimerExpired();

private:

    // ----------------------------------------------------------
    // 内部状态
    // ----------------------------------------------------------

    /** 当前玩家 Pawn 是否在边界内 */
    bool bPlayerInside = true;  // 默认 true（关卡加载时假设玩家在内部，宽限期保护）

    /**
     * 边界宽限期是否已激活（BeginPlay 后等待 BoundaryInitGracePeriod）。
     * 宽限期内不触发任何边界失败逻辑（EC-10）。
     */
    bool bInGracePeriod = true;

    /**
     * 边界失败倒计时是否正在进行。
     * 防止 EC-11：两个边界触发器同时越界时只处理首个。
     */
    bool bBoundaryFailPending = false;

    /** 边界失败倒计时 FTimerHandle */
    FTimerHandle BoundaryFailTimerHandle;

    /** 宽限期 FTimerHandle（BeginPlay 后延迟 BoundaryInitGracePeriod 秒清除宽限） */
    FTimerHandle GracePeriodTimerHandle;

    /** 缓存 Manager 引用（BeginPlay 中获取，EndPlay 中注销） */
    UPROPERTY(Transient)
    TWeakObjectPtr<AUrbanLevelManager> CachedManager;

    // ----------------------------------------------------------
    // 宽限期结束回调
    // ----------------------------------------------------------

    /**
     * BoundaryInitGracePeriod 到期后调用，正式启用边界检测。
     * EC-10 保护：关卡加载期间玩家偶尔出现在边界外不触发失败。
     */
    UFUNCTION()
    void OnGracePeriodExpired();

    /**
     * 辅助函数：判断指定 Actor 是否是玩家 Pawn。
     * 使用 APawn::IsPlayerControlled() 判断。
     */
    bool IsPlayerPawn(AActor* Actor) const;

#if WITH_EDITORONLY_DATA
    /** 编辑器可视化 Billboard */
    UPROPERTY(VisibleAnywhere, Category = "AreaTrigger|Debug")
    UBillboardComponent* EditorBillboard = nullptr;
#endif
};
