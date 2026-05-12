# S-010: 实现自动存档和崩溃恢复

## Meta
- **Epic**: E-002 存档系统 (Save System)
- **Type**: Logic
- **Priority**: P1 (must-have)
- **Effort**: M
- **Status**: Ready

## GDD Requirements
- TR-S11-004: Auto-save every 30s during RUN_ACTIVE (ObservationProgress increments only)
- TR-S11-005: Crash recovery via bRunInProgress flag
- TR-S11-007: Corruption: rename to _corrupted_[timestamp].sav, reset to new game, no crash

## ADR Guidance
- ADR-005: S11.OnRunStarted 设置 bRunInProgress=true 并 StartAutoSaveTimer()
- ADR-005: S11.OnRunEnded 时设置 bRunInProgress=false 并 StopAutoSaveTimer()
- ADR-003: AutoSave 间隔（30s）必须来自 DataAsset，不可硬编码
- ADR-002: S11 通过订阅 S05 的 OnRunStarted/OnRunEnded 事件触发

## Control Manifest Rules
- S11-03: 存档配置（AutoSave 间隔等）必须来自 DataAsset
- S11-05: 存档/读档操作必须异步执行
- G-05: 跨系统通信通过事件总线（S11 订阅 S05 的 OnRunStarted/OnRunEnded）
- G-07: 订阅事件在 BeginPlay/PostInit 完成；解除绑定在 EndPlay/Deinitialize
- G-09: AutoSaveIntervalSeconds 存储在 DataAsset
- N-05: 禁止在 Tick 中同步 IO
- N-15: 禁止硬编码数值常量（如 30s 间隔）

## Description
实现自动存档计时器和崩溃恢复完整机制：

### 1. AutoSave 计时器

**StartAutoSaveTimer():**
- 创建 FTimerHandle，按 DataAsset 配置的间隔（默认 30s）定时触发
- 触发时调用 SaveToSlot("slot_auto", Callback)（异步，通过 FIFO 队列）
- AutoSave 仅保存 ObservationProgress 增量（不是全量数据）—— 具体保存什么由调用者决定

**StopAutoSaveTimer():**
- 清除 FTimerHandle
- 取消队列中等待的 AutoSave 请求

### 2. 崩溃恢复机制

**写入时（OnRunStarted 处理）：**
1. 设置 `UObserverSaveGame.bRunInProgress = true`
2. 设置 `UObserverSaveGame.LastRunID = RunConfig.GenerateRunID()`
3. 立即执行一次 SaveToSlot("slot_auto") 将崩溃标记写入磁盘
4. StartAutoSaveTimer()

**运行结束时（OnRunEnded 处理）：**
1. StopAutoSaveTimer()
2. 设置 `bRunInProgress = false`
3. 清除 `LastRunID`
4. 执行最终存档（包含完整进度数据）

**检测时（PostInit 阶段 -- S-008 已实现基础）：**
- 如果加载的存档 bRunInProgress == true，说明上次运行中崩溃
- 保持 bRunInProgress 状态，等待上层系统（S05）通过 WasLastSessionCrash() 查询
- S05 决定是否恢复（显示恢复提示）或放弃（ClearCrashFlag）

### 3. DataAsset 配置 (USaveSystemConfig)
```cpp
UCLASS()
class USaveSystemConfig : public UDataAsset
{
    UPROPERTY(EditAnywhere, Category="AutoSave",
              meta=(ClampMin="5.0", ClampMax="300.0",
                    ToolTip="Auto-save interval in seconds during RUN_ACTIVE"))
    float AutoSaveIntervalSeconds = 30.0f;

    UPROPERTY(EditAnywhere, Category="Slots",
              meta=(ToolTip="Maximum number of manual save slots"))
    int32 MaxManualSlots = 1;

    UPROPERTY(EditAnywhere, Category="Recovery",
              meta=(ToolTip="Whether to enable crash recovery feature"))
    bool bEnableCrashRecovery = true;
};
```

### 4. 事件绑定
- 在 PostInit 中绑定 S05 的 OnRunStarted 和 OnRunEnded 事件
- 注意：Sprint 1 中 S05 尚未实现，因此绑定代码需要容忍 S05 subsystem 为 nullptr 的情况（降级模式）

## Acceptance Criteria
- [ ] AC-1: StartAutoSaveTimer() 按 DataAsset 配置的间隔定时触发存档
- [ ] AC-2: StopAutoSaveTimer() 正确清除计时器，不再触发
- [ ] AC-3: OnRunStarted 处理：设置 bRunInProgress=true，写入磁盘，启动计时器
- [ ] AC-4: OnRunEnded 处理：停止计时器，设置 bRunInProgress=false，执行最终存档
- [ ] AC-5: 崩溃恢复检测：模拟崩溃（加载带 bRunInProgress=true 的存档），WasLastSessionCrash() 返回 true
- [ ] AC-6: ClearCrashFlag() 清除标记并持久化
- [ ] AC-7: USaveSystemConfig DataAsset 存在，AutoSaveIntervalSeconds 可在编辑器中调整
- [ ] AC-8: DataAsset 加载实现三级回退：指定路径 -> 默认路径 -> CDO + 错误日志
- [ ] AC-9: S05 不存在时（降级模式），AutoSave 不启动但不崩溃

## Test Evidence
- **Type**: Integration
- **Path**: tests/integration/save-system/test_auto_save_crash_recovery.cpp

## Dependencies
- Blocked by: S-008 (SaveToSlot 核心流程和 FIFO 队列)
- Blocks: 无（S05 RunLoop 在后续 Epic 中将消费崩溃恢复接口）
