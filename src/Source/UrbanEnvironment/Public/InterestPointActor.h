// InterestPointActor.h
// S-027: 兴趣点 Actor — NPC 可交互的场景标注点
// Story: S-027 | Epic: E-004 城市环境系统
// GDD §6.2 GetInterestPointsInRadius 接口契约
//
// 功能:
//   - EInterestPointType 枚举 (6 种类型)
//   - BeginPlay 自动注册到 AUrbanLevelManager::InterestPointRegistry
//   - EndPlay 自动注销
//   - 向 AUrbanLevelManager::GetInterestPointsInRadius 提供数据

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UrbanLevelManager.h"           // FInterestPointData (owner: S-022/S-027)
#include "InterestPointActor.generated.h"

class UBillboardComponent;

// ============================================================
// EInterestPointType — 兴趣点类型
// GDD §6.2 场景标注类别
// ============================================================

/**
 * 兴趣点的场景功能类别。
 * AI 根据类型选择适合的交互动画和停留行为。
 * GDD §6.2
 */
UENUM(BlueprintType)
enum class EInterestPointType : uint8
{
    /** 座椅（长椅、椅子）— NPC 坐下休息 */
    IPT_Bench           UMETA(DisplayName = "Bench"),

    /** 报摊/报刊亭 — NPC 阅读或驻足 */
    IPT_Newsstand       UMETA(DisplayName = "Newsstand"),

    /** 入口/门廊 — NPC 站岗或等候 */
    IPT_Entrance        UMETA(DisplayName = "Entrance"),

    /** 商摊/摊位 — NPC 围观或购物 */
    IPT_Vendor          UMETA(DisplayName = "Vendor"),

    /** 垃圾桶/邮筒等街道设施 — NPC 短暂停留 */
    IPT_StreetFixture   UMETA(DisplayName = "Street Fixture"),

    /** 自定义 — 关卡设计师手动配置类型 */
    IPT_Custom          UMETA(DisplayName = "Custom"),
};

// ============================================================
// AInterestPointActor
// ============================================================

/**
 * AInterestPointActor
 * 编辑器可放置的 NPC 兴趣点标注 Actor。
 *
 * 功能:
 *   - 提供 FInterestPointData 供 AUrbanLevelManager::GetInterestPointsInRadius 查询
 *   - BeginPlay 自动注册到 AUrbanLevelManager::InterestPointRegistry
 *   - EndPlay 自动注销
 *   - 支持 6 种类型 (EInterestPointType)
 *   - bOccupied 防止多 NPC 同时占用
 *
 * 使用方式（关卡布置）:
 *   1. 在关卡中放置此 Actor
 *   2. 设置 PointType / PointID / SuggestedStayDuration / Priority
 *   3. 运行时自动被 AUrbanLevelManager 收集，供 S02 AIBehavior 通过
 *      GetInterestPointsInRadius(Center, Radius) 查询
 *
 * 占用管理:
 *   AI 开始交互时调用 SetOccupied(true)，离开时调用 SetOccupied(false)。
 *   bOccupied = true 时，该兴趣点不会出现在 GetInterestPointsInRadius 结果中。
 */
UCLASS(BlueprintType, Blueprintable,
       meta = (DisplayName = "Interest Point Actor"))
class URBANENVIRONMENT_API AInterestPointActor : public AActor
{
    GENERATED_BODY()

public:

    AInterestPointActor();

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // ----------------------------------------------------------
    // 编辑器可配置属性
    // ----------------------------------------------------------

    /**
     * 兴趣点功能类别。
     * 决定 NPC 选择何种交互动画与停留行为。
     * GDD §6.2
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "InterestPoint",
        meta = (ToolTip = "兴趣点类型，影响 NPC 选择的交互行为。GDD §6.2"))
    EInterestPointType PointType = EInterestPointType::IPT_Bench;

    /**
     * 兴趣点唯一标识符（关卡内唯一）。
     * 若为 NAME_None，BeginPlay 中自动使用 Actor Name 填充并记录 Warning。
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "InterestPoint",
        meta = (ToolTip = "关卡内唯一标识符。NAME_None 将自动使用 Actor Name"))
    FName PointID = NAME_None;

    /**
     * NPC 在此兴趣点的推荐停留时长（秒）。
     * 范围: [0.5, 60] 秒，默认 3 秒。
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "InterestPoint",
        meta = (ClampMin = "0.5", ClampMax = "60.0",
                ToolTip = "NPC 推荐停留时长（秒）。GDD §6.2"))
    float SuggestedStayDuration = 3.0f;

    /**
     * 兴趣点优先级权重 [0, 10]。
     * S02 AIBehavior 按优先级筛选最优兴趣点。
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "InterestPoint",
        meta = (ClampMin = "0.0", ClampMax = "10.0",
                ToolTip = "兴趣点优先级权重 [0,10]。AI 按此值选择最优兴趣点"))
    float Priority = 1.0f;

    // ----------------------------------------------------------
    // 查询接口
    // ----------------------------------------------------------

    /** 返回兴趣点类型 */
    UFUNCTION(BlueprintPure, Category = "InterestPoint")
    EInterestPointType GetInterestPointType() const { return PointType; }

    /**
     * 构建并返回 FInterestPointData，供 AUrbanLevelManager 注册表使用。
     * Location 来自 Actor 的 GetActorLocation()。
     */
    UFUNCTION(BlueprintPure, Category = "InterestPoint")
    FInterestPointData BuildInterestPointData() const;

    /**
     * 设置兴趣点占用状态。
     * @param bNewOccupied  true = NPC 开始占用，false = NPC 离开
     */
    UFUNCTION(BlueprintCallable, Category = "InterestPoint")
    void SetOccupied(bool bNewOccupied);

    /** 查询当前是否被 NPC 占用 */
    UFUNCTION(BlueprintPure, Category = "InterestPoint")
    bool IsOccupied() const { return bOccupied; }

private:

    /** 当前是否被某 NPC 占用（防止多 NPC 拥挤） */
    bool bOccupied = false;

    /**
     * 缓存注册目标 Manager（EndPlay 注销时使用）。
     * BeginPlay 中通过 UGameplayStatics::GetActorOfClass 获取。
     */
    UPROPERTY(Transient)
    TWeakObjectPtr<AUrbanLevelManager> CachedManager;

#if WITH_EDITORONLY_DATA
    /** 编辑器可视化 Billboard（兴趣点图标）*/
    UPROPERTY(VisibleAnywhere, Category = "InterestPoint|Debug")
    UBillboardComponent* EditorBillboard = nullptr;
#endif
};
