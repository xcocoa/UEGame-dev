// spatial_query_stress_test.cpp
// S-028: S01/S02 空间查询接口集成测试
// Story: S-028 | Epic: E-004 城市环境系统
//
// 测试范围（按验收标准 AC 分组）：
//   AC-1: 所有 9 个接口从 AUrbanLevelManager 公开暴露（反射验证）
//   AC-2: GetWaypointsForSchedule / GetInterestPointsInRadius 空注册表安全返回
//   AC-3: IsLineOfSightBlocked / IsLineOfSightBlockedByEnvironment — 无 World 时安全降级（false）
//   AC-4: IsWithinMissionBoundary — 无 AreaTrigger 注册时安全降级（true）
//   AC-5: GetNearestCandidateCoverPoint — 空注册表返回 nullptr 不崩溃
//   AC-6: OnEnvironmentReady 广播时 bEnvironmentReady == true（结构验证）
//   EC-*: 注册接口 nullptr 安全（RegisterAreaTrigger/RegisterInterestPoint）
//   DATA: FInterestPointData 结构体字段存在性反射验证
//
// 运行方式（UE4 Automation Framework）：
//   编辑器: Window > Session Frontend > Automation > UrbanEnvironment.S028
//   命令行: UnrealEditor-Cmd.exe [Project] -ExecCmds="Automation RunTests UrbanEnvironment.S028"
//
// 注意：集成测试使用 CDO（Class Default Object）模式，
//       不依赖完整关卡加载（GetWorld() == nullptr），
//       验证所有接口在无 World 情况下的安全降级行为。

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "UrbanLevelManager.h"
#include "AreaTriggerActor.h"
#include "InterestPointActor.h"
#include "ObserverStructs.h"     // FInterestPointData (via UrbanLevelManager.h)

