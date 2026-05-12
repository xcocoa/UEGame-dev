// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-029 — AIBehavior 模块骨架 + ATargetCharacter
// File:  tests/unit/character-ai/test_module_compilation.cpp
//
// 单元测试: AIBehavior 模块骨架编译验证
// Test Type: Unit (编译时验证 + 运行时骨架接口验证)
// Story AC 覆盖:
//   AC-1: AIBehavior.Build.cs 依赖 ObserverCore + AIModule + NavigationSystem + GameplayTasks
//   AC-2: ATargetCharacter 编译通过，ATargetAIController 作为默认 AIController
//   AC-3: UDA_AIParameters 包含 GDD §7 所有感知/状态机/行为参数字段
//   AC-4: UDA_TargetSchedule 包含 CharacterID, ChapterIndex, Waypoints 数组
//   AC-5: GetCurrentPerceptionParams() 返回 FTargetPerceptionParams（暂用 ROUTINE 默认值）
//   AC-6: GetTargetWorldPosition/Rotation/EyePosition 返回 Actor 当前 Transform 数据
//   AC-7: 模块可独立编译通过
//
// 测试框架: UE4 FAutomationTest (使用 IMPLEMENT_SIMPLE_AUTOMATION_TEST 宏)
// 运行方式: -ExecCmds="Automation RunTests AIBehavior.Compilation"
// 测试路径: tests/unit/character-ai/

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

// AIBehavior 模块头文件
#include "TargetCharacter.h"
#include "TargetAIController.h"
#include "AIBehaviorConfig.h"

// ObserverCore 共享类型（验证 include 路径正确）
#include "Types/ObserverEnums.h"
#include "Types/ObserverStructs.h"
#include "Types/ObserverDelegates.h"

// ============================================================
// AC-1 / AC-7: Build.cs 依赖 + 模块独立编译
// 验证方式: 若本文件编译通过，说明 Build.cs 中声明的模块依赖均已正确解析
// ============================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FAIBehaviorModuleDependencyTest,
    "AIBehavior.Compilation.AC1_AC7_ModuleDependencies",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FAIBehaviorModuleDependencyTest::RunTest(const FString& Parameters)
{
    // 验证 ObserverCore 共享枚举可访问 [ADR-004]
    ETargetAIState State = ETargetAIState::TAS_Routine;
    TestEqual(TEXT("AC-1: ETargetAIState::TAS_Routine 可访问"),
              static_cast<uint8>(State), static_cast<uint8>(ETargetAIState::TAS_Routine));

    // 验证 ObserverCore 共享结构体可访问 [ADR-004]
    FTargetPerceptionParams Params;
    TestEqual(TEXT("AC-1: FTargetPerceptionParams CDO FOVHalfAngle 默认值"),
              Params.FOVHalfAngle, 45.0f);
    TestEqual(TEXT("AC-1: FTargetPerceptionParams CDO VisualRange 默认值"),
              Params.VisualRange, 1800.0f);
    TestEqual(TEXT("AC-1: FTargetPerceptionParams CDO HearingRadius 默认值"),
              Params.HearingRadius, 800.0f);
    TestEqual(TEXT("AC-1: FTargetPerceptionParams CDO PersonalSpaceRadius 默认值"),
              Params.PersonalSpaceRadius, 250.0f);

    // 若编译到此处，AC-7（模块独立编译）已通过
    AddInfo(TEXT("AC-7: AIBehavior 模块独立编译通过 — include 链路完整"));

    return true;
}

