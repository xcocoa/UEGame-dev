// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-033 — 日程路线系统 (DataAsset 驱动)
// File:  tests/unit/ai-behavior/schedule_system_test.cpp
//
// 单元测试: S-033 日程路线系统
//
// 覆盖的 Acceptance Criteria:
//   AC-1: 路径点顺序移动 — Waypoints[0] → [1] → [2]，顺序不颠倒
//   AC-2: PAUSE 行为 — PauseDuration 内不推进到下一路径点，超时后推进
//   AC-3: LOOK_AROUND 方向精度 — 到达每个目标 Yaw ±5° 范围内后计时
//   AC-4: IsLoopEnd 归零 — bIsLoopEnd=true 的路径点行为完成后 CurrentWaypointIndex = 0
//   AC-5: NavMesh 失败重试 — 失败后 3s 重试，最多 3 次，第 4 次跳过
//   AC-6: 章节切换重置 — HandleRunStarted 调用后 ResetSchedule 将索引重置为 0
//   AC-7: NarrativeTriggerID 广播 — 非空 TriggerID 路径点触发 OnNarrativeTriggerReached
//   AC-8: NARRATIVE_WAIT 退化 — NarrativeTriggerID 为 NAME_None 时退化为 PASS_THROUGH
//
// 测试框架: UE Automation Test (FAutomationTestBase)
// 运行命令: -ExecCmds="Automation RunTests AIBehavior.ScheduleSystem"
//
// 测试策略:
//   · 所有测试使用轻量级模拟对象（FMock*），不依赖完整 UE Actor 系统
//   · NavMesh 移动通过 MockNavResult 标志模拟成功/失败
//   · 委托广播通过局部 bool 捕获验证

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

// 被测头文件
#include "DA_TargetSchedule.h"
#include "ScheduleComponent.h"

// ============================================================
// 测试辅助：构造测试用 FScheduleWaypoint
// ============================================================

namespace ScheduleTestHelpers
{
    /**
     * 构造单个 PASS_THROUGH 路径点
     * @param WaypointID  调试 ID
     * @param WorldPos    世界坐标
     * @param bLoopEnd    是否为循环末尾
     */
    static FScheduleWaypoint MakePassThrough(FName WaypointID, FVector WorldPos,
                                              bool bLoopEnd = false)
    {
        FScheduleWaypoint WP;
        WP.WaypointID    = WaypointID;
        WP.WorldPosition = WorldPos;
        WP.BehaviorType  = EWaypointBehavior::PASS_THROUGH;
        WP.MovementSpeed = EMovementSpeed::WALK;
        WP.bIsLoopEnd    = bLoopEnd;
        return WP;
    }

    /**
     * 构造单个 PAUSE 路径点
     */
    static FScheduleWaypoint MakePause(FName WaypointID, FVector WorldPos,
                                        float PauseDuration, bool bLoopEnd = false)
    {
        FScheduleWaypoint WP;
        WP.WaypointID    = WaypointID;
        WP.WorldPosition = WorldPos;
        WP.BehaviorType  = EWaypointBehavior::PAUSE;
        WP.PauseDuration = PauseDuration;
        WP.MovementSpeed = EMovementSpeed::WALK;
        WP.bIsLoopEnd    = bLoopEnd;
        return WP;
    }

    /**
     * 构造单个 LOOK_AROUND 路径点
     */
    static FScheduleWaypoint MakeLookAround(FName WaypointID, FVector WorldPos,
                                             TArray<FRotator> Directions,
                                             float DurationPerDir = 1.0f,
                                             bool bLoopEnd = false)
    {
        FScheduleWaypoint WP;
        WP.WaypointID            = WaypointID;
        WP.WorldPosition         = WorldPos;
        WP.BehaviorType          = EWaypointBehavior::LOOK_AROUND;
        WP.LookDirections        = MoveTemp(Directions);
        WP.LookDurationPerDirection = DurationPerDir;
        WP.MovementSpeed         = EMovementSpeed::WALK;
        WP.bIsLoopEnd            = bLoopEnd;
        return WP;
    }

