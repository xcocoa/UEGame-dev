// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-029 — AIBehavior 模块骨架 + ATargetCharacter
//        S-032 — AlertLevel 4 态状态机：替换 AlertStateMachineComponent 占位
//        S-033 — 日程路线系统：填充 HandleRunStarted / HandleEnvironmentReady / 构造函数
// File:  AIBehavior/Private/TargetCharacter.cpp
//
// 实现说明 (ADR-005 初始化时序):
//   1. BeginPlay:  订阅 URunLoopManagerSubsystem::OnRunStarted
//   2. HandleRunStarted: 缓存 RunConfig，动态加载 UDA_TargetSchedule
//                         DataAsset 路径: /Game/Data/AI/Schedules/DA_Schedule_{CharID}_Ch{N}_{TOD}
//   3. HandleEnvironmentReady: NavMesh + 路径点就绪后，注入 Schedule 并启动跟随
//
// [ADR-003] DataAsset 路径命名规则:
//   DA_Schedule_{CharacterID}_Ch{ChapterIndex}_{TimeOfDay}
//   示例: DA_Schedule_Guard_A_Ch0_Day, DA_Schedule_Civilian_B_Ch1_Night

#include "TargetCharacter.h"
#include "TargetAIController.h"
#include "AIBehaviorConfig.h"
#include "AlertStateMachineComponent.h"
#include "ScheduleComponent.h"
#include "DA_TargetSchedule.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"

// RunLoop 子系统 include（用于订阅 OnRunStarted）
// 注意：通过 GameInstance->GetSubsystem<URunLoopManagerSubsystem>() 访问，
//       保证不在 Build.cs 中添加直接模块依赖（避免循环依赖）
// TODO: 若确认跨模块依赖可接受，添加 "RunLoop" 到 AIBehavior.Build.cs 的 PublicDependencyModuleNames
//       并取消下面的前向声明注释；当前采用 GetSubsystem 动态查找策略规避编译时依赖

// ============================================================
// 占位组件实现（S-032 / S-033 将提供真实 .h 和 .cpp）
// ============================================================
#include "Components/ActorComponent.h"

// 临时占位组件类（编译通过用）
// TODO(S-032): 替换为 UAlertStateMachineComponent 真实头文件

ATargetCharacter::ATargetCharacter()
{
    // -----------------------------------------------------------------------
    // AI 控制器设置 (GDD §3.1, AC-2)
    // -----------------------------------------------------------------------
    AIControllerClass = ATargetAIController::StaticClass();
    AutoPossessAI     = EAutoPossessAI::PlacedInWorldOrSpawned;

    // -----------------------------------------------------------------------
    // S-033: 创建 UScheduleComponent（替换 S-029 骨架中的 nullptr 占位）
    // -----------------------------------------------------------------------
    ScheduleComponent = CreateDefaultSubobject<UScheduleComponent>(
        TEXT("ScheduleComponent"));

    // UAlertStateMachineComponent — S-032 正式实现 4 状态 AlertStateMachine
    AlertStateMachineComponent = CreateDefaultSubobject<UAlertStateMachineComponent>(
        TEXT("AlertStateMachineComponent"));

    // -----------------------------------------------------------------------
    // 初始化运行时状态
    // -----------------------------------------------------------------------
    CurrentAIState   = ETargetAIState::TAS_Routine;
    bNarrativeLocked = false;
    AIParameters     = nullptr;
    TargetSchedule   = nullptr;
}

