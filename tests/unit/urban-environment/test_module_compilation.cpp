// tests/unit/urban-environment/test_module_compilation.cpp
// S-022: UrbanEnvironment 模块编译验证测试
// Story: S-022 | Epic: E-004 城市环境系统
// Test Type: Unit (编译期 + 静态断言)
//
// 目的：验证 AC-1 ~ AC-6 的结构性要求
//   AC-1: UrbanEnvironment.Build.cs 正确声明（通过模块加载验证）
//   AC-2: AUrbanLevelManager 包含所有 Appendix B 注册表成员（通过 offsetof/sizeof 验证）
//   AC-3: 三个 DataAsset 类存在且包含必要字段（通过字段访问验证）
//   AC-4: OnEnvironmentReady Delegate 已声明（通过类型检查验证）
//   AC-5: InitializeEnvironment 函数存在（通过函数指针验证）
//   AC-6: 模块可独立编译（本文件编译通过即为验证）
//
// 运行方式（UE4 Automation Framework）：
//   编辑器: Window > Session Frontend > Automation > UrbanEnvironment.Compilation
//   命令行: UnrealEditor-Cmd.exe [Project] -ExecCmds="Automation RunTests UrbanEnvironment.Compilation"

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

// S-022 模块头文件
#include "UrbanLevelManager.h"
#include "UrbanEnvironmentConfig.h"

// ObserverCore 共享类型（验证依赖可解析）
#include "ObserverEnums.h"
#include "ObserverStructs.h"
#include "ObserverDelegates.h"

// ============================================================
// 编译期静态断言 (Compile-time Assertions)
// 这些断言在包含此文件时即刻执行，无需运行时
// ============================================================

// AC-2: 验证 AUrbanLevelManager 继承自 AActor
static_assert(
    TIsDerivedFrom<AUrbanLevelManager, AActor>::IsDerived,
    "AC-2 FAIL: AUrbanLevelManager 必须继承自 AActor (ADR-001)"
);

// AC-3: 验证三个 DataAsset 类继承自 UDataAsset
static_assert(
    TIsDerivedFrom<UCoverSystemConfig, UDataAsset>::IsDerived,
    "AC-3 FAIL: UCoverSystemConfig 必须继承自 UDataAsset (ADR-003)"
);
static_assert(
    TIsDerivedFrom<UCrowdConfig, UDataAsset>::IsDerived,
    "AC-3 FAIL: UCrowdConfig 必须继承自 UDataAsset (ADR-003)"
);
static_assert(
    TIsDerivedFrom<UTimeOfDayConfig, UDataAsset>::IsDerived,
    "AC-3 FAIL: UTimeOfDayConfig 必须继承自 UDataAsset (ADR-003)"
);

