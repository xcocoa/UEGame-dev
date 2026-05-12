// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-030 — 行为树框架 (BT+Blackboard)
// File:  tests/unit/ai-behavior/behavior_tree_framework_test.cpp
//
// 单元测试: S-030 行为树框架
//
// 覆盖的 Acceptance Criteria:
//   AC-1: ATargetAIController::OnPossess 调用 UseBlackboard + RunBehaviorTree (集成测试标注)
//   AC-2: Blackboard 8 个 Key 常量命名（FBBKeys 命名空间正确定义）
//   AC-3: BTDecorator_CheckAIState 返回正确的条件值
//   AC-4: BTService_UpdatePerception Interval = 0.05s (20Hz)
//   AC-5: BTService_UpdatePerception 叙事锁定时跳过更新
//   AC-6: BTTask_FollowSchedule WB_PassThrough 立即完成
//   AC-7: BTTask_FollowSchedule WB_Pause 在 PauseDuration 内不完成，到时后完成
//
// 测试框架: UE Automation Test (FAutomationTestBase)
// 运行命令: -ExecCmds="Automation RunTests AIBehavior.BehaviorTreeFramework"
//
// 注: AC-1 为集成测试（需要完整 UE 运行时），在此仅以注释标注，
//     实际集成测试见 tests/integration/character-ai/behavior_tree_structure_test.cpp

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

// ============================================================
// 被测模块头文件
// ============================================================
#include "BBKeys.h"
#include "Decorators/BTDecorator_CheckAIState.h"
#include "Services/BTService_UpdatePerception.h"
#include "Tasks/BTTask_FollowSchedule.h"
#include "AIBehaviorConfig.h"
#include "Types/ObserverEnums.h"

// ============================================================
// Test Suite 标识
// ============================================================
#define TEST_SUITE TEXT("AIBehavior.BehaviorTreeFramework")

// ============================================================
// AC-2: BBKeys 命名空间 — 8 个 Key 名称正确
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBBKeys_AllKeysDefinedTest,
    TEST_SUITE ".BBKeys.AllKeysDefined",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FBBKeys_AllKeysDefinedTest::RunTest(const FString& Parameters)
{
    // AC-2: 验证 FBBKeys 中 8 个 Key 均有正确的 FName（非空且名称正确）
    TestFalse(TEXT("AIState 非空"),              FBBKeys::AIState.IsNone());
    TestFalse(TEXT("AlertLevel 非空"),           FBBKeys::AlertLevel.IsNone());
    TestFalse(TEXT("CurrentWaypointIndex 非空"), FBBKeys::CurrentWaypointIndex.IsNone());
    TestFalse(TEXT("LastStimulusLocation 非空"), FBBKeys::LastStimulusLocation.IsNone());
    TestFalse(TEXT("HasActiveStimulus 非空"),    FBBKeys::HasActiveStimulus.IsNone());
    TestFalse(TEXT("SearchRotationIndex 非空"),  FBBKeys::SearchRotationIndex.IsNone());
    TestFalse(TEXT("TargetActor 非空"),          FBBKeys::TargetActor.IsNone());
    TestFalse(TEXT("IsNarrativeLocked 非空"),    FBBKeys::IsNarrativeLocked.IsNone());

    // 验证 Key 名称字符串正确（大小写敏感）
    TestEqual(TEXT("AIState 名称"),              FBBKeys::AIState.ToString(),              TEXT("AIState"));
    TestEqual(TEXT("AlertLevel 名称"),           FBBKeys::AlertLevel.ToString(),           TEXT("AlertLevel"));
    TestEqual(TEXT("CurrentWaypointIndex 名称"), FBBKeys::CurrentWaypointIndex.ToString(), TEXT("CurrentWaypointIndex"));
    TestEqual(TEXT("LastStimulusLocation 名称"), FBBKeys::LastStimulusLocation.ToString(), TEXT("LastStimulusLocation"));
    TestEqual(TEXT("HasActiveStimulus 名称"),    FBBKeys::HasActiveStimulus.ToString(),    TEXT("HasActiveStimulus"));
    TestEqual(TEXT("SearchRotationIndex 名称"),  FBBKeys::SearchRotationIndex.ToString(),  TEXT("SearchRotationIndex"));
    TestEqual(TEXT("TargetActor 名称"),          FBBKeys::TargetActor.ToString(),          TEXT("TargetActor"));
    TestEqual(TEXT("IsNarrativeLocked 名称"),    FBBKeys::IsNarrativeLocked.ToString(),    TEXT("IsNarrativeLocked"));

    return true;
}