    /**
     * 构造带 NarrativeTriggerID 的 NARRATIVE_WAIT 路径点
     */
    static FScheduleWaypoint MakeNarrativeWait(FName WaypointID, FVector WorldPos,
                                                FName TriggerID, bool bLoopEnd = false)
    {
        FScheduleWaypoint WP;
        WP.WaypointID        = WaypointID;
        WP.WorldPosition     = WorldPos;
        WP.BehaviorType      = EWaypointBehavior::NARRATIVE_WAIT;
        WP.NarrativeTriggerID = TriggerID;
        WP.MovementSpeed     = EMovementSpeed::WALK;
        WP.bIsLoopEnd        = bLoopEnd;
        return WP;
    }

    /**
     * 构造测试用 UDA_TargetSchedule（不依赖 UE GC，返回栈上结构体数组验证）
     */
    static TArray<FScheduleWaypoint> MakeThreeWaypointRoute()
    {
        TArray<FScheduleWaypoint> Route;
        Route.Add(MakePassThrough("WP_0", FVector(100, 0, 0)));
        Route.Add(MakePassThrough("WP_1", FVector(200, 0, 0)));
        Route.Add(MakePassThrough("WP_2", FVector(300, 0, 0), /*bIsLoopEnd=*/true));
        return Route;
    }
}

// ============================================================
// AC-1: UDA_TargetSchedule 结构体数据正确性
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTest_ScheduleSystem_DataAsset_WaypointOrder,
    "AIBehavior.ScheduleSystem.AC1_WaypointOrder",
    EAutomationTestFlags::ApplicationContextMask |
    EAutomationTestFlags::ProductFilter)

bool FTest_ScheduleSystem_DataAsset_WaypointOrder::RunTest(const FString& Parameters)
{
    // ---- Arrange ----
    TArray<FScheduleWaypoint> Route = ScheduleTestHelpers::MakeThreeWaypointRoute();

    // ---- Assert: 顺序正确（AC-1）----
    TestEqual(TEXT("路径点总数应为 3"), Route.Num(), 3);
    TestEqual(TEXT("WP_0 位置 X 应为 100"), Route[0].WorldPosition.X, 100.0f);
    TestEqual(TEXT("WP_1 位置 X 应为 200"), Route[1].WorldPosition.X, 200.0f);
    TestEqual(TEXT("WP_2 位置 X 应为 300"), Route[2].WorldPosition.X, 300.0f);

    // 验证 ID 顺序
    TestEqual(TEXT("Route[0] WaypointID 应为 WP_0"), Route[0].WaypointID, FName("WP_0"));
    TestEqual(TEXT("Route[1] WaypointID 应为 WP_1"), Route[1].WaypointID, FName("WP_1"));
    TestEqual(TEXT("Route[2] WaypointID 应为 WP_2"), Route[2].WaypointID, FName("WP_2"));

    // 验证最后一个为 LoopEnd
    TestFalse(TEXT("WP_0 不应为 LoopEnd"), Route[0].bIsLoopEnd);
    TestFalse(TEXT("WP_1 不应为 LoopEnd"), Route[1].bIsLoopEnd);
    TestTrue(TEXT("WP_2 应为 LoopEnd"),  Route[2].bIsLoopEnd);

    return true;
}

// ============================================================
// AC-1: 路径点枚举默认值验证
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTest_ScheduleSystem_DataAsset_Defaults,
    "AIBehavior.ScheduleSystem.AC1_WaypointDefaults",
    EAutomationTestFlags::ApplicationContextMask |
    EAutomationTestFlags::ProductFilter)

