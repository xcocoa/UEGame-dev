// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-029 — AIBehavior 模块骨架 + ATargetCharacter
// File:  AIBehavior/AIBehavior.Build.cs
//
// [ADR-004] AIBehavior 通过 ObserverCore 共享类型与其他模块通信，禁止直接引用其他游戏模块
// [ADR-002] 跨系统 Delegate 均在 ObserverDelegates.h 集中声明，AIBehavior 仅订阅/广播
// Control Manifest: AIBehavior 不得直接引用 StealthSystem 模块头文件

using UnrealBuildTool;

public class AIBehavior : ModuleRules
{
    public AIBehavior(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "ObserverCore",    // 共享类型: ETargetAIState, FTargetPerceptionParams, Delegates [ADR-004]
            "AIModule",        // AAIController, UBehaviorTreeComponent, UBlackboardComponent [GDD 3.1]
            "NavigationSystem",// UNavMeshBoundsVolume, NavMesh 查询 [ADR-005, S06 依赖]
            "GameplayTasks"    // UGameplayTasksComponent, BT Task 异步任务支持
        });

        PrivateDependencyModuleNames.AddRange(new string[]
        {
            // S-034: UCrowdManagerComponent 需要调用 AUrbanLevelManager::RegisterCrowdAgent
            //        和 GetInterestPointsInRadius — UrbanEnvironment 仅在 .cpp 中 include，
            //        故放 Private 依赖，不污染 AIBehavior 公共 API。
            //        [ADR-004 Exception]: AIBehavior → UrbanEnvironment 单向依赖，
            //        UrbanEnvironment Control Manifest G-16 禁止反向依赖，方向安全。
            "UrbanEnvironment"
        });

        // [ADR-004] 禁止添加其他游戏模块依赖（如 StealthSystem、NarrativeSystem 等）
        // AIBehavior 通过 ObserverCore Delegate 广播状态，不持有其他系统的直接引用
        // Control Manifest: 严禁 include StealthSystem 模块任何头文件
        // S-034 Exception: UrbanEnvironment 作为 Private 依赖添加（见上）
    }
}