// ============================================================
// AC-1: AUrbanLevelManager 公开接口存在性验证（反射）
// 9 个接口必须全部可通过反射找到
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpatialQuery_AllInterfaces_Exist,
    "UrbanEnvironment.S028.AllInterfaces_Exist",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSpatialQuery_AllInterfaces_Exist::RunTest(const FString& Parameters)
{
    // Arrange
    UClass* ManagerClass = AUrbanLevelManager::StaticClass();
    TestNotNull(TEXT("AC-1: AUrbanLevelManager::StaticClass() 不应为 nullptr"), ManagerClass);
    if (!ManagerClass) { return false; }

    // ----------------------------------------------------------
    // S01 接口（5 个）
    // ----------------------------------------------------------

    // AC-1-S01-1: GetEffectiveOcclusionAtPosition
    TestNotNull(
        TEXT("AC-1: AUrbanLevelManager 应有 UFUNCTION GetEffectiveOcclusionAtPosition"),
        ManagerClass->FindFunctionByName(TEXT("GetEffectiveOcclusionAtPosition"))
    );

    // AC-1-S01-2: GetCrowdDensityAtLocation
    TestNotNull(
        TEXT("AC-1: AUrbanLevelManager 应有 UFUNCTION GetCrowdDensityAtLocation"),
        ManagerClass->FindFunctionByName(TEXT("GetCrowdDensityAtLocation"))
    );

    // AC-1-S01-3: IsLineOfSightBlockedByEnvironment
    TestNotNull(
        TEXT("AC-1: AUrbanLevelManager 应有 UFUNCTION IsLineOfSightBlockedByEnvironment"),
        ManagerClass->FindFunctionByName(TEXT("IsLineOfSightBlockedByEnvironment"))
    );

    // AC-1-S01-4: GetNearestCandidateCoverPoint
    TestNotNull(
        TEXT("AC-1: AUrbanLevelManager 应有 UFUNCTION GetNearestCandidateCoverPoint"),
        ManagerClass->FindFunctionByName(TEXT("GetNearestCandidateCoverPoint"))
    );

    // AC-1-S01-5: IsWithinMissionBoundary
    TestNotNull(
        TEXT("AC-1: AUrbanLevelManager 应有 UFUNCTION IsWithinMissionBoundary"),
        ManagerClass->FindFunctionByName(TEXT("IsWithinMissionBoundary"))
    );

    // ----------------------------------------------------------
    // S02 接口（4 个）
    // ----------------------------------------------------------

    // AC-1-S02-1: GetWaypointsForSchedule
    TestNotNull(
        TEXT("AC-1: AUrbanLevelManager 应有 UFUNCTION GetWaypointsForSchedule"),
        ManagerClass->FindFunctionByName(TEXT("GetWaypointsForSchedule"))
    );

    // AC-1-S02-2: FindPath
    TestNotNull(
        TEXT("AC-1: AUrbanLevelManager 应有 UFUNCTION FindPath"),
        ManagerClass->FindFunctionByName(TEXT("FindPath"))
    );

    // AC-1-S02-3: ProjectToNavMesh
    TestNotNull(
        TEXT("AC-1: AUrbanLevelManager 应有 UFUNCTION ProjectToNavMesh"),
        ManagerClass->FindFunctionByName(TEXT("ProjectToNavMesh"))
    );

    // AC-1-S02-4: GetInterestPointsInRadius
    TestNotNull(
        TEXT("AC-1: AUrbanLevelManager 应有 UFUNCTION GetInterestPointsInRadius"),
        ManagerClass->FindFunctionByName(TEXT("GetInterestPointsInRadius"))
    );

    // ----------------------------------------------------------
    // 注册接口（4 个）— S-028 补全
    // ----------------------------------------------------------
    TestNotNull(
        TEXT("AC-1: AUrbanLevelManager 应有 UFUNCTION RegisterAreaTrigger"),
        ManagerClass->FindFunctionByName(TEXT("RegisterAreaTrigger"))
    );
    TestNotNull(
        TEXT("AC-1: AUrbanLevelManager 应有 UFUNCTION UnregisterAreaTrigger"),
        ManagerClass->FindFunctionByName(TEXT("UnregisterAreaTrigger"))
    );
    TestNotNull(
        TEXT("AC-1: AUrbanLevelManager 应有 UFUNCTION RegisterInterestPoint"),
        ManagerClass->FindFunctionByName(TEXT("RegisterInterestPoint"))
    );
    TestNotNull(
        TEXT("AC-1: AUrbanLevelManager 应有 UFUNCTION UnregisterInterestPoint"),
        ManagerClass->FindFunctionByName(TEXT("UnregisterInterestPoint"))
    );

    // ----------------------------------------------------------
    // 注册表 UPROPERTY 存在性
    // ----------------------------------------------------------
    TestNotNull(
        TEXT("AC-1: AUrbanLevelManager 应有 UPROPERTY InterestPointRegistry"),
        ManagerClass->FindPropertyByName(TEXT("InterestPointRegistry"))
    );
    TestNotNull(
        TEXT("AC-1: AUrbanLevelManager 应有 UPROPERTY AreaTriggerRegistry"),
        ManagerClass->FindPropertyByName(TEXT("AreaTriggerRegistry"))
    );

    return true;
}

// ============================================================
// AC-3: IsLineOfSightBlocked — CDO 无 World 时安全降级返回 false
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpatialQuery_IsLineOfSightBlocked_NoWorld_ReturnsFalse,
    "UrbanEnvironment.S028.IsLineOfSightBlocked_NoWorld_ReturnsFalse",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSpatialQuery_IsLineOfSightBlocked_NoWorld_ReturnsFalse::RunTest(const FString& Parameters)
{
    // Arrange — CDO 无关联 World（GetWorld() == nullptr）
    AUrbanLevelManager* CDO = GetMutableDefault<AUrbanLevelManager>();
    TestNotNull(TEXT("AC-3: AUrbanLevelManager CDO 不应为 nullptr"), CDO);
    if (!CDO) { return false; }

    // Act
    const bool bBlocked = CDO->IsLineOfSightBlocked(
        FVector(0.f, 0.f, 0.f),
        FVector(500.f, 0.f, 0.f),
        ECC_Visibility
    );

    // Assert — 无 World 时视为视线畅通（安全降级）
    TestFalse(
        TEXT("AC-3: IsLineOfSightBlocked 在 GetWorld()==nullptr 时应返回 false（安全降级）"),
        bBlocked
    );

    return true;
}