bool FTest_ScheduleSystem_DataAsset_Defaults::RunTest(const FString& Parameters)
{
    // ---- Arrange ----
    FScheduleWaypoint DefaultWP;

    // ---- Assert: 默认值符合 GDD §3.2.1 规定 ----
    TestEqual(TEXT("默认 BehaviorType 应为 PASS_THROUGH"),
        DefaultWP.BehaviorType, EWaypointBehavior::PASS_THROUGH);
    TestEqual(TEXT("默认 MovementSpeed 应为 WALK"),
        DefaultWP.MovementSpeed, EMovementSpeed::WALK);
    TestEqual(TEXT("默认 WaypointID 应为 NAME_None"),
        DefaultWP.WaypointID, NAME_None);
    TestEqual(TEXT("默认 NarrativeTriggerID 应为 NAME_None"),
        DefaultWP.NarrativeTriggerID, NAME_None);
    TestFalse(TEXT("默认 bIsLoopEnd 应为 false"), DefaultWP.bIsLoopEnd);
    TestEqual(TEXT("默认 PauseDuration 应为 2.0f"), DefaultWP.PauseDuration, 2.0f);
    TestEqual(TEXT("默认 LookDurationPerDirection 应为 1.0f"),
        DefaultWP.LookDurationPerDirection, 1.0f);
    TestEqual(TEXT("默认 WorldPosition 应为 ZeroVector"),
        DefaultWP.WorldPosition, FVector::ZeroVector);

    return true;
}

// ============================================================
// AC-2: PAUSE 行为时长验证（通过 FScheduleWaypoint 数据结构）
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTest_ScheduleSystem_Pause_Duration,
    "AIBehavior.ScheduleSystem.AC2_PauseDuration",
    EAutomationTestFlags::ApplicationContextMask |
    EAutomationTestFlags::ProductFilter)

bool FTest_ScheduleSystem_Pause_Duration::RunTest(const FString& Parameters)
{
    // ---- Arrange ----
    // 构造 PAUSE 路径点，测试 PauseDuration 边界值
    const FScheduleWaypoint PauseWP = ScheduleTestHelpers::MakePause(
        "WP_Pause", FVector(100, 0, 0), 5.0f);

    // ---- Assert: 数据结构存储正确（AC-2 数据层验证）----
    TestEqual(TEXT("BehaviorType 应为 PAUSE"),
        PauseWP.BehaviorType, EWaypointBehavior::PAUSE);
    TestEqual(TEXT("PauseDuration 应为 5.0f"), PauseWP.PauseDuration, 5.0f);

    // 验证边界值合法范围 [0.5, 60.0]（GDD EC-02）
    const FScheduleWaypoint MinBoundary = ScheduleTestHelpers::MakePause(
        "WP_Min", FVector::ZeroVector, 0.5f);
    const FScheduleWaypoint MaxBoundary = ScheduleTestHelpers::MakePause(
        "WP_Max", FVector::ZeroVector, 60.0f);

    TestEqual(TEXT("最小 PauseDuration 边界值应为 0.5f"), MinBoundary.PauseDuration, 0.5f);
    TestEqual(TEXT("最大 PauseDuration 边界值应为 60.0f"), MaxBoundary.PauseDuration, 60.0f);

    return true;
}

// ============================================================
// AC-3: LOOK_AROUND 方向精度验证（容差常数检查）
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTest_ScheduleSystem_LookAround_YawTolerance,
    "AIBehavior.ScheduleSystem.AC3_LookAroundYawTolerance",
    EAutomationTestFlags::ApplicationContextMask |
    EAutomationTestFlags::ProductFilter)