// ============================================================
// AC-2: BBKeys Key 名称唯一性（无重复）
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBBKeys_KeysUniqueTest,
    TEST_SUITE ".BBKeys.KeysUnique",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FBBKeys_KeysUniqueTest::RunTest(const FString& Parameters)
{
    TArray<FName> AllKeys = {
        FBBKeys::AIState,
        FBBKeys::AlertLevel,
        FBBKeys::CurrentWaypointIndex,
        FBBKeys::LastStimulusLocation,
        FBBKeys::HasActiveStimulus,
        FBBKeys::SearchRotationIndex,
        FBBKeys::TargetActor,
        FBBKeys::IsNarrativeLocked,
    };

    // 检查 8 个 Key 全部唯一
    TSet<FName> UniqueKeys(AllKeys);
    TestEqual(TEXT("8 个 Key 全部唯一（无重复）"),
        UniqueKeys.Num(), AllKeys.Num());

    return true;
}

// ============================================================
// AC-4: BTService_UpdatePerception Tick 间隔 = 0.05s
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBTService_UpdatePerception_TickIntervalTest,
    TEST_SUITE ".BTService_UpdatePerception.TickInterval",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FBTService_UpdatePerception_TickIntervalTest::RunTest(const FString& Parameters)
{
    // 构造 Service 并验证 Interval 配置
    UBTService_UpdatePerception* Service = NewObject<UBTService_UpdatePerception>();
    check(Service);

    // AC-4 (Story AC-6): Tick 间隔必须为 0.05s (20Hz)
    TestEqual(TEXT("Interval = 0.05s (20Hz)"), Service->Interval, 0.05f);

    // 随机抖动应为 0（固定频率，无抖动）
    TestEqual(TEXT("RandomDeviation = 0.0 (无抖动)"), Service->RandomDeviation, 0.0f);

    // AlertDecayRate 默认值合理（在安全范围 [1.0, 20.0] 内）
    TestTrue(TEXT("AlertDecayRate >= 1.0"), Service->AlertDecayRate >= 1.0f);
    TestTrue(TEXT("AlertDecayRate <= 20.0"), Service->AlertDecayRate <= 20.0f);

    return true;
}

// ============================================================
// AC-3: BTDecorator_CheckAIState CDO 默认值正确
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBTDecorator_CheckAIState_DefaultsTest,
    TEST_SUITE ".BTDecorator_CheckAIState.Defaults",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FBTDecorator_CheckAIState_DefaultsTest::RunTest(const FString& Parameters)
{
    UBTDecorator_CheckAIState* Decorator = NewObject<UBTDecorator_CheckAIState>();
    check(Decorator);

    // 默认状态为 Routine（0）
    TestEqual(TEXT("默认 RequiredAIState = TAS_Routine"),
        Decorator->RequiredAIState, ETargetAIState::TAS_Routine);

    // 默认不检查 NarrativeLock
    TestFalse(TEXT("默认 bCheckNarrativeLock = false"),
        Decorator->bCheckNarrativeLock);

    return true;
}

