# S-006: 创建 SaveSystem 模块和 USaveSystemSubsystem 骨架

## Meta
- **Epic**: E-002 存档系统 (Save System)
- **Type**: Logic
- **Priority**: P0 (blocker)
- **Effort**: S
- **Status**: Ready

## GDD Requirements
- TR-S11-001: UObserverSaveGame extends USaveGame with CRC32 checksum validation
- TR-S11-002: 2 slots MVP: slot_manual_0, slot_auto
- 架构文档 Section 7: SaveSystem 模块结构（Build.cs 依赖 ObserverCore）

## ADR Guidance
- ADR-001: S11 实现为 UGameInstanceSubsystem (USaveSystemSubsystem)；跨关卡持久化
- ADR-004: SaveSystem.Build.cs 依赖 ObserverCore 获取共享类型
- ADR-005: S11 是 PostInit 序列第一步（Step 1），必须最先初始化

## Control Manifest Rules
- S11-01: S11 最先完成 PostInit（PostInit 序列第一步）
- S11-04: 实现为 UGameInstanceSubsystem，在游戏实例生命周期内持久
- F-01: S11 必须最先初始化，为 S05/S03/S10 提供存档数据
- G-01: 使用 GetGameInstance()->GetSubsystem<T>() 发现
- G-14: SaveSystem Build.cs 依赖 ObserverCore（唯一游戏模块依赖）

## Description
创建 SaveSystem 模块和 USaveSystemSubsystem 骨架实现：

### 1. 模块结构
- `Source/SaveSystem/SaveSystem.Build.cs` -- 依赖 Core, CoreUObject, Engine, ObserverCore
- `Source/SaveSystem/Public/SaveSystemSubsystem.h` -- USaveSystemSubsystem 类声明
- `Source/SaveSystem/Public/ObserverSaveGame.h` -- UObserverSaveGame 类声明（骨架）
- `Source/SaveSystem/Private/SaveSystemSubsystem.cpp` -- 实现骨架
- `Source/SaveSystem/Private/SaveMigrator.h/.cpp` -- 版本迁移器骨架

### 2. USaveSystemSubsystem 公开接口（骨架）
```cpp
void PostInit();                        // ADR-005 Step 1
void SaveToSlot(const FString& SlotID, FOnSaveComplete Callback);
void LoadFromSlot(const FString& SlotID, FOnLoadComplete Callback);
bool SlotExists(const FString& SlotID) const;
void DeleteSlot(const FString& SlotID);
void CommitSeenNode(const FString& CharacterID, const FString& NodeID);
bool WasLastSessionCrash() const;
FString GetCrashRecoveryRunID() const;
void ClearCrashFlag();
void StartAutoSaveTimer();
void StopAutoSaveTimer();
const UObserverSaveGame* GetLoadedSaveData() const;
```

### 3. Delegate 成员
- `FOnSaveCorrupted OnSaveCorrupted` (BlueprintAssignable)

此 Story 只建立骨架（函数签名 + 空实现 / TODO 标记），具体逻辑在后续 Story 中实现。

## Acceptance Criteria
- [ ] AC-1: SaveSystem.Build.cs 存在，依赖 Core/CoreUObject/Engine/ObserverCore
- [ ] AC-2: USaveSystemSubsystem 继承 UGameInstanceSubsystem，包含所有公开接口声明
- [ ] AC-3: UObserverSaveGame 类继承 USaveGame，包含基础 UPROPERTY 字段声明（骨架）
- [ ] AC-4: PostInit() 方法存在且可被 UObserverGameInstance::PostInitSystems() 调用
- [ ] AC-5: 模块编译通过，USaveSystemSubsystem 可通过 GetSubsystem<T>() 发现
- [ ] AC-6: SaveMigrator 骨架文件存在

## Test Evidence
- **Type**: Unit
- **Path**: tests/unit/save-system/test_subsystem_creation.cpp

## Dependencies
- Blocked by: S-001 (ObserverCore 模块), S-003 (FProgressSaveData/FNarrativeSaveData 结构体), S-004 (FOnSaveCorrupted Delegate)
- Blocks: S-007, S-008, S-009, S-010