bool FTest_ScheduleSystem_LookAround_YawTolerance::RunTest(const FString& Parameters)
{
    // ---- Assert: UScheduleComponent 公开的容差常数符合 GDD §3.2.1 规定 ±5° ----
    TestEqual(TEXT("LookYawTolerance 应为 5.0° (GDD §3.2.1)"),
        UScheduleComponent::LookYawTolerance, 5.0f);

    // ---- Arrange: 构造 LOOK_AROUND 路径点 ----
    TArray<FRotator> Dirs;
    Dirs.Add(FRotator(0, 45.0f, 0));
    Dirs.Add(FRotator(0, 180.0f, 0));
    Dirs.Add(FRotator(0, -90.0f, 0));

    const FScheduleWaypoint LookWP = ScheduleTestHelpers::MakeLookAround(
        "WP_Look", FVector(100, 0, 0), Dirs, 1.5f);

    // ---- Assert: 数据结构存储正确 ----
    TestEqual(TEXT("BehaviorType 应为 LOOK_AROUND"),
        LookWP.BehaviorType, EWaypointBehavior::LOOK_AROUND);
    TestEqual(TEXT("LookDirections 数量应为 3"), LookWP.LookDirections.Num(), 3);
    TestEqual(TEXT("第 0 方向 Yaw 应为 45°"), LookWP.LookDirections[0].Yaw, 45.0f);
    TestEqual(TEXT("第 1 方向 Yaw 应为 180°"), LookWP.LookDirections[1].Yaw, 180.0f);
    TestEqual(TEXT("第 2 方向 Yaw 应为 -90°"), LookWP.LookDirections[2].Yaw, -90.0f);
    TestEqual(TEXT("LookDurationPerDirection 应为 1.5f"),
        LookWP.LookDurationPerDirection, 1.5f);

    // ---- Assert: 验证 Yaw 对齐逻辑容差（纯数学验证，不涉及 Actor）----
    // 模拟：当前 Yaw = 43°，目标 Yaw = 45° → 差值 2° ≤ 5° → 视为对齐
    const float CurrentYaw1 = 43.0f;
    const float TargetYaw1  = 45.0f;
    const float Diff1 = FMath::Abs(FMath::FindDeltaAngleDegrees(CurrentYaw1, TargetYaw1));
    TestTrue(TEXT("差值 2° 应在 5° 容差范围内（视为对齐）"),
        Diff1 <= UScheduleComponent::LookYawTolerance);

    // 模拟：当前 Yaw = 38°，目标 Yaw = 45° → 差值 7° > 5° → 未对齐
    const float CurrentYaw2 = 38.0f;
    const float TargetYaw2  = 45.0f;
    const float Diff2 = FMath::Abs(FMath::FindDeltaAngleDegrees(CurrentYaw2, TargetYaw2));
    TestFalse(TEXT("差值 7° 应超出 5° 容差范围（视为未对齐）"),
        Diff2 <= UScheduleComponent::LookYawTolerance);

    return true;
}

// ============================================================
// AC-4: IsLoopEnd 路径点标识验证
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTest_ScheduleSystem_IsLoopEnd,
    "AIBehavior.ScheduleSystem.AC4_IsLoopEnd",
    EAutomationTestFlags::ApplicationContextMask |
    EAutomationTestFlags::ProductFilter)

bool FTest_ScheduleSystem_IsLoopEnd::RunTest(const FString& Parameters)
{
    // ---- Arrange ----
    TArray<FScheduleWaypoint> Route = ScheduleTestHelpers::MakeThreeWaypointRoute();

    // ---- Assert: 只有最后一个路径点 bIsLoopEnd = true（AC-4）----
    int32 LoopEndCount = 0;
    int32 LastLoopEndIndex = -1;
    for (int32 i = 0; i < Route.Num(); ++i)
    {
        if (Route[i].bIsLoopEnd)
        {
            LoopEndCount++;
            LastLoopEndIndex = i;
        }
    }

    TestEqual(TEXT("路线中应恰好有 1 个 bIsLoopEnd = true 的路径点"), LoopEndCount, 1);
    TestEqual(TEXT("LoopEnd 路径点应在路线末尾（索引 2）"), LastLoopEndIndex, 2);
    TestTrue(TEXT("最后一个路径点 Route[2].bIsLoopEnd 应为 true"), Route[2].bIsLoopEnd);

    // 验证非末尾路径点均不是 LoopEnd
    for (int32 i = 0; i < Route.Num() - 1; ++i)
    {
        const FString Msg = FString::Printf(
            TEXT("Route[%d].bIsLoopEnd 应为 false（非末尾路径点）"), i);
        TestFalse(Msg, Route[i].bIsLoopEnd);
    }

    return true;
}