// ============================================================
// UE Automation Test: AC-4 ~ AC-5 运行时结构验证
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FUrbanEnvironmentCompilationTest,
    "UrbanEnvironment.Compilation.S022_ModuleSkeleton",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FUrbanEnvironmentCompilationTest::RunTest(const FString& Parameters)
{
    // ----------------------------------------------------------
    // AC-4: 验证 OnEnvironmentReady Delegate 已在 AUrbanLevelManager 中声明
    // 通过 UClass 反射系统验证 UPROPERTY 存在
    // ----------------------------------------------------------
    {
        UClass* ManagerClass = AUrbanLevelManager::StaticClass();
        TestNotNull(TEXT("AC-4: AUrbanLevelManager::StaticClass() 不应为 nullptr"), ManagerClass);

        if (ManagerClass)
        {
            // 验证 OnEnvironmentReady UPROPERTY 存在
            FMulticastDelegateProperty* OnReadyProp = CastField<FMulticastDelegateProperty>(
                ManagerClass->FindPropertyByName(TEXT("OnEnvironmentReady"))
            );
            TestNotNull(
                TEXT("AC-4: AUrbanLevelManager 应声明 UPROPERTY OnEnvironmentReady (FOnEnvironmentReady)"),
                OnReadyProp
            );

            // 验证 OnTimeOfDaySet UPROPERTY 存在（ADR-004 FOnTimeOfDaySet）
            FMulticastDelegateProperty* OnTimeOfDayProp = CastField<FMulticastDelegateProperty>(
                ManagerClass->FindPropertyByName(TEXT("OnTimeOfDaySet"))
            );
            TestNotNull(
                TEXT("AC-4: AUrbanLevelManager 应声明 UPROPERTY OnTimeOfDaySet (FOnTimeOfDaySet)"),
                OnTimeOfDayProp
            );

            // 验证 OnPlayerExitMissionBoundary UPROPERTY 存在（ADR-004）
            FMulticastDelegateProperty* OnBoundaryProp = CastField<FMulticastDelegateProperty>(
                ManagerClass->FindPropertyByName(TEXT("OnPlayerExitMissionBoundary"))
            );
            TestNotNull(
                TEXT("AC-4: AUrbanLevelManager 应声明 UPROPERTY OnPlayerExitMissionBoundary"),
                OnBoundaryProp
            );

            // 验证 OnMissionBoundaryFailed UPROPERTY 存在（ADR-004）
            FMulticastDelegateProperty* OnFailedProp = CastField<FMulticastDelegateProperty>(
                ManagerClass->FindPropertyByName(TEXT("OnMissionBoundaryFailed"))
            );
            TestNotNull(
                TEXT("AC-4: AUrbanLevelManager 应声明 UPROPERTY OnMissionBoundaryFailed"),
                OnFailedProp
            );
        }
    }

    // ----------------------------------------------------------
    // AC-2: 验证注册表 UPROPERTY 成员存在
    // ----------------------------------------------------------
    {
        UClass* ManagerClass = AUrbanLevelManager::StaticClass();
        if (ManagerClass)
        {
            // CoverPointRegistry: TMap<uint32, ACoverPointActor*>
            FProperty* CoverRegProp = ManagerClass->FindPropertyByName(TEXT("CoverPointRegistry"));
            TestNotNull(
                TEXT("AC-2: AUrbanLevelManager 应有 CoverPointRegistry (TMap<uint32, ACoverPointActor*>)"),
                CoverRegProp
            );

            // WaypointRegistry: TMap<FName, TArray<FWaypointData>>
            FProperty* WaypointRegProp = ManagerClass->FindPropertyByName(TEXT("WaypointRegistry"));
            TestNotNull(
                TEXT("AC-2: AUrbanLevelManager 应有 WaypointRegistry (TMap<FName, TArray<FWaypointData>>)"),
                WaypointRegProp
            );

            // CrowdZoneRegistry: TArray<ACrowdZoneActor*>
            FProperty* CrowdZoneProp = ManagerClass->FindPropertyByName(TEXT("CrowdZoneRegistry"));
            TestNotNull(
                TEXT("AC-2: AUrbanLevelManager 应有 CrowdZoneRegistry (TArray<ACrowdZoneActor*>)"),
                CrowdZoneProp
            );

            // AreaTriggerRegistry: TArray<AAreaTriggerActor*>
            FProperty* AreaTriggerProp = ManagerClass->FindPropertyByName(TEXT("AreaTriggerRegistry"));
            TestNotNull(
                TEXT("AC-2: AUrbanLevelManager 应有 AreaTriggerRegistry (TArray<AAreaTriggerActor*>)"),
                AreaTriggerProp
            );

            // CrowdDensityGrid: TArray<float>
            FProperty* DensityGridProp = ManagerClass->FindPropertyByName(TEXT("CrowdDensityGrid"));
            TestNotNull(
                TEXT("AC-2: AUrbanLevelManager 应有 CrowdDensityGrid (TArray<float>)"),
                DensityGridProp
            );
        }
    }

    // ----------------------------------------------------------
    // AC-3: 验证 UCoverSystemConfig 关键字段存在
    // ----------------------------------------------------------
    {
        UClass* CoverConfigClass = UCoverSystemConfig::StaticClass();
        TestNotNull(TEXT("AC-3: UCoverSystemConfig::StaticClass() 不应为 nullptr"), CoverConfigClass);

        if (CoverConfigClass)
        {
            TestNotNull(
                TEXT("AC-3: UCoverSystemConfig 应有 MaxQueryDistance"),
                CoverConfigClass->FindPropertyByName(TEXT("MaxQueryDistance"))
            );
            TestNotNull(
                TEXT("AC-3: UCoverSystemConfig 应有 ThreatOcclusionWeight"),
                CoverConfigClass->FindPropertyByName(TEXT("ThreatOcclusionWeight"))
            );
            TestNotNull(
                TEXT("AC-3: UCoverSystemConfig 应有 MinEffectiveOcclusion"),
                CoverConfigClass->FindPropertyByName(TEXT("MinEffectiveOcclusion"))
            );
        }
    }

    // ----------------------------------------------------------
    // AC-3: 验证 UCrowdConfig 关键字段存在
    // ----------------------------------------------------------
    {
        UClass* CrowdConfigClass = UCrowdConfig::StaticClass();
        TestNotNull(TEXT("AC-3: UCrowdConfig::StaticClass() 不应为 nullptr"), CrowdConfigClass);

        if (CrowdConfigClass)
        {
            TestNotNull(
                TEXT("AC-3: UCrowdConfig 应有 GridCellSize"),
                CrowdConfigClass->FindPropertyByName(TEXT("GridCellSize"))
            );
            TestNotNull(
                TEXT("AC-3: UCrowdConfig 应有 DensityRefreshInterval"),
                CrowdConfigClass->FindPropertyByName(TEXT("DensityRefreshInterval"))
            );
            TestNotNull(
                TEXT("AC-3: UCrowdConfig 应有 GaussianSigma"),
                CrowdConfigClass->FindPropertyByName(TEXT("GaussianSigma"))
            );
        }
    }

    // ----------------------------------------------------------
    // AC-3: 验证 UTimeOfDayConfig 关键字段存在
    // ----------------------------------------------------------
    {
        UClass* TimeOfDayConfigClass = UTimeOfDayConfig::StaticClass();
        TestNotNull(TEXT("AC-3: UTimeOfDayConfig::StaticClass() 不应为 nullptr"), TimeOfDayConfigClass);

        if (TimeOfDayConfigClass)
        {
            TestNotNull(
                TEXT("AC-3: UTimeOfDayConfig 应有 TimeOfDay"),
                TimeOfDayConfigClass->FindPropertyByName(TEXT("TimeOfDay"))
            );
            TestNotNull(
                TEXT("AC-3: UTimeOfDayConfig 应有 AIVisionRangeMultiplier"),
                TimeOfDayConfigClass->FindPropertyByName(TEXT("AIVisionRangeMultiplier"))
            );
            TestNotNull(
                TEXT("AC-3: UTimeOfDayConfig 应有 BoundaryFailDelay"),
                TimeOfDayConfigClass->FindPropertyByName(TEXT("BoundaryFailDelay"))
            );
        }
    }

    // ----------------------------------------------------------
    // AC-5: 验证 BeginPlay 调用 InitializeEnvironment
    // 通过反射验证 InitializeEnvironment 函数存在（UFUNCTION 注册）
    // ----------------------------------------------------------
    {
        UClass* ManagerClass = AUrbanLevelManager::StaticClass();
        if (ManagerClass)
        {
            UFunction* InitEnvFunc = ManagerClass->FindFunctionByName(TEXT("InitializeEnvironment"));
            TestNotNull(
                TEXT("AC-5: AUrbanLevelManager 应有 UFUNCTION InitializeEnvironment()"),
                InitEnvFunc
            );
        }
    }

    // ----------------------------------------------------------
    // AC-6: 编译通过即为 Pass（本文件能通过编译意味着所有包含的头文件均可解析）
    // ----------------------------------------------------------
    AddInfo(TEXT("AC-6: UrbanEnvironment 模块头文件编译通过 (S-022 骨架完整)"));

    return true;
}