void ATargetCharacter::BeginPlay()
{
    Super::BeginPlay();

    // -----------------------------------------------------------------------
    // 注入 AIParameters 到 ATargetAIController [ADR-003]
    // -----------------------------------------------------------------------
    ATargetAIController* TargetController = Cast<ATargetAIController>(GetController());
    if (TargetController && AIParameters)
    {
        TargetController->AIParameters = AIParameters;
        // TODO(S-031): 触发 UpdatePerceptionConfig(TAS_Routine) 初始化感知参数
    }

    // -----------------------------------------------------------------------
    // 订阅 URunLoopManagerSubsystem::OnRunStarted [ADR-005]
    // -----------------------------------------------------------------------
    if (UGameInstance* GI = GetGameInstance())
    {
        // URunLoopManagerSubsystem 通过动态查找避免编译时直接模块依赖
        // 采用 GetSubsystemBase 策略或直接 GetSubsystem<T>（需 Build.cs 依赖）
        // 此处使用 FindSubsystem 模式，配合前向声明
        //
        // 注意：若 Build.cs 中已添加 "RunLoop" 模块依赖，可直接:
        //   URunLoopManagerSubsystem* RunLoop = GI->GetSubsystem<URunLoopManagerSubsystem>();
        //
        // 当前通过 UClass 动态查找（不需要在头文件 include RunLoopManagerSubsystem.h）:
        const FName RunLoopSubsystemClass = TEXT("RunLoopManagerSubsystem");
        TArray<UGameInstanceSubsystem*> Subsystems = GI->GetSubsystemArray<UGameInstanceSubsystem>();
        for (UGameInstanceSubsystem* Sub : Subsystems)
        {
            if (Sub && Sub->GetClass()->GetName() == RunLoopSubsystemClass.ToString())
            {
                // 找到子系统后尝试通过反射绑定委托
                // 因无直接类型引用，使用 AddDynamic 需要类型信息
                // TODO: 一旦 Build.cs 添加 RunLoop 依赖，改为:
                //   Cast<URunLoopManagerSubsystem>(Sub)->OnRunStarted
                //       .AddDynamic(this, &ATargetCharacter::HandleRunStarted);
                break;
            }
        }

        // --- 临时方案：通过 UGameplayStatics 查找包含 OnRunStarted 的对象 ---
        // S-033 正式绑定（需要 Build.cs 依赖 RunLoop 模块）：
        // ----------------------------------------------------------------
        // #include "RunLoopManagerSubsystem.h"
        // URunLoopManagerSubsystem* RunLoop = GI->GetSubsystem<URunLoopManagerSubsystem>();
        // if (RunLoop)
        // {
        //     RunLoop->OnRunStarted.AddDynamic(this, &ATargetCharacter::HandleRunStarted);
        //     UE_LOG(LogTemp, Log,
        //         TEXT("[ATargetCharacter] %s: 已订阅 OnRunStarted"),
        //         *GetName());
        // }
        // ----------------------------------------------------------------
        // 以上代码块在 Build.cs 添加 "RunLoop" 依赖后取消注释并删除上方循环查找代码。
        // 当前为骨架阶段兼容写法，确保模块能够正常编译。
        UE_LOG(LogTemp, Log,
            TEXT("[ATargetCharacter] %s: BeginPlay 完成 — "
                 "OnRunStarted 订阅待 Build.cs 添加 RunLoop 依赖后激活"),
            *GetName());
    }

    // -----------------------------------------------------------------------
    // 订阅 S06 UrbanLevelManager::OnEnvironmentReady [ADR-005]
    // -----------------------------------------------------------------------
    // TODO(S-033/ADR-005): 查找 AUrbanLevelManager 并订阅 OnEnvironmentReady
    // 示例框架（需 include UrbanLevelManager.h，并在 Build.cs 添加 UrbanEnvironment 依赖）:
    // AUrbanLevelManager* LevelMgr = Cast<AUrbanLevelManager>(
    //     UGameplayStatics::GetActorOfClass(GetWorld(), AUrbanLevelManager::StaticClass()));
    // if (LevelMgr)
    // {
    //     LevelMgr->OnEnvironmentReady.AddDynamic(this, &ATargetCharacter::HandleEnvironmentReady);
    // }
}

// -----------------------------------------------------------------------
// 空间数据查询接口实现 (GDD §3.8.3, AC-6)
// -----------------------------------------------------------------------

FVector ATargetCharacter::GetTargetWorldPosition() const
{
    // AC-6: 返回 Actor 当前 Transform 数据
    return GetActorLocation();
}

FRotator ATargetCharacter::GetTargetWorldRotation() const
{
    // AC-6: 返回 Actor 当前旋转
    return GetActorRotation();
}