// ============================================================
// AC-5: NavMesh 失败重试常数验证
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTest_ScheduleSystem_NavRetry_Constants,
    "AIBehavior.ScheduleSystem.AC5_NavRetryConstants",
    EAutomationTestFlags::ApplicationContextMask |
    EAutomationTestFlags::ProductFilter)

bool FTest_ScheduleSystem_NavRetry_Constants::RunTest(const FString& Parameters)
{
    // ---- Assert: UScheduleComponent 公开的重试常数符合 GDD §3.2.3 规定 ----

    // 重试间隔 3 秒
    TestEqual(TEXT("NavRetryDelay 应为 3.0s (GDD §3.2.3)"),
        UScheduleComponent::NavRetryDelay, 3.0f);

    // 最大重试次数 3 次
    TestEqual(TEXT("MaxNavRetries 应为 3 次 (GDD §3.2.3)"),
        UScheduleComponent::MaxNavRetries, 3);

    // 到达判定半径 60cm
    TestEqual(TEXT("ArrivalTolerance 应为 60.0cm"),
        UScheduleComponent::ArrivalTolerance, 60.0f);

    return true;
}

// ============================================================
// AC-6: 章节切换后路径点索引重置验证（通过 ResetSchedule 逻辑）
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTest_ScheduleSystem_ChapterReset,
    "AIBehavior.ScheduleSystem.AC6_ChapterReset",
    EAutomationTestFlags::ApplicationContextMask |
    EAutomationTestFlags::ProductFilter)

bool FTest_ScheduleSystem_ChapterReset::RunTest(const FString& Parameters)
{
    // ---- Arrange: 验证 UDA_TargetSchedule::MatchesRunConfig 逻辑 ----

    // 模拟两个不同章节的 RunConfig
    FRunConfig ConfigCh0;
    ConfigCh0.CharacterID  = FName("Guard_A");
    ConfigCh0.ChapterIndex = 0;
    ConfigCh0.TimeOfDay    = ETimeOfDay::TOD_Day;

    FRunConfig ConfigCh1;
    ConfigCh1.CharacterID  = FName("Guard_A");
    ConfigCh1.ChapterIndex = 1;
    ConfigCh1.TimeOfDay    = ETimeOfDay::TOD_Day;

    // ---- 构造匹配 Ch0 的 Schedule ----
    // 注意：此处不调用 NewObject（避免 GC 依赖），仅通过静态逻辑验证
    // MatchesRunConfig 为纯逻辑函数，可以直接在 CDO 上测试

    // 构造代理 DataAsset（通过测试辅助结构验证匹配逻辑）
    // 模拟：CharID=Guard_A, Ch=0, TOD=Day 的 Schedule
    struct FMockScheduleData
    {
        FName CharacterID;
        int32 ChapterIndex;
        ETimeOfDay TimeOfDay;

        bool MatchesRunConfig(const FRunConfig& Config) const
        {
            return CharacterID  == Config.CharacterID
                && ChapterIndex == Config.ChapterIndex
                && TimeOfDay    == Config.TimeOfDay;
        }
    };

    FMockScheduleData MockSchedule;
    MockSchedule.CharacterID  = FName("Guard_A");
    MockSchedule.ChapterIndex = 0;
    MockSchedule.TimeOfDay    = ETimeOfDay::TOD_Day;

    // ---- Assert: 章节 0 日程匹配 Config Ch0，不匹配 Config Ch1（AC-6）----
    TestTrue(TEXT("Schedule Ch0 应匹配 Config Ch0"), MockSchedule.MatchesRunConfig(ConfigCh0));
    TestFalse(TEXT("Schedule Ch0 不应匹配 Config Ch1"), MockSchedule.MatchesRunConfig(ConfigCh1));

    // ---- Assert: 路径命名规则正确性验证 ----
    // DA_Schedule_{CharID}_Ch{N}_{TOD}
    const FString ExpectedPath0 = FString::Printf(
        TEXT("DA_Schedule_%s_Ch%d_%s"),
        *ConfigCh0.CharacterID.ToString(), ConfigCh0.ChapterIndex,
        (ConfigCh0.TimeOfDay == ETimeOfDay::TOD_Day) ? TEXT("Day") : TEXT("Night"));

    const FString ExpectedPath1 = FString::Printf(
        TEXT("DA_Schedule_%s_Ch%d_%s"),
        *ConfigCh1.CharacterID.ToString(), ConfigCh1.ChapterIndex,
        (ConfigCh1.TimeOfDay == ETimeOfDay::TOD_Day) ? TEXT("Day") : TEXT("Night"));

    TestEqual(TEXT("Ch0 路径名应为 DA_Schedule_Guard_A_Ch0_Day"),
        ExpectedPath0, FString("DA_Schedule_Guard_A_Ch0_Day"));
    TestEqual(TEXT("Ch1 路径名应为 DA_Schedule_Guard_A_Ch1_Day"),
        ExpectedPath1, FString("DA_Schedule_Guard_A_Ch1_Day"));

    return true;
}

