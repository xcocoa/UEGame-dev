// UrbanEnvironment.Build.cs
// S-022: UrbanEnvironment 模块构建配置
// Story: S-022 | Epic: E-004 城市环境系统
// Control Manifest G-14: 必须依赖 ObserverCore + NavigationSystem
// Control Manifest G-16: 禁止依赖 AIBehavior 或 StealthSystem

using UnrealBuildTool;

public class UrbanEnvironment : ModuleRules
{
    public UrbanEnvironment(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        // AC-1: PublicDependencyModuleNames 包含 ObserverCore, NavigationSystem, Core, CoreUObject, Engine
        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "ObserverCore",      // G-14: Required — ETimeOfDay, ECoverType, FCoverPointData, FWaypointData 等共享类型
            "NavigationSystem",  // G-14: Required — UNavigationSystemV1, FNavLocation, ARecastNavMesh
            "AIModule",          // Required — UNavigationQueryFilter, AIController 引用（仅用于导航查询，非 AIBehavior）
        });

        PrivateDependencyModuleNames.AddRange(new string[]
        {
            // 私有依赖项（仅在 .cpp 中使用的模块）
            // TODO(S-023~S-028): 随功能模块扩展逐步添加
        });

        // G-16: 严禁添加 "AIBehavior" 或 "StealthSystem" 到任何依赖列表
        // 违反此规则将导致循环依赖并破坏模块边界

        PublicIncludePaths.AddRange(new string[]
        {
            // 头文件公开路径由 UBT 自动推断 (Public/ 目录)
        });

        PrivateIncludePaths.AddRange(new string[]
        {
            // 私有头文件路径由 UBT 自动推断 (Private/ 目录)
        });
    }
}