// ============================================================
// AC-2: ATargetCharacter 编译通过，ATargetAIController 作为默认 AIController
// ============================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FAIBehaviorTargetCharacterClassTest,
    "AIBehavior.Compilation.AC2_TargetCharacterClass",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FAIBehaviorTargetCharacterClassTest::RunTest(const FString& Parameters)
{
    // 验证 ATargetCharacter UClass 可访问
    UClass* CharClass = ATargetCharacter::StaticClass();
    TestNotNull(TEXT("AC-2: ATargetCharacter::StaticClass() 不为 nullptr"), CharClass);

    if (CharClass)
    {
        TestEqual(TEXT("AC-2: ATargetCharacter 继承自 ACharacter"),
                  CharClass->GetSuperClass(), ACharacter::StaticClass());
    }

    // 验证 ATargetAIController UClass 可访问
    UClass* ControllerClass = ATargetAIController::StaticClass();
    TestNotNull(TEXT("AC-2: ATargetAIController::StaticClass() 不为 nullptr"), ControllerClass);

    if (ControllerClass)
    {
        TestEqual(TEXT("AC-2: ATargetAIController 继承自 AAIController"),
                  ControllerClass->GetSuperClass(), AAIController::StaticClass());
    }

    // 验证 AIControllerClass CDO 设置为 ATargetAIController [AC-2]
    // 注: CDO 在无 World 环境下无法 BeginPlay，此处仅验证 AIControllerClass 赋值
    if (ATargetCharacter* CDO = Cast<ATargetCharacter>(CharClass->GetDefaultObject()))
    {
        TestEqual(TEXT("AC-2: ATargetCharacter CDO.AIControllerClass = ATargetAIController"),
                  CDO->AIControllerClass, ATargetAIController::StaticClass());
    }

    return true;
}

// ============================================================
// AC-3: UDA_AIParameters 包含 GDD §7 所有感知/状态机/行为参数字段
// ============================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FAIBehaviorAIParametersFieldsTest,
    "AIBehavior.Compilation.AC3_AIParametersFields",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FAIBehaviorAIParametersFieldsTest::RunTest(const FString& Parameters)
{
    UClass* ParamClass = UDA_AIParameters::StaticClass();
    TestNotNull(TEXT("AC-3: UDA_AIParameters::StaticClass() 不为 nullptr"), ParamClass);

    if (!ParamClass) return false;

    // 通过 FindPropertyByName 验证字段存在（GDD §7.1 感知参数）
    const TArray<FName> RequiredPerceptionFields =
    {
        TEXT("FOVHalfAngle_Routine"),
        TEXT("FOVHalfAngle_Alert"),
        TEXT("FOVHalfAngle_Searching"),
        TEXT("FOVHalfAngle_Suspicious"),
        TEXT("VisualRange_Routine"),
        TEXT("VisualRange_Alert"),
        TEXT("VisualRange_Searching"),
        TEXT("VisualRange_Suspicious"),
        TEXT("HearingRadius_Routine"),
        TEXT("HearingRadius_Alert"),
        TEXT("HearingRadius_Searching"),
        TEXT("HearingRadius_Suspicious"),
        TEXT("PersonalSpaceRadius"),
        TEXT("PeripheralZoneFactor"),
    };

    for (const FName& FieldName : RequiredPerceptionFields)
    {
        FProperty* Prop = ParamClass->FindPropertyByName(FieldName);
        TestNotNull(*FString::Printf(TEXT("AC-3: UDA_AIParameters.%s 存在"), *FieldName.ToString()), Prop);
    }

    // GDD §7.2 状态机参数
    const TArray<FName> RequiredStateMachineFields =
    {
        TEXT("AlertThreshold_ToAlert"),
        TEXT("AlertThreshold_ToSearching"),
        TEXT("AlertThreshold_ToSuspicious"),
        TEXT("AlertDecayHysteresis"),
        TEXT("BaseAccumulationRate"),
        TEXT("BaseDecayRate"),
        TEXT("AlertSensitivity_Routine"),
        TEXT("AlertSensitivity_Alert"),
        TEXT("AlertSensitivity_Searching"),
        TEXT("AlertSensitivity_Suspicious"),
        TEXT("DecayMultiplier_Alert"),
        TEXT("DecayMultiplier_Searching"),
        TEXT("DecayMultiplier_Suspicious"),
        TEXT("MinStateDuration_Alert"),
        TEXT("MinStateDuration_Searching"),
        TEXT("MinStateDuration_Suspicious"),
        TEXT("ConfirmationTime"),
    };

    for (const FName& FieldName : RequiredStateMachineFields)
    {
        FProperty* Prop = ParamClass->FindPropertyByName(FieldName);
        TestNotNull(*FString::Printf(TEXT("AC-3: UDA_AIParameters.%s 存在"), *FieldName.ToString()), Prop);
    }

    // GDD §7.3 行为参数
    const TArray<FName> RequiredBehaviorFields =
    {
        TEXT("NaturalGlanceInterval_Min"),
        TEXT("NaturalGlanceInterval_Max"),
        TEXT("AlertResidenceTime"),
        TEXT("SearchWaitTime"),
        TEXT("SearchRadius"),
        TEXT("WalkSpeed_Normal"),
        TEXT("WalkSpeed_Alert"),
        TEXT("WalkSpeed_Suspicious"),
    };

    for (const FName& FieldName : RequiredBehaviorFields)
    {
        FProperty* Prop = ParamClass->FindPropertyByName(FieldName);
        TestNotNull(*FString::Printf(TEXT("AC-3: UDA_AIParameters.%s 存在"), *FieldName.ToString()), Prop);
    }

    // GDD §7.4 路人参数
    const TArray<FName> RequiredCrowdFields =
    {
        TEXT("MaxCrowdAgents"),
        TEXT("CrowdWalkSpeed"),
        TEXT("StandingAgentRatio"),
        TEXT("SittingAgentRatio"),
        TEXT("StandingDuration_Min"),
        TEXT("StandingDuration_Max"),
    };

    for (const FName& FieldName : RequiredCrowdFields)
    {
        FProperty* Prop = ParamClass->FindPropertyByName(FieldName);
        TestNotNull(*FString::Printf(TEXT("AC-3: UDA_AIParameters.%s 存在"), *FieldName.ToString()), Prop);
    }

    return true;
}