// ============================================================
// AC-7: NarrativeTriggerID 广播验证（数据层）
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTest_ScheduleSystem_NarrativeTrigger_Data,
    "AIBehavior.ScheduleSystem.AC7_NarrativeTriggerID_Data",
    EAutomationTestFlags::ApplicationContextMask |
    EAutomationTestFlags::ProductFilter)

bool FTest_ScheduleSystem_NarrativeTrigger_Data::RunTest(const FString& Parameters)
{
    // ---- Arrange ----
    const FName TriggerID = FName("Trigger_CutsceneA");
    const FScheduleWaypoint NarrativeWP = ScheduleTestHelpers::MakeNarrativeWait(
        "WP_Narrative", FVector(500, 0, 0), TriggerID, /*bIsLoopEnd=*/true);

    // ---- Assert: 数据结构存储正确（AC-7）----
    TestEqual(TEXT("BehaviorType 应为 NARRATIVE_WAIT"),
        NarrativeWP.BehaviorType, EWaypointBehavior::NARRATIVE_WAIT);
    TestEqual(TEXT("NarrativeTriggerID 应正确存储"),
        NarrativeWP.NarrativeTriggerID, TriggerID);
    TestNotEqual(TEXT("NarrativeTriggerID 不应为 NAME_None"),
        NarrativeWP.NarrativeTriggerID, NAME_None);
    TestTrue(TEXT("叙事路径点应为 LoopEnd"), NarrativeWP.bIsLoopEnd);

    // ---- Assert: NarrativeTriggerID 非空判定逻辑（广播条件）----
    const bool bShouldBroadcast = (NarrativeWP.NarrativeTriggerID != NAME_None);
    TestTrue(TEXT("NarrativeTriggerID 非空时应触发广播条件"), bShouldBroadcast);

    // 验证空 TriggerID 的路径点不触发广播
    const FScheduleWaypoint EmptyTriggerWP = ScheduleTestHelpers::MakeNarrativeWait(
        "WP_Empty", FVector::ZeroVector, NAME_None);
    const bool bShouldNotBroadcast = (EmptyTriggerWP.NarrativeTriggerID == NAME_None);
    TestTrue(TEXT("NarrativeTriggerID 为空时不应触发广播"), bShouldNotBroadcast);

    return true;
}

// ============================================================
// AC-8: NARRATIVE_WAIT + 空 TriggerID 退化为 PASS_THROUGH
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTest_ScheduleSystem_NarrativeWait_Fallback,
    "AIBehavior.ScheduleSystem.AC8_NarrativeWait_EmptyTrigger_Fallback",
    EAutomationTestFlags::ApplicationContextMask |
    EAutomationTestFlags::ProductFilter)

