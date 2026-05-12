// Copyright (c) Claude Code Game Studios. All Rights Reserved.
// Story: S-005 — UObserverGameInstance 和 PostInitSystems()
// File:  ObserverCore/Public/Interfaces/ISaveDataProvider.h
//
// 存档数据提供者接口 [AC-6]
// 各子系统实现此接口，向 S11 SaveSystem 提供/恢复存档数据

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "ISaveDataProvider.generated.h"

// UInterface 声明（UE4 反射所需的空壳类）
UINTERFACE(MinimalAPI, Blueprintable)
class USaveDataProvider : public UInterface
{
    GENERATED_BODY()
};

/**
 * ISaveDataProvider
 *
 * 存档数据提供者接口 [AC-6]
 *
 * 设计意图:
 *   S11 SaveSystem 在执行存档时，遍历所有实现此接口的子系统，
 *   调用 GetSaveData() 收集各系统需要持久化的数据；
 *   在恢复存档时，调用 RestoreSaveData() 将数据分发回各系统。
 *
 * 实现规范:
 *   - GetSaveData()       必须是幂等的（多次调用返回相同数据）
 *   - RestoreSaveData()   必须能处理空字符串（首次启动无存档的情况）
 *   - GetSaveProviderID() 返回值在运行期内必须唯一且稳定
 *
 * 实现示例（在子系统头文件中）:
 *   class URunLoopSubsystem : public UGameInstanceSubsystem,
 *                             public ISaveDataProvider
 *   {
 *       virtual FString GetSaveData() const override;
 *       virtual void    RestoreSaveData(const FString& SaveData) override;
 *       virtual FName   GetSaveProviderID() const override
 *                       { return FName(TEXT("RunLoopSubsystem")); }
 *   };
 *
 * 子系统注册表（S11 在 E-002 实现时维护）:
 *   S05 RunLoopSubsystem      — GetSaveProviderID: "RunLoopSubsystem"
 *   S03 NarrativeSubsystem    — GetSaveProviderID: "NarrativeSubsystem"
 *   S10 ScoringRatingSubsystem — GetSaveProviderID: "ScoringRatingSubsystem"
 *   S01 StealthTrackingSubsystem — GetSaveProviderID: "StealthTrackingSubsystem"
 */
class OBSERVERCORE_API ISaveDataProvider
{
    GENERATED_BODY()

public:
    /**
     * GetSaveData
     *
     * 返回此系统当前需要持久化的状态数据（JSON 序列化字符串）。
     * S11 在触发存档时调用此方法收集数据。
     *
     * 实现要求:
     *   - 幂等：多次调用返回相同内容（不产生副作用）
     *   - 不应返回临时中间状态（仅在系统处于稳定状态时才产生正确输出）
     *   - 空字符串表示此系统本次无需持久化
     *
     * @return 序列化后的状态字符串（通常为 JSON），空字符串表示无数据
     */
    virtual FString GetSaveData() const = 0;

    /**
     * RestoreSaveData
     *
     * 从存档字符串恢复此系统的状态。
     * S11 在加载存档后按 GetSaveProviderID() 将数据路由到对应系统。
     *
     * 实现要求:
     *   - 必须能处理空字符串（首次启动或该系统无历史存档时）
     *   - 必须能处理过期的存档版本（向前兼容）
     *   - 恢复失败时记录 Warning，不得 crash，应回退到默认状态
     *
     * @param SaveData  S11 存储的序列化数据；首次启动时为空字符串
     */
    virtual void RestoreSaveData(const FString& SaveData) = 0;

    /**
     * GetSaveProviderID
     *
     * 返回此 Provider 的唯一标识符。
     * S11 以此 ID 为 Key 在存档文件中路由数据。
     *
     * 实现要求:
     *   - 在整个运行生命周期内返回相同值（稳定性）
     *   - 在所有实现 ISaveDataProvider 的系统中全局唯一
     *   - 重构时若修改此值必须同时提供存档迁移逻辑（在 S11 中处理）
     *
     * @return 唯一稳定的系统标识符（如 FName(TEXT("RunLoopSubsystem"))）
     */
    virtual FName GetSaveProviderID() const = 0;
};