// ============================================================
// AC-3b: IsLineOfSightBlockedByEnvironment — CDO 无 World 时安全降级返回 false
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpatialQuery_IsLineOfSightBlockedByEnv_NoWorld_ReturnsFalse,
    "UrbanEnvironment.S028.IsLineOfSightBlockedByEnvironment_NoWorld_ReturnsFalse",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSpatialQuery_IsLineOfSightBlockedByEnv_NoWorld_ReturnsFalse::RunTest(const FString& Parameters)
{
    // Arrange
    AUrbanLevelManager* CDO = GetMutableDefault<AUrbanLevelManager>();
    TestNotNull(TEXT("AC-3b: AUrbanLevelManager CDO 不应为 nullptr"), CDO);
    if (!CDO) { return false; }

    // Act
    const bool bBlocked = CDO->IsLineOfSightBlockedByEnvironment(
        FVector(100.f, 100.f, 100.f),
        FVector(600.f, 100.f, 100.f)
    );

    // Assert
    TestFalse(
        TEXT("AC-3b: IsLineOfSightBlockedByEnvironment 在 GetWorld()==nullptr 时应返回 false"),
        bBlocked
    );

    return true;
}

// ============================================================
// AC-4: IsWithinMissionBoundary — 无 AreaTrigger 注册时安全降级返回 true
// （无边界定义 = 全部在边界内，GDD §5.3 安全降级规则）
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpatialQuery_IsWithinMissionBoundary_NoTrigger_ReturnsTrue,
    "UrbanEnvironment.S028.IsWithinMissionBoundary_NoTrigger_ReturnsTrue",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSpatialQuery_IsWithinMissionBoundary_NoTrigger_ReturnsTrue::RunTest(const FString& Parameters)
{
    // Arrange — CDO 的 AreaTriggerRegistry 为空（无任何边界触发器注册）
    AUrbanLevelManager* CDO = GetMutableDefault<AUrbanLevelManager>();
    TestNotNull(TEXT("AC-4: AUrbanLevelManager CDO 不应为 nullptr"), CDO);
    if (!CDO) { return false; }

    // Act — 测试任意世界位置
    const bool bInside = CDO->IsWithinMissionBoundary(FVector(9999.f, 9999.f, 0.f));

    // Assert — 无边界定义时返回 true（安全降级：无约束 = 不越界）
    TestTrue(
        TEXT("AC-4: IsWithinMissionBoundary 在无边界触发器注册时应返回 true（安全降级）"),
        bInside
    );

    // Act — 原点也应返回 true
    const bool bOriginInside = CDO->IsWithinMissionBoundary(FVector::ZeroVector);
    TestTrue(
        TEXT("AC-4: IsWithinMissionBoundary 在无边界触发器注册时，原点位置也应返回 true"),
        bOriginInside
    );

    return true;
}

// ============================================================
// AC-5: GetNearestCandidateCoverPoint — 空注册表返回 nullptr 不崩溃
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpatialQuery_GetNearestCoverPoint_EmptyRegistry_ReturnsNull,
    "UrbanEnvironment.S028.GetNearestCoverPoint_EmptyRegistry_ReturnsNull",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSpatialQuery_GetNearestCoverPoint_EmptyRegistry_ReturnsNull::RunTest(const FString& Parameters)
{
    // Arrange — CDO 的 CoverPointRegistry 为空
    AUrbanLevelManager* CDO = GetMutableDefault<AUrbanLevelManager>();
    TestNotNull(TEXT("AC-5: AUrbanLevelManager CDO 不应为 nullptr"), CDO);
    if (!CDO) { return false; }

    // Act
    const FCoverPointData* Result = CDO->GetNearestCandidateCoverPoint(
        FVector(0.f, 0.f, 0.f),
        75.0f
    );

    // Assert — 空注册表应返回 nullptr，不崩溃
    TestNull(
        TEXT("AC-5: GetNearestCandidateCoverPoint 在 CoverPointRegistry 为空时应返回 nullptr"),
        Result
    );

    return true;
}