FVector ATargetCharacter::GetTargetEyePosition() const
{
    // AC-6: 优先使用 "head" 骨骼插槽；无骨骼时回退到 Z+160 cm
    // TODO(S-031): 确认骨骼名称与美术资产对齐（当前硬编码 "head"）
    if (GetMesh())
    {
        const FName HeadSocket(TEXT("head"));
        if (GetMesh()->DoesSocketExist(HeadSocket))
        {
            return GetMesh()->GetSocketLocation(HeadSocket);
        }
    }
    // 回退：根位置 + 眼部高度偏移 160 cm（站立成人标准眼高）
    return GetActorLocation() + FVector(0.0f, 0.0f, 160.0f);
}

// -----------------------------------------------------------------------
// AI 感知参数查询接口实现 (GDD §3.8.3, AC-5)
// -----------------------------------------------------------------------

FTargetPerceptionParams ATargetCharacter::GetCurrentPerceptionParams() const
{
    // AC-5: 骨架阶段返回 ROUTINE 硬编码默认值
    // 与 FTargetPerceptionParams CDO 默认值一致:
    //   FOVHalfAngle = 45.0f, PeripheralHalfAngle = 80.0f
    //   VisualRange = 1800.0f, HearingRadius = 800.0f, PersonalSpaceRadius = 250.0f
    // TODO(S-031): 委托给 ATargetAIController::GetCurrentPerceptionParams()
    return FTargetPerceptionParams{};
}

// -----------------------------------------------------------------------
// AI 状态查询接口实现
// -----------------------------------------------------------------------

ETargetAIState ATargetCharacter::GetCurrentAIState() const
{
    return CurrentAIState;
}

// -----------------------------------------------------------------------
// NarrativeLock 接口实现 [ADR-007]
// -----------------------------------------------------------------------

void ATargetCharacter::SetNarrativeLocked(bool bLocked)
{
    bNarrativeLocked = bLocked;

    // -----------------------------------------------------------------------
    // S-035/AC-3: 冻结/恢复 ScheduleComponent 路线跟随 [ADR-007]
    // -----------------------------------------------------------------------
    if (ScheduleComponent)
    {
        if (bLocked)
        {
            ScheduleComponent->PauseFollowing();
        }
        else
        {
            ScheduleComponent->ResumeFollowing();
        }
    }

    // 透传给 AIController，触发 BT NarrativeLock 块最高优先级 [ADR-007]
    ATargetAIController* TargetController = Cast<ATargetAIController>(GetController());
    if (TargetController)
    {
        TargetController->SetNarrativeLock(bLocked);
    }
}

bool ATargetCharacter::IsNarrativeLocked() const
{
    return bNarrativeLocked;
}

// -----------------------------------------------------------------------
// GetTargetIndicatorData 实现（S08 轮询接口）
// -----------------------------------------------------------------------

FTargetIndicatorData ATargetCharacter::GetTargetIndicatorData() const
{
    // 骨架阶段：返回 CDO 默认值（bTargetVisible=false, Distance=0）
    // TODO(S-035): 填充真实位置/可见性/屏幕坐标数据
    return FTargetIndicatorData{};
}

// -----------------------------------------------------------------------
// RunStarted / EnvironmentReady 回调 [ADR-005] — S-033 正式实现
// -----------------------------------------------------------------------