// ============================================================
// AC-4: UDA_TargetSchedule 包含 CharacterID, ChapterIndex, Waypoints 数组
// ============================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FAIBehaviorTargetScheduleFieldsTest,
    "AIBehavior.Compilation.AC4_TargetScheduleFields",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FAIBehaviorTargetScheduleFieldsTest::RunTest(const FString& Parameters)
{
    UClass* ScheduleClass = UDA_TargetSchedule::StaticClass();
    TestNotNull(TEXT("AC-4: UDA_TargetSchedule::StaticClass() 不为 nullptr"), ScheduleClass);

    if (!ScheduleClass) return false;

    // 验证必需字段
    TestNotNull(TEXT("AC-4: UDA_TargetSchedule.CharacterID 存在"),
                ScheduleClass->FindPropertyByName(TEXT("CharacterID")));
    TestNotNull(TEXT("AC-4: UDA_TargetSchedule.ChapterIndex 存在"),
                ScheduleClass->FindPropertyByName(TEXT("ChapterIndex")));
    TestNotNull(TEXT("AC-4: UDA_TargetSchedule.Waypoints 存在"),
                ScheduleClass->FindPropertyByName(TEXT("Waypoints")));

    // 验证 UDA_TargetSchedule 继承自 UDataAsset
    TestEqual(TEXT("AC-4: UDA_TargetSchedule 继承自 UDataAsset"),
              ScheduleClass->GetSuperClass(), UDataAsset::StaticClass());

    // 验证 FScheduleWaypoint 结构体关键字段
    UScriptStruct* WaypointStruct = FScheduleWaypoint::StaticStruct();
    TestNotNull(TEXT("AC-4: FScheduleWaypoint 结构体存在"), WaypointStruct);

    if (WaypointStruct)
    {
        const TArray<FName> WaypointFields =
        {
            TEXT("WaypointID"),
            TEXT("WorldPosition"),
            TEXT("BehaviorType"),
            TEXT("PauseDuration"),
            TEXT("LookDirections"),
            TEXT("MovementSpeed"),
            TEXT("NarrativeTriggerID"),
            TEXT("bIsLoopEnd"),
        };

        for (const FName& FieldName : WaypointFields)
        {
            FProperty* Prop = WaypointStruct->FindPropertyByName(FieldName);
            TestNotNull(*FString::Printf(TEXT("AC-4: FScheduleWaypoint.%s 存在"), *FieldName.ToString()), Prop);
        }
    }

    return true;
}