// ============================================================
// AC-5b: GetEffectiveOcclusionAtPosition — 空注册表返回 0.0 不崩溃
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpatialQuery_GetEffectiveOcclusion_EmptyRegistry_ReturnsZero,
    "UrbanEnvironment.S028.GetEffectiveOcclusion_EmptyRegistry_ReturnsZero",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSpatialQuery_GetEffectiveOcclusion_EmptyRegistry_ReturnsZero::RunTest(const FString& Parameters)
{
    // Arrange — CDO 的 CoverPointRegistry 为空
    AUrbanLevelManager* CDO = GetMutableDefault<AUrbanLevelManager>();
    TestNotNull(TEXT("AC-5b: AUrbanLevelManager CDO 不应为 nullptr"), CDO);
    if (!CDO) { return false; }

    // Act
    const float Occlusion = CDO->GetEffectiveOcclusionAtPosition(
        FVector(0.f, 0.f, 0.f),   // PlayerPos
        FVector(500.f, 0.f, 0.f)  // TargetPos（NPC 方向）
    );

    // Assert — 无掩体时返回 0.0（无遮蔽）
    TestTrue(
        TEXT("AC-5b: GetEffectiveOcclusionAtPosition 在空 CoverPointRegistry 时应返回 0.0"),
        FMath::IsNearlyEqual(Occlusion, 0.0f, 0.001f)
    );

    // 值域验证 [0, 1]
    TestTrue(
        TEXT("AC-5b: GetEffectiveOcclusionAtPosition 返回值应在 [0, 1] 范围内"),
        Occlusion >= 0.0f && Occlusion <= 1.0f
    );

    return true;
}

// ============================================================
// AC-2: GetInterestPointsInRadius — 空注册表返回空数组不崩溃
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpatialQuery_GetInterestPointsInRadius_EmptyRegistry_ReturnsEmpty,
    "UrbanEnvironment.S028.GetInterestPointsInRadius_EmptyRegistry_ReturnsEmpty",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSpatialQuery_GetInterestPointsInRadius_EmptyRegistry_ReturnsEmpty::RunTest(const FString& Parameters)
{
    // Arrange — CDO 的 InterestPointRegistry 为空
    AUrbanLevelManager* CDO = GetMutableDefault<AUrbanLevelManager>();
    TestNotNull(TEXT("AC-2: AUrbanLevelManager CDO 不应为 nullptr"), CDO);
    if (!CDO) { return false; }

    // Act
    const TArray<FInterestPointData> Result = CDO->GetInterestPointsInRadius(
        FVector(0.f, 0.f, 0.f),
        500.0f
    );

    // Assert
    TestTrue(
        TEXT("AC-2: GetInterestPointsInRadius 在空 InterestPointRegistry 时应返回空数组"),
        Result.Num() == 0
    );

    // ----------------------------------------------------------
    // 边界值：Radius <= 0 时应立即返回空数组
    // ----------------------------------------------------------
    const TArray<FInterestPointData> ZeroRadius = CDO->GetInterestPointsInRadius(
        FVector(0.f, 0.f, 0.f),
        0.0f
    );
    TestTrue(
        TEXT("AC-2: GetInterestPointsInRadius 在 Radius=0 时应返回空数组"),
        ZeroRadius.Num() == 0
    );

    const TArray<FInterestPointData> NegRadius = CDO->GetInterestPointsInRadius(
        FVector(0.f, 0.f, 0.f),
        -100.0f
    );
    TestTrue(
        TEXT("AC-2: GetInterestPointsInRadius 在 Radius<0 时应返回空数组"),
        NegRadius.Num() == 0
    );

    return true;
}

// ============================================================
// AC-2b: GetWaypointsForSchedule — 空注册表 / NAME_None 均安全返回
// （此测试为 S-028 验证，与 S-023 的 AC-5 互补）
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpatialQuery_GetWaypointsForSchedule_EmptyRegistry_ReturnsEmpty,
    "UrbanEnvironment.S028.GetWaypointsForSchedule_EmptyRegistry_ReturnsEmpty",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSpatialQuery_GetWaypointsForSchedule_EmptyRegistry_ReturnsEmpty::RunTest(const FString& Parameters)
{
    // Arrange — CDO 的 WaypointRegistry 为空
    AUrbanLevelManager* CDO = GetMutableDefault<AUrbanLevelManager>();
    TestNotNull(TEXT("AC-2b: AUrbanLevelManager CDO 不应为 nullptr"), CDO);
    if (!CDO) { return false; }

    // Act
    const TArray<FWaypointData> Result = CDO->GetWaypointsForSchedule(
        FName(TEXT("S028_TestSchedule_DoesNotExist"))
    );

    // Assert
    TestTrue(
        TEXT("AC-2b: GetWaypointsForSchedule 在空注册表时应返回空数组，不崩溃"),
        Result.Num() == 0
    );

    return true;
}

