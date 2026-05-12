using UnrealBuildTool;
using System.IO;

public class ObserverCore : ModuleRules
{
    public ObserverCore(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine"
        });

        // 公开子目录，使依赖模块可以直接 #include "ObserverStructs.h" 而非 "Types/ObserverStructs.h"
        PublicIncludePaths.AddRange(new string[]
        {
            Path.Combine(ModuleDirectory, "Public", "Types"),
            Path.Combine(ModuleDirectory, "Public", "Interfaces"),
        });

        // 禁止添加任何游戏模块依赖 [ADR-004, G-14]
        // ObserverCore 是所有游戏模块的唯一共享类型源
    }
}