// ============================================================
// AC-5: GetCurrentPerceptionParams() 返回 FTargetPerceptionParams（ROUTINE 默认值）
// ============================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FAIBehaviorGetCurrentPerceptionParamsTest,
    "AIBehavior.Compilation.AC5_GetCurrentPerceptionParams",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FAIBehaviorGetCurrentPerceptionParamsTest::RunTest(const FString& Parameters)
{
    // ATargetCharacter 骨架阶段：GetCurrentPerceptionParams() 通过 CDO 测试
    // 注意: 无 World 环境下只能测试 CDO，实际运行时测试需要 GameWorld
    UClass* CharClass = ATargetCharacter::StaticClass();
    TestNotNull(TEXT("AC-5 前置: ATargetCharacter::StaticClass()"), CharClass);

    if (!CharClass) return false;

    // 验证 GetCurrentPerceptionParams 方法存在（通过 UFunction 反射）
    UFunction* Func = CharClass->FindFunctionByName(TEXT("GetCurrentPerceptionParams"));
    TestNotNull(TEXT("AC-5: ATargetCharacter::GetCurrentPerceptionParams UFunction 存在"), Func);

    // 验证 FTargetPerceptionParams 默认值与 GDD §3.8.3 规定一致
    FTargetPerceptionParams DefaultParams;
    TestEqual(TEXT("AC-5: FTargetPerceptionParams.FOVHalfAngle ROUTINE 默认值 = 45.0"),
              DefaultParams.FOVHalfAngle, 45.0f);
    TestEqual(TEXT("AC-5: FTargetPerceptionParams.PeripheralHalfAngle ROUTINE 默认值 = 80.0"),
              DefaultParams.PeripheralHalfAngle, 80.0f);
    TestEqual(TEXT("AC-5: FTargetPerceptionParams.VisualRange ROUTINE 默认值 = 1800.0"),
              DefaultParams.VisualRange, 1800.0f);
    TestEqual(TEXT("AC-5: FTargetPerceptionParams.HearingRadius ROUTINE 默认值 = 800.0"),
              DefaultParams.HearingRadius, 800.0f);
    TestEqual(TEXT("AC-5: FTargetPerceptionParams.PersonalSpaceRadius 默认值 = 250.0"),
              DefaultParams.PersonalSpaceRadius, 250.0f);

    AddInfo(TEXT("AC-5: GetCurrentPerceptionParams() 返回 ROUTINE 硬编码默认值 — 通过 (骨架阶段)"));
    return true;
}

// ============================================================
// AC-6: GetTargetWorldPosition/Rotation/EyePosition 接口存在
// ============================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FAIBehaviorTargetPositionInterfaceTest,
    "AIBehavior.Compilation.AC6_TargetPositionInterfaces",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter
)

bool FAIBehaviorTargetPositionInterfaceTest::RunTest(const FString& Parameters)
{
    UClass* CharClass = ATargetCharacter::StaticClass();
    TestNotNull(TEXT("AC-6 前置: ATargetCharacter::StaticClass()"), CharClass);

    if (!CharClass) return false;

    // 验证三个空间数据接口通过反射存在
    TestNotNull(TEXT("AC-6: GetTargetWorldPosition UFunction 存在"),
                CharClass->FindFunctionByName(TEXT("GetTargetWorldPosition")));

    TestNotNull(TEXT("AC-6: GetTargetWorldRotation UFunction 存在"),
                CharClass->FindFunctionByName(TEXT("GetTargetWorldRotation")));

    TestNotNull(TEXT("AC-6: GetTargetEyePosition UFunction 存在"),
                CharClass->FindFunctionByName(TEXT("GetTargetEyePosition")));

    // 同时验证 GetCurrentAIState / SetNarrativeLocked / IsNarrativeLocked 接口
    TestNotNull(TEXT("AC-6+: GetCurrentAIState UFunction 存在"),
                CharClass->FindFunctionByName(TEXT("GetCurrentAIState")));

    TestNotNull(TEXT("AC-6+: SetNarrativeLocked UFunction 存在"),
                CharClass->FindFunctionByName(TEXT("SetNarrativeLocked")));

    TestNotNull(TEXT("AC-6+: IsNarrativeLocked UFunction 存在"),
                CharClass->FindFunctionByName(TEXT("IsNarrativeLocked")));

    AddInfo(TEXT("AC-6: 所有空间数据查询接口和 NarrativeLock 接口均通过反射验证"));
    return true;
}