// ============================================================
// EC: RegisterAreaTrigger / RegisterInterestPoint — nullptr 安全
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpatialQuery_RegisterMethods_NullptrSafe,
    "UrbanEnvironment.S028.RegisterMethods_NullptrSafe",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSpatialQuery_RegisterMethods_NullptrSafe::RunTest(const FString& Parameters)
{
    // Arrange
    AUrbanLevelManager* CDO = GetMutableDefault<AUrbanLevelManager>();
    TestNotNull(TEXT("EC: AUrbanLevelManager CDO 不应为 nullptr"), CDO);
    if (!CDO) { return false; }

    // Act & Assert — 传入 nullptr 时所有注册/注销方法不应崩溃
    CDO->RegisterAreaTrigger(nullptr);
    CDO->UnregisterAreaTrigger(nullptr);
    CDO->RegisterInterestPoint(nullptr);
    CDO->UnregisterInterestPoint(nullptr);

    // 到达此行即代表没有崩溃
    AddInfo(TEXT("EC: 所有注册/注销方法在传入 nullptr 时安全退出，无崩溃"));

    return true;
}

// ============================================================
// AC-6: OnEnvironmentReady 广播结构验证
// 验证 bEnvironmentReady / IsEnvironmentReady() 存在且可访问
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpatialQuery_EnvironmentReady_StructureValid,
    "UrbanEnvironment.S028.EnvironmentReady_StructureValid",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSpatialQuery_EnvironmentReady_StructureValid::RunTest(const FString& Parameters)
{
    // Arrange
    UClass* ManagerClass = AUrbanLevelManager::StaticClass();
    TestNotNull(TEXT("AC-6: AUrbanLevelManager::StaticClass() 不应为 nullptr"), ManagerClass);
    if (!ManagerClass) { return false; }

    // Assert — OnEnvironmentReady UPROPERTY（BlueprintAssignable delegate）存在
    TestNotNull(
        TEXT("AC-6: AUrbanLevelManager 应有 UPROPERTY OnEnvironmentReady"),
        ManagerClass->FindPropertyByName(TEXT("OnEnvironmentReady"))
    );

    // Assert — IsEnvironmentReady UFUNCTION 存在
    TestNotNull(
        TEXT("AC-6: AUrbanLevelManager 应有 UFUNCTION IsEnvironmentReady"),
        ManagerClass->FindFunctionByName(TEXT("IsEnvironmentReady"))
    );

    // Assert — CDO 初始状态 bEnvironmentReady == false（尚未初始化）
    AUrbanLevelManager* CDO = GetMutableDefault<AUrbanLevelManager>();
    if (CDO)
    {
        TestFalse(
            TEXT("AC-6: AUrbanLevelManager CDO 初始状态 IsEnvironmentReady() 应为 false（BeginPlay 尚未调用）"),
            CDO->IsEnvironmentReady()
        );
    }

    return true;
}

// ============================================================
// DATA: FInterestPointData 结构体字段存在性（反射验证）
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpatialQuery_FInterestPointData_StructFields_Exist,
    "UrbanEnvironment.S028.FInterestPointData_StructFields_Exist",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSpatialQuery_FInterestPointData_StructFields_Exist::RunTest(const FString& Parameters)
{
    // Arrange
    UScriptStruct* IPStruct = FInterestPointData::StaticStruct();
    TestNotNull(TEXT("DATA: FInterestPointData::StaticStruct() 不应为 nullptr"), IPStruct);
    if (!IPStruct) { return false; }

    // Assert — 关键字段必须存在
    TestNotNull(
        TEXT("DATA: FInterestPointData 应有字段 Location"),
        IPStruct->FindPropertyByName(TEXT("Location"))
    );
    TestNotNull(
        TEXT("DATA: FInterestPointData 应有字段 PointID"),
        IPStruct->FindPropertyByName(TEXT("PointID"))
    );
    TestNotNull(
        TEXT("DATA: FInterestPointData 应有字段 SuggestedStayDuration"),
        IPStruct->FindPropertyByName(TEXT("SuggestedStayDuration"))
    );
    TestNotNull(
        TEXT("DATA: FInterestPointData 应有字段 Priority"),
        IPStruct->FindPropertyByName(TEXT("Priority"))
    );
    TestNotNull(
        TEXT("DATA: FInterestPointData 应有字段 bOccupied"),
        IPStruct->FindPropertyByName(TEXT("bOccupied"))
    );

    // Assert — 默认值语义验证
    FInterestPointData DefaultData;
    TestTrue(
        TEXT("DATA: FInterestPointData 默认 Location 应为 ZeroVector"),
        DefaultData.Location.IsNearlyZero()
    );
    TestTrue(
        TEXT("DATA: FInterestPointData 默认 PointID 应为 NAME_None"),
        DefaultData.PointID == NAME_None
    );
    TestTrue(
        TEXT("DATA: FInterestPointData 默认 SuggestedStayDuration 应为 3.0"),
        FMath::IsNearlyEqual(DefaultData.SuggestedStayDuration, 3.0f, 0.001f)
    );
    TestTrue(
        TEXT("DATA: FInterestPointData 默认 Priority 应为 1.0"),
        FMath::IsNearlyEqual(DefaultData.Priority, 1.0f, 0.001f)
    );
    TestFalse(
        TEXT("DATA: FInterestPointData 默认 bOccupied 应为 false"),
        DefaultData.bOccupied
    );

    return true;
}