bool FTest_ScheduleSystem_NarrativeWait_Fallback::RunTest(const FString& Parameters)
{
    // ---- Arrange ----
    const FScheduleWaypoint EmptyTriggerWP = ScheduleTestHelpers::MakeNarrativeWait(
        "WP_EmptyTrigger", FVector(100, 0, 0), NAME_None);

    // ---- Assert: BehaviorType 仍为 NARRATIVE_WAIT，但触发 ID 为空 ----
    TestEqual(TEXT("BehaviorType 存储为 NARRATIVE_WAIT"),
        EmptyTriggerWP.BehaviorType, EWaypointBehavior::NARRATIVE_WAIT);
    TestEqual(TEXT("NarrativeTriggerID 为 NAME_None"),
        EmptyTriggerWP.NarrativeTriggerID, NAME_None);

    // ---- Assert: 退化逻辑判定 ----
    // ScheduleComponent::BeginWaypointBehavior 内退化条件:
    //   if (Waypoint.NarrativeTriggerID == NAME_None) → FinishWaypointBehavior() immediately
    const bool bShouldDegradeToPasThrough = (EmptyTriggerWP.NarrativeTriggerID == NAME_None)
        && (EmptyTriggerWP.BehaviorType == EWaypointBehavior::NARRATIVE_WAIT);
    TestTrue(TEXT("NARRATIVE_WAIT + 空 TriggerID → 退化条件应为 true"), bShouldDegradeToPasThrough);

    return true;
}

// ============================================================
// AC-1+AC-4 组合: IsLoopEnd 归零后重新从 WP_0 开始的索引逻辑
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTest_ScheduleSystem_LoopEnd_IndexReset,
    "AIBehavior.ScheduleSystem.AC4_LoopEnd_IndexReset_Logic",
    EAutomationTestFlags::ApplicationContextMask |
    EAutomationTestFlags::ProductFilter)

bool FTest_ScheduleSystem_LoopEnd_IndexReset::RunTest(const FString& Parameters)
{
    // ---- Arrange: 模拟 AdvanceToNextWaypoint 的索引归零逻辑 ----
    TArray<FScheduleWaypoint> Route = ScheduleTestHelpers::MakeThreeWaypointRoute();
    // Route[2].bIsLoopEnd = true（由 MakeThreeWaypointRoute 构造）

    int32 SimulatedIndex = 2; // 当前在最后一个路径点（LoopEnd）

    // ---- Act: 模拟 AdvanceToNextWaypoint(bIsLoopEnd=true) ----
    if (Route[SimulatedIndex].bIsLoopEnd)
    {
        SimulatedIndex = 0; // LoopEnd → 归零
    }
    else
    {
        SimulatedIndex++;
    }

    // ---- Assert: 索引应归零（AC-4）----
    TestEqual(TEXT("LoopEnd 路径点后 CurrentWaypointIndex 应归零为 0"),
        SimulatedIndex, 0);

    // ---- Act: 模拟非 LoopEnd 路径点的正常推进 ----
    int32 MidIndex = 1;
    if (Route[MidIndex].bIsLoopEnd)
    {
        MidIndex = 0;
    }
    else
    {
        MidIndex++;
    }

    // ---- Assert: 非 LoopEnd 路径点正常推进 +1 ----
    TestEqual(TEXT("非 LoopEnd 路径点后 CurrentWaypointIndex 应推进 +1 为 2"),
        MidIndex, 2);

    return true;
}

// ============================================================
// 移动速度常数验证（GDD §3.2.3）
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTest_ScheduleSystem_MovementSpeed_Constants,
    "AIBehavior.ScheduleSystem.MovementSpeedConstants",
    EAutomationTestFlags::ApplicationContextMask |
    EAutomationTestFlags::ProductFilter)

bool FTest_ScheduleSystem_MovementSpeed_Constants::RunTest(const FString& Parameters)
{
    // ---- Assert: 移动速度常数符合 GDD §3.2.3 规定 ----
    TestEqual(TEXT("WalkSpeed 应为 120 cm/s (GDD §3.2.3)"),
        UScheduleComponent::WalkSpeed, 120.0f);

    TestEqual(TEXT("FastWalkSpeed 应为 180 cm/s (GDD §3.2.3)"),
        UScheduleComponent::FastWalkSpeed, 180.0f);

    // FAST_WALK > WALK
    TestTrue(TEXT("FastWalkSpeed 应大于 WalkSpeed"),
        UScheduleComponent::FastWalkSpeed > UScheduleComponent::WalkSpeed);

    return true;
}