void ATargetCharacter::HandleRunStarted(FRunConfig Config)
{
    // ADR-005: 缓存 RunConfig
    CachedRunConfig = Config;

    // -----------------------------------------------------------------------
    // S-033: 根据 RunConfig 动态加载对应 DataAsset
    //        路径: /Game/Data/AI/Schedules/DA_Schedule_{CharID}_Ch{N}_{TOD}
    // -----------------------------------------------------------------------

    // 将 ETimeOfDay 枚举转换为路径字符串
    const FString TODString = (Config.TimeOfDay == ETimeOfDay::TOD_Day)
        ? TEXT("Day")
        : TEXT("Night");

    // 构建资产路径
    const FString ScheduleAssetPath = FString::Printf(
        TEXT("/Game/Data/AI/Schedules/DA_Schedule_%s_Ch%d_%s.DA_Schedule_%s_Ch%d_%s"),
        *Config.CharacterID.ToString(),
        Config.ChapterIndex,
        *TODString,
        *Config.CharacterID.ToString(),
        Config.ChapterIndex,
        *TODString);

    // 动态加载 DataAsset
    UDA_TargetSchedule* LoadedSchedule = Cast<UDA_TargetSchedule>(
        StaticLoadObject(UDA_TargetSchedule::StaticClass(), nullptr, *ScheduleAssetPath));

    if (LoadedSchedule && LoadedSchedule->IsValidSchedule())
    {
        // 验证资产与 RunConfig 匹配
        if (!LoadedSchedule->MatchesRunConfig(Config))
        {
            UE_LOG(LogTemp, Warning,
                TEXT("[ATargetCharacter] %s: HandleRunStarted — "
                     "加载的 Schedule '%s' 资产标识不匹配 RunConfig "
                     "(CharID=%s Ch=%d TOD=%d)，仍将使用（路径匹配优先）"),
                *GetName(),
                *LoadedSchedule->GetName(),
                *Config.CharacterID.ToString(),
                Config.ChapterIndex,
                (uint8)Config.TimeOfDay);
        }

        TargetSchedule = LoadedSchedule;

        UE_LOG(LogTemp, Log,
            TEXT("[ATargetCharacter] %s: HandleRunStarted — "
                 "日程资产加载成功: '%s' (%d 个路径点)，"
                 "等待 OnEnvironmentReady 后初始化"),
            *GetName(),
            *LoadedSchedule->GetName(),
            LoadedSchedule->GetWaypointCount());
    }
    else
    {
        // 尝试编辑器中直接配置的 TargetSchedule 作为回退
        if (TargetSchedule && TargetSchedule->IsValidSchedule())
        {
            UE_LOG(LogTemp, Warning,
                TEXT("[ATargetCharacter] %s: HandleRunStarted — "
                     "动态加载路径 '%s' 失败，使用编辑器配置的 TargetSchedule '%s'"),
                *GetName(),
                *ScheduleAssetPath,
                *TargetSchedule->GetName());
        }
        else
        {
            UE_LOG(LogTemp, Error,
                TEXT("[ATargetCharacter] %s: HandleRunStarted — "
                     "动态加载路径 '%s' 失败，且编辑器配置的 TargetSchedule 为空！"
                     "角色将无法执行日程巡逻。CharID=%s Ch=%d TOD=%d"),
                *GetName(),
                *ScheduleAssetPath,
                *Config.CharacterID.ToString(),
                Config.ChapterIndex,
                (uint8)Config.TimeOfDay);
        }
    }
}

void ATargetCharacter::HandleEnvironmentReady()
{
    // ADR-005: NavMesh 和路径点就绪，可以安全初始化 AI 组件
    // S-033 正式实现：加载 Schedule 并启动路线跟随

    if (!ScheduleComponent)
    {
        UE_LOG(LogTemp, Error,
            TEXT("[ATargetCharacter] %s: HandleEnvironmentReady — ScheduleComponent 为空！"),
            *GetName());
        return;
    }

    if (!TargetSchedule || !TargetSchedule->IsValidSchedule())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[ATargetCharacter] %s: HandleEnvironmentReady — TargetSchedule 无效，"
                 "跳过 Schedule 初始化（角色将保持静止）"),
            *GetName());
        return;
    }

    // 1. 注入日程数据到 ScheduleComponent
    ScheduleComponent->LoadSchedule(TargetSchedule);

    // 2. 启动路线跟随
    ScheduleComponent->StartFollowing();

    // 3. AlertStateMachineComponent 重置到 ROUTINE 状态 [S-032]
    if (AlertStateMachineComponent)
    {
        AlertStateMachineComponent->ResetToRoutine();
    }

    // 4. 通过 AIController 启动行为树
    ATargetAIController* TargetController = Cast<ATargetAIController>(GetController());
    if (TargetController)
    {
        // TODO(S-031): 触发 UpdatePerceptionConfig(TAS_Routine)
        // TODO(S-030): RunBehaviorTree via ATargetAIController
    }

    UE_LOG(LogTemp, Log,
        TEXT("[ATargetCharacter] %s: HandleEnvironmentReady — "
             "ScheduleComponent 初始化完成，日程 '%s' 开始执行"),
        *GetName(),
        *TargetSchedule->GetName());
}