// ============================================================
// STRESS-1: GetCrowdDensityAtLocation — 空密度网格安全返回 0.0
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpatialQuery_GetCrowdDensity_InvalidGrid_ReturnsZero,
    "UrbanEnvironment.S028.GetCrowdDensity_InvalidGrid_ReturnsZero",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSpatialQuery_GetCrowdDensity_InvalidGrid_ReturnsZero::RunTest(const FString& Parameters)
{
    // Arrange — CDO 的 CrowdDensityGrid 未初始化
    AUrbanLevelManager* CDO = GetMutableDefault<AUrbanLevelManager>();
    TestNotNull(TEXT("STRESS-1: AUrbanLevelManager CDO 不应为 nullptr"), CDO);
    if (!CDO) { return false; }

    // Act
    const float Density = CDO->GetCrowdDensityAtLocation(FVector(500.f, 500.f, 0.f));

    // Assert — 未初始化时返回 0.0，不崩溃
    TestTrue(
        TEXT("STRESS-1: GetCrowdDensityAtLocation 在密度网格未初始化时应返回 0.0"),
        FMath::IsNearlyEqual(Density, 0.0f, 0.001f)
    );

    // 值域验证 [0, 1]
    TestTrue(
        TEXT("STRESS-1: GetCrowdDensityAtLocation 返回值应在 [0, 1] 范围内"),
        Density >= 0.0f && Density <= 1.0f
    );

    return true;
}

// ============================================================
// STRESS-2: AAreaTriggerActor 继承链与枚举存在性验证
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpatialQuery_AAreaTriggerActor_ClassValid,
    "UrbanEnvironment.S028.AAreaTriggerActor_ClassValid",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSpatialQuery_AAreaTriggerActor_ClassValid::RunTest(const FString& Parameters)
{
    // Assert — 继承自 AActor
    TestTrue(
        TEXT("STRESS-2: AAreaTriggerActor 应继承自 AActor"),
        AAreaTriggerActor::StaticClass()->IsChildOf(AActor::StaticClass())
    );

    // Assert — UPROPERTY 存在性
    UClass* TriggerClass = AAreaTriggerActor::StaticClass();
    TestNotNull(TEXT("STRESS-2: AAreaTriggerActor::StaticClass() 不应为 nullptr"), TriggerClass);
    if (!TriggerClass) { return false; }

    TestNotNull(
        TEXT("STRESS-2: AAreaTriggerActor 应有 UPROPERTY TriggerType"),
        TriggerClass->FindPropertyByName(TEXT("TriggerType"))
    );
    TestNotNull(
        TEXT("STRESS-2: AAreaTriggerActor 应有 UPROPERTY TriggerID"),
        TriggerClass->FindPropertyByName(TEXT("TriggerID"))
    );
    TestNotNull(
        TEXT("STRESS-2: AAreaTriggerActor 应有 UPROPERTY TriggerBox"),
        TriggerClass->FindPropertyByName(TEXT("TriggerBox"))
    );

    // Assert — UFUNCTION 存在性
    TestNotNull(
        TEXT("STRESS-2: AAreaTriggerActor 应有 UFUNCTION GetTriggerType"),
        TriggerClass->FindFunctionByName(TEXT("GetTriggerType"))
    );
    TestNotNull(
        TEXT("STRESS-2: AAreaTriggerActor 应有 UFUNCTION ContainsPoint"),
        TriggerClass->FindFunctionByName(TEXT("ContainsPoint"))
    );
    TestNotNull(
        TEXT("STRESS-2: AAreaTriggerActor 应有 UFUNCTION IsPlayerInside"),
        TriggerClass->FindFunctionByName(TEXT("IsPlayerInside"))
    );

    // Assert — CDO 默认 TriggerType 为 ATT_MissionBoundary
    AAreaTriggerActor* CDO = GetMutableDefault<AAreaTriggerActor>();
    if (CDO)
    {
        TestTrue(
            TEXT("STRESS-2: AAreaTriggerActor CDO 默认 TriggerType 应为 ATT_MissionBoundary"),
            CDO->GetTriggerType() == EAreaTriggerType::ATT_MissionBoundary
        );
    }

    return true;
}