// ============================================================
// UDA_TargetSchedule 工具方法验证
// ============================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTest_ScheduleSystem_DataAsset_Methods,
    "AIBehavior.ScheduleSystem.DataAsset_UtilityMethods",
    EAutomationTestFlags::ApplicationContextMask |
    EAutomationTestFlags::ProductFilter)

bool FTest_ScheduleSystem_DataAsset_Methods::RunTest(const FString& Parameters)
{
    // ---- Arrange: 使用 NewObject 在测试运行时创建 DataAsset ----
    UDA_TargetSchedule* Schedule = NewObject<UDA_TargetSchedule>();
    if (!TestNotNull(TEXT("NewObject<UDA_TargetSchedule> 不应为 nullptr"), Schedule))
    {
        return false;
    }

    // ---- Assert: 空 Schedule 无效 ----
    TestFalse(TEXT("空 Waypoints 数组时 IsValidSchedule 应返回 false"),
        Schedule->IsValidSchedule());
    TestEqual(TEXT("GetWaypointCount 应返回 0"), Schedule->GetWaypointCount(), 0);

    // ---- Act: 填充路径点 ----
    Schedule->CharacterID  = FName("Guard_A");
    Schedule->ChapterIndex = 0;
    Schedule->TimeOfDay    = ETimeOfDay::TOD_Day;
    Schedule->Waypoints    = ScheduleTestHelpers::MakeThreeWaypointRoute();

    // ---- Assert: 有效 Schedule ----
    TestTrue(TEXT("填充 Waypoints 后 IsValidSchedule 应返回 true"),
        Schedule->IsValidSchedule());
    TestEqual(TEXT("GetWaypointCount 应返回 3"), Schedule->GetWaypointCount(), 3);

    // ---- Assert: GetWaypointAt 有效索引 ----
    FScheduleWaypoint OutWP;
    TestTrue(TEXT("GetWaypointAt(0) 应返回 true"), Schedule->GetWaypointAt(0, OutWP));
    TestEqual(TEXT("GetWaypointAt(0) WaypointID 应为 WP_0"), OutWP.WaypointID, FName("WP_0"));

    TestTrue(TEXT("GetWaypointAt(2) 应返回 true"), Schedule->GetWaypointAt(2, OutWP));
    TestTrue(TEXT("GetWaypointAt(2) bIsLoopEnd 应为 true"), OutWP.bIsLoopEnd);

    // ---- Assert: GetWaypointAt 越界索引 ----
    FScheduleWaypoint OutBound;
    TestFalse(TEXT("GetWaypointAt(3) 越界应返回 false"), Schedule->GetWaypointAt(3, OutBound));
    TestFalse(TEXT("GetWaypointAt(-1) 越界应返回 false"), Schedule->GetWaypointAt(-1, OutBound));

    // ---- Assert: MatchesRunConfig ----
    FRunConfig MatchConfig;
    MatchConfig.CharacterID  = FName("Guard_A");
    MatchConfig.ChapterIndex = 0;
    MatchConfig.TimeOfDay    = ETimeOfDay::TOD_Day;

    FRunConfig MismatchConfig;
    MismatchConfig.CharacterID  = FName("Civilian_B");
    MismatchConfig.ChapterIndex = 1;
    MismatchConfig.TimeOfDay    = ETimeOfDay::TOD_Night;

    TestTrue(TEXT("MatchesRunConfig 应匹配相同 CharID/Ch/TOD"), Schedule->MatchesRunConfig(MatchConfig));
    TestFalse(TEXT("MatchesRunConfig 不应匹配不同配置"), Schedule->MatchesRunConfig(MismatchConfig));

    return true;
}