// ============================================================
// 默认值验证测试（不依赖 World/关卡，纯 CDO 测试）
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FUrbanEnvironmentDefaultValuesTest,
    "UrbanEnvironment.Compilation.S022_DataAssetDefaults",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FUrbanEnvironmentDefaultValuesTest::RunTest(const FString& Parameters)
{
    // 通过 CDO 验证 DataAsset 默认值在 GDD §7 规定的范围内

    // UCoverSystemConfig 默认值验证
    {
        UCoverSystemConfig* CoverCDO = GetMutableDefault<UCoverSystemConfig>();
        TestNotNull(TEXT("UCoverSystemConfig CDO 不应为 nullptr"), CoverCDO);
        if (CoverCDO)
        {
            TestTrue(TEXT("MaxQueryDistance 默认值应在 [100, 2000] 范围内"),
                CoverCDO->MaxQueryDistance >= 100.0f && CoverCDO->MaxQueryDistance <= 2000.0f);
            TestTrue(TEXT("ThreatOcclusionWeight + DistanceWeight + ReachabilityWeight 应约等于 1.0"),
                FMath::IsNearlyEqual(
                    CoverCDO->ThreatOcclusionWeight + CoverCDO->DistanceWeight + CoverCDO->ReachabilityWeight,
                    1.0f, 0.01f
                )
            );
            TestTrue(TEXT("MinEffectiveOcclusion 应在 [0, 1] 范围内"),
                CoverCDO->MinEffectiveOcclusion >= 0.0f && CoverCDO->MinEffectiveOcclusion <= 1.0f);
        }
    }

    // UCrowdConfig 默认值验证
    {
        UCrowdConfig* CrowdCDO = GetMutableDefault<UCrowdConfig>();
        TestNotNull(TEXT("UCrowdConfig CDO 不应为 nullptr"), CrowdCDO);
        if (CrowdCDO)
        {
            TestTrue(TEXT("GridCellSize 默认值应为 200 cm (GDD §3.4)"),
                FMath::IsNearlyEqual(CrowdCDO->GridCellSize, 200.0f, 0.1f));
            TestTrue(TEXT("DensityRefreshInterval 默认值应为 0.5 s (GDD §3.7)"),
                FMath::IsNearlyEqual(CrowdCDO->DensityRefreshInterval, 0.5f, 0.01f));
            TestTrue(TEXT("HighDensityThreshold 应大于 LowDensityThreshold"),
                CrowdCDO->HighDensityThreshold > CrowdCDO->LowDensityThreshold);
        }
    }

    // UTimeOfDayConfig 默认值验证
    {
        UTimeOfDayConfig* ToD_CDO = GetMutableDefault<UTimeOfDayConfig>();
        TestNotNull(TEXT("UTimeOfDayConfig CDO 不应为 nullptr"), ToD_CDO);
        if (ToD_CDO)
        {
            TestTrue(TEXT("BoundaryFailDelay 默认值应为 3.0 s (GDD §5.3)"),
                FMath::IsNearlyEqual(ToD_CDO->BoundaryFailDelay, 3.0f, 0.01f));
            TestTrue(TEXT("BoundaryInitGracePeriod 默认值应为 3.0 s (GDD §5.3)"),
                FMath::IsNearlyEqual(ToD_CDO->BoundaryInitGracePeriod, 3.0f, 0.01f));
            TestTrue(TEXT("PatrolSpeedMultiplier 应在 [0.1, 2.0] 范围内"),
                ToD_CDO->PatrolSpeedMultiplier >= 0.1f && ToD_CDO->PatrolSpeedMultiplier <= 2.0f);
        }
    }

    return true;
}
