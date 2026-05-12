// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-005 — UObserverGameInstance 和 PostInitSystems()
// File:  ObserverCore/Public/ObserverHelpers.h
//
// 全局辅助模板函数 — 安全获取 GameInstanceSubsystem
// [ADR-001] [G-01] [G-03] [N-01]

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

DECLARE_LOG_CATEGORY_EXTERN(LogObserverHelper, Log, All);

/**
 * GetObserverSubsystem<T>
 *
 * 安全获取 UGameInstanceSubsystem 的全局辅助函数。
 *
 * 用法:
 *   auto* RunLoop = GetObserverSubsystem<URunLoopSubsystem>(this);
 *   if (RunLoop)
 *   {
 *       RunLoop->DoSomething();
 *   }
 *
 * 安全保证:
 *   - WorldContextObject 为 nullptr 时返回 nullptr 并记录 Warning
 *   - GameInstance 为 nullptr 时返回 nullptr 并记录 Warning
 *   - Subsystem 不存在时返回 nullptr 并记录 Warning
 *   — 以上三种情况均不会崩溃（优雅降级）[AC-5]
 *
 * [ADR-001] 持久化系统唯一访问路径
 * [G-01]    禁止直接访问 GameInstance 成员
 * [G-03]    禁止跨系统直接引用（通过此函数解耦）
 * [N-01]    *** 禁止缓存返回值为成员变量 ***
 *           每次使用时调用此函数，UE4 Subsystem 生命周期由引擎管理，
 *           缓存裸指针在地图切换或会话重置后将成为悬空指针。
 *
 * @param WorldContextObject  任意实现 GetWorld() 的 UObject（Actor、Component、Widget 等）
 * @return 指向子系统实例的指针，失败时返回 nullptr
 */
template<typename T>
T* GetObserverSubsystem(const UObject* WorldContextObject)
{
    if (!IsValid(WorldContextObject))
    {
        UE_LOG(LogObserverHelper, Warning,
            TEXT("GetObserverSubsystem<%s>: WorldContextObject is null or pending kill"),
            *T::StaticClass()->GetName());
        return nullptr;
    }

    UGameInstance* GI = UGameplayStatics::GetGameInstance(WorldContextObject);
    if (!IsValid(GI))
    {
        UE_LOG(LogObserverHelper, Warning,
            TEXT("GetObserverSubsystem<%s>: GameInstance is null"),
            *T::StaticClass()->GetName());
        return nullptr;
    }

    T* Subsystem = GI->GetSubsystem<T>();
    if (!IsValid(Subsystem))
    {
        UE_LOG(LogObserverHelper, Warning,
            TEXT("GetObserverSubsystem<%s>: Subsystem not found — "
                 "ensure it is registered as a UGameInstanceSubsystem"),
            *T::StaticClass()->GetName());
        return nullptr;
    }

    return Subsystem;
}

/**
 * GetUrbanLevelManager
 *
 * 获取 S06 AUrbanLevelManager（关卡级 Actor 单例）[ADR-001, G-04]
 *
 * AUrbanLevelManager 是关卡级单例 Actor（非 Subsystem），
 * 通过 UGameplayStatics::GetActorOfClass 查找。
 *
 * [AC-5] Lobby 地图无 S06 时返回 nullptr，不崩溃。
 *        调用方必须检查返回值。
 *
 * [N-01] 同样禁止缓存返回值 — 地图切换时 Actor 将被销毁。
 *
 * 当前状态: E-004 实现 S06 模块后，将前向声明替换为实际 include，
 *           并将此函数实现移至 ObserverHelpers.cpp。
 *
 * @param WorldContextObject  任意可提供 World 上下文的 UObject
 * @return 指向关卡内 AUrbanLevelManager 实例的指针；无则返回 nullptr
 */
// 前向声明 — 实际类在 UrbanEnvironment 模块中 (E-004)
class AUrbanLevelManager;

// TODO [E-004]: 替换下方占位实现为真实逻辑：
//
//   #include "UrbanEnvironment/Public/UrbanLevelManager.h"
//
//   FORCEINLINE AUrbanLevelManager* GetUrbanLevelManager(const UObject* WorldContextObject)
//   {
//       if (!IsValid(WorldContextObject)) { return nullptr; }
//       UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject,
//                           EGetWorldErrorMode::LogAndReturnNull);
//       if (!World) { return nullptr; }
//       return Cast<AUrbanLevelManager>(
//                  UGameplayStatics::GetActorOfClass(World, AUrbanLevelManager::StaticClass()));
//   }

FORCEINLINE AUrbanLevelManager* GetUrbanLevelManager(const UObject* /*WorldContextObject*/)
{
    // E-004 实现后替换为实际逻辑
    return nullptr;
}