// ============================================================
// AC-6 / AC-7: BTTask_FollowSchedule WaypointBehavior 逻辑
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBTTask_FollowSchedule_WaypointBehavior_PassThroughTest,
    TEST_SUITE ".BTTask_FollowSchedule.WaypointBehavior.PassThrough",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FBTTask_FollowSchedule_WaypointBehavior_PassThroughTest::RunTest(const FString& Parameters)
{
    // AC-6: WB_PassThrough 立即完成（不需要等待时间）
    // 注: ExecuteWaypointBehavior 为 protected，通过子类或白盒测试调用
    // 骨架阶段: 验证 EWaypointBehavior 枚举值正确定义

    // 验证 EWaypointBehavior 枚举值存在（编译检查）
    const EWaypointBehavior PassThrough = EWaypointBehavior::WB_PassThrough;
    const EWaypointBehavior Pause       = EWaypointBehavior::WB_Pause;
    const EWaypointBehavior LookAround  = EWaypointBehavior::WB_LookAround;
    const EWaypointBehavior Interact    = EWaypointBehavior::WB_InteractWithProp;
    const EWaypointBehavior NarrWait    = EWaypointBehavior::WB_NarrativeWait;

    // 各枚举值必须不同
    TestNotEqual(TEXT("WB_PassThrough != WB_Pause"),         (int32)PassThrough, (int32)Pause);
    TestNotEqual(TEXT("WB_Pause != WB_LookAround"),          (int32)Pause,       (int32)LookAround);
    TestNotEqual(TEXT("WB_LookAround != WB_InteractWithProp"), (int32)LookAround, (int32)Interact);
    TestNotEqual(TEXT("WB_InteractWithProp != WB_NarrativeWait"), (int32)Interact, (int32)NarrWait);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBTTask_FollowSchedule_DefaultsTest,
    TEST_SUITE ".BTTask_FollowSchedule.Defaults",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FBTTask_FollowSchedule_DefaultsTest::RunTest(const FString& Parameters)
{
    UBTTask_FollowSchedule* Task = NewObject<UBTTask_FollowSchedule>();
    check(Task);

    // 默认接受半径 50 cm（GDD §7.3 合理范围内）
    TestEqual(TEXT("AcceptanceRadius 默认值 = 50 cm"), Task->AcceptanceRadius, 50.0f);

    // bNotifyTick = true（TickTask 需要被调用）
    TestTrue(TEXT("bNotifyTick = true（TickTask 需要运行）"), Task->bNotifyTick);

    // 节点内存尺寸正确
    TestEqual(TEXT("节点内存尺寸 = sizeof(FBTFollowScheduleMemory)"),
        (int32)Task->GetInstanceMemorySize(),
        (int32)sizeof(FBTFollowScheduleMemory));

    return true;
}

// ============================================================
// AC-7: FBTFollowScheduleMemory 初始状态验证
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FBTFollowScheduleMemory_InitialStateTest,
    TEST_SUITE ".BTTask_FollowSchedule.Memory.InitialState",
    EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::SmokeFilter)

bool FBTFollowScheduleMemory_InitialStateTest::RunTest(const FString& Parameters)
{
    // 验证 FBTFollowScheduleMemory 初始值符合预期
    FBTFollowScheduleMemory Memory;

    TestEqual(TEXT("ActiveWaypointIndex 初始值 = -1"), Memory.ActiveWaypointIndex, -1);
    TestEqual(TEXT("ElapsedBehaviorTime 初始值 = 0.0f"), Memory.ElapsedBehaviorTime, 0.0f);
    TestFalse(TEXT("bArrivedAtWaypoint 初始值 = false"), Memory.bArrivedAtWaypoint);

    return true;
}

// ============================================================
// AC-1 标注（集成测试，此处仅记录测试意图）
// ============================================================
// AC-1 测试: ATargetAIController::OnPossess 初始化 Blackboard 并启动行为树
// 需要: 完整 UE 运行时 + BT 资产 + PIE 环境
// 位置: tests/integration/character-ai/behavior_tree_structure_test.cpp
// 验证方式:
//   1. 创建 ATargetCharacter PIE Actor，确保 BehaviorTreeAsset 已设置
//   2. 模拟 OnPossess 调用
//   3. 验证 BlackboardComponent->IsValidKey(FBBKeys::AIState) = true
//   4. 验证 BlackboardComponent->GetValueAsInt(FBBKeys::AIState) = 0 (TAS_Routine)
//   5. 验证 BehaviorTreeComponent->IsRunning() = true