// ============================================================
// STRESS-3: AInterestPointActor 类结构验证
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FSpatialQuery_AInterestPointActor_ClassValid,
    "UrbanEnvironment.S028.AInterestPointActor_ClassValid",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FSpatialQuery_AInterestPointActor_ClassValid::RunTest(const FString& Parameters)
{
    // Assert — 继承自 AActor
    TestTrue(
        TEXT("STRESS-3: AInterestPointActor 应继承自 AActor"),
        AInterestPointActor::StaticClass()->IsChildOf(AActor::StaticClass())
    );

    // Assert — UPROPERTY 存在性
    UClass* IPClass = AInterestPointActor::StaticClass();
    TestNotNull(TEXT("STRESS-3: AInterestPointActor::StaticClass() 不应为 nullptr"), IPClass);
    if (!IPClass) { return false; }

    TestNotNull(
        TEXT("STRESS-3: AInterestPointActor 应有 UPROPERTY PointType"),
        IPClass->FindPropertyByName(TEXT("PointType"))
    );
    TestNotNull(
        TEXT("STRESS-3: AInterestPointActor 应有 UPROPERTY PointID"),
        IPClass->FindPropertyByName(TEXT("PointID"))
    );
    TestNotNull(
        TEXT("STRESS-3: AInterestPointActor 应有 UPROPERTY SuggestedStayDuration"),
        IPClass->FindPropertyByName(TEXT("SuggestedStayDuration"))
    );
    TestNotNull(
        TEXT("STRESS-3: AInterestPointActor 应有 UPROPERTY Priority"),
        IPClass->FindPropertyByName(TEXT("Priority"))
    );

    // Assert — UFUNCTION 存在性
    TestNotNull(
        TEXT("STRESS-3: AInterestPointActor 应有 UFUNCTION GetInterestPointType"),
        IPClass->FindFunctionByName(TEXT("GetInterestPointType"))
    );
    TestNotNull(
        TEXT("STRESS-3: AInterestPointActor 应有 UFUNCTION BuildInterestPointData"),
        IPClass->FindFunctionByName(TEXT("BuildInterestPointData"))
    );
    TestNotNull(
        TEXT("STRESS-3: AInterestPointActor 应有 UFUNCTION SetOccupied"),
        IPClass->FindFunctionByName(TEXT("SetOccupied"))
    );
    TestNotNull(
        TEXT("STRESS-3: AInterestPointActor 应有 UFUNCTION IsOccupied"),
        IPClass->FindFunctionByName(TEXT("IsOccupied"))
    );

    // Assert — CDO 默认状态
    AInterestPointActor* CDO = GetMutableDefault<AInterestPointActor>();
    if (CDO)
    {
        // 默认不被占用
        TestFalse(
            TEXT("STRESS-3: AInterestPointActor CDO 初始状态 IsOccupied() 应为 false"),
            CDO->IsOccupied()
        );

        // 默认类型为 IPT_Bench
        TestTrue(
            TEXT("STRESS-3: AInterestPointActor CDO 默认 PointType 应为 IPT_Bench"),
            CDO->GetInterestPointType() == EInterestPointType::IPT_Bench
        );
    }

    return true;
}
